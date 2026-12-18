// Демо 7 (Arduino): режим AP+STA одночасно та простий портал налаштування.
// ESP32 і підключається до роутера, і роздає власну мережу.
// Також показано збереження налаштувань у flash (Preferences) і mDNS (http://esp32demo.local).
#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "wifi_config.h"


WebServer server(80);
Preferences prefs;

static void handleRoot()
{
    String html =
        "<!doctype html><meta charset='utf-8'><h1>Налаштування Wi-Fi</h1>"
        "<form action='/save' method='post'>SSID: <input name='ssid'><br>"
        "Пароль: <input name='pass' type='password'><br>"
        "<button>Зберегти і підключити</button></form><p>STA IP: ";
    html += WiFi.localIP().toString();
    html += "</p>";
    server.send(200, "text/html; charset=utf-8", html);
}

static void handleSave()
{
    // Збереження в енергонезалежну пам'ять (NVS)
    prefs.putString("ssid", server.arg("ssid"));
    prefs.putString("pass", server.arg("pass"));
    server.send(200, "text/plain; charset=utf-8", "Збережено, перепідключення...");
    WiFi.begin(server.arg("ssid").c_str(), server.arg("pass").c_str());
}

void setup()
{
    Serial.begin(115200);
    delay(1500);

    prefs.begin("wifi", false);
    String ssid = prefs.getString("ssid", WIFI_STA_SSID);
    String pass = prefs.getString("pass", WIFI_STA_PASS);

    WiFi.mode(WIFI_AP_STA);  // обидва режими одночасно
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    WiFi.begin(ssid.c_str(), pass.c_str());
    Serial.printf("AP IP: %s\n", WiFi.softAPIP().toString().c_str());

    // mDNS: доступ за іменем замість IP
    if (MDNS.begin("esp32demo")) {
        MDNS.addService("http", "tcp", 80);
    }

    server.on("/", handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.begin();
}

void loop()
{
    server.handleClient();
    static uint32_t last = 0;
    if (millis() - last > 5000) {
        last = millis();
        Serial.printf("STA: %s (%s)\n", WiFi.status() == WL_CONNECTED ? "підключено" : "немає", WiFi.localIP().toString().c_str());
    }
}
