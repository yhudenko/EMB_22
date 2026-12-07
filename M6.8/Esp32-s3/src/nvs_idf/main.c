// Збереження даних у flash між перезапусками (ESP-IDF, ESP32-S3)
//
// NVS (Non-Volatile Storage) зберігає пари "ключ -> значення" в окремому
// розділі flash ("nvs" у таблиці розділів) і сама розподіляє записи по
// секторах (wear leveling).
//
// Порядок роботи:
//   nvs_flash_init() -> nvs_open() -> nvs_get_*() / nvs_set_*() -> nvs_commit() -> nvs_close()
//
// Перевірка: дочекайтеся кількох записів uptime і натисніть RESET
// (або вимкніть живлення) — після старту будуть виведені збережені значення.

#include <inttypes.h>
#include <stdio.h>

#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

// Простір імен — окрема "папка" для ключів (назви до 15 символів)
#define NVS_NAMESPACE "demo"

// Як часто зберігати uptime. Flash має обмежену кількість циклів стирання
// (~100 000 на сектор), тому не варто писати занадто часто.
#define SAVE_PERIOD_S 10

// Структура зберігається як масив байтів (blob)
typedef struct {
    uint8_t brightness;
    uint16_t interval_ms;
    float threshold;
} settings_t;

static const settings_t DEFAULT_SETTINGS = {
    .brightness = 50,
    .interval_ms = 1000,
    .threshold = 1.5f,
};

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    // Розділ заповнений або записаний несумісною версією NVS — стерти і створити заново
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

// Лічильник перезапусків (u32)
static uint32_t update_boot_count(nvs_handle_t h)
{
    uint32_t boots = 0;
    // ESP_ERR_NVS_NOT_FOUND — ключа ще немає (перший запуск після стирання)
    const esp_err_t err = nvs_get_u32(h, "boots", &boots);
    if (err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_ERROR_CHECK(err);
    }

    boots++;
    ESP_ERROR_CHECK(nvs_set_u32(h, "boots", boots));
    // Без commit зміни можуть не потрапити у flash
    ESP_ERROR_CHECK(nvs_commit(h));
    return boots;
}

// Структура налаштувань (blob)
static settings_t load_settings(nvs_handle_t h)
{
    settings_t s;
    size_t len = sizeof(s);
    const esp_err_t err = nvs_get_blob(h, "cfg", &s, &len);

    if (err == ESP_OK && len == sizeof(s)) {
        return s;
    }

    // Немає ключа або змінився розмір структури — записати значення за замовчуванням
    printf("Settings not found, writing defaults\n");
    ESP_ERROR_CHECK(nvs_set_blob(h, "cfg", &DEFAULT_SETTINGS, sizeof(DEFAULT_SETTINGS)));
    ESP_ERROR_CHECK(nvs_commit(h));
    return DEFAULT_SETTINGS;
}

// Рядок. Якщо розмір невідомий: nvs_get_str(h, key, NULL, &len) повертає
// потрібну довжину (з '\0'), після чого можна виділити буфер
static void print_last_message(nvs_handle_t h)
{
    char buf[64];
    size_t len = sizeof(buf);
    const esp_err_t err = nvs_get_str(h, "last", buf, &len);

    if (err == ESP_OK) {
        printf("Last message: \"%s\"\n", buf);
    } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        printf("Last message: <none>\n");
    } else {
        printf("nvs_get_str: %s\n", esp_err_to_name(err));
    }
}

static void print_stats(void)
{
    nvs_stats_t stats;
    ESP_ERROR_CHECK(nvs_get_stats(NULL, &stats));
    printf("NVS entries: used %u, free %u, total %u, namespaces %u\n",
           (unsigned)stats.used_entries, (unsigned)stats.free_entries,
           (unsigned)stats.total_entries, (unsigned)stats.namespace_count);
}

void app_main(void)
{
    vTaskDelay(pdMS_TO_TICKS(10000));  // дати час підключити монітор порту
    printf("\n=== NVS demo (ESP-IDF) ===\n");

    init_nvs();

    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h));

    const uint32_t boots = update_boot_count(h);
    printf("Boot count: %" PRIu32 "\n", boots);

    uint32_t prev_uptime = 0;
    if (nvs_get_u32(h, "uptime", &prev_uptime) == ESP_OK) {
        printf("Previous session uptime (last save): %" PRIu32 " s\n", prev_uptime);
    }

    print_last_message(h);

    const settings_t s = load_settings(h);
    printf("Settings: brightness=%u, interval=%u ms, threshold=%.2f\n",
           (unsigned)s.brightness, (unsigned)s.interval_ms, s.threshold);

    // Повідомлення для наступного запуску
    char msg[32];
    snprintf(msg, sizeof(msg), "written at boot #%" PRIu32, boots);
    ESP_ERROR_CHECK(nvs_set_str(h, "last", msg));
    ESP_ERROR_CHECK(nvs_commit(h));

    print_stats();

    // Періодично зберігати час роботи поточного сеансу
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(SAVE_PERIOD_S * 1000));

        const uint32_t uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
        ESP_ERROR_CHECK(nvs_set_u32(h, "uptime", uptime_s));
        ESP_ERROR_CHECK(nvs_commit(h));
        printf("Saved uptime: %" PRIu32 " s\n", uptime_s);
    }
}
