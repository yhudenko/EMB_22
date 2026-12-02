// Демо гібернації (hibernation) для ESP32-S3.
//
// Гібернація — це глибокий сон, у якому додатково примусово вимкнено всі домени RTC:
// RTC-периферію (RTC IO, ULP, touch), RTC slow memory та RTC fast memory.
// Працює лише RTC-контролер із RTC-таймером та логікою пробудження EXT1.
// Це найекономніший режим, з якого чип може прокинутися сам.
//
// Наслідки:
//  - вміст RTC-пам'яті (RTC_DATA_ATTR) НЕ зберігається;
//  - недоступні EXT0, touch, ULP; доступні лише таймер та EXT1;
//  - внутрішні підтяжки RTC IO не працюють, потрібна зовнішня
//    (кнопка BOOT на платі вже має зовнішню підтяжку до 3.3 В).
//
// Індикація: білий — холодний старт, синій — пробудження таймером,
// жовтий — пробудження кнопкою, зелений — активна робота.

#include "sleep_demo_common.h"

// Тривалість сну, с
constexpr uint64_t SLEEP_TIME_S = 10;
// Тривалість активної фази, мс
constexpr uint32_t AWAKE_TIME_MS = 5000;

// "Магічне" число для перевірки, чи вижив вміст RTC-пам'яті
constexpr uint32_t RTC_MAGIC = 0xC0FFEE42;

// Змінні в RTC slow memory. Після гібернації їх вміст непередбачуваний,
// бо пам'ять була знеструмлена (bootloader не ініціалізує їх при пробудженні).
RTC_DATA_ATTR static uint32_t rtcMagic = 0;
RTC_DATA_ATTR static uint32_t rtcBootCount = 0;

// Перевірка та ініціалізація RTC-пам'яті з виведенням результату
static void checkRtcMemory(esp_sleep_wakeup_cause_t cause) {
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) {
        Serial.println("Cold boot: initializing RTC memory");
    } else if (rtcMagic == RTC_MAGIC) {
        Serial.printf("RTC memory still holds old data (boot counter = %lu)\n", (unsigned long)rtcBootCount);
        Serial.println("Unexpected for hibernation: SRAM remanence or RTC memory was not powered down");
        rtcBootCount++;
        return;
    } else {
        Serial.printf("RTC memory content LOST (magic = 0x%08lX, counter = 0x%08lX)\n", (unsigned long)rtcMagic,
                      (unsigned long)rtcBootCount);
        Serial.println("As expected: RTC memory was powered down during hibernation");
    }

    rtcMagic = RTC_MAGIC;
    rtcBootCount = 1;
}

void setup() {
    serialBeginAndWait();
    configureButtonInput();

    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    ledShowWakeCause(cause);

    Serial.println();
    Serial.println("=== ESP32-S3 Hibernation demo ===");
    Serial.printf("Reset reason:  %s\n", resetReasonToString(esp_reset_reason()));
    Serial.printf("Wake-up cause: %s\n", wakeupCauseToString(cause));
    if (cause == ESP_SLEEP_WAKEUP_EXT1) {
        Serial.printf("EXT1 wake-up pin mask: 0x%llX\n", esp_sleep_get_ext1_wakeup_status());
    }
    checkRtcMemory(cause);

    // Показуємо колір причини пробудження
    delay(1000);

    // Активна фаза: імітація корисної роботи
    ledAwake();
    Serial.printf("Working for %lu ms...\n", (unsigned long)AWAKE_TIME_MS);
    delay(AWAKE_TIME_MS);

    waitForButtonRelease();

    // Пробудження за RTC-таймером (працює від внутрішнього RC-генератора, живиться в гібернації)
    esp_sleep_enable_timer_wakeup(SLEEP_TIME_S * 1000000ULL);

    // Пробудження за рівнем LOW на GPIO0 через EXT1 (на ESP32-S3 — режим ANY_LOW).
    // На відміну від EXT0, EXT1 працює і при вимкненому домені RTC_PERIPH.
    esp_sleep_enable_ext1_wakeup(1ULL << WAKE_BUTTON_PIN, ESP_EXT1_WAKEUP_ANY_LOW);

    // Примусово вимикаємо всі домени RTC — саме це перетворює глибокий сон на гібернацію
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
    // Внутрішній генератор 8 МГц у гібернації також не потрібен
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC8M, ESP_PD_OPTION_OFF);

    Serial.printf("Entering hibernation for %llu s (press BOOT to wake up earlier)\n", SLEEP_TIME_S);
    Serial.println("All RTC domains are powered down, RTC memory will be lost");
    Serial.println("USB connection will be lost until wake-up");
    Serial.flush();
    ledOff();

    // Після цього виклику чип засинає; повернення з функції не відбувається
    esp_deep_sleep_start();
}

void loop() {
    // Ніколи не виконується: після пробудження програма стартує з setup()
}
