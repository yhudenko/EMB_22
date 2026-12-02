/*
 * Програма 2 (STM32Cube HAL): бенчмарк clock tree на STM32F411 (Black Pill, HSE 25 MHz).
 *
 * Та сама ідея, що й у program1, але тактування налаштовується через HAL_RCC_OscConfig()/
 * HAL_RCC_ClockConfig(). HAL сам задає flash latency, SystemCoreClock та SysTick.
 *
 * Вивід через USART1: PA9 = TX, PA10 = RX, 115200 8N1 (потрібен USB-UART адаптер).
 * Натисніть KEY (PA0), щоб повторити бенчмарк.
 */
#include "stm32f4xx_hal.h"
#include <stdio.h>
#include <string.h>

static UART_HandleTypeDef huart1;

/* ------------------------------------------------------------------ */
/* Конфігурації тактування                                             */
/* ------------------------------------------------------------------ */
typedef struct {
    const char *name;
    uint32_t    sysclk_src;       /* RCC_SYSCLKSOURCE_xxx                  */
    uint32_t    pllm, plln, pllp; /* f = HSE / M * N / P                    */
    uint32_t    apb1_div;         /* APB1 макс. 50 MHz                      */
    uint32_t    latency;          /* wait states Flash для 2.7-3.6 V        */
} clk_cfg_t;

static const clk_cfg_t configs[] = {
    { "HSI 16 MHz",       RCC_SYSCLKSOURCE_HSI,     0,   0, 0,             RCC_HCLK_DIV1, FLASH_LATENCY_0 },
    { "HSE 25 MHz",       RCC_SYSCLKSOURCE_HSE,     0,   0, 0,             RCC_HCLK_DIV1, FLASH_LATENCY_0 },
    { "PLL(HSE) 48 MHz",  RCC_SYSCLKSOURCE_PLLCLK, 25, 192, RCC_PLLP_DIV4, RCC_HCLK_DIV1, FLASH_LATENCY_1 },
    { "PLL(HSE) 84 MHz",  RCC_SYSCLKSOURCE_PLLCLK, 25, 336, RCC_PLLP_DIV4, RCC_HCLK_DIV2, FLASH_LATENCY_2 },
    { "PLL(HSE) 100 MHz", RCC_SYSCLKSOURCE_PLLCLK, 25, 200, RCC_PLLP_DIV2, RCC_HCLK_DIV2, FLASH_LATENCY_3 },
};
#define NUM_CONFIGS (sizeof(configs) / sizeof(configs[0]))

/* ------------------------------------------------------------------ */
/* Колбеки HAL                                                         */
/* ------------------------------------------------------------------ */
void SysTick_Handler(void)
{
    HAL_IncTick();
}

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

/* ------------------------------------------------------------------ */
/* USART1 - HAL_UART_Init() рахує BRR від поточної PCLK2                */
/* ------------------------------------------------------------------ */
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
    HAL_UART_Init(&huart1);
}

static char line[160];
#define PRINT(...) do {                                                        \
        int n_ = snprintf(line, sizeof(line), __VA_ARGS__);                    \
        if (n_ > (int)sizeof(line) - 1) n_ = sizeof(line) - 1;                 \
        HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)n_, HAL_MAX_DELAY); \
    } while (0)

/* ------------------------------------------------------------------ */
/* Перемикання тактування (HAL)                                        */
/* ------------------------------------------------------------------ */
static void power_init(void)
{
    /* Voltage scale 1 потрібен для SYSCLK > 84 MHz (задається, поки PLL вимкнено) */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
}

/* Повертає 1 при успіху, 0 при помилці (система лишається на HSI) */
static int clock_apply(const clk_cfg_t *cfg)
{
    RCC_ClkInitTypeDef clk = {0};
    RCC_OscInitTypeDef osc = {0};

    /* 1. Переводимо SYSCLK на HSI: PLL не можна переналаштувати, поки він тактує SYSCLK */
    clk.ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                         RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_HSI;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0) != HAL_OK) return 0;

    /* 2. Генератори та PLL */
    osc.OscillatorType      = RCC_OSCILLATORTYPE_HSI | RCC_OSCILLATORTYPE_HSE;
    osc.HSIState            = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.HSEState            = (cfg->sysclk_src == RCC_SYSCLKSOURCE_HSI) ? RCC_HSE_OFF : RCC_HSE_ON;

    if (cfg->sysclk_src == RCC_SYSCLKSOURCE_PLLCLK) {
        osc.PLL.PLLState  = RCC_PLL_ON;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
        osc.PLL.PLLM      = cfg->pllm;
        osc.PLL.PLLN      = cfg->plln;
        osc.PLL.PLLP      = cfg->pllp;
        osc.PLL.PLLQ      = 8;  /* USB не використовується; вихід 48 MHz тримаємо <= 48 MHz */
    } else {
        osc.PLL.PLLState  = RCC_PLL_OFF;
    }
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) return 0;

    /* 3. Перемикаємо SYSCLK; HAL сам дотримується порядку зміни flash latency і переналаштовує SysTick */
    clk.SYSCLKSource   = cfg->sysclk_src;
    clk.APB1CLKDivider = cfg->apb1_div;
    if (HAL_RCC_ClockConfig(&clk, cfg->latency) != HAL_OK) return 0;

    return 1;
}

