idf_component_register(
    SRCS "wifi.c"
    INCLUDE_DIRS "."
    REQUIRES esp_wifi mqtt_app esp_event esp_netif nvs_flash web_server app_config
)