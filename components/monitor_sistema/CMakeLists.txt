idf_component_register(
    SRCS "monitor_sistema.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_partition spi_flash nvs_flash esp_wifi app_update
                  bootloader_support esp_timer mqtt_app
)