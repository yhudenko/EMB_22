/*
 * Програма 6 (STM32Cube HAL): АЦП -> PWM з режимом SLEEP між вимірюваннями (STM32F411, Black Pill).
 *
 * Логіка:
 *   1. Прокидаємось від RTC wakeup timer (кожні sleep_period_s секунд).
 *   2. Вмикаємо АЦП, міряємо напругу на PA1 (усереднення ADC_SAMPLES вибірок), вимикаємо АЦП.
 *   3. Перераховуємо скважність PWM на PA6 (TIM3_CH1) пропорційно напрузі: 0 V -> 0%, 3.3 V -> 100%.
 *   4. Засинаємо у SLEEP. TIM3 продовжує генерувати PWM без участі ядра.
 *
 * Економія енергії в цьому демо:
 *   - SYSCLK = HSE 25 MHz без PLL + Voltage scale 3 (замість 100 MHz і scale 1);
 *   - АЦП вмикається лише на час вимірювання (HAL_ADC_Stop() знімає ADON);
 *   - у SLEEP вимкнено такт непотрібної периферії через RCC->xxxLPENR
 *     (за замовчуванням у SLEEP тактується ВСЯ периферія);
 *   - SysTick призупинено на час сну, будить лише RTC.
 *
 * Що потрібно під'єднати:
 *   - потенціометр 10 кОм: крайні виводи на 3V3 і GND, середній -> PA1 (ADC1_IN1).
 *     Без нього PA1 "висить у повітрі" і АЦП показує випадкові значення
 *     (для перевірки можна з'єднати PA1 з GND або 3V3);
 *   - LED + резистор 330 Ом: PA6 -> резистор -> LED -> GND (або осцилограф на PA6);
 *   - USB-UART адаптер: PA9 -> RX адаптера, PA10 -> TX адаптера, GND -> GND (115200 8N1);
 *   - кварц 32.768 kHz (LSE) на Black Pill вже є; якщо не стартує - буде LSI.
 *
 * ==========================================================================
 * PWM і тактові імпульси в режимах сну STM32F411
 * ==========================================================================
 *
 *  Режим   | PWM від TIM            | Статичний рівень GPIO | RTC_OUT PC13 512/1 Hz | MCO1 (PA8)
 *  --------+------------------------+-----------------------+-----------------------+---------------------------
 *  Run     | так                    | так                   | так                   | так
 *  Sleep   | так (будь-яка f, duty) | так                   | так                   | так
 *  Stop    | ні (таймер "застигає") | так                   | так                   | HSE/PLL ні, LSE не гарант.
 *  Standby | ні                     | ні                    | так                   | ні
 *
 * SLEEP - повноцінний PWM:
 *   ядро стоїть, а таймери, DMA та PLL працюють. Можна генерувати PWM, тактові
 *   імпульси, навіть складні послідовності через TIM + DMA без CPU. Щоб зменшити струм:
 *     - знизити SYSCLK (HSE напряму або AHB prescaler);
 *     - вимкнути такт непотрібної периферії у сні: RCC->AHB1LPENR, APB1LPENR, APB2LPENR;
 *     - sleep-on-exit (МК засинає одразу після виходу з переривання).
 *
 * STOP - лише статичний рівень:
 *   такт таймерів зупинений, PWM "застигає" в поточному стані (HIGH або LOW).
 *   GPIO зберігають вихідний рівень - можна тримати увімкненим реле, MOSFET, LED.
 *   LPTIM, який працює у STOP, у F411 відсутній (є лише у F410).
 *
 * STOP/STANDBY - RTC calibration output на PC13:
 *   єдине джерело періодичного сигналу, що працює навіть у STANDBY:
 *     - 512 Hz або 1 Hz, скважність 50%, тактування від LSE;
 *     - PC13 на Black Pill = вбудований LED, тож на 1 Hz LED блимає,
 *       коли МК у STANDBY (струм - мікроампери):
 *         HAL_RTCEx_SetCalibrationOutPut(&hrtc, RTC_CALIBOUTPUT_1HZ);  // або _512HZ
 *       (потрібні AsynchPrediv = 127, SynchPrediv = 255);
 *     - обмеження PC13: струм до 3 мА (лише на втікання), до 2 MHz;
 *       частоти фіксовані - довільний PWM неможливий.
 *
 * STANDBY - статичний рівень лише через PC13:
 *   можна використати RTC alarm output (OSEL/POL) - пін тримає рівень, поки
 *   встановлено прапорець alarm. Це скоріше трюк, ніж стандартне рішення.
 *
 * Практичні рекомендації:
 *   - PWM довільної частоти + низьке споживання -> SLEEP + знижена частота + LPENR (мА);
 *   - потрібен лише фіксований рівень            -> STOP (десятки мкА);
 *   - повільний "пульс" 1 Hz / 512 Hz            -> RTC на PC13 у STOP/STANDBY (мкА);
 *   - складний PWM і глибокий сон одночасно      -> зовнішній PWM-драйвер (напр. PCA9685).
 * ==========================================================================
 */
