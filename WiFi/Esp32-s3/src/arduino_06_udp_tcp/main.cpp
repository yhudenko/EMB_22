// Демо 6 (Arduino): сирі сокети - UDP (приймання/відправка) і TCP-сервер (ехо).
// Перевірка з ПК:
//   UDP: echo hello | ncat -u <IP> 4210    (або Python socket)
//   TCP: ncat <IP> 4220
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include "wifi_config.h"

WiFiUDP udp;
WiFiServer tcpServer(4220);
const uint16_t UDP_PORT = 4210;

void setup()
{
    Serial.begin(115200);
    delay(1500);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.printf("\nIP: %s\n", WiFi.localIP().toString().c_str());

    udp.begin(UDP_PORT);
    tcpServer.begin();
}

void loop()
{
    // --- UDP: датаграми без з'єднання ---
    int size = udp.parsePacket();
    if (size > 0) {
        char buf[256];
        int len = udp.read(buf, sizeof(buf) - 1);
        buf[len] = 0;
        Serial.printf("UDP від %s:%u: %s\n", udp.remoteIP().toString().c_str(), udp.remotePort(), buf);
        // Відповідь відправнику
        udp.beginPacket(udp.remoteIP(), udp.remotePort());
        udp.printf("ESP32 отримав: %s", buf);
        udp.endPacket();
    }

    // --- TCP: потік з встановленням з'єднання ---
    WiFiClient client = tcpServer.available();
    if (client) {
        Serial.println("TCP клієнт підключився");
        client.println("Привіт! Пишіть текст - я поверну його назад.");
        while (client.connected()) {
            if (client.available()) {
                String line = client.readStringUntil('\n');
                Serial.println("TCP: " + line);
                client.println("echo: " + line);
            }
            delay(1);
        }
        client.stop();
        Serial.println("TCP клієнт відключився");
    }
}
