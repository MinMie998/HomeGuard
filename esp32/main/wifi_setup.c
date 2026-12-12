#include "wifi_setup.h"

#include <stdio.h>
#include <string.h>

#include "bootloader_random.h"
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "portal_dns.h"
#include "sdkconfig.h"

#define BOOT_BUTTON GPIO_NUM_0
#define BOOT_HOLD_MS 3000
#define RETRY_MS 3000
#define STA_STOP_TIMEOUT_MS 2000
#define SETUP_FALLBACK_MS 30000
#define TRIAL_TIMEOUT_MS 25000
#define PORTAL_CLOSE_MS 60000
#define SCAN_TIMEOUT_MS 9000
#define SCAN_RETRY_MS 200

typedef enum {
    WIFI_START,
    WIFI_STOP,
    WIFI_DISCONNECT,
    WIFI_GOT_IP,
    WIFI_LOST_IP,
    WIFI_SUBMIT,
    WIFI_SCAN_REQUEST,
    WIFI_SCAN_DONE
} MessageType;

typedef struct {
    MessageType type;
    union {
        esp_ip4_addr_t ip;
        HgWifiCredentials credentials;
        bool scan_ok;
    } value;
} WifiMessage;

static const char *const TAG = "wifi_setup";
static esp_netif_t *station_netif;
static esp_netif_t *portal_netif;
static QueueHandle_t messages;
static SemaphoreHandle_t status_lock;
static nvs_handle_t storage;
static wifi_config_t portal_config;
static HgWifiStatus live;
static HgWifiStatus published;
static bool queued_submission;
static bool queued_scan;
static HgWifiScan scan;
static HgWifiScan published_scan;
static bool driver_scanning;
static int64_t scan_deadline;
static int64_t scan_start_at;

/* Wi-Fi 工作任务是下面这些连接状态和 NVS 配置的唯一写入者。 */
static HgWifiCredentials saved;
static HgWifiCredentials trial;
static bool has_saved;
static bool trial_active;
static bool station_enabled;
static bool station_stopping;
static int64_t retry_at;
static int64_t stop_by;
static int64_t offline_since;
static int64_t trial_deadline;
static int64_t close_at;
/* 自动回退热点在恢复后关闭，手动开启的配网入口保留。 */
static bool auto_close;
static unsigned missed_events;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void publish(bool consumed_submission, bool consumed_scan)
{
    xSemaphoreTake(status_lock, portMAX_DELAY);
    published = live;
    published_scan = scan;
    if (consumed_submission) {
        queued_submission = false;
    }
    if (consumed_scan) {
        queued_scan = false;
    }
    xSemaphoreGive(status_lock);
}

void hg_wifi_get_status(HgWifiStatus *out)
{
    xSemaphoreTake(status_lock, portMAX_DELAY);
    *out = published;
    if (queued_submission) {
        out->phase = HG_WIFI_CONNECTING;
        out->error = NULL;
        out->station_ip.addr = 0;
    }
    xSemaphoreGive(status_lock);
}

void hg_wifi_get_scan(HgWifiScan *out)
{
    xSemaphoreTake(status_lock, portMAX_DELAY);
    *out = published_scan;
    if (queued_scan) {
        out->phase = HG_SCAN_RUNNING;
    }
    xSemaphoreGive(status_lock);
}

bool hg_wifi_request_scan(void)
{
    const WifiMessage msg = {.type = WIFI_SCAN_REQUEST};
    xSemaphoreTake(status_lock, portMAX_DELAY);
    bool accepted = published.portal_open && !queued_submission &&
                    published.phase != HG_WIFI_CONNECTING;
    if (accepted && !queued_scan && published_scan.phase != HG_SCAN_RUNNING) {
        accepted = xQueueSend(messages, &msg, 0) == pdTRUE;
        queued_scan = accepted;
    }
    xSemaphoreGive(status_lock);
    return accepted;
}

bool hg_wifi_submit(const HgWifiCredentials *credentials)
{
    if (!hg_wifi_credentials_valid(credentials)) {
        return false;
    }
    const WifiMessage msg = {.type = WIFI_SUBMIT, .value.credentials = *credentials};
    xSemaphoreTake(status_lock, portMAX_DELAY);
    const bool accepted = published.portal_open && !queued_submission &&
                          published.phase != HG_WIFI_CONNECTING &&
                          xQueueSend(messages, &msg, 0) == pdTRUE;
    if (accepted) {
        queued_submission = true;
    }
    xSemaphoreGive(status_lock);
    return accepted;
}

