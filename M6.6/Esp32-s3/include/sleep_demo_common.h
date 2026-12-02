#pragma once

// Спільні налаштування та допоміжні функції для всіх демо-програм сну

#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_system.h>

// Кнопка BOOT на платі: активний рівень LOW, на платі є зовнішня підтяжка до 3.3 В.
// GPIO0 є RTC GPIO, тому придатний для пробудження з усіх режимів сну.
constexpr gpio_num_t WAKE_BUTTON_PIN = GPIO_NUM_0;

// Вбудований адресний RGB-світлодіод WS2812
constexpr uint8_t RGB_LED_PIN = 48;

// Яскравість світлодіода (0..255), невелика, щоб не сліпив
constexpr uint8_t LED_BRIGHTNESS = 20;

// Встановлення кольору RGB-світлодіода
inline void ledSet(uint8_t r, uint8_t g, uint8_t b) { neopixelWrite(RGB_LED_PIN, r, g, b); }

// Вимкнення світлодіода. WS2812 живиться від 3.3 В, які не зникають під час сну,
// тому він зберігає останній колір — перед сном його обов'язково треба погасити.
inline void ledOff() { ledSet(0, 0, 0); }

// Зелений колір — пристрій активний і "виконує роботу"
inline void ledAwake() { ledSet(0, LED_BRIGHTNESS, 0); }

// Індикація причини пробудження:
// синій — таймер, жовтий — кнопка, білий — холодний старт / скидання
inline void ledShowWakeCause(esp_sleep_wakeup_cause_t cause) {
    switch (cause) {
        case ESP_SLEEP_WAKEUP_TIMER:
            ledSet(0, 0, LED_BRIGHTNESS);
            break;
        case ESP_SLEEP_WAKEUP_EXT0:
        case ESP_SLEEP_WAKEUP_EXT1:
        case ESP_SLEEP_WAKEUP_GPIO:
            ledSet(LED_BRIGHTNESS, LED_BRIGHTNESS, 0);
            break;
        default:
            ledSet(LED_BRIGHTNESS, LED_BRIGHTNESS, LED_BRIGHTNESS);
            break;
    }
}

// Текстовий опис причини пробудження
inline const char *wakeupCauseToString(esp_sleep_wakeup_cause_t cause) {
    switch (cause) {
        case ESP_SLEEP_WAKEUP_UNDEFINED: return "UNDEFINED (not a wake-up from sleep: power-on or reset)";
        case ESP_SLEEP_WAKEUP_EXT0: return "EXT0 (single RTC GPIO level)";
        case ESP_SLEEP_WAKEUP_EXT1: return "EXT1 (RTC GPIO mask)";
        case ESP_SLEEP_WAKEUP_TIMER: return "TIMER (RTC timer)";
        case ESP_SLEEP_WAKEUP_TOUCHPAD: return "TOUCHPAD";
        case ESP_SLEEP_WAKEUP_ULP: return "ULP coprocessor";
        case ESP_SLEEP_WAKEUP_GPIO: return "GPIO (digital GPIO, light sleep)";
        case ESP_SLEEP_WAKEUP_UART: return "UART";
        default: return "OTHER";
    }
}

// Текстовий опис причини скидання (reset) чипа
inline const char *resetReasonToString(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON: return "POWERON (power-on)";
        case ESP_RST_EXT: return "EXT (external pin)";
        case ESP_RST_SW: return "SW (software reset)";
        case ESP_RST_PANIC: return "PANIC (exception)";
        case ESP_RST_INT_WDT: return "INT_WDT (interrupt watchdog)";
        case ESP_RST_TASK_WDT: return "TASK_WDT (task watchdog)";
        case ESP_RST_WDT: return "WDT (other watchdog)";
        case ESP_RST_DEEPSLEEP: return "DEEPSLEEP (wake-up from deep sleep)";
        case ESP_RST_BROWNOUT: return "BROWNOUT";
        case ESP_RST_SDIO: return "SDIO";
        default: return "UNKNOWN";
    }
}

// Запуск Serial з очікуванням підключення USB CDC.
// Після глибокого сну USB перепідключається заново, тому без очікування
// перші повідомлення можуть загубитися.
inline void serialBeginAndWait(uint32_t timeoutMs = 3000) {
    Serial.begin(115200);
    const uint32_t start = millis();
    while (!Serial && (millis() - start) < timeoutMs) {
        delay(10);
    }
    delay(200);
}

// Повернення піна кнопки у звичайний цифровий режим.
// Після пробудження через EXT0/EXT1 пін може залишатися в RTC-режимі та/або
// бути "заморожений" (hold), тому спочатку знімаємо утримання і деініціалізуємо RTC IO.
inline void configureButtonInput() {
    rtc_gpio_hold_dis(WAKE_BUTTON_PIN);
    rtc_gpio_deinit(WAKE_BUTTON_PIN);
    pinMode(WAKE_BUTTON_PIN, INPUT_PULLUP);
}

// Очікування відпускання кнопки перед засинанням.
// Пробудження відбувається за рівнем LOW, тому якщо кнопка затиснута,
// чип прокинеться одразу після засинання.
inline void waitForButtonRelease() {
    if (digitalRead(WAKE_BUTTON_PIN) == LOW) {
        Serial.println("Release the BOOT button to continue...");
        while (digitalRead(WAKE_BUTTON_PIN) == LOW) {
            delay(10);
        }
        // Затримка від брязкоту контактів
        delay(50);
    }
}
