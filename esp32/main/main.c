#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "sdkconfig.h"
#include "setup_http.h"
#include "state_json.h"
#include "wifi_setup.h"

#define LINK_UART UART_NUM_1
#define LINK_BAUD 115200
#define HTTP_PORT 80

static const char *const TAG = "homeguard";
static HgTelemetry telemetry;
static SemaphoreHandle_t telemetry_lock;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void read_stm32(void *arg)
{
    (void)arg;
    uint8_t data[128];
    for (;;) {
        const int count = uart_read_bytes(LINK_UART, data, sizeof(data), pdMS_TO_TICKS(100));
        if (count > 0) {
            xSemaphoreTake(telemetry_lock, portMAX_DELAY);
            hg_telemetry_feed(&telemetry, data, (size_t)count, now_ms());
            xSemaphoreGive(telemetry_lock);
        }
    }
}

static void start_uart(void)
{
    const uart_config_t config = {
        .baud_rate = LINK_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    ESP_ERROR_CHECK(uart_driver_install(LINK_UART, 1024, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LINK_UART, &config));
    ESP_ERROR_CHECK(uart_set_pin(LINK_UART, UART_PIN_NO_CHANGE, CONFIG_HG_UART_RX_GPIO,
                                UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(gpio_set_pull_mode(CONFIG_HG_UART_RX_GPIO, GPIO_PULLUP_ONLY));
    if (xTaskCreate(read_stm32, "stm32_rx", 3072, NULL, 5, NULL) != pdPASS) {
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }
    ESP_LOGI(TAG, "STM32 UART RX GPIO %d, %d 8N1", CONFIG_HG_UART_RX_GPIO, LINK_BAUD);
}

static esp_err_t state_handler(httpd_req_t *request)
{
    HgSnapshot state;
    xSemaphoreTake(telemetry_lock, portMAX_DELAY);
    const uint32_t time = now_ms();
    hg_telemetry_snapshot(&telemetry, &state, time);
    xSemaphoreGive(telemetry_lock);

    HgNetwork network;
    hg_wifi_get_network(hg_setup_request_is_direct(request), &network);

    network.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    network.min_heap_bytes = esp_get_minimum_free_heap_size();
    char json[1536];
    const size_t length = hg_state_json(json, sizeof(json), &state, &network, time);
    if (length == 0) {
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Snapshot too large");
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_send(request, json, (ssize_t)length);
}

static void start_http(void)
{
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = HTTP_PORT;
    config.stack_size = 6144;
    config.lru_purge_enable = true;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    const httpd_uri_t route = {.uri = "/api/state", .method = HTTP_GET, .handler = state_handler};
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &route));
    ESP_ERROR_CHECK(hg_setup_register_routes(server));
}

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    telemetry_lock = xSemaphoreCreateMutex();
    if (telemetry_lock == NULL) {
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }
    start_uart();
    hg_wifi_start();
    start_http();
}