static void log_portal(void)
{
    esp_netif_ip_info_t info;
    ESP_ERROR_CHECK(esp_netif_get_ip_info(portal_netif, &info));
    ESP_LOGI(TAG, "Setup Wi-Fi: %s, password: %s, open http://" IPSTR "/",
             (const char *)portal_config.ap.ssid, (const char *)portal_config.ap.password,
             IP2STR(&info.ip));
}

static void set_portal(bool open)
{
    if (live.portal_open != open) {
        const wifi_mode_t mode = open ? (station_enabled ? WIFI_MODE_APSTA : WIFI_MODE_AP) : WIFI_MODE_STA;
        const esp_err_t error = esp_wifi_set_mode(mode);
        if (error != ESP_OK) {
            ESP_LOGW(TAG, "Set Wi-Fi mode: %s", esp_err_to_name(error));
            return;
        }
        live.portal_open = open;
    }
    if (open) {
        log_portal();
    }
}

static esp_err_t set_station_config(const HgWifiCredentials *credentials)
{
    wifi_config_t config = {.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK};
    memcpy(config.sta.ssid, credentials->ssid, strlen(credentials->ssid));
    memcpy(config.sta.password, credentials->password, strlen(credentials->password));
    return esp_wifi_set_config(WIFI_IF_STA, &config);
}

static void start_station(void)
{
    if (!trial_active && !has_saved) {
        return;
    }
    esp_err_t error = esp_wifi_set_mode(live.portal_open ? WIFI_MODE_APSTA : WIFI_MODE_STA);
    if (error == ESP_OK) {
        station_enabled = true;
        error = set_station_config(trial_active ? &trial : &saved);
    }
    if (error == ESP_OK) {
        retry_at = now_ms();
    } else {
        ESP_LOGW(TAG, "Set station config: %s", esp_err_to_name(error));
        if (trial_active) {
            trial_deadline = now_ms();
        }
    }
}

/* 先停止旧 STA，再从 STA_STOP 启动试连，旧网络的 DHCP 事件不会当作新配置成功。 */
static void switch_station(void)
{
    retry_at = 0;
    live.station_ip.addr = 0;
    if (station_stopping) {
        return;
    }
    if (!station_enabled) {
        start_station();
        return;
    }
    const esp_err_t error = esp_wifi_set_mode(WIFI_MODE_AP);
    if (error == ESP_OK) {
        station_stopping = true;
        stop_by = now_ms() + STA_STOP_TIMEOUT_MS;
    } else {
        ESP_LOGW(TAG, "Stop station: %s", esp_err_to_name(error));
        if (trial_active) {
            trial_deadline = now_ms();
        }
    }
}

static void resume_station(void)
{
    station_enabled = false;
    station_stopping = false;
    start_station();
}

static void fail_trial(const char *error)
{
    trial_active = false;
    memset(&trial, 0, sizeof(trial));
    live.phase = HG_WIFI_FAILED;
    live.error = error;
    /* 试连失败仍保留原配置，网关在后台恢复原网络。 */
    switch_station();
}

static void got_ip(esp_ip4_addr_t ip)
{
    wifi_ap_record_t access_point;
    if (!station_enabled || station_stopping || !ip.addr ||
        esp_wifi_sta_get_ap_info(&access_point) != ESP_OK) {
        return;
    }
    if (trial_active && strcmp((const char *)access_point.ssid, trial.ssid) != 0) {
        return;
    }
    live.station_ip = ip;
    retry_at = 0;
    ESP_LOGI(TAG, "Gateway API: http://" IPSTR "/api/state", IP2STR(&ip));
    if (trial_active) {
        esp_err_t error = nvs_set_blob(storage, "station", &trial, sizeof(trial));
        if (error == ESP_OK) {
            error = nvs_commit(storage);
        }
        if (error != ESP_OK) {
            ESP_LOGE(TAG, "Save Wi-Fi settings: %s", esp_err_to_name(error));
            fail_trial("storage_failed");
            return;
        }
        saved = trial;
        has_saved = true;
        trial_active = false;
        memset(&trial, 0, sizeof(trial));
        auto_close = true;
        live.error = NULL;
    }
    /* 回滚时保留刚才的试连失败结果，原网络是否恢复由 station_ip 表示。 */
    if (live.phase != HG_WIFI_FAILED) live.phase = HG_WIFI_CONNECTED;
    if (live.portal_open && auto_close && !close_at) {
        close_at = now_ms() + PORTAL_CLOSE_MS;
    }
}