#include "stm32f4xx_hal.h"
#include <stdio.h>

/* Скільки спати між вимірюваннями, секунд (1..65536 для CK_SPRE_16BITS) */
static uint32_t sleep_period_s = 10U;

#define ADC_SAMPLES   16U      /* кількість вибірок для усереднення      */
#define ADC_MAX       4095U    /* 12-біт                                 */
#define PWM_FREQ_HZ   1000U    /* бажана частота PWM                      */
#define PWM_STEPS     4096U    /* роздільна здатність PWM (ARR + 1)       */

static UART_HandleTypeDef huart1;
static RTC_HandleTypeDef  hrtc;
static ADC_HandleTypeDef  hadc1;
static TIM_HandleTypeDef  htim3;

static char line[160];
#define PRINT(...) do {                                                        \
        int n_ = snprintf(line, sizeof(line), __VA_ARGS__);                    \
        if (n_ > (int)sizeof(line) - 1) n_ = sizeof(line) - 1;                 \
        HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)n_, HAL_MAX_DELAY); \
    } while (0)

/* ------------------------------------------------------------------ */
/* Обробники переривань                                                */
/* ------------------------------------------------------------------ */
void SysTick_Handler(void)     { HAL_IncTick(); }
void RTC_WKUP_IRQHandler(void) { HAL_RTCEx_WakeUpTimerIRQHandler(&hrtc); }

static void Error_Handler(void)
{
    __disable_irq();
    while (1) { }
}

/* ------------------------------------------------------------------ */
/* Тактування: SYSCLK = HSE 25 MHz без PLL (економний режим)          */
/* ------------------------------------------------------------------ */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    /* Scale 3 достатньо для SYSCLK <= 64 MHz і зменшує споживання ядра */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState       = RCC_HSE_ON;
    osc.PLL.PLLState   = RCC_PLL_OFF;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

    clk.ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                         RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_HSE;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0) != HAL_OK) Error_Handler();
}

/* Частота таймерів на APB1 (x2, якщо подільник APB1 != 1) */
static uint32_t get_apb1_timer_clk(void)
{
    uint32_t pclk1 = HAL_RCC_GetPCLK1Freq();
    return ((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV1) ? pclk1 : pclk1 * 2U;
}

/* ------------------------------------------------------------------ */
/* USART1: PA9 TX, PA10 RX                                             */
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

/* ------------------------------------------------------------------ */
/* LED PC13 (активний LOW): світиться, поки МК не спить                */
/* ------------------------------------------------------------------ */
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

#define LED_ON()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET)
#define LED_OFF() HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET)

/* ------------------------------------------------------------------ */
/* АЦП: ADC1_IN1 на PA1                                                */
/* ------------------------------------------------------------------ */
void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1) {
        __HAL_RCC_ADC1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        GPIO_InitTypeDef gpio = {0};
        gpio.Pin  = GPIO_PIN_1;
        gpio.Mode = GPIO_MODE_ANALOG;
        gpio.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(GPIOA, &gpio);
    }
}

static void adc_init(void)
{
    hadc1.Instance                   = ADC1;
    hadc1.Init.ClockPrescaler        = ADC_CLOCK_SYNC_PCLK_DIV4;   /* 25/4 = 6.25 MHz */
    hadc1.Init.Resolution            = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode          = DISABLE;
    hadc1.Init.ContinuousConvMode    = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion       = 1;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection          = ADC_EOC_SINGLE_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler();

    ADC_ChannelConfTypeDef ch = {0};
    ch.Channel      = ADC_CHANNEL_1;
    ch.Rank         = 1;
    ch.SamplingTime = ADC_SAMPLETIME_480CYCLES;   /* довгий семплінг для потенціометра */
    if (HAL_ADC_ConfigChannel(&hadc1, &ch) != HAL_OK) Error_Handler();
}

