# Використовується лише в ESP-IDF середовищах (idf_*).
# Демо вибирається за іменем середовища PlatformIO (змінна DEMO з scripts/idf_demo.py): папка src/<env>/
set(DEMO $ENV{DEMO})
if(NOT DEMO)
    message(FATAL_ERROR "Вкажіть демо: запускайте через pio -e idf_...")
endif()

idf_component_register(
    SRCS "${DEMO}/main.c"
    INCLUDE_DIRS "../include"
    REQUIRES esp_wifi esp_event esp_netif nvs_flash esp_http_server esp_timer
)
