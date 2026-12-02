/*
 * Програма 3 (STM32Cube HAL): демо режиму SLEEP на STM32F411 (Black Pill).
 *
 * SLEEP - найлегший режим сну:
 *   - зупиняється лише тактування ядра Cortex-M4 (інструкція WFI);
 *   - вся периферія, генератори (HSE/PLL) та SRAM продовжують працювати;
 *   - будь-яке дозволене переривання будить ядро майже миттєво (кілька тактів);
 *   - після пробудження виконання продовжується з наступної інструкції після WFI.
 *
 * Джерела пробудження в цьому демо:
 *   - кнопка KEY (PA0, EXTI0, спадаючий фронт);
 *   - RTC wakeup timer (від LSE 32.768 kHz) кожні WAKEUP_PERIOD_S секунд.
 *   УВАГА: SysTick (1 мс) теж є перериванням, тому перед сном його треба
 *   призупинити (HAL_SuspendTick), інакше МК прокидатиметься кожну мілісекунду.
 *
 * Індикація:
 *   - LED PC13 (активний LOW): блимає, коли МК не спить; гасне на час сну;
 *   - лог через USART1: PA9 = TX, PA10 = RX, 115200 8N1 (потрібен USB-UART адаптер).
 *
 * Що потрібно з обладнання:
 *   - Black Pill з кварцом 32.768 kHz (LSE). Якщо LSE не запуститься,
 *     програма автоматично перейде на LSI (~32 kHz, менш точний).
 *   - USB-UART адаптер: PA9 -> RX адаптера, PA10 -> TX адаптера, GND -> GND.
 *
 * Прошивка: у SLEEP SWD зазвичай доступний, але якщо ST-Link не підключається -
 * затисніть NRST, запустіть upload і відпустіть NRST.
 */
#include "stm32f4xx_hal.h"
#include <stdio.h>

#define WAKEUP_PERIOD_S 10U   /* період RTC wakeup timer, секунд */

static UART_HandleTypeDef huart1;
static RTC_HandleTypeDef  hrtc;

static volatile uint8_t wake_by_button;
static volatile uint8_t wake_by_rtc;

static char line[160];
#define PRINT(...) do {                                                        \
        int n_ = snprintf(line, sizeof(line), __VA_ARGS__);                    \
        if (n_ > (int)sizeof(line) - 1) n_ = sizeof(line) - 1;                 \
        HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)n_, HAL_MAX_DELAY); \
    } while (0)

/* ------------------------------------------------------------------ */
/* Обробники переривань та колбеки HAL                                 */
/* ------------------------------------------------------------------ */
void SysTick_Handler(void)      { HAL_IncTick(); }
void EXTI0_IRQHandler(void)     { HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0); }
void RTC_WKUP_IRQHandler(void)  { HAL_RTCEx_WakeUpTimerIRQHandler(&hrtc); }

void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    if (pin == GPIO_PIN_0) wake_by_button = 1;
}

void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *h)
{
    (void)h;
    wake_by_rtc = 1;
}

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

/* Кнопка KEY PA0: замикає на GND -> pull-up, переривання по спадаючому фронту */
static void button_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = GPIO_PIN_0;
    gpio.Mode = GPIO_MODE_IT_FALLING;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &gpio);

    HAL_NVIC_SetPriority(EXTI0_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
}

/* RTC від LSE (або LSI, якщо LSE не стартував), ck_spre = 1 Hz */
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

    HAL_NVIC_SetPriority(RTC_WKUP_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(RTC_WKUP_IRQn);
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
    button_init();
    rtc_init();

    PRINT("\r\n=== SLEEP mode demo (HAL) ===\r\n");
    PRINT("Wakeup: KEY (PA0) or RTC every %u s\r\n", WAKEUP_PERIOD_S);

    /* Періодичний таймер: RTC сам перезавантажується кожні WAKEUP_PERIOD_S */
    if (HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, WAKEUP_PERIOD_S - 1U,
                                    RTC_WAKEUPCLOCK_CK_SPRE_16BITS) != HAL_OK) {
        Error_Handler();
    }

    uint32_t cycle = 0;
    while (1) {
        /* Активна фаза: блимаємо LED ~1 с */
        led_blink(5, 200);

        PRINT("[%lu] Entering SLEEP...\r\n", (unsigned long)++cycle);
        /* HAL_UART_Transmit() дочекався TC - можна засинати */

        wake_by_button = 0;
        wake_by_rtc    = 0;
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);   /* скидаємо можливий брязкіт кнопки */

        HAL_SuspendTick();                      /* інакше SysTick розбудить через 1 мс */
        HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI);
        /* --- тут ядро стоїть, доки не прийде переривання --- */
        HAL_ResumeTick();

        /* Тактування не змінилося: PLL 100 MHz працював весь час сну */
        PRINT("[%lu] Woke up by: %s%s (SYSCLK=%lu Hz)\r\n", (unsigned long)cycle,
              wake_by_button ? "KEY " : "", wake_by_rtc ? "RTC" : "",
              (unsigned long)HAL_RCC_GetSysClockFreq());

        if (wake_by_button) {
            while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET) { }  /* чекаємо відпускання */
            HAL_Delay(30);
        }
    }
}
