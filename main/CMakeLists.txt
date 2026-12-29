idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES bluetooth mqtt_app wifi gpio_app nvs_flash driver interr_externa lectura_adc interr_timer monitor_sistema
)