// Демо легкого сну (light sleep) для ESP32-S3.
//
// У легкому сні CPU зупиняється, тактування периферії вимикається, але вміст
// усієї оперативної пам'яті та стан програми зберігаються. Після пробудження
// виконання продовжується з наступного рядка після esp_light_sleep_start().
//
// Джерела пробудження: RTC-таймер (кожні SLEEP_TIME_S секунд) та кнопка BOOT (GPIO0).
// Індикація: зелений — активна робота, синій — пробудження таймером,
// жовтий — пробудження кнопкою, світлодіод вимкнений — сон.

#include <driver/gpio.h>
#include <esp_timer.h>

#include "sleep_demo_common.h"

// Тривалість сну, с
constexpr uint64_t SLEEP_TIME_S = 5;
// Тривалість активної фази, мс
constexpr uint32_t AWAKE_TIME_MS = 3000;

// Звичайна змінна в SRAM — у легкому сні її значення зберігається
static uint32_t wakeCount = 0;

void setup() {
    serialBeginAndWait();
    configureButtonInput();

    Serial.println();
    Serial.println("=== ESP32-S3 Light Sleep demo ===");
    Serial.printf("Reset reason: %s\n", resetReasonToString(esp_reset_reason()));
    Serial.printf("Wake-up sources: RTC timer (%llu s) and BOOT button (GPIO%d, LOW level)\n", SLEEP_TIME_S,
                  (int)WAKE_BUTTON_PIN);

    // Джерела пробудження налаштовуються один раз і діють для всіх наступних засинань
    esp_sleep_enable_timer_wakeup(SLEEP_TIME_S * 1000000ULL);

    // Пробудження від цифрового GPIO за рівнем (доступне лише в легкому сні)
    gpio_wakeup_enable(WAKE_BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
}

void loop() {
    // Активна фаза: імітація корисної роботи
    ledAwake();
    Serial.printf("[%lu ms] Awake, working for %lu ms...\n", (unsigned long)millis(), (unsigned long)AWAKE_TIME_MS);
    delay(AWAKE_TIME_MS);

    waitForButtonRelease();

    Serial.printf("[%lu ms] Entering light sleep for up to %llu s (press BOOT to wake up earlier)\n",
                  (unsigned long)millis(), SLEEP_TIME_S);
    // Дочікуємося відправлення всіх даних, інакше вони обріжуться під час сну
    Serial.flush();
    ledOff();

    const int64_t sleepStartUs = esp_timer_get_time();
    // Тут виконання зупиняється і після пробудження продовжується з наступного рядка
    const esp_err_t err = esp_light_sleep_start();
    const int64_t sleptMs = (esp_timer_get_time() - sleepStartUs) / 1000;

    if (err != ESP_OK) {
        Serial.printf("Light sleep rejected: %s\n", esp_err_to_name(err));
        return;
    }

    wakeCount++;
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    ledShowWakeCause(cause);

    Serial.println();
    Serial.printf("Woke up #%lu after %lld ms of sleep\n", (unsigned long)wakeCount, sleptMs);
    Serial.printf("Wake-up cause: %s\n", wakeupCauseToString(cause));
    Serial.printf("millis() kept counting: %lu ms\n", (unsigned long)millis());
    Serial.println("RAM and program state preserved, execution continued after esp_light_sleep_start()");

    // Показуємо колір причини пробудження
    delay(1000);
}
