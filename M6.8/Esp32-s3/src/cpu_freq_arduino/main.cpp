// Демонстрація керування частотою CPU в Arduino (ESP32-S3)
//
// Стартова частота задається в platformio.ini: board_build.f_cpu
// Під час роботи частота змінюється функцією setCpuFrequencyMhz().

#include <Arduino.h>
#include <esp_timer.h>

// Кількість ітерацій тестового навантаження
static constexpr uint32_t BENCH_ITERATIONS = 10000000;

// Частоти, які працюють разом з Wi-Fi/BT та USB.
// 40/20/10 МГц теж допустимі, але на них PLL вимикається і USB CDC може відвалитися.
static constexpr uint32_t FREQS_MHZ[] = {240, 160, 80};

// Обчислювальне навантаження з вимірюванням часу і реальної частоти
// (за лічильником тактів CPU)
static void runBenchmark(const char *label) {
    const uint32_t c0 = ESP.getCycleCount();
    const int64_t t0 = esp_timer_get_time();

    // volatile не дає компілятору викинути або перенести цикл
    volatile uint32_t x = 1;
    for (uint32_t i = 0; i < BENCH_ITERATIONS; i++) {
        x = x * 1664525u + 1013904223u;
    }

    const int64_t dtUs = esp_timer_get_time() - t0;
    const uint32_t cycles = ESP.getCycleCount() - c0;

    Serial.printf("%-26s CPU %3u MHz | time %7lld us | measured %3u MHz\n", label,
                  (unsigned)getCpuFrequencyMhz(), dtUs, (unsigned)(cycles / dtUs));
}

void setup() {
    // Дати час на підключення USB CDC, щоб не загубити перші повідомлення
    Serial.begin(115200);
    const uint32_t start = millis();
    while (!Serial && (millis() - start) < 3000) {
        delay(10);
    }
    delay(200);

    Serial.println("\n=== CPU frequency demo (Arduino) ===");
    Serial.printf("XTAL: %u MHz, APB: %u MHz, F_CPU (board_build.f_cpu): %u MHz\n",
                  (unsigned)getXtalFrequencyMhz(), (unsigned)(getApbFrequency() / 1000000),
                  (unsigned)(F_CPU / 1000000));

    runBenchmark("startup (f_cpu)");
}

void loop() {
    for (uint32_t mhz : FREQS_MHZ) {
        // Дочекатися відправлення даних перед зміною тактування
        Serial.flush();

        if (!setCpuFrequencyMhz(mhz)) {
            Serial.printf("setCpuFrequencyMhz(%u) failed\n", (unsigned)mhz);
            continue;
        }

        char label[32];
        snprintf(label, sizeof(label), "setCpuFrequencyMhz(%u)", (unsigned)mhz);
        runBenchmark(label);
    }

    Serial.println();
    delay(5000);
}
