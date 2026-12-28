idf_component_register(
    SRCS "lectura_adc.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_adc mqtt_app
)