idf_component_register(
    SRCS "interr_externa.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_gpio mqtt_app
)