// Демо ESP-IDF 2: підключення до роутера (STA) через систему подій.
#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "wifi_config.h"

static const char *TAG = "sta";

// Біти події: підключено / остаточна помилка
#define CONNECTED_BIT BIT0
#define FAIL_BIT BIT1
#define MAX_RETRY 5

static EventGroupHandle_t s_events;
static int s_retry = 0;

// Єдиний обробник для подій Wi-Fi та IP
static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data) {
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    esp_wifi_connect();  // драйвер запущено - починаємо підключення
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    if (s_retry < MAX_RETRY) {
      s_retry++;
      ESP_LOGW(TAG, "Повторна спроба %d/%d", s_retry, MAX_RETRY);
      esp_wifi_connect();
    } else {
      xEventGroupSetBits(s_events, FAIL_BIT);
    }
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
    ESP_LOGI(TAG, "Отримано IP: " IPSTR, IP2STR(&e->ip_info.ip));
    s_retry = 0;
    xEventGroupSetBits(s_events, CONNECTED_BIT);
  }
}

void app_main(void) {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ESP_ERROR_CHECK(nvs_flash_init());
  }
  s_events = xEventGroupCreate();

  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_sta();

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));

  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler, NULL));

  wifi_config_t wc = {0};
  strncpy((char *)wc.sta.ssid, WIFI_STA_SSID, sizeof(wc.sta.ssid) - 1);
  strncpy((char *)wc.sta.password, WIFI_STA_PASS, sizeof(wc.sta.password) - 1);
  wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;  // мінімальний допустимий рівень захисту
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
  ESP_ERROR_CHECK(esp_wifi_start());

  // Чекаємо результат підключення
  EventBits_t bits = xEventGroupWaitBits(s_events, CONNECTED_BIT | FAIL_BIT, pdFALSE, pdFALSE,
                                         portMAX_DELAY);
  if (bits & CONNECTED_BIT) {
    wifi_ap_record_t ap;
    esp_wifi_sta_get_ap_info(&ap);
    ESP_LOGI(TAG, "Підключено до '%s', RSSI %d", (char *)ap.ssid, ap.rssi);
  } else {
    ESP_LOGE(TAG, "Не вдалося підключитись");
  }
}
