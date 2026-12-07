// Демонстрація керування частотою CPU в ESP-IDF (ESP32-S3)
//
// Стартова частота: CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_* у sdkconfig.defaults
// Зміна під час роботи: esp_pm_configure() (потрібно CONFIG_PM_ENABLE=y)
//
// Як працює DFS (Dynamic Frequency Scaling):
//  - поки на будь-якому ядрі виконується задача, FreeRTOS утримує блокування
//    ESP_PM_CPU_FREQ_MAX, тому CPU працює на max_freq_mhz;
//  - коли обидва ядра простоюють (idle), частота падає до min_freq_mhz;
//  - власне блокування ESP_PM_CPU_FREQ_MAX утримує максимальну частоту
//    навіть під час простою (наприклад, поки задача чекає на периферію).

#include <inttypes.h>
#include <stdio.h>

#include "esp_cpu.h"
#include "esp_err.h"
#include "esp_pm.h"
#include "esp_private/esp_clk.h"  // esp_clk_cpu_freq(), esp_clk_xtal_freq()
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

// Кількість ітерацій тестового навантаження
#define BENCH_ITERATIONS 10000000u

// Обчислювальне навантаження з вимірюванням часу і реальної частоти
// (за лічильником тактів CPU)
static void run_benchmark(const char *label)
{
    const uint32_t freq_mhz = (uint32_t)(esp_clk_cpu_freq() / 1000000);
    const uint32_t c0 = esp_cpu_get_cycle_count();
    const int64_t t0 = esp_timer_get_time();

    // volatile не дає компілятору викинути або перенести цикл
    volatile uint32_t x = 1;
    for (uint32_t i = 0; i < BENCH_ITERATIONS; i++) {
        x = x * 1664525u + 1013904223u;
    }

    const int64_t dt_us = esp_timer_get_time() - t0;
    const uint32_t cycles = esp_cpu_get_cycle_count() - c0;

    printf("%-26s CPU %3" PRIu32 " MHz | time %7" PRId64 " us | measured %3" PRIu32 " MHz\n",
           label, freq_mhz, dt_us, (uint32_t)(cycles / dt_us));
}

// Фіксована частота: min = max, DFS фактично вимкнено
static void set_fixed_freq(int mhz)
{
    const esp_pm_config_t cfg = {
        .max_freq_mhz = mhz,
        .min_freq_mhz = mhz,
        .light_sleep_enable = false,
    };
    ESP_ERROR_CHECK(esp_pm_configure(&cfg));
}

void app_main(void)
{
    // Час на перепідключення USB і відкриття монітора порту
    vTaskDelay(pdMS_TO_TICKS(10000));

    printf("\n=== CPU frequency demo (ESP-IDF) ===\n");
    printf("XTAL: %d MHz, CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ: %d MHz\n",
           esp_clk_xtal_freq() / 1000000, CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);
    run_benchmark("startup (sdkconfig)");

    // 1. Фіксовані частоти
    printf("\n--- 1. Fixed frequency (min = max) ---\n");
    const int freqs_mhz[] = {240, 160, 80};
    for (size_t i = 0; i < sizeof(freqs_mhz) / sizeof(freqs_mhz[0]); i++) {
        set_fixed_freq(freqs_mhz[i]);

        char label[32];
        snprintf(label, sizeof(label), "fixed %d MHz", freqs_mhz[i]);
        run_benchmark(label);
    }

    // 2. Динамічна зміна частоти.
    // min = 80 МГц: нижче (40 МГц від кварцу) вимикається PLL,
    // і консоль через вбудований USB (USB Serial/JTAG) може відвалитися.
    printf("\n--- 2. DFS: max 240 MHz, min 80 MHz ---\n");
    const esp_pm_config_t dfs = {
        .max_freq_mhz = 240,
        .min_freq_mhz = 80,
        .light_sleep_enable = false,  // автоматичний light sleep вимагає CONFIG_FREERTOS_USE_TICKLESS_IDLE
    };
    ESP_ERROR_CHECK(esp_pm_configure(&dfs));

    // Задача активна -> FreeRTOS тримає CPU на максимальній частоті
    run_benchmark("DFS, task running");

    // Статистика режимів (CONFIG_PM_PROFILING) накопичується від старту,
    // тому порівнюйте, наскільки зміниться час у кожному режимі між двома виводами.
    printf("\nIdle 2 s WITHOUT lock -> CPU drops to min (APB_MIN mode)\n");
    vTaskDelay(pdMS_TO_TICKS(2000));
    esp_pm_dump_locks(stdout);

    // 3. Власне блокування максимальної частоти
    esp_pm_lock_handle_t max_lock;
    ESP_ERROR_CHECK(esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "demo_max", &max_lock));

    printf("\nIdle 2 s WITH ESP_PM_CPU_FREQ_MAX lock -> CPU stays at max (CPU_MAX mode)\n");
    ESP_ERROR_CHECK(esp_pm_lock_acquire(max_lock));
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_ERROR_CHECK(esp_pm_lock_release(max_lock));
    esp_pm_dump_locks(stdout);

    printf("\nDone. Press RST to run the demo again.\n");
}
