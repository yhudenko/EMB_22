# ESP32-S3: режими сну

Демо-програми режимів енергозбереження для ESP32-S3 N16R8 (Arduino, PlatformIO).

## Структура проєкту

| Середовище | Файл | Режим |
|---|---|---|
| `program1` | [src/program1/main.cpp](src/program1/main.cpp) | Легкий сон (light sleep) |
| `program2` | [src/program2/main.cpp](src/program2/main.cpp) | Глибокий сон (deep sleep) |
| `program3` | [src/program3/main.cpp](src/program3/main.cpp) | Гібернація (hibernation) |

Спільні налаштування та допоміжні функції: [include/sleep_demo_common.h](include/sleep_demo_common.h).

### Збірка та завантаження

```sh
pio run -e program1 -t upload -t monitor
pio run -e program2 -t upload -t monitor
pio run -e program3 -t upload -t monitor
```

### Апаратні ресурси

| Ресурс | Пін | Призначення |
|---|---|---|
| Кнопка BOOT | GPIO0 (RTC GPIO, активний LOW) | Пробудження |
| RGB-світлодіод WS2812 | GPIO48 | Індикація стану |

Кольори світлодіода:

| Колір | Значення |
|---|---|
| Білий | Холодний старт (подача живлення / скидання) |
| Синій | Пробудження RTC-таймером |
| Жовтий | Пробудження кнопкою BOOT |
| Зелений | Активна фаза ("робота") |
| Вимкнений | Сон |

> WS2812 живиться від 3.3 В, яка під час сну не вимикається, тому світлодіод
> зберігає останній колір. Перед засинанням програми його гасять.

### Що демонструє кожна програма

**program1 — легкий сон.** Цикл "3 с роботи → до 5 с сну". Пробудження таймером
або кнопкою (GPIO wake-up). Після пробудження виконання продовжується з того ж місця,
змінні в RAM та `millis()` зберігаються. Виводиться фактичний час сну та причина пробудження.

**program2 — глибокий сон.** Цикл "5 с роботи → до 10 с сну". Пробудження таймером
або кнопкою (EXT0). Після пробудження чип перезапускається з `setup()`. Лічильник із
`RTC_DATA_ATTR` зростає, а звичайна змінна в RAM щоразу дорівнює 1.

**program3 — гібернація.** Те саме, що й глибокий сон, але всі домени RTC вимкнено.
Пробудження таймером або кнопкою (EXT1). Програма перевіряє "магічне" число в
RTC-пам'яті й показує, що її вміст втрачено.

### Особливості USB CDC

На платі за замовчуванням `Serial` працює через вбудований USB (USB CDC).

- У глибокому сні та гібернації USB зникає, і після пробудження пристрій
  підключається до ПК заново. Монітор PlatformIO перепідключається автоматично,
  але перші рядки можна втратити. Тому програми чекають до 3 с на підключення.
- У легкому сні USB також може "зависати" або відключатися.
- Якщо лог нестабільний, підключіться до порту UART ("COM") на платі та розкоментуйте
  `build_unflags`/`build_flags` у [platformio.ini](platformio.ini).

> Струм споживання **плати розробника** у сні значно вищий, ніж у самого чипа (LDO,
> USB-UART міст, світлодіоди живлення, WS2812, PSRAM), і зазвичай становить
> сотні мкА – одиниці мА. Значення з datasheet досяжні лише на власній платі.

---

## Режими сну ESP32

### Домени живлення

Чип поділено на домени живлення, які можна вимикати незалежно:

| Домен | Що містить |
|---|---|
| Digital core | CPU, основна SRAM, ROM, цифрова периферія (SPI, I2C, UART, таймери...) |
| Radio / Modem | Wi-Fi, Bluetooth, RF |
| RTC_PERIPH | RTC IO, ULP-співпроцесор, touch-сенсори, підтяжки RTC IO |
| RTC_SLOW_MEM | RTC slow memory (8 КБ) — `RTC_DATA_ATTR`, `RTC_NOINIT_ATTR`, пам'ять ULP |
| RTC_FAST_MEM | RTC fast memory (8 КБ) — wake stub, `RTC_FAST_ATTR` |
| RTC controller | RTC-таймер, логіка пробудження (працює завжди, поки є живлення) |
| XTAL / RC 8M | Зовнішній кварц, внутрішній генератор 8 МГц |

### Загальне порівняння

