// Демо 9 (Arduino): те саме веб-налаштування, що й демо 8, але на WebSocket-версії
// бібліотеки Settings (SettingsESPWS).
//
// Чим відрізняється від демо 8:
//  * Потрібна додаткова бібліотека links2004/WebSockets (див. lib_deps в platformio.ini).
//  * Замість SettingsESP використовується SettingsESPWS. WebSocket - постійне
//    з'єднання браузер <-> ESP (порт 81), тому сервер сам ПУШИТЬ оновлення, а
//    браузер їх не опитує. Дані приходять швидше і рівномірно.
//  * Немає onUpdate(): оновлення можна слати з будь-якого місця програми
//    через sett.updater().update(id, значення).
//  * Зміна значення в базі (db[ключ] = ...) теж автоматично відправляється у браузер.
//  * Додатково у WS-версії поруч із HTTP (порт 80) працює WebSocket-сервер на порту 81:
//    браузер відкриває одне постійне з'єднання, а ESP шле по ньому оновлення.
#include <Arduino.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <GyverDBFile.h>
#include <SettingsESPWS.h>  // стандартний WebServer ESP + WebSocket
#include "wifi_config.h"

#ifndef LED_RGB_PIN
#ifdef RGB_BUILTIN
#define LED_RGB_PIN RGB_BUILTIN
#else
#define LED_RGB_PIN 48
#endif
#endif

// База ключ-значення, що автоматично зберігається у файл /data.db (LittleFS)
GyverDBFile db(&LittleFS, "/data.db");
// Веб-налаштування з WebSocket: заголовок сторінки + база даних
SettingsESPWS sett("ESP32 Settings (WS)", &db);

// DB_KEYS створює enum kk з числовими хешами імен. Ключ = комірка бази =
// ідентифікатор віджета (див. докладніше в демо 8).
DB_KEYS(
    kk,
    wifi_ssid,
    wifi_pass,
    apply,
    led,
    R,
    G,
    B,
    brightness,
    rssi,
    uptime);

// Застосувати стан до RGB-світлодіода (зелений, з урахуванням яскравості 0..100 %)
static void applyLed() {
  bool on = db[kk::led];
  uint8_t level = on ? (uint8_t)((int)db[kk::brightness] * 255 / 100) : 0;
  neopixelWrite(LED_RGB_PIN, 0, level, 0);
}

// Білдер: описує віджети. Віджети з bool-результатом повертають true,
// коли користувач їх змінив.
void build(sets::Builder& b) {
  {
    sets::Group g(b, "Wi-Fi");
    b.Input(kk::wifi_ssid, "SSID");
    b.Pass(kk::wifi_pass, "Пароль");
    if (b.Button(kk::apply, "Зберегти і перезавантажити")) {
      db.update();  // записати базу негайно
      ESP.restart();
    }
  }
  {
    sets::Group g(b, "Керування");
    if (b.Switch(kk::led, "Світлодіод")) applyLed();
    if (b.Switch(kk::R, "Світлодіод R")) applyLed(); // Slider
    if (b.Switch(kk::G, "Світлодіод G")) applyLed(); // Slider
    if (b.Switch(kk::B, "Світлодіод B")) applyLed(); // Slider
    if (b.Slider(kk::brightness, "Яскравість", 0, 100, 1, "%")) applyLed();
  }
  {
    sets::Group g(b, "Стан");
    // Початкові значення; далі їх оновлює loop() через WebSocket
    b.LabelNum(kk::rssi, "RSSI, дБм", WiFi.RSSI());
    b.LabelNum(kk::uptime, "Аптайм, с", millis() / 1000);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  // Режим Wi-Fi - до sett.begin()
  WiFi.mode(WIFI_AP_STA);

  LittleFS.begin(true);
  db.begin();
  // init() задає значення лише якщо ключа ще немає в базі
  db.init(kk::wifi_ssid, WIFI_STA_SSID);
  db.init(kk::wifi_pass, WIFI_STA_PASS);
  db.init(kk::led, false);
  db.init(kk::brightness, 50);

  sett.begin();
  sett.onBuild(build);  // onUpdate тут не потрібен

  WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
  Serial.printf("AP IP: %s\n", WiFi.softAPIP().toString().c_str());

  if (db[kk::wifi_ssid].length()) {
    WiFi.begin(db[kk::wifi_ssid], db[kk::wifi_pass]);
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500);
      Serial.print(".");
    }
    Serial.printf("\nSTA IP: %s\n", WiFi.localIP().toString().c_str());
  }
  applyLed();
}

void loop() {
  sett.tick();  // обслуговує HTTP і WebSocket; викликати постійно, без довгих delay

  // Раз на секунду штовхаємо нові значення в браузер
  static uint32_t tmr = 0;
  if (millis() - tmr >= 1000) {
    tmr = millis();
    // Відправити оновлення віджету негайно (значення в базу не пишеться).
    // Альтернатива: db[ключ] = значення - оновлення піде само, але це змінює базу
    // і призводить до запису у flash, тому для швидких даних не підходить.
    sett.updater().update(kk::uptime, millis() / 1000);
    sett.updater().update(kk::rssi, WiFi.RSSI());
  }
}
