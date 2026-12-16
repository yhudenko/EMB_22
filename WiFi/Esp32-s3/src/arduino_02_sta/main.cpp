// Демо 2 (Arduino): підключення до роутера (STA), події Wi-Fi, автоперепідключення.
#include <Arduino.h>
#include <WiFi.h>
#include "wifi_config.h"

// Обробник подій Wi-Fi; викликається з системного потоку
static void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info)
{
    switch (event) {
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            Serial0.println("[подія] З'єднано з точкою доступу (IP ще немає)");
            break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            // IP отримано по DHCP - тепер можна працювати з мережею
            Serial0.printf("[подія] Отримано IP: %s\n", WiFi.localIP().toString().c_str());
            break;
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            Serial0.printf("[подія] Відключено, причина: %d\n", info.wifi_sta_disconnected.reason);
            break;
        default:
            break;
    }
}

void setup()
{
    Serial0.begin(115200);
    delay(1500);

    WiFi.onEvent(onWiFiEvent);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);  // самостійно перепідключатись при втраті зв'язку
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);

    Serial0.print("Підключення");
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial0.print(".");
    }
    Serial0.println();
}

void loop()
{
    if (WiFi.status() == WL_CONNECTED) {
        Serial0.printf(
            "IP: %s | шлюз: %s | маска: %s | DNS: %s\n",
            WiFi.localIP().toString().c_str(),
            WiFi.gatewayIP().toString().c_str(),
            WiFi.subnetMask().toString().c_str(),
            WiFi.dnsIP().toString().c_str()
        );
        Serial0.printf("MAC: %s | RSSI: %d дБм | канал: %d\n", WiFi.macAddress().c_str(), WiFi.RSSI(), WiFi.channel());
    }
    else {
        Serial0.println("Немає з'єднання");
    }
    delay(5000);
}
