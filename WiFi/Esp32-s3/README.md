

## Wi-Fi демо

Налаштування мережі: `include/wifi_config.h`. Запуск: `pio run -e <демо> -t upload`, монітор: `pio device monitor`.

| Середовище | Що показує |
|---|---|
| arduino_01_scan | сканування мереж (RSSI, канал, шифрування) |
| arduino_02_sta | підключення до роутера, події, IP/шлюз/DNS |
| arduino_03_ap | власна точка доступу |
| arduino_04_webserver | HTTP-сервер, керування LED, JSON |
| arduino_05_http_client | HTTP/HTTPS GET, POST JSON |
| arduino_06_udp_tcp | UDP та TCP-сервер (ехо) |
| arduino_07_ap_sta | AP+STA, портал налаштувань, NVS, mDNS |
| arduino_08_settings | веб-панель налаштувань на GyverLibs/Settings (Wi-Fi, LED, слайдер, статус, збереження в LittleFS) |
| arduino_09_settings_ws | те саме на WebSocket-версії SettingsESPWS (оновлення пушаться з сервера) |
| idf_01_scan .. idf_04_http_server | те саме на ESP-IDF: scan, STA, SoftAP, HTTP-сервер |

Демо ESP-IDF вибираються через `scripts/idf_demo.py` + `src/CMakeLists.txt`.
