// Збереження даних у flash між перезапусками (Arduino, ESP32-S3)
//
// Бібліотека Preferences — обгортка над NVS (Non-Volatile Storage) з ESP-IDF.
// NVS зберігає пари "ключ -> значення" в окремому розділі flash ("nvs")
// і сама розподіляє записи по секторах (wear leveling).
//
// Обмеження:
//  - назва простору імен (namespace) і ключа — до 15 символів;
//  - flash має обмежену кількість циклів стирання (~100 000 на сектор),
//    тому не варто писати в циклі без паузи — лише коли значення змінилося;
//  - put*() з тим самим значенням нічого не записує у flash.
//
// Команди в моніторі порту (Enter для відправлення):
//   r          — перезапуск (esp_restart), щоб перевірити, що дані збереглися
//   c          — стерти всі ключі простору імен
//   b <0..255> — змінити яскравість у структурі налаштувань
//   <текст>    — зберегти довільний рядок

#include <Arduino.h>
#include <Preferences.h>

// Простір імен — окрема "папка" для ключів цієї програми
static constexpr const char *NVS_NAMESPACE = "demo";

// Структура зберігається як масив байтів (blob)
struct Settings {
    uint8_t brightness;
    uint16_t intervalMs;
    float threshold;
};

static constexpr Settings DEFAULT_SETTINGS = {50, 1000, 1.5f};

static Preferences prefs;
static Settings settings;

static void printSettings() {
    Serial.printf("Settings: brightness=%u, interval=%u ms, threshold=%.2f\n",
                  (unsigned)settings.brightness, (unsigned)settings.intervalMs,
                  settings.threshold);
}

static void loadSettings() {
    // Якщо ключа немає або змінився розмір структури — значення за замовчуванням
    if (prefs.getBytesLength("cfg") == sizeof(Settings)) {
        prefs.getBytes("cfg", &settings, sizeof(Settings));
    } else {
        settings = DEFAULT_SETTINGS;
    }
}

static void handleCommand(String line) {
    line.trim();
    if (line.isEmpty()) {
        return;
    }

    if (line == "r") {
        Serial.println("Restarting...");
        Serial.flush();
        prefs.end();
        ESP.restart();
    } else if (line == "c") {
        prefs.clear();
        loadSettings();
        Serial.println("Namespace cleared");
    } else if (line.startsWith("b ")) {
        const long value = line.substring(2).toInt();
        if (value < 0 || value > 255) {
            Serial.println("Brightness must be 0..255");
            return;
        }
        settings.brightness = (uint8_t)value;
        prefs.putBytes("cfg", &settings, sizeof(Settings));
        printSettings();
    } else {
        prefs.putString("last", line);
        Serial.printf("Saved string: \"%s\"\n", line.c_str());
    }

    Serial.printf("Free NVS entries: %u\n", (unsigned)prefs.freeEntries());
}

void setup() {
    // Дати час на підключення USB CDC, щоб не загубити перші повідомлення
    Serial.begin(115200);
    const uint32_t start = millis();
    while (!Serial && (millis() - start) < 3000) {
        delay(10);
    }
    delay(10000);

    Serial.println("\n=== NVS / Preferences demo (Arduino) ===");

    // false = читання і запис; true = лише читання
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        Serial.println("prefs.begin() failed");
        return;
    }

    // Лічильник перезапусків: друге значення get*() — за замовчуванням,
    // якщо ключа ще немає (перший запуск після прошивки/стирання)
    const uint32_t boots = prefs.getUInt("boots", 0) + 1;
    prefs.putUInt("boots", boots);
    Serial.printf("Boot count: %u\n", (unsigned)boots);

    Serial.printf("Last saved string: \"%s\"\n", prefs.getString("last", "<none>").c_str());

    loadSettings();
    printSettings();

    Serial.printf("Free NVS entries: %u\n", (unsigned)prefs.freeEntries());
    Serial.println("Commands: r = restart, c = clear, b <0..255> = brightness, other = save text");
}

void loop() {
    if (Serial.available()) {
        handleCommand(Serial.readStringUntil('\n'));
    }
    delay(10);
}
