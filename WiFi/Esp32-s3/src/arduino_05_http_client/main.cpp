// Демо 5 (Arduino): ESP32 як HTTP/HTTPS клієнт (запит даних з інтернету).
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "wifi_config.h"

// Звичайний HTTP-запит
static void httpGet() {
  HTTPClient http;
  http.begin("http://worldtimeapi.org/api/timezone/Europe/Kyiv");
  int code = http.GET();  // код відповіді або від'ємна помилка
  Serial.printf("HTTP код: %d\n", code);
  if (code > 0) Serial.println(http.getString());
  http.end();
}

// HTTPS-запит. setInsecure() НЕ перевіряє сертифікат - лише для навчання!
// У реальних проєктах використовуйте client.setCACert(...)
static void httpsGet() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  https.begin(client, "https://example.com/");
  int code = https.GET();
  Serial.printf("HTTPS код: %d, розмір: %d байт\n", code, https.getSize());
  https.end();
}

// POST з JSON
static void httpPost() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  https.begin(client, "https://httpbin.org/post");
  https.addHeader("Content-Type", "application/json");
  int code = https.POST("{\"device\":\"esp32-s3\",\"value\":42}");
  Serial.printf("POST код: %d\n", code);
  if (code > 0) Serial.println(https.getString());
  https.end();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nПідключено");

  httpGet();
  httpsGet();
  httpPost();
}

void loop() {}
