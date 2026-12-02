/*
 * Програма 5 (STM32Cube HAL): демо режиму STANDBY (максимальний сон) на STM32F411 (Black Pill).
 *
 * STANDBY - найглибший сон:
 *   - вимикається регулятор 1.2 V: ядро, SRAM, регістри периферії ЗНЕСТРУМЛЕНІ;
 *   - вміст SRAM ВТРАЧАЄТЬСЯ, пробудження = RESET (програма стартує з main());
 *   - зберігається лише backup-домен: RTC, LSE, backup-регістри RTC_BKPxR;
 *   - струм ~2-3 мкА (на голому МК; на платі більше через LED живлення, LDO тощо).
 *
 * Джерела пробудження зі STANDBY на F411:
 *   - RTC wakeup timer / alarm / tamper / timestamp;
 *   - WKUP pin (PA0), ЛИШЕ ПО НАРОСТАЮЧОМУ ФРОНТУ;
 *   - NRST (кнопка RESET);
 *   - IWDG reset.
 *
 * ВАЖЛИВО про кнопку KEY (PA0) на Black Pill:
 *   KEY замикає PA0 на GND, а WKUP pin реагує на перехід LOW -> HIGH (у STANDBY
 *   на PA0 автоматично вмикається pull-down). Тому вбудована KEY НЕ розбудить МК.
 *   Щоб будити кнопкою: додайте зовнішню кнопку між PA0 і 3V3 через резистор
 *   ~1 кОм (резистор захищає від КЗ, якщо одночасно натиснути й KEY).
 *   Без додаткового обладнання будить RTC (кожні STANDBY_PERIOD_S с) або NRST.
 *
 * Що демонструє програма:
 *   - причину старту (холодний старт / вихід зі STANDBY через RTC, WKUP чи NRST);
 *   - змінна у SRAM після STANDBY завжди скидається;
 *   - лічильник у backup-регістрі RTC_BKP_DR0 зберігається між пробудженнями.
 *
 * Індикація:
 *   - LED PC13 (активний LOW): блимає AWAKE_TIME_S с після старту; у сні вимкнений;
 *   - лог через USART1: PA9 = TX, PA10 = RX, 115200 8N1 (потрібен USB-UART адаптер).
 *
 * Що потрібно з обладнання:
 *   - Black Pill з кварцом 32.768 kHz (LSE). Якщо LSE не запуститься,
 *     програма автоматично перейде на LSI (~32 kHz, менш точний).
 *   - USB-UART адаптер: PA9 -> RX адаптера, PA10 -> TX адаптера, GND -> GND.
 *   - (необов'язково) зовнішня кнопка PA0 -> 1 кОм -> 3V3 для WKUP pin.
 *
 * Прошивка: у STANDBY SWD не працює. Прошивайте, поки блимає LED (AWAKE_TIME_S),
 * або затисніть NRST, запустіть upload і відпустіть NRST.
 * Альтернатива: BOOT0 + NRST -> МК стартує в bootloader і не засинає.
 */
#include "stm32f4xx_hal.h"
#include <stdio.h>

#define STANDBY_PERIOD_S 10U   /* скільки спати у STANDBY, секунд       */
#define AWAKE_TIME_S     3U    /* скільки не спати після пробудження, с */

static UART_HandleTypeDef huart1;
static RTC_HandleTypeDef  hrtc;

/* Звичайна змінна в SRAM - після STANDBY завжди починається з 0 */
static uint32_t sram_counter;

static char line[160];
#define PRINT(...) do {                                                        \
        int n_ = snprintf(line, sizeof(line), __VA_ARGS__);                    \
        if (n_ > (int)sizeof(line) - 1) n_ = sizeof(line) - 1;                 \
        HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)n_, HAL_MAX_DELAY); \
    } while (0)

/* ------------------------------------------------------------------ */
/* Обробники переривань                                                */
/* ------------------------------------------------------------------ */
void SysTick_Handler(void) { HAL_IncTick(); }

static void Error_Handler(void)
{
    __disable_irq();
    while (1) { }
}

/* ------------------------------------------------------------------ */
/* Тактування: HSE 25 MHz -> PLL -> SYSCLK 100 MHz                     */
/* ------------------------------------------------------------------ */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState       = RCC_HSE_ON;
    osc.PLL.PLLState   = RCC_PLL_ON;
    osc.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM       = 25;
    osc.PLL.PLLN       = 200;
    osc.PLL.PLLP       = RCC_PLLP_DIV2;
    osc.PLL.PLLQ       = 8;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

    clk.ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                         RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_3) != HAL_OK) Error_Handler();
}

/* ------------------------------------------------------------------ */
/* Периферія                                                           */
/* ------------------------------------------------------------------ */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        __HAL_RCC_USART1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        GPIO_InitTypeDef gpio = {0};
        gpio.Pin       = GPIO_PIN_9 | GPIO_PIN_10;
        gpio.Mode      = GPIO_MODE_AF_PP;
        gpio.Pull      = GPIO_PULLUP;
        gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
        gpio.Alternate = GPIO_AF7_USART1;
        HAL_GPIO_Init(GPIOA, &gpio);
    }
}

static void uart_init(void)
{
    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 115200;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK) Error_Handler();
}

/* LED PC13, активний LOW */
static void led_init(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_13;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &gpio);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);  /* вимкнено */
}

static void led_blink(uint32_t times, uint32_t period_ms)
{
    for (uint32_t i = 0; i < times; i++) {
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
        HAL_Delay(period_ms / 2U);
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
        HAL_Delay(period_ms / 2U);
    }
}