static void stop_scan(void)
{
    if (driver_scanning) {
        /* 停止事件稍后到达时，由 finish_scan 释放驱动结果。 */
        (void)esp_wifi_scan_stop();
    }
    scan.phase = HG_SCAN_IDLE;
    scan.count = 0;
}

static bool supports_portal(wifi_auth_mode_t mode)
{
    return mode == WIFI_AUTH_WPA2_PSK || mode == WIFI_AUTH_WPA_WPA2_PSK ||
           mode == WIFI_AUTH_WPA3_PSK || mode == WIFI_AUTH_WPA2_WPA3_PSK;
}

static void finish_scan(bool ok)
{
    const bool collect = driver_scanning && scan.phase == HG_SCAN_RUNNING && ok;
    driver_scanning = false;
    if (collect) {
        wifi_ap_record_t record;
        scan.count = 0;
        while (esp_wifi_scan_get_ap_record(&record) == ESP_OK) {
            if (supports_portal(record.authmode) &&
                strcmp((const char *)record.ssid, (const char *)portal_config.ap.ssid) != 0) {
                hg_wifi_scan_add(&scan, (const char *)record.ssid, record.rssi);
            }
        }
        scan.phase = HG_SCAN_READY;
    } else if (scan.phase == HG_SCAN_RUNNING) {
        scan.phase = HG_SCAN_FAILED;
        scan.count = 0;
    }
    (void)esp_wifi_clear_ap_list();
}

static void update_scan(int64_t time)
{
    if (driver_scanning && time >= scan_deadline) {
        (void)esp_wifi_scan_stop();
        finish_scan(false);
    }
    if (scan.phase != HG_SCAN_RUNNING || driver_scanning || time < scan_start_at) {
        return;
    }
    if (time >= scan_deadline || trial_active || !live.portal_open) {
        finish_scan(false);
        return;
    }
    if (station_stopping) {
        return;
    }

    /* ESP32-S3 需开启 STA 才能扫描，配网热点继续工作。 */
    if (!station_enabled) {
        if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK) {
            finish_scan(false);
            return;
        }
        station_enabled = true;
    }
    const wifi_scan_config_t config = {
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active = {.min = 25, .max = 100},
        .home_chan_dwell_time = 35
    };
    const esp_err_t error = esp_wifi_scan_start(&config, false);
    if (error == ESP_OK) {
        driver_scanning = true;
    } else if (error == ESP_ERR_WIFI_STATE || error == ESP_ERR_WIFI_NOT_STARTED) {
        scan_start_at = time + SCAN_RETRY_MS;
    } else {
        ESP_LOGW(TAG, "Scan: %s", esp_err_to_name(error));
        finish_scan(false);
    }
}

static void on_message(const WifiMessage *msg)
{
    switch (msg->type) {
    case WIFI_START:
        if (station_enabled && !station_stopping && !live.station_ip.addr &&
            (has_saved || trial_active)) {
            retry_at = now_ms();
        }
        break;
    case WIFI_STOP:
        if (station_stopping) {
            resume_station();
        }
        break;
    case WIFI_DISCONNECT:
    case WIFI_LOST_IP:
        close_at = 0;
        if (live.station_ip.addr) {
            offline_since = now_ms();
        }
        live.station_ip.addr = 0;
        if (live.phase == HG_WIFI_CONNECTED) {
            live.phase = HG_WIFI_WAITING;
        }
        if (station_enabled && !station_stopping &&
            (trial_active || has_saved)) {
            retry_at = now_ms() + RETRY_MS;
        }
        break;
    case WIFI_GOT_IP:
        got_ip(msg->value.ip);
        break;
    case WIFI_SUBMIT:
        stop_scan();
        auto_close = false;
        trial = msg->value.credentials;
        trial_active = true;
        trial_deadline = now_ms() + TRIAL_TIMEOUT_MS;
        close_at = 0;
        live.phase = HG_WIFI_CONNECTING;
        live.error = NULL;
        switch_station();
        break;
    case WIFI_SCAN_REQUEST:
        if (live.portal_open && !trial_active) {
            scan.phase = HG_SCAN_RUNNING;
            scan.count = 0;
            scan_start_at = now_ms();
            scan_deadline = scan_start_at + SCAN_TIMEOUT_MS;
        }
        break;
    case WIFI_SCAN_DONE:
        finish_scan(msg->value.scan_ok);
        break;
    }
}

