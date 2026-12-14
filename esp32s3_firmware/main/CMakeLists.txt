idf_component_register(
    SRCS "app_main.cpp"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp-dl
        esp_new_jpeg
        esp_http_client
        esp_event
        nvs_flash
        esp_netif
        esp_wifi
        esp_driver_ledc
)

target_add_binary_data(
    ${COMPONENT_LIB}
    "../../models/model.espdl"
    BINARY
)