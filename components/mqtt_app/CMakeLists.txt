idf_component_register(
    SRCS "mqtt.c"
    INCLUDE_DIRS "."
    REQUIRES mqtt gpio_app app_config    
)