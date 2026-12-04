# Список джерел основного компонента + залежності.
# driver/i2c.h ще живий в IDF 6.x (legacy), тому потрібен компонент driver.
# esp_driver_* в IDF 6.x винесені з driver — тому їх прописуємо окремо.
idf_component_register(
    SRCS
        "main.c"
        "telemetry.c"
        "sensors.c"
        "nmea.c"
        "bmp280.c"
        "imu.c"
        "storage.c"
        "power.c"
        "backend_client.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        driver
        esp_driver_gpio
        esp_driver_uart
        esp_wifi
        esp_netif
        esp_event
        esp_http_client
        esp_hw_support
        esp_system
        nvs_flash
        lwip
        spiffs
        mbedtls
        esp_timer
)