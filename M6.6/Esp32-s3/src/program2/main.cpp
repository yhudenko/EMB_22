// Демо глибокого сну (deep sleep) для ESP32-S3.
//
// У глибокому сні вимикаються CPU, основна SRAM, більшість периферії та радіо.
// Живими залишаються RTC-контролер, RTC-таймер, RTC-периферія (RTC GPIO, ULP, touch)
// та RTC-пам'ять. Пробудження — це перезапуск чипа: програма починається
// знову з setup(), а loop() ніколи не виконується.
//
// Джерела пробудження: RTC-таймер та кнопка BOOT (GPIO0) через EXT0.
// Змінні з атрибутом RTC_DATA_ATTR зберігаються між циклами сну,
// звичайні змінні — скидаються.
// Індикація: білий — холодний старт, синій — пробудження таймером,
// жовтий — пробудження кнопкою, зелений — активна робота.

#include "sleep_demo_common.h"

// Тривалість сну, с
constexpr uint64_t SLEEP_TIME_S = 10;
// Тривалість активної фази, мс
constexpr uint32_t AWAKE_TIME_MS = 5000;

// Лічильник у RTC slow memory: зберігається у глибокому сні, скидається при вимкненні живлення
RTC_DATA_ATTR static uint32_t rtcBootCount = 0;
// Сумарний час активної роботи, також у RTC-пам'яті
RTC_DATA_ATTR static uint32_t rtcTotalAwakeMs = 0;

// Звичайна змінна в SRAM: після глибокого сну завжди починається з 0
static uint32_t ramCounter = 0;

void setup() {
    serialBeginAndWait();
    configureButtonInput();

    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    ledShowWakeCause(cause);

    rtcBootCount++;
    ramCounter++;

    Serial.println();
    Serial.println("=== ESP32-S3 Deep Sleep demo ===");
    Serial.printf("Reset reason:  %s\n", resetReasonToString(esp_reset_reason()));
    Serial.printf("Wake-up cause: %s\n", wakeupCauseToString(cause));
    Serial.printf("RTC_DATA_ATTR boot counter: %lu (preserved in RTC memory)\n", (unsigned long)rtcBootCount);
    Serial.printf("Regular RAM counter:        %lu (always reset after deep sleep)\n", (unsigned long)ramCounter);
    Serial.printf("Total awake time before this boot: %lu ms\n", (unsigned long)rtcTotalAwakeMs);

    // Показуємо колір причини пробудження
    delay(1000);

    // Активна фаза: імітація корисної роботи
    ledAwake();
    Serial.printf("Working for %lu ms...\n", (unsigned long)AWAKE_TIME_MS);
    delay(AWAKE_TIME_MS);

    waitForButtonRelease();

    // Пробудження за RTC-таймером
    esp_sleep_enable_timer_wakeup(SLEEP_TIME_S * 1000000ULL);

    // Пробудження за рівнем LOW на одному RTC GPIO (EXT0).
    // EXT0 вимагає увімкненого домену RTC_PERIPH — ESP-IDF залишає його ввімкненим автоматично,
    // тому можна використати внутрішню підтяжку RTC IO.
    rtc_gpio_pullup_en(WAKE_BUTTON_PIN);
    rtc_gpio_pulldown_dis(WAKE_BUTTON_PIN);
    esp_sleep_enable_ext0_wakeup(WAKE_BUTTON_PIN, 0);

    rtcTotalAwakeMs += millis();

    Serial.printf("Entering deep sleep for %llu s (press BOOT to wake up earlier)\n", SLEEP_TIME_S);
    Serial.println("USB connection will be lost until wake-up");
    Serial.flush();
    ledOff();

    // Після цього виклику чип засинає; повернення з функції не відбувається
    esp_deep_sleep_start();
}

void loop() {
    // Ніколи не виконується: після пробудження з глибокого сну програма стартує з setup()
}