static void wifi_worker(void *arg)
{
    (void)arg;
#if CONFIG_HG_UART_RX_GPIO != 0
    int64_t button_since = -1;
    bool button_handled = false;
#endif
    for (;;) {
        WifiMessage msg = {0};
        const bool received = xQueueReceive(messages, &msg, pdMS_TO_TICKS(100)) == pdTRUE;
        if (received) {
            on_message(&msg);
        }
        /* 队列溢出时先处理旧事件，再向驱动核实实际连接，避免沿用失效 IP。 */
        if (!uxQueueMessagesWaiting(messages) &&
            __atomic_exchange_n(&missed_events, 0U, __ATOMIC_RELAXED)) {
            ESP_LOGW(TAG, "Wi-Fi queue overflow, checking station");
            esp_netif_ip_info_t info;
            wifi_ap_record_t ap;
            if (station_enabled && !station_stopping) {
                if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK &&
                    esp_netif_get_ip_info(station_netif, &info) == ESP_OK && info.ip.addr) {
                    got_ip(info.ip);
                } else {
                    const WifiMessage lost = {.type = WIFI_DISCONNECT};
                    on_message(&lost);
                }
            }
        }
        const int64_t time = now_ms();
        if (trial_active && time >= trial_deadline) {
            fail_trial("connect_timeout");
        }
        if (station_stopping && time >= stop_by) {
            /* 即使停止事件没进入队列，也能从已切好的 AP 模式恢复。 */
            wifi_mode_t mode;
            if (esp_wifi_get_mode(&mode) == ESP_OK && mode == WIFI_MODE_AP) {
                resume_station();
            } else {
                ESP_LOGW(TAG, "Waiting for STA stop");
                stop_by = time + STA_STOP_TIMEOUT_MS;
            }
        }
        update_scan(time);
        if (retry_at != 0 && time >= retry_at && scan.phase != HG_SCAN_RUNNING) {
            const esp_err_t error = esp_wifi_connect();
            retry_at = error == ESP_OK ? 0 : time + RETRY_MS;
        }
        if (!live.portal_open && !live.station_ip.addr && time - offline_since >= SETUP_FALLBACK_MS) {
            set_portal(true);
            auto_close = live.portal_open;
        }
#if CONFIG_HG_UART_RX_GPIO != 0
        if (gpio_get_level(BOOT_BUTTON) != 0) {
            button_since = -1;
            button_handled = false;
        } else if (button_since < 0) {
            button_since = time;
        } else if (!button_handled && time - button_since >= BOOT_HOLD_MS) {
            button_handled = true;
            auto_close = false;
            close_at = 0;
            set_portal(true);
        }
#endif
        if (close_at != 0 && time >= close_at) {
            close_at = 0;
            if (live.station_ip.addr && !trial_active) {
                xSemaphoreTake(status_lock, portMAX_DELAY);
                if (!queued_submission) {
                    stop_scan();
                    set_portal(false);
                    if (live.portal_open) close_at = time + RETRY_MS;
                    published = live;
                }
                xSemaphoreGive(status_lock);
            }
        }
        publish(received && msg.type == WIFI_SUBMIT, received && msg.type == WIFI_SCAN_REQUEST);
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    WifiMessage msg = {0};
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        msg.type = WIFI_GOT_IP;
        msg.value.ip = event->ip_info.ip;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP) {
        msg.type = WIFI_LOST_IP;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        const wifi_event_sta_scan_done_t *event = data;
        msg.type = WIFI_SCAN_DONE;
        msg.value.scan_ok = event->status == 0;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        msg.type = WIFI_START;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_STOP) {
        msg.type = WIFI_STOP;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        msg.type = WIFI_DISCONNECT;
    } else {
        return;
    }
    if (xQueueSend(messages, &msg, 0) != pdTRUE) {
        __atomic_fetch_add(&missed_events, 1U, __ATOMIC_RELAXED);
    }
}

