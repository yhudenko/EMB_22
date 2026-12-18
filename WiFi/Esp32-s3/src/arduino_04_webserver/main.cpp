// Демо 4 (Arduino): HTTP веб-сервер. Керування світлодіодом + JSON з даними.
// Відкрийте в браузері IP, який виведено в Serial0.
#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include "wifi_config.h"


#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif

WebServer server(80);  // HTTP порт 80
bool ledOn = false;

// Головна сторінка (HTML)
static void handleRoot()
{
    String html =
        "<!doctype html><meta charset='utf-8'><meta name='viewport' "
        "content='width=device-width,initial-scale=1'>"
        "<h1>ESP32-S3</h1><p>LED: ";
    html += ledOn ? "ON" : "OFF";
    html +=
        "</p><a href='/led?state=1'>Увімкнути</a> | <a href='/led?state=0'>Вимкнути</a>"
        " | <a href='/api/status'>JSON</a>";
    server.send(200, "text/html; charset=utf-8", html);
}

// Обробка GET-параметра: /led?state=1
static void handleLed()
{
    Serial0.printf("\n/led called, uri=%s, args=%d\n", server.uri().c_str(), server.args());
    if (server.hasArg("state")) {
        ledOn = server.arg("state") == "1";
        digitalWrite(LED_BUILTIN, ledOn);
        Serial0.printf("Led %s\n", ledOn ? "ON" : "OFF");
    }
    // Перенаправлення назад на головну
    server.sendHeader("Location", "/");
    server.send(303);
}

// Приклад REST-подібної відповіді у форматі JSON
static void handleStatus()
{
    String json = "{\"led\":";
    json += ledOn ? "true" : "false";
    json += ",\"uptime_s\":" + String(millis() / 1000);
    json += ",\"rssi\":" + String(WiFi.RSSI());
    json += ",\"free_heap\":" + String(ESP.getFreeHeap()) + "}";
    server.send(200, "application/json", json);
}

void setup()
{
    Serial0.begin(115200);
    delay(1500);
    pinMode(LED_BUILTIN, OUTPUT);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial0.print(".");
    }
    Serial0.printf("\nВідкрийте: http://%s/\n", WiFi.localIP().toString().c_str());

    // Реєстрація маршрутів
    server.on("/", handleRoot);
    server.on("/led", handleLed);
    server.on("/api/status", handleStatus);
    // Браузер сам запитує іконку; відповідаємо порожньо, щоб не було помилки в логах
    server.on("/favicon.ico", []() { server.send(204); });
    server.onNotFound([]() {
        Serial0.printf("\n404: %s\n", server.uri().c_str());
        server.send(404, "text/plain", "Not found");
    });
    server.begin();
}

void loop()
{
    server.handleClient();  // обробка вхідних запитів
}
