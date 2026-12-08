#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bridge.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "psa/crypto.h"
#include "sdkconfig.h"

static const char *TAG = "homeguard_ota";
static const esp_partition_t *staging;
static mbedtls_svc_key_id_t signing_key;

static int HexDigit(char digit)
{
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
    return -1;
}

static bool LoadSigningKey(void)
{
    uint8_t key[32];
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    if (strlen(CONFIG_HG_OTA_KEY) != sizeof(key) * 2 || psa_crypto_init() != PSA_SUCCESS) return false;
    for (unsigned i = 0; i < sizeof(key); ++i) {
        int high = HexDigit(CONFIG_HG_OTA_KEY[2 * i]);
        int low = HexDigit(CONFIG_HG_OTA_KEY[2 * i + 1]);
        if (high < 0 || low < 0) return false;
        key[i] = (high << 4) | low;
    }
    psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_bits(&attributes, sizeof(key) * 8);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_status_t status = psa_import_key(&attributes, key, sizeof(key), &signing_key);
    volatile uint8_t *clear = key;
    for (unsigned i = 0; i < sizeof(key); ++i) clear[i] = 0;
    psa_reset_key_attributes(&attributes);
    return status == PSA_SUCCESS;
}

static esp_err_t Receive(httpd_req_t *request, void *data, size_t size)
{
    char *bytes = data;
    while (size) {
        int count = httpd_req_recv(request, bytes, size);
        if (count <= 0) return ESP_FAIL;
        bytes += count;
        size -= count;
    }
    return ESP_OK;
}

static bool PackageValid(const OtaPackage *package, size_t size)
{
    if (package->magic != OTA_PACKAGE_MAGIC || !package->version) return false;
    for (unsigned slot = 0; slot < 2; ++slot) {
        uint32_t length = package->length[slot];
        if (length < 8 || length > OTA_SLOT_SIZE || (length & 3u)) return false;
    }
    return size == sizeof(*package) + package->length[0] + package->length[1];
}

static const char *StageImage(httpd_req_t *request, const OtaPackage *package, unsigned slot,
                              size_t offset, uint8_t *buffer)
{
    psa_hash_operation_t hash = PSA_HASH_OPERATION_INIT;
    uint32_t crc = UINT32_MAX;
    const char *error = NULL;
    if (psa_hash_setup(&hash, PSA_ALG_SHA_256) != PSA_SUCCESS) return "hash_init_failed";

    for (size_t remaining = package->length[slot]; remaining && !error;) {
        size_t count = remaining < 4096 ? remaining : 4096;
        if (Receive(request, buffer, count) != ESP_OK) error = "upload_interrupted";
        else if (esp_partition_write(staging, offset, buffer, count) != ESP_OK) error = "staging_write_failed";
        else if (esp_partition_read(staging, offset, buffer, count) != ESP_OK) error = "staging_read_failed";
        else if (psa_hash_update(&hash, buffer, count) != PSA_SUCCESS) error = "hash_update_failed";
        if (!error) crc = ota_crc_update(crc, buffer, count);
        offset += count;
        remaining -= count;
    }
    if (!error && ~crc != package->crc[slot]) error = "image_crc_mismatch";
    if (!error && psa_hash_verify(&hash, package->sha256[slot], sizeof(package->sha256[slot])) != PSA_SUCCESS) {
        error = "image_hash_mismatch";
    }
    psa_hash_abort(&hash);
    return error;
}