/* Середнє з кількох вимірювань. HAL_ADC_Stop() вимикає АЦП (ADON = 0) */
static uint32_t adc_read_avg(uint32_t samples)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i < samples; i++) {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
            sum += HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }
    return sum / samples;
}

/* ------------------------------------------------------------------ */
/* PWM: TIM3_CH1 на PA6, ~1 kHz, 4096 кроків                           */
/* ------------------------------------------------------------------ */
static void pwm_init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin       = GPIO_PIN_6;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* f_PWM = TIMCLK / (PSC + 1) / PWM_STEPS */
    uint32_t psc = get_apb1_timer_clk() / (PWM_FREQ_HZ * PWM_STEPS);
    if (psc > 0U) psc--;

    htim3.Instance               = TIM3;
    htim3.Init.Prescaler         = psc;
    htim3.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim3.Init.Period            = PWM_STEPS - 1U;
    htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) Error_Handler();

    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode     = TIM_OCMODE_PWM1;
    oc.Pulse      = 0;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_1) != HAL_OK) Error_Handler();
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK) Error_Handler();
}

static uint32_t pwm_get_freq(void)
{
    return get_apb1_timer_clk() / (htim3.Init.Prescaler + 1U) / PWM_STEPS;
}

/* ------------------------------------------------------------------ */
/* RTC від LSE (або LSI, якщо LSE не стартував), ck_spre = 1 Hz        */
/* ------------------------------------------------------------------ */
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
/* Вимикаємо у SLEEP такт периферії, яка не потрібна під час сну.      */
/* TIM3 і GPIOA (вихід PWM) залишаються тактованими.                   */
/* ------------------------------------------------------------------ */
static void sleep_clock_gating_init(void)
{
    __HAL_RCC_ADC1_CLK_SLEEP_DISABLE();
    __HAL_RCC_USART1_CLK_SLEEP_DISABLE();
    __HAL_RCC_GPIOB_CLK_SLEEP_DISABLE();
    __HAL_RCC_GPIOC_CLK_SLEEP_DISABLE();   /* стан виходу PC13 зберігається */
    __HAL_RCC_GPIOH_CLK_SLEEP_DISABLE();
    __HAL_RCC_DMA1_CLK_SLEEP_DISABLE();
    __HAL_RCC_DMA2_CLK_SLEEP_DISABLE();
    __HAL_RCC_PWR_CLK_SLEEP_DISABLE();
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
    adc_init();
    pwm_init();
    sleep_clock_gating_init();

    PRINT("\r\n=== ADC -> PWM with SLEEP demo (HAL) ===\r\n");
    PRINT("SYSCLK=%lu Hz, PWM on PA6 = %lu Hz, ADC on PA1, period %lu s\r\n",
          (unsigned long)HAL_RCC_GetSysClockFreq(), (unsigned long)pwm_get_freq(),
          (unsigned long)sleep_period_s);

    /* Періодичний таймер: RTC сам перезавантажується кожні sleep_period_s */
    if (HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, sleep_period_s - 1U,
                                    RTC_WAKEUPCLOCK_CK_SPRE_16BITS) != HAL_OK) {
        Error_Handler();
    }

    uint32_t cycle = 0;
    while (1) {
        LED_ON();

        /* 1. Вимірювання */
        uint32_t adc = adc_read_avg(ADC_SAMPLES);
        uint32_t mv  = adc * 3300U / ADC_MAX;

        /* 2. Нова скважність: 0..4095 -> 0..4096 (4096 > ARR дає 100%) */
        uint32_t ccr = adc * PWM_STEPS / ADC_MAX;
        __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, ccr);
        uint32_t duty_x10 = ccr * 1000U / PWM_STEPS;

        PRINT("[%lu] ADC=%4lu (%4lu mV) -> PWM duty %3lu.%lu%%, sleeping %lu s...\r\n",
              (unsigned long)++cycle, (unsigned long)adc, (unsigned long)mv,
              (unsigned long)(duty_x10 / 10U), (unsigned long)(duty_x10 % 10U),
              (unsigned long)sleep_period_s);
        /* HAL_UART_Transmit() дочекався TC - можна засинати */

        LED_OFF();

        /* 3. SLEEP: ядро стоїть, TIM3 продовжує генерувати PWM на PA6 */
        HAL_SuspendTick();
        HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI);
        HAL_ResumeTick();
    }
}
