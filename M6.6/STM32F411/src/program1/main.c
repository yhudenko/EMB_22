/*
 * Програма 1 (CMSIS): бенчмарк clock tree на STM32F411 (Black Pill, HSE 25 MHz).
 *
 * Одне й те саме навантаження виконується на кількох конфігураціях SYSCLK,
 * програма виводить кількість тактів CPU та реальний час виконання.
 *
 * Вивід через USART1: PA9 = TX, PA10 = RX, 115200 8N1 (потрібен USB-UART адаптер).
 * Натисніть KEY (PA0), щоб повторити бенчмарк.
 */
#include "stm32f4xx.h"
#include <stdio.h>
#include <string.h>

#define UART_BAUD 115200U

/* ------------------------------------------------------------------ */
/* Конфігурації тактування                                             */
/* ------------------------------------------------------------------ */
typedef enum { SRC_HSI, SRC_HSE, SRC_PLL } clk_src_t;

typedef struct {
    const char *name;
    clk_src_t   src;
    uint32_t    pllm, plln, pllp; /* f = HSE / M * N / P                    */
    uint32_t    ppre1;            /* подільник APB1 (APB1 макс. 50 MHz)     */
    uint32_t    latency;          /* wait states Flash для 2.7-3.6 V        */
} clk_cfg_t;

static const clk_cfg_t configs[] = {
    /* назва              джерело  M    N    P  APB1                 WS */
    { "HSI 16 MHz",       SRC_HSI,  0,   0,  0, RCC_CFGR_PPRE1_DIV1, 0 },
    { "HSE 25 MHz",       SRC_HSE,  0,   0,  0, RCC_CFGR_PPRE1_DIV1, 0 },
    { "PLL(HSE) 48 MHz",  SRC_PLL, 25, 192,  4, RCC_CFGR_PPRE1_DIV1, 1 },
    { "PLL(HSE) 84 MHz",  SRC_PLL, 25, 336,  4, RCC_CFGR_PPRE1_DIV2, 2 },
    { "PLL(HSE) 100 MHz", SRC_PLL, 25, 200,  2, RCC_CFGR_PPRE1_DIV2, 3 },
};
#define NUM_CONFIGS (sizeof(configs) / sizeof(configs[0]))

/* ------------------------------------------------------------------ */
/* Допоміжні функції: частоти шин                                      */
/* ------------------------------------------------------------------ */
static uint32_t get_hclk(void) { return SystemCoreClock; } /* AHB /1 */

static uint32_t get_pclk1(void)
{
    uint32_t idx = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
    return get_hclk() >> APBPrescTable[idx];
}

static uint32_t get_pclk2(void)
{
    uint32_t idx = (RCC->CFGR & RCC_CFGR_PPRE2) >> RCC_CFGR_PPRE2_Pos;
    return get_hclk() >> APBPrescTable[idx];
}

/* Таймери отримують x2, якщо подільник APB не дорівнює 1 */
static uint32_t get_timclk1(void)
{
    return ((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV1) ? get_pclk1() : get_pclk1() * 2U;
}

/* ------------------------------------------------------------------ */
/* Лічильник тактів DWT                                                */
/* ------------------------------------------------------------------ */
static void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void delay_ms(uint32_t ms)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = ms * (SystemCoreClock / 1000U);
    while ((DWT->CYCCNT - start) < ticks) { }
}

/* ------------------------------------------------------------------ */
/* USART1 (APB2) - швидкість (baud rate) залежить від PCLK2!          */
/* ------------------------------------------------------------------ */
static void uart_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

    /* PA9, PA10 -> AF7 (USART1) */
    GPIOA->MODER = (GPIOA->MODER & ~(GPIO_MODER_MODER9 | GPIO_MODER_MODER10)) |
                   GPIO_MODER_MODER9_1 | GPIO_MODER_MODER10_1;
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~(0xFU << 4 | 0xFU << 8)) | (7U << 4) | (7U << 8);

    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

/* Викликати після кожної зміни тактування */
static void uart_set_baud(void)
{
    USART1->CR1 &= ~USART_CR1_UE;
    USART1->BRR = (get_pclk2() + UART_BAUD / 2U) / UART_BAUD;
    USART1->CR1 |= USART_CR1_UE;
}

static void uart_wait_tc(void)
{
    while (!(USART1->SR & USART_SR_TC)) { }
}

static void uart_puts(const char *s)
{
    while (*s) {
        while (!(USART1->SR & USART_SR_TXE)) { }
        USART1->DR = (uint8_t)*s++;
    }
}

static char line[160];
#define PRINT(...) do { snprintf(line, sizeof(line), __VA_ARGS__); uart_puts(line); } while (0)

/* ------------------------------------------------------------------ */
/* Перемикання тактування (прямий доступ до регістрів RCC)            */
/* ------------------------------------------------------------------ */
static void power_init(void)
{
    /* Voltage scale 1 потрібен для SYSCLK > 84 MHz (задається, поки PLL вимкнено) */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    PWR->CR |= PWR_CR_VOS;

    /* ART-акселератор: prefetch + кеш інструкцій/даних */
    FLASH->ACR |= FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
}

static int hse_start(void)
{
    RCC->CR |= RCC_CR_HSEON;
    for (uint32_t t = 0; t < 1000000U; t++) {
        if (RCC->CR & RCC_CR_HSERDY) return 1;
    }
    return 0;
}

