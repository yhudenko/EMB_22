// Демо 3 (Arduino): створення власної точки доступу (AP).
// Підключіться телефоном до мережі WIFI_AP_SSID; ESP32 має адресу 192.168.4.1.
#include <Arduino.h>
#include <WiFi.h>
#include "wifi_config.h"

static void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
    const uint8_t *m = info.wifi_ap_staconnected.mac;
    Serial0.printf("[подія] Клієнт підключився: %02X:%02X:%02X:%02X:%02X:%02X\n", m[0], m[1],
                  m[2], m[3], m[4], m[5]);
  } else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
    Serial0.println("[подія] Клієнт відключився");
  }
}

void setup() {
  Serial0.begin(115200);
  delay(1500);

  WiFi.onEvent(onWiFiEvent);
  WiFi.mode(WIFI_AP);
  // Аргументи: SSID, пароль, канал, приховати SSID (0/1), макс. клієнтів
  bool ok = WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS, WIFI_AP_CHANNEL, 0, WIFI_AP_MAX_CONN);
  Serial0.printf("softAP: %s, IP: %s\n", ok ? "OK" : "ПОМИЛКА",
                WiFi.softAPIP().toString().c_str());
}

void loop() {
  Serial0.printf("Клієнтів підключено: %d\n", WiFi.softAPgetStationNum());
  delay(5000);
}
