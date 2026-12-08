idf_component_register(SRCS "main.c" "telemetry.c" "state_json.c"
                            "wifi_setup.c" "wifi_credentials.c" "wifi_scan.c" "setup_http.c"
                            "portal_dns.c" "captive_dns.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "setup.html"
    PRIV_REQUIRES bootloader_support esp_driver_gpio esp_driver_uart esp_event esp_netif esp_wifi
                  esp_http_server esp_timer esp_hw_support lwip nvs_flash)
