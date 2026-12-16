// Демо 1 (Arduino): сканування Wi-Fi мереж навколо.
#include <Arduino.h>
#include <WiFi.h>

// Перетворення типу шифрування в текст
static const char *authName(wifi_auth_mode_t m) {
  switch (m) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    default: return "other";
  }
}

void setup() {
  Serial0.begin(115200);
  delay(1500);

  // Для сканування потрібен режим станції; відключаємось від попередньої мережі
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
}

void loop() {
  Serial0.println("Сканування...");
  // Блокуюче сканування; повертає кількість знайдених мереж
  int n = WiFi.scanNetworks();
  if (n <= 0) {
    Serial0.println("Мереж не знайдено");
  } else {
    for (int i = 0; i < n; i++) {
      // RSSI - рівень сигналу в дБм (ближче до 0 = краще)
      Serial0.printf("%2d | %-32s | RSSI %4d | канал %2d | %-9s | %s\n", i + 1,
                    WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i),
                    authName(WiFi.encryptionType(i)), WiFi.BSSIDstr(i).c_str());
    }
  }
  WiFi.scanDelete();  // звільняємо пам'ять результатів
  delay(10000);
}
