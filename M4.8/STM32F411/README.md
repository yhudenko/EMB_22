# Weather station — STM32F411 (Black Pill) + FreeRTOS

BME280 (власний драйвер), SSD1306 128x64 (GyverOLED), DS1307 RTC (опційно), рівень батареї з АЦП, CLI через UART.

## Підключення
| Пристрій | Піни |
|---|---|
| I2C1 (BME280, SSD1306, DS1307) | PB6 SCL, PB7 SDA, 100 кГц |
| USART1 (ST-Link VCP), 115200 | PA9 TX, PA10 RX |
| Батарея 0..3.3 В | PA1 |

## Структура `src/`
| Шар | Файли | Призначення |
|---|---|---|
| config | `AppConfig.h` | Піни, адреси, періоди, стеки, пріоритети |
| rtos | `rtos/Mutex.h`, `rtos/Task.h` | RAII-м'ютекс, базовий клас задачі |
| hal | `hal/I2cBus.*` | Потокобезпечна I2C-шина (м'ютекс), `ExclusiveAccess` для GyverOLED |
| drivers | `drivers/Bme280.*`, `drivers/Ds1307.*`, `drivers/BatteryMonitor.*` | BME280 (автопошук 0x76/0x77, цілочисельна компенсація з datasheet), RTC, АЦП |
| util | `util/DateTime.*` | Валідація, парсинг, форматування, день тижня |
| app | `app/SystemState.h` | Останні дані, потокобезпечний `snapshot()` |
| ui | `ui/Display.*` | Рендер 128x64: час/дата, іконка батареї + %, T/H/P |
| services | `services/*Service.*` | Задачі FreeRTOS: sensors (1 с), clock (250 мс), display (250 мс), cli |
| — | `main.cpp` | Лише з'єднує об'єкти й запускає планувальник |

## Поведінка
- Відсутній або відключений BME280 / DS1307 / дисплей автоматично шукається знову кожен цикл; на екрані — `BME280 not found`, `RTC not found` або `RTC: time not set`.
- Батарея: 0..3.3 В → 0..100 % лінійно (межі `kBatteryEmptyMv` / `kBatteryFullMv` в `AppConfig.h`).

## Команди UART
```
help
get [time|env|bat]
set time YYYY-MM-DD HH:MM:SS
i2c            # рівні SDA/SCL + сканування шини
```

## Збірка
```
pio run -t upload
pio device monitor
```
Бібліотеки: `stm32duino/STM32duino FreeRTOS`, `gyverlibs/GyverOLED`.

## Примітки
- DS1307 потребує живлення 4.5–5.5 В — модуль живити від 5V (PB6/PB7 толерантні до 5 В). DS3231 також сумісний.
- Шина I2C 100 кГц через обмеження DS1307; повне оновлення екрана ≈ 95 мс.
