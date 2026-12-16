// Демо ESP-IDF 3: власна точка доступу (SoftAP). IP за замовчуванням 192.168.4.1.
#include <string.h>
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "wifi_config.h"

static const char *TAG = "softap";

// Події підключення/відключення клієнтів
static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data) {
  if (id == WIFI_EVENT_AP_STACONNECTED) {
    wifi_event_ap_staconnected_t *e = (wifi_event_ap_staconnected_t *)data;
    ESP_LOGI(TAG, "Клієнт " MACSTR " підключився, AID=%d", MAC2STR(e->mac), e->aid);
  } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
    wifi_event_ap_stadisconnected_t *e = (wifi_event_ap_stadisconnected_t *)data;
    ESP_LOGI(TAG, "Клієнт " MACSTR " відключився", MAC2STR(e->mac));
  }
}

void app_main(void) {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ESP_ERROR_CHECK(nvs_flash_init());
  }
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_ap();  // створює також DHCP-сервер для клієнтів

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL));

  wifi_config_t wc = {0};
  strncpy((char *)wc.ap.ssid, WIFI_AP_SSID, sizeof(wc.ap.ssid) - 1);
  strncpy((char *)wc.ap.password, WIFI_AP_PASS, sizeof(wc.ap.password) - 1);
  wc.ap.ssid_len = strlen(WIFI_AP_SSID);
  wc.ap.channel = WIFI_AP_CHANNEL;
  wc.ap.max_connection = WIFI_AP_MAX_CONN;
  wc.ap.authmode = WIFI_AUTH_WPA2_PSK;

  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wc));
  ESP_ERROR_CHECK(esp_wifi_start());
  ESP_LOGI(TAG, "Точка доступу '%s' запущена, канал %d", WIFI_AP_SSID, WIFI_AP_CHANNEL);
}