| Режим | CPU | RAM | Wi-Fi/BT | RTC-периферія | RTC-пам'ять | Після пробудження |
|---|---|---|---|---|---|---|
| Active | Працює | Так | Працює | Так | Так | — |
| Modem-sleep | Працює | Так | Періодично вимкнено | Так | Так | — |
| Light-sleep | Призупинено | Зберігається | Вимкнено (з'єднання можна втримати) | Так | Так | Продовження з місця засинання |
| Deep-sleep | Вимкнено | Втрачається | Вимкнено | За потребою | Зберігається | Перезапуск (`ESP_RST_DEEPSLEEP`) |
| Hibernation | Вимкнено | Втрачається | Вимкнено | Вимкнено | Втрачається | Перезапуск (`ESP_RST_DEEPSLEEP`) |
| Power-off (CHIP_PU = LOW) | Вимкнено | Втрачається | Вимкнено | Вимкнено | Втрачається | Холодний старт |

### Орієнтовне споживання (тільки чип, за datasheet)

| Режим | ESP32 | ESP32-S3 |
|---|---|---|
| Active (Wi-Fi TX) | сотні мА (пікові до ~380 мА) | сотні мА (пікові до ~350 мА) |
| Modem-sleep | 20–68 мА | десятки мА (залежно від частоти й кількості ядер) |
| Light-sleep | ~0.8 мА | ~240 мкА |
| Deep-sleep + ULP | ~100–150 мкА | залежить від навантаження ULP |
| Deep-sleep (RTC-таймер + RTC-пам'ять) | ~10 мкА | ~7–8 мкА |
| Hibernation (лише RTC-таймер) | ~5 мкА | < deep sleep (кілька мкА) |
| Power-off | ~1 мкА | ~1 мкА |

Точні значення залежать від ревізії чипа, температури, напруги та конфігурації — див.
datasheet відповідного чипа.

### Джерела пробудження

| Джерело | API | Light | Deep | Hibernation | Примітки |
|---|---|---|---|---|---|
| RTC-таймер | `esp_sleep_enable_timer_wakeup()` | ✔ | ✔ | ✔ | Тактується від RC 150 кГц або зовнішнього 32 кГц |
| EXT0 (один RTC GPIO) | `esp_sleep_enable_ext0_wakeup()` | ✔ | ✔ | ✘ | Потрібен домен RTC_PERIPH |
| EXT1 (маска RTC GPIO) | `esp_sleep_enable_ext1_wakeup()` | ✔ | ✔ | ✔ | ESP32: `ALL_LOW`/`ANY_HIGH`; S2/S3: `ANY_LOW`/`ANY_HIGH`. Без RTC_PERIPH — лише зовнішні підтяжки |
| Touch-сенсор | `esp_sleep_enable_touchpad_wakeup()` | ✔ | ✔ | ✘ | Потрібен RTC_PERIPH |
| ULP-співпроцесор | `esp_sleep_enable_ulp_wakeup()` | ✔ | ✔ | ✘ | ULP працює під час сну, читає датчики, будить CPU за умовою |
| Будь-який GPIO | `gpio_wakeup_enable()` + `esp_sleep_enable_gpio_wakeup()` | ✔ | ✘* | ✘ | Рівень LOW/HIGH, не фронт |
| UART | `esp_sleep_enable_uart_wakeup()` | ✔ | ✘ | ✘ | За кількістю фронтів на RX; перший символ втрачається |
| Wi-Fi / BT | `esp_sleep_enable_wifi_wakeup()` | ✔ | ✘ | ✘ | Для auto light sleep із підтримкою з'єднання |

\* На ESP32-C3/C6/H2 існує `esp_deep_sleep_enable_gpio_wakeup()` для пробудження з deep sleep
від звичайних GPIO; на ESP32/S2/S3 для цього використовуються лише EXT0/EXT1.

RTC GPIO на ESP32-S3: GPIO0–GPIO21.

### Опис режимів

#### Active

Усе працює. CPU до 240 МГц, радіо активне. Найбільше споживання.

#### Modem-sleep

CPU працює, радіо вимикається між DTIM-інтервалами точки доступу, а з'єднання Wi-Fi
зберігається. Вмикається автоматично в режимі STA:

```cpp
WiFi.setSleep(true);                 // WIFI_PS_MIN_MODEM (за замовчуванням)
esp_wifi_set_ps(WIFI_PS_MAX_MODEM);  // ще ощадливіше, більша затримка
```

Додатково можна знизити частоту CPU: `setCpuFrequencyMhz(80);` (Dynamic Frequency Scaling).

#### Light-sleep

CPU призупиняється, тактування цифрової периферії вимикається, але вміст SRAM та
регістрів зберігається. Пробудження — за мілісекунди, програма продовжується з наступного
рядка після `esp_light_sleep_start()`.

- **Ручний** — `esp_light_sleep_start()` (program1).
- **Автоматичний (auto light sleep)** — FreeRTOS сам засинає, коли всі задачі
  заблоковані (`esp_pm_configure()` з `light_sleep_enable = true`). Потребує
  `CONFIG_PM_ENABLE` та `CONFIG_FREERTOS_USE_TICKLESS_IDLE`, які **вимкнені** у
  стандартних бібліотеках Arduino-ESP32. Доступно в ESP-IDF або з власним sdkconfig.

Особливості:
- Wi-Fi/BT вимикаються; з'єднання можна втримати лише в auto light sleep.
- `esp_timer` та `millis()` коригуються з урахуванням часу сну.
- На ESP32-S3 у light sleep можна додатково вимикати CPU (`CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP`).

#### Deep-sleep

Вимикаються CPU, основна SRAM, цифрова периферія та радіо. Працюють RTC-контролер,
RTC-таймер і, за потребою, RTC-периферія та RTC-пам'ять. Пробудження = перезапуск
через bootloader (~сотні мс), програма стартує з `setup()`.

Що зберігається:
- змінні `RTC_DATA_ATTR` (RTC slow memory, ініціалізуються лише при холодному старті);
- змінні `RTC_NOINIT_ATTR` (не ініціалізуються ніколи);
- стан утримуваних пінів (`rtc_gpio_hold_en()`, `gpio_deep_sleep_hold_en()`);
- програма ULP.

Додаткові можливості:
- **Wake stub** — функція `esp_wake_deep_sleep()` у RTC fast memory, яка виконується
  одразу після пробудження до запуску bootloader. Дозволяє швидко щось перевірити
  й знову заснути.
- **ULP-співпроцесор** (ULP-FSM, на S2/S3 також ULP-RISC-V) працює під час сну,
  читає датчики й будить CPU лише за потреби.

ESP-IDF автоматично залишає ввімкненими тільки ті домени RTC, які потрібні
(`ESP_PD_OPTION_AUTO`). Керування вручну:

```cpp
esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
```

#### Hibernation

Різновид глибокого сну, у якому примусово вимкнено всі домени RTC:

```cpp
esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH,   ESP_PD_OPTION_OFF);
esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
esp_deep_sleep_start();
```

Працюють лише RTC-контролер, RTC-таймер (від внутрішнього RC) та логіка EXT1.

- RTC-пам'ять втрачається — дані між циклами зберігати лише у flash (NVS/Preferences)
  або зовні.
- Недоступні EXT0, touch, ULP, wake stub.
- Внутрішні підтяжки RTC IO не працюють — для EXT1 потрібна зовнішня підтяжка.
- Найменше споживання серед режимів, з яких чип прокидається самостійно.

#### Power-off

Повне вимкнення через пін `CHIP_PU` (EN) = LOW або зовнішній ключ живлення.
Чип може "прокинутися" лише ззовні (наприклад, RTC-мікросхемою або кнопкою, яка
керує живленням).

### Рекомендації

- Перед сном викликайте `Serial.flush()`, інакше кінець виводу загубиться.
- Не засинайте, поки кнопка пробудження затиснута, — пробудження відбувається за рівнем
  і станеться одразу.
- Після пробудження через EXT0/EXT1 пін лишається в RTC-режимі: для звичайного
  використання викличте `rtc_gpio_hold_dis()` та `rtc_gpio_deinit()`.
- Перед сном переводьте зовнішні пристрої в режим низького споживання та фіксуйте рівні
  керувальних пінів (`gpio_hold_en()`), щоб уникнути витоків струму.
- Вибирайте режим за часом сну: до сотень мс — light sleep; секунди й більше — deep sleep;
  довгі інтервали без потреби в RTC-пам'яті — hibernation.

### Посилання

- [ESP-IDF: Sleep Modes (ESP32-S3)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/sleep_modes.html)
- [ESP-IDF: Power Management](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/power_management.html)
- [ESP32-S3 Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf)
- [ESP32 Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