/* RTC від LSE (або LSI, якщо LSE не стартував), ck_spre = 1 Hz.
 * Після STANDBY RTC вже працює (backup-домен не скидається) - повторна
 * ініціалізація лише підтверджує ті самі налаштування. */
static void rtc_init(void)
{
    RCC_OscInitTypeDef       osc  = {0};
    RCC_PeriphCLKInitTypeDef pclk = {0};
    uint32_t sync_div = 255U;               /* LSE: 32768 / 128 / 256 = 1 Hz */

    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();             /* RTC у backup-домені, потрібен доступ */

    osc.OscillatorType = RCC_OSCILLATORTYPE_LSE;
    osc.LSEState       = RCC_LSE_ON;
    osc.PLL.PLLState   = RCC_PLL_NONE;
    if (HAL_RCC_OscConfig(&osc) == HAL_OK) {
        pclk.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
    } else {
        PRINT("LSE failed to start, using LSI\r\n");
        osc.OscillatorType = RCC_OSCILLATORTYPE_LSI;
        osc.LSIState       = RCC_LSI_ON;
        if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();
        pclk.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
        sync_div = 249U;                    /* LSI: 32000 / 128 / 250 ~ 1 Hz */
    }
    pclk.PeriphClockSelection = RCC_PERIPHCLK_RTC;
    if (HAL_RCCEx_PeriphCLKConfig(&pclk) != HAL_OK) Error_Handler();
    __HAL_RCC_RTC_ENABLE();

    hrtc.Instance            = RTC;
    hrtc.Init.HourFormat     = RTC_HOURFORMAT_24;
    hrtc.Init.AsynchPrediv   = 127U;
    hrtc.Init.SynchPrediv    = sync_div;
    hrtc.Init.OutPut         = RTC_OUTPUT_DISABLE;
    hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
    hrtc.Init.OutPutType     = RTC_OUTPUT_TYPE_OPENDRAIN;
    if (HAL_RTC_Init(&hrtc) != HAL_OK) Error_Handler();
}

/* ------------------------------------------------------------------ */
/* Причина старту та вхід у STANDBY                                    */
/* ------------------------------------------------------------------ */
static void report_wakeup_reason(void)
{
    if (__HAL_PWR_GET_FLAG(PWR_FLAG_SB)) {
        /* Ми щойно вийшли зі STANDBY. Уточнюємо джерело пробудження */
        const char *reason;
        if (__HAL_RTC_WAKEUPTIMER_GET_FLAG(&hrtc, RTC_FLAG_WUTF)) {
            reason = "RTC wakeup timer";
        } else if (__HAL_PWR_GET_FLAG(PWR_FLAG_WU)) {
            reason = "WKUP pin (PA0)";
        } else {
            reason = "NRST";
        }
        __HAL_PWR_CLEAR_FLAG(PWR_FLAG_SB);
        PRINT("Woke up from STANDBY, source: %s\r\n", reason);
    } else {
        /* Холодний старт (живлення) або RESET поза STANDBY: обнуляємо лічильник */
        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, 0);
        PRINT("Cold start / RESET\r\n");
    }

    uint32_t bkp_counter = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR0) + 1U;
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, bkp_counter);
    sram_counter++;

    PRINT("Backup register counter: %lu (retained)\r\n", (unsigned long)bkp_counter);
    PRINT("SRAM counter:            %lu (always 1 - SRAM is lost)\r\n",
          (unsigned long)sram_counter);
}

static void enter_standby(void)
{
    /* RTC wakeup timer: одноразово через STANDBY_PERIOD_S секунд */
    if (HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, STANDBY_PERIOD_S - 1U,
                                    RTC_WAKEUPCLOCK_CK_SPRE_16BITS) != HAL_OK) {
        Error_Handler();
    }

    /* Скидаємо ВСІ прапорці пробудження, інакше МК прокинеться одразу */
    HAL_PWR_DisableWakeUpPin(PWR_WAKEUP_PIN1);
    __HAL_RTC_WAKEUPTIMER_CLEAR_FLAG(&hrtc, RTC_FLAG_WUTF);
    __HAL_RTC_WAKEUPTIMER_EXTI_CLEAR_FLAG();
    __HAL_PWR_CLEAR_FLAG(PWR_FLAG_WU);

    /* WKUP pin PA0: наростаючий фронт (див. примітку про KEY у шапці файлу) */
    HAL_PWR_EnableWakeUpPin(PWR_WAKEUP_PIN1);

    HAL_PWR_EnterSTANDBYMode();
    /* Сюди виконання НІКОЛИ не повертається: пробудження = RESET */
}

/* ------------------------------------------------------------------ */
/* Головна програма                                                    */
/* ------------------------------------------------------------------ */
int main(void)
{
    HAL_Init();
    SystemClock_Config();
    led_init();
    uart_init();
    rtc_init();

    PRINT("\r\n=== STANDBY mode demo (HAL) ===\r\n");
    report_wakeup_reason();

    /* Активна фаза: блимаємо LED AWAKE_TIME_S секунд (у цей час можна прошити МК) */
    led_blink(AWAKE_TIME_S * 5U, 200);

    PRINT("Entering STANDBY for %u s. Wake up: RTC, NRST or PA0 -> 3V3\r\n",
          STANDBY_PERIOD_S);
    /* HAL_UART_Transmit() дочекався TC - можна засинати */

    enter_standby();

    while (1) { }   /* недосяжно */
}
