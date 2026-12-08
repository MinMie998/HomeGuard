idf_component_register(SRCS "main.c" "bridge.c"
    INCLUDE_DIRS "../../common" "."
    PRIV_REQUIRES esp_driver_uart esp_event esp_netif esp_wifi esp_http_server esp_partition
                  esp_timer nvs_flash mbedtls)