static void sysclk_switch(uint32_t sw, uint32_t sws)
{
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | sw;
    while ((RCC->CFGR & RCC_CFGR_SWS) != sws) { }
}

/* Повертає 1 при успіху, 0 якщо HSE не запустився (система лишається на HSI) */
static int clock_apply(const clk_cfg_t *cfg)
{
    /* 1. Безпечний стан: максимум wait states, SYSCLK від HSI */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_3WS;
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) { }
    sysclk_switch(RCC_CFGR_SW_HSI, RCC_CFGR_SWS_HSI);

    /* 2. PLL можна переналаштувати лише коли він вимкнений */
    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) { }

    /* 3. Подільники шин: AHB /1, APB1 з конфігурації, APB2 /1 */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) |
                RCC_CFGR_HPRE_DIV1 | cfg->ppre1 | RCC_CFGR_PPRE2_DIV1;

    int ok = 1;
    if (cfg->src == SRC_HSI) {
        RCC->CR &= ~RCC_CR_HSEON;
    } else if (!hse_start()) {
        ok = 0;
    } else if (cfg->src == SRC_HSE) {
        sysclk_switch(RCC_CFGR_SW_HSE, RCC_CFGR_SWS_HSE);
    } else {
        /* 4. PLL: вхід VCO = 25/M = 1 MHz, VCO = вхід * N, SYSCLK = VCO / P */
        RCC->PLLCFGR = (RCC->PLLCFGR & ~(RCC_PLLCFGR_PLLM | RCC_PLLCFGR_PLLN |
                                         RCC_PLLCFGR_PLLP | RCC_PLLCFGR_PLLSRC)) |
                       (cfg->pllm << RCC_PLLCFGR_PLLM_Pos) |
                       (cfg->plln << RCC_PLLCFGR_PLLN_Pos) |
                       (((cfg->pllp / 2U) - 1U) << RCC_PLLCFGR_PLLP_Pos) |
                       RCC_PLLCFGR_PLLSRC_HSE;
        RCC->CR |= RCC_CR_PLLON;
        while (!(RCC->CR & RCC_CR_PLLRDY)) { }
        sysclk_switch(RCC_CFGR_SW_PLL, RCC_CFGR_SWS_PLL);
    }

    /* 5. Зменшуємо wait states до мінімуму для нової частоти */
    if (ok) {
        FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | (cfg->latency << FLASH_ACR_LATENCY_Pos);
    }

    SystemCoreClockUpdate();
    return ok;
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

static bench_result_t measure_end(uint32_t start)
{
    bench_result_t r;
    r.cycles  = DWT->CYCCNT - start;
    r.time_us = (uint32_t)((uint64_t)r.cycles * 1000000U / SystemCoreClock);
    return r;
}

/* ------------------------------------------------------------------ */
/* Головна програма                                                    */
/* ------------------------------------------------------------------ */
static void button_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    GPIOA->MODER &= ~GPIO_MODER_MODER0;                                         /* вхід    */
    GPIOA->PUPDR  = (GPIOA->PUPDR & ~GPIO_PUPDR_PUPDR0) | GPIO_PUPDR_PUPDR0_0;  /* pull-up */
}

static void wait_button(void)
{
    while (GPIOA->IDR & GPIO_IDR_ID0) { }     /* чекаємо натискання (активний LOW) */
    delay_ms(30);
    while (!(GPIOA->IDR & GPIO_IDR_ID0)) { }  /* чекаємо відпускання */
    delay_ms(30);
}

static void run_benchmark(void)
{
    bench_result_t primes_res[NUM_CONFIGS];
    bench_result_t crc_res[NUM_CONFIGS];
    int            ok[NUM_CONFIGS];

    for (uint32_t i = 0; i < NUM_CONFIGS; i++) {
        const clk_cfg_t *cfg = &configs[i];

        uart_wait_tc();            /* не обриваємо кадр, що зараз передається */
        ok[i] = clock_apply(cfg);
        uart_set_baud();           /* PCLK2 змінилась -> перераховуємо BRR */

        PRINT("\r\n=== %s ===\r\n", cfg->name);
        if (!ok[i]) {
            PRINT("HSE failed to start, skipped\r\n");
            continue;
        }
        PRINT("SYSCLK=%lu HCLK=%lu PCLK1=%lu PCLK2=%lu TIMCLK1=%lu Flash WS=%lu\r\n",
              (unsigned long)SystemCoreClock, (unsigned long)get_hclk(),
              (unsigned long)get_pclk1(), (unsigned long)get_pclk2(),
              (unsigned long)get_timclk1(),
              (unsigned long)(FLASH->ACR & FLASH_ACR_LATENCY));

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
    SystemCoreClockUpdate();
    power_init();
    dwt_init();
    button_init();
    uart_init();
    uart_set_baud();

    for (uint32_t i = 0; i < CRC_BUF_SIZE; i++) {
        crc_buf[i] = (uint8_t)(i * 31U + 7U);
    }

    PRINT("\r\nSTM32F411 clock tree benchmark (CMSIS)\r\n");

    while (1) {
        run_benchmark();
        PRINT("\r\nPress KEY (PA0) to rerun...\r\n");
        wait_button();
    }
}