static void read_setup_password(void)
{
    uint32_t secret[2];
    size_t length = sizeof(secret);
    const esp_err_t result = nvs_get_blob(storage, "ap_secret", secret, &length);
    if (result != ESP_OK || length != sizeof(secret)) {
        /* 在启动 Wi-Fi 前启用内部熵源，生成每台设备独有的初始配网密码。 */
        bootloader_random_enable();
        esp_fill_random(secret, sizeof(secret));
        bootloader_random_disable();
        ESP_ERROR_CHECK(nvs_set_blob(storage, "ap_secret", secret, sizeof(secret)));
        ESP_ERROR_CHECK(nvs_commit(storage));
    }
    /* 格式固定为 8 位数字，前导零也保留。每台设备沿用 NVS 内的随机数。 */
    const uint64_t saved_secret = (uint64_t)secret[0] << 32 | secret[1];
    snprintf((char *)portal_config.ap.password, sizeof(portal_config.ap.password), "%08lu",
             (unsigned long)(saved_secret % 100000000U));
}

void hg_wifi_start(void)
{
    ESP_ERROR_CHECK(nvs_open("hg_wifi", NVS_READWRITE, &storage));
    size_t length = sizeof(saved);
    has_saved = nvs_get_blob(storage, "station", &saved, &length) == ESP_OK &&
                length == sizeof(saved) && hg_wifi_credentials_valid(&saved);
    messages = xQueueCreate(12, sizeof(WifiMessage));
    status_lock = xSemaphoreCreateMutex();
    if (!messages || !status_lock) {
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    portal_config.ap.channel = 1;
    portal_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    portal_config.ap.max_connection = 2;
    portal_config.ap.pmf_cfg.capable = true;
    snprintf((char *)portal_config.ap.ssid, sizeof(portal_config.ap.ssid),
             "HomeGuard-%02X%02X", (unsigned)mac[4], (unsigned)mac[5]);
    read_setup_password();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    station_netif = esp_netif_create_default_wifi_sta();
    portal_netif = esp_netif_create_default_wifi_ap();
    /* 在 DHCP 开始发租约前公布热点自己的 DNS 地址。 */
    ESP_ERROR_CHECK_WITHOUT_ABORT(hg_portal_dns_start(portal_netif));
    const wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, on_event, NULL));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &portal_config));
    if (has_saved) {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(set_station_config(&saved));
        station_enabled = true;
    } else {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        live.portal_open = true;
    }
    ESP_ERROR_CHECK(esp_wifi_start());
    if (live.portal_open) {
        log_portal();
    }

#if CONFIG_HG_UART_RX_GPIO != 0
    const gpio_config_t button = {
        .pin_bit_mask = 1ULL << BOOT_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE
    };
    ESP_ERROR_CHECK(gpio_config(&button));
#endif
    offline_since = now_ms();
    publish(false, false);
    if (xTaskCreate(wifi_worker, "wifi_setup", 4096, NULL, 4, NULL) != pdPASS) {
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }
}

bool hg_wifi_is_portal_ip(esp_ip4_addr_t local_ip)
{
    HgWifiStatus status;
    esp_netif_ip_info_t info;
    hg_wifi_get_status(&status);
    return status.portal_open && esp_netif_get_ip_info(portal_netif, &info) == ESP_OK &&
           info.ip.addr != 0 && info.ip.addr == local_ip.addr;
}

void hg_wifi_get_network(bool direct, HgNetwork *out)
{
    *out = (HgNetwork){.direct = direct};
    if (direct) {
        esp_netif_ip_info_t info;
        if (esp_netif_get_ip_info(portal_netif, &info) == ESP_OK && info.ip.addr != 0) {
            snprintf(out->ip, sizeof(out->ip), IPSTR, IP2STR(&info.ip));
        }
    } else {
        HgWifiStatus status;
        hg_wifi_get_status(&status);
        if (status.station_ip.addr != 0) {
            snprintf(out->ip, sizeof(out->ip), IPSTR, IP2STR(&status.station_ip));
        }
        wifi_ap_record_t access_point;
        if (esp_wifi_sta_get_ap_info(&access_point) == ESP_OK) {
            out->has_rssi = true;
            out->rssi_dbm = access_point.rssi;
        }
    }
}
