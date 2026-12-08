#include <string.h>
#include <inttypes.h>
#include <stdlib.h>
#include "bridge.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#define LINK UART_NUM_1

void Bridge_Init(void)
{
    const uart_config_t config = {
        .baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    ESP_ERROR_CHECK(uart_param_config(LINK, &config));
    ESP_ERROR_CHECK(uart_set_pin(LINK, CONFIG_HG_UART_TX, CONFIG_HG_UART_RX, -1, -1, -1, -1));
    ESP_ERROR_CHECK(uart_driver_install(LINK, 2048, 0, 0, NULL, 0));
}

static esp_err_t Send(uint32_t command, uint32_t offset, const void *data, size_t size)
{
    const OtaRequest request = {OTA_REQUEST_MAGIC, command, offset, size};
    uint32_t crc = ~ota_crc_update(ota_crc_update(UINT32_MAX, &request, sizeof(request)), data, size);
    if (uart_write_bytes(LINK, &request, sizeof(request)) != sizeof(request) ||
        (size && uart_write_bytes(LINK, data, size) != (int)size) ||
        uart_write_bytes(LINK, &crc, sizeof(crc)) != sizeof(crc)) return ESP_FAIL;
    return uart_wait_tx_done(LINK, pdMS_TO_TICKS(500));
}

static bool Exchange(uint32_t command, uint32_t offset, const void *data, size_t size,
                     uint32_t timeout_ms, OtaReply *reply)
{
    size_t received = 0;
    uint8_t *frame = (uint8_t *)reply;
    const int64_t expires = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
    uart_flush_input(LINK);
    if (Send(command, offset, data, size) != ESP_OK) return false;
    while (esp_timer_get_time() < expires) {
        uint8_t byte;
        if (uart_read_bytes(LINK, &byte, 1, pdMS_TO_TICKS(20)) != 1) continue;
        if (received < sizeof(reply->magic)) {
            received = ota_sync_push(OTA_REPLY_MAGIC, received, byte);
            if (received == sizeof(reply->magic)) reply->magic = OTA_REPLY_MAGIC;
            continue;
        }
        frame[received++] = byte;
        if (received != sizeof(*reply)) continue;
        if (reply->command == command && reply->crc == ota_crc(reply, offsetof(OtaReply, crc))) {
            return reply->status == OTA_OK;
        }
        received = 0;
    }
    return false;
}

static bool WaitStatus(uint32_t mode, uint32_t timeout_ms, OtaReply *reply)
{
    const int64_t expires = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
    while (esp_timer_get_time() < expires) {
        if (Exchange(OTA_STATUS, 0, NULL, 0, 500, reply) && reply->value == mode &&
            (reply->slot < 2 || (mode == OTA_BOOTLOADER && reply->slot == OTA_NO_SLOT))) return true;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    return false;
}

const char *Bridge_CheckVersion(uint32_t version, OtaReply *reply)
{
    if (!Exchange(OTA_STATUS, 0, NULL, 0, 800, reply)) return "stm32_unreachable";
    const bool valid = (reply->slot < 2 && (reply->value == OTA_APPLICATION || reply->value == OTA_BOOTLOADER)) ||
                       (reply->slot == OTA_NO_SLOT && reply->value == OTA_BOOTLOADER);
    return valid && reply->version < version ? NULL : "incompatible_version";
}

const char *Bridge_Update(const esp_partition_t *partition, const OtaPackage *package, uint32_t *active_slot)
{
    OtaReply reply;
    OtaImage image = {0};
    uint32_t offset;
    size_t position = 0;
    uint8_t *chunk = malloc(OTA_CHUNK_SIZE);
    const char *error;
    if (!chunk) return "low_memory";

    error = Bridge_CheckVersion(package->version, &reply);
    if (!error && reply.value == OTA_APPLICATION &&
               (Send(OTA_ENTER, 0, NULL, 0) != ESP_OK || !WaitStatus(OTA_BOOTLOADER, 7000, &reply))) {
        error = "bootloader_unreachable";
    }

    if (!error) {
        image.slot = reply.slot == 0 ? 1 : 0;
        image.version = package->version;
        image.length = package->length[image.slot];
        image.crc = package->crc[image.slot];
        position = sizeof(*package) + (image.slot ? package->length[0] : 0);
        if (!Exchange(OTA_BEGIN, 0, &image, sizeof(image), 30000, &reply)) error = "stm32_erase_failed";
    }

    for (offset = 0; !error && offset < image.length;) {
        uint32_t count = image.length - offset;
        if (count > OTA_CHUNK_SIZE) count = OTA_CHUNK_SIZE;
        if (esp_partition_read(partition, position + offset, chunk, count) != ESP_OK) {
            error = "staging_read_failed";
        } else if (!Exchange(OTA_DATA, offset, chunk, count, 2500, &reply) || reply.value != offset + count) {
            error = "stm32_write_failed";
        }
        offset += count;
    }
    free(chunk);
    if (error) return error;
    if (!Exchange(OTA_FINISH, offset, NULL, 0, 5000, &reply)) return "stm32_verify_failed";
    if (!Exchange(OTA_RUN, 0, NULL, 0, 2500, &reply)) return "stm32_reboot_unconfirmed";
    vTaskDelay(pdMS_TO_TICKS(200));
    if (!WaitStatus(OTA_APPLICATION, 45000, &reply)) return "stm32_boot_unconfirmed";
    if (reply.version != image.version || reply.slot != image.slot) return "stm32_rolled_back";
    *active_slot = reply.slot;
    return NULL;
}
