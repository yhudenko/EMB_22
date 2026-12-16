#pragma once

// Налаштування для всіх демо. Змініть під свою мережу.

// Ваш роутер (режим STA - станція/клієнт)
#define WIFI_STA_SSID "Test"
#define WIFI_STA_PASS "12345678"

// Власна точка доступу ESP32 (режим AP). Пароль мінімум 8 символів.
#define WIFI_AP_SSID "ESP32-S3"
#define WIFI_AP_PASS "12345678"
#define WIFI_AP_CHANNEL 1
#define WIFI_AP_MAX_CONN 4
