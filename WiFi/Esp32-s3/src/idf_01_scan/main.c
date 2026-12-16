// Демо ESP-IDF 1: сканування Wi-Fi мереж.
#include <stdio.h>
#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "scan";

void app_main(void) {
  // NVS потрібна Wi-Fi драйверу для збереження калібрувань
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ESP_ERROR_CHECK(nvs_flash_init());
  }

  // Стандартна послідовність ініціалізації мережі в ESP-IDF
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_sta();
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_start());

  while (1) {
    // true = чекати завершення сканування
    ESP_ERROR_CHECK(esp_wifi_scan_start(NULL, true));

    uint16_t count = 20;  // максимум записів, які ми прочитаємо
    wifi_ap_record_t records[20];
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&count, records));

    ESP_LOGI(TAG, "Знайдено мереж: %u", count);
    for (int i = 0; i < count; i++) {
      ESP_LOGI(TAG, "%2d | %-32s | RSSI %4d | канал %2d | auth %d", i + 1,
               (char *)records[i].ssid, records[i].rssi, records[i].primary,
               records[i].authmode);
    }
    vTaskDelay(pdMS_TO_TICKS(10000));
  }
}
