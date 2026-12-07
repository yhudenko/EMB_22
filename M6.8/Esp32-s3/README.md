# ESP32-S3: частота процесора та NVS

Плата: ESP32-S3 N16R8 (16 МБ flash, 8 МБ PSRAM), кварц 40 МГц.

## Частота CPU

За замовчуванням CPU працює на **240 МГц**. Допустимі значення:

| Частота | Джерело | Примітка |
|---|---|---|
| 240 / 160 / 80 МГц | PLL | працюють Wi-Fi, BT, USB |
| 40 / 20 / 10 МГц | кварц (XTAL) | Wi-Fi/BT не працюють, USB-консоль може відвалитися |

Нижча частота зменшує струм споживання в активному режимі, але код виконується повільніше.

### Arduino

- **Стартова частота** — у `platformio.ini`:
  ```ini
  board_build.f_cpu = 160000000L
  ```
- **Під час роботи:**
  ```cpp
  setCpuFrequencyMhz(80);
  getCpuFrequencyMhz();
  ```

### ESP-IDF

- **Стартова частота** — у `sdkconfig.defaults` (або `pio run -e cpu_freq_idf -t menuconfig`):
  ```
  CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_160=y
  ```
- **Під час роботи** — керування живленням (Power Management, потрібне `CONFIG_PM_ENABLE=y`):
  ```c
  esp_pm_config_t pm = { .max_freq_mhz = 240, .min_freq_mhz = 80 };
  esp_pm_configure(&pm);
  ```
  Динамічна зміна частоти (DFS): поки виконується будь-яка задача, CPU працює на `max_freq_mhz`;
  коли обидва ядра простоюють — на `min_freq_mhz`. Якщо `min = max`, частота фіксована.
- **Блокування** `ESP_PM_CPU_FREQ_MAX` (`esp_pm_lock_create/acquire/release`) утримує максимальну
  частоту навіть під час простою.

## NVS: збереження даних між перезапусками

**NVS** (Non-Volatile Storage) — сховище пар «ключ → значення» в окремому розділі flash (`nvs` у таблиці розділів).
Дані зберігаються після перезапуску, RESET і вимкнення живлення.

- Ключі згруповані в **простори імен** (namespace); назви ключів і просторів — до 15 символів.
- Типи: цілі (`u8`…`u64`, `i8`…`i64`), рядки, масиви байтів (blob, наприклад структура).
- Записи розподіляються по секторах (wear leveling), але ресурс flash обмежений (~100 000 стирань на сектор):
  записуйте лише при зміні значення, а не в циклі без паузи.
- Звичайне прошивання NVS не стирає. Стерти всю flash: `pio run -e <env> -t erase`.

### Arduino (`Preferences`)

```cpp
#include <Preferences.h>
Preferences prefs;

prefs.begin("demo", false);                 // false = читання і запис
uint32_t boots = prefs.getUInt("boots", 0); // 0 — якщо ключа ще немає
prefs.putUInt("boots", boots + 1);
prefs.putString("last", "hello");
prefs.putBytes("cfg", &settings, sizeof(settings));
prefs.end();
```

### ESP-IDF (`nvs_flash`)

```c
#include "nvs_flash.h"

nvs_flash_init();                            // при ESP_ERR_NVS_NO_FREE_PAGES — nvs_flash_erase() і знову init
nvs_handle_t h;
nvs_open("demo", NVS_READWRITE, &h);
uint32_t boots = 0;
nvs_get_u32(h, "boots", &boots);             // ESP_ERR_NVS_NOT_FOUND — ключа ще немає
nvs_set_u32(h, "boots", boots + 1);
nvs_commit(h);                               // без commit дані можуть не записатися
nvs_close(h);
```

## Програми

| Середовище | Код | Що робить |
|---|---|---|
| `cpu_freq_arduino` | `src/cpu_freq_arduino/` | Стартує на 160 МГц (`f_cpu`), далі в циклі перемикає 240 → 160 → 80 МГц через `setCpuFrequencyMhz()` і на кожній частоті запускає тестове навантаження. |
| `cpu_freq_idf` | `src/cpu_freq_idf/` | Стартує на 160 МГц (`sdkconfig`); тестове навантаження на фіксованих частотах 240/160/80 МГц; DFS 240 ↔ 80 МГц; статистика `esp_pm_dump_locks()` для простою без блокування та з блокуванням `ESP_PM_CPU_FREQ_MAX`. |
| `nvs_arduino` | `src/nvs_arduino/` | `Preferences`: лічильник перезапусків, рядок і структура налаштувань. Команди в моніторі: `r` — перезапуск, `c` — стерти ключі, `b <0..255>` — змінити яскравість, інший текст — зберегти як рядок. |
| `nvs_idf` | `src/nvs_idf/` | `nvs_flash`: лічильник перезапусків, рядок, структура (blob), кожні 10 с зберігає uptime. Після RESET виводить збережені значення та статистику NVS. |

Тестове навантаження виводить заявлену частоту, час виконання та реально виміряну частоту (за лічильником тактів CPU):
на 80 МГц цикл виконується втричі довше, ніж на 240 МГц.

Запуск:
```
pio run -e cpu_freq_arduino -t upload -t monitor
pio run -e cpu_freq_idf -t upload -t monitor
pio run -e nvs_arduino -t upload -t monitor
pio run -e nvs_idf -t upload -t monitor
```

### Особливості збірки ESP-IDF

- `build_src_filter` з ESP-IDF не працює — `src/CMakeLists.txt` бере файли з папки `src/<назва env>`,
  тому назва ESP-IDF середовища має збігатися з назвою папки.
- `sdkconfig.defaults` спільний для всіх ESP-IDF середовищ і застосовується лише під час першої генерації `sdkconfig.<env>`.
  Після змін у `sdkconfig.defaults` видаліть `sdkconfig.<env>`.
- `CONFIG_PM_PROFILING=y` додає до `esp_pm_dump_locks()` час у кожному режимі.
  Значення накопичуються від старту, тому аналізуйте різницю між двома виводами.