static uint32_t get_timclk1(void)
{
    uint32_t pclk1 = HAL_RCC_GetPCLK1Freq();
    return ((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV1) ? pclk1 : pclk1 * 2U;
}

/* ------------------------------------------------------------------ */
/* Бенчмарки                                                           */
/* ------------------------------------------------------------------ */
#define PRIMES_LIMIT 20000U
#define CRC_BUF_SIZE 4096U
#define CRC_ROUNDS   8U

static uint8_t crc_buf[CRC_BUF_SIZE];

static uint32_t count_primes(uint32_t limit)
{
    uint32_t count = 0;
    for (uint32_t n = 2; n < limit; n++) {
        uint32_t is_prime = 1;
        for (uint32_t d = 2; d * d <= n; d++) {
            if (n % d == 0) { is_prime = 0; break; }
        }
        count += is_prime;
    }
    return count;
}

static uint32_t crc32_sw(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFU;
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; i++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}

typedef struct {
    uint32_t cycles;
    uint32_t time_us;
} bench_result_t;

static void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static bench_result_t measure_end(uint32_t start)
{
    bench_result_t r;
    r.cycles  = DWT->CYCCNT - start;
    r.time_us = (uint32_t)((uint64_t)r.cycles * 1000000U / HAL_RCC_GetHCLKFreq());
    return r;
}

/* ------------------------------------------------------------------ */
/* Головна програма                                                    */
/* ------------------------------------------------------------------ */
static void button_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = GPIO_PIN_0;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &gpio);
}

static void wait_button(void)
{
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET) { }    /* чекаємо натискання   */
    HAL_Delay(30);
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET) { }  /* чекаємо відпускання */
    HAL_Delay(30);
}

static void run_benchmark(void)
{
    bench_result_t primes_res[NUM_CONFIGS];
    bench_result_t crc_res[NUM_CONFIGS];
    int            ok[NUM_CONFIGS];

    for (uint32_t i = 0; i < NUM_CONFIGS; i++) {
        const clk_cfg_t *cfg = &configs[i];

        /* HAL_UART_Transmit() вже дочекався TC, тож можна безпечно перемикати тактування */
        ok[i] = clock_apply(cfg);
        uart_init();               /* PCLK2 змінилась -> перераховуємо BRR */

        PRINT("\r\n=== %s ===\r\n", cfg->name);
        if (!ok[i]) {
            PRINT("Clock config failed (HSE?), skipped\r\n");
            continue;
        }
        PRINT("SYSCLK=%lu HCLK=%lu PCLK1=%lu PCLK2=%lu TIMCLK1=%lu Flash WS=%lu\r\n",
              (unsigned long)HAL_RCC_GetSysClockFreq(), (unsigned long)HAL_RCC_GetHCLKFreq(),
              (unsigned long)HAL_RCC_GetPCLK1Freq(), (unsigned long)HAL_RCC_GetPCLK2Freq(),
              (unsigned long)get_timclk1(), (unsigned long)__HAL_FLASH_GET_LATENCY());

        uint32_t start = DWT->CYCCNT;
        uint32_t primes = count_primes(PRIMES_LIMIT);
        primes_res[i] = measure_end(start);

        start = DWT->CYCCNT;
        uint32_t crc = 0;
        for (uint32_t r = 0; r < CRC_ROUNDS; r++) {
            crc ^= crc32_sw(crc_buf, CRC_BUF_SIZE);
        }
        crc_res[i] = measure_end(start);

        PRINT("primes<%u: %lu found | %10lu cycles | %8lu us\r\n", PRIMES_LIMIT,
              (unsigned long)primes, (unsigned long)primes_res[i].cycles,
              (unsigned long)primes_res[i].time_us);
        PRINT("crc32 %uKB: 0x%08lX | %10lu cycles | %8lu us\r\n",
              (CRC_BUF_SIZE * CRC_ROUNDS) / 1024U, (unsigned long)crc,
              (unsigned long)crc_res[i].cycles, (unsigned long)crc_res[i].time_us);
    }

    PRINT("\r\n--- Summary (speedup vs %s) ---\r\n", configs[0].name);
    PRINT("%-18s %10s %10s\r\n", "config", "primes", "crc32");
    for (uint32_t i = 0; i < NUM_CONFIGS; i++) {
        if (!ok[i] || !ok[0]) continue;
        uint32_t sp1 = primes_res[0].time_us * 100U / primes_res[i].time_us;
        uint32_t sp2 = crc_res[0].time_us * 100U / crc_res[i].time_us;
        PRINT("%-18s %7lu.%02lux %7lu.%02lux\r\n", configs[i].name,
              (unsigned long)(sp1 / 100U), (unsigned long)(sp1 % 100U),
              (unsigned long)(sp2 / 100U), (unsigned long)(sp2 % 100U));
    }
}

int main(void)
{
    HAL_Init();          /* SysTick 1 мс, ART prefetch/кеші */
    power_init();
    dwt_init();
    button_init();
    uart_init();

    for (uint32_t i = 0; i < CRC_BUF_SIZE; i++) {
        crc_buf[i] = (uint8_t)(i * 31U + 7U);
    }

    PRINT("\r\nSTM32F411 clock tree benchmark (HAL)\r\n");

    while (1) {
        run_benchmark();
        PRINT("\r\nPress KEY (PA0) to rerun...\r\n");
        wait_button();
    }
}