static const char *StagePackage(httpd_req_t *request, OtaPackage *package)
{
    if (request->content_len > staging->size || request->content_len < sizeof(*package) ||
        Receive(request, package, sizeof(*package)) != ESP_OK ||
        !PackageValid(package, request->content_len)) return "invalid_package";

    /* 先验清单再擦 Flash。清单中的镜像哈希也在认证范围内。 */
    if (psa_mac_verify(signing_key, PSA_ALG_HMAC(PSA_ALG_SHA_256), (const uint8_t *)package,
                       offsetof(OtaPackage, hmac), package->hmac, sizeof(package->hmac)) != PSA_SUCCESS) {
        return "authentication_failed";
    }
    OtaReply reply;
    const char *error = Bridge_CheckVersion(package->version, &reply);
    if (error) return error;

    uint8_t *buffer = malloc(4096);
    if (!buffer) return "low_memory";
    const size_t erase_size = (request->content_len + 4095u) & ~4095u;
    if (esp_partition_erase_range(staging, 0, erase_size) != ESP_OK) {
        error = "staging_erase_failed";
    } else {
        error = StageImage(request, package, 0, sizeof(*package), buffer);
        if (!error) error = StageImage(request, package, 1, sizeof(*package) + package->length[0], buffer);
    }
    free(buffer);
    return error;
}

static esp_err_t Upload(httpd_req_t *request)
{
    OtaPackage package;
    uint32_t slot = OTA_NO_SLOT;
    char response[100];
    const char *error = StagePackage(request, &package);
    if (!error) error = Bridge_Update(staging, &package, &slot);

    httpd_resp_set_type(request, "application/json");
    if (error) {
        ESP_LOGW(TAG, "STM32 OTA did not complete: %s", error);
        httpd_resp_set_status(request, "409 Conflict");
        httpd_resp_set_hdr(request, "Connection", "close");
        snprintf(response, sizeof(response), "{\"ok\":false,\"error\":\"%s\"}", error);
        httpd_resp_sendstr(request, response);
        /* 失败时可能仍有未读的请求内容，关闭本次连接。 */
        return ESP_FAIL;
    }
    snprintf(response, sizeof(response), "{\"ok\":true,\"version\":%" PRIu32 ",\"slot\":\"%c\"}",
             package.version, slot == 0 ? 'A' : 'B');
    ESP_LOGI(TAG, "STM32 confirmed version %" PRIu32 " in slot %c", package.version, slot == 0 ? 'A' : 'B');
    return httpd_resp_sendstr(request, response);
}

static void WifiEvent(void *argument, esp_event_base_t base, int32_t id, void *data)
{
    (void)argument;
    if (base == WIFI_EVENT && (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED)) {
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "STM32 OTA listening at http://" IPSTR ":8080/stm32/ota", IP2STR(&event->ip_info.ip));
    }
}

void app_main(void)
{
    size_t ssid_length = strlen(CONFIG_HG_WIFI_SSID);
    if (!ssid_length || ssid_length > 32 || strlen(CONFIG_HG_WIFI_PASSWORD) > 63 || !LoadSigningKey()) {
        ESP_LOGE(TAG, "Set Wi-Fi and a 64-hex OTA signing key in menuconfig");
        return;
    }
    staging = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "stm32");
    if (!staging || staging->size < sizeof(OtaPackage) + 2 * OTA_SLOT_SIZE) {
        ESP_LOGE(TAG, "STM32 staging partition is missing or too small");
        return;
    }

    Bridge_Init();
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    if (!esp_netif_create_default_wifi_sta()) {
        ESP_LOGE(TAG, "Cannot allocate station network interface");
        return;
    }
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t wifi = {0};
    memcpy(wifi.sta.ssid, CONFIG_HG_WIFI_SSID, ssid_length);
    memcpy(wifi.sta.password, CONFIG_HG_WIFI_PASSWORD, strlen(CONFIG_HG_WIFI_PASSWORD));
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, WifiEvent, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, WifiEvent, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi));
    ESP_ERROR_CHECK(esp_wifi_start());

    httpd_handle_t server = NULL;
    httpd_config_t http = HTTPD_DEFAULT_CONFIG();
    http.server_port = 8080;
    http.stack_size = 8192;
    http.recv_wait_timeout = 10;
    const httpd_uri_t route = {.uri = "/stm32/ota", .method = HTTP_POST, .handler = Upload};
    ESP_ERROR_CHECK(httpd_start(&server, &http));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &route));
}
