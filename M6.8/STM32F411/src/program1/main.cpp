#include <stdio.h>
#include <string.h>

#include "stm32f4xx_hal.h"
#include "flash_settings.h"

static tpSettings settings;
static UART_HandleTypeDef huart1;

extern "C" void SysTick_Handler(void)
{
    HAL_IncTick();
}

// printf -> USART1
extern "C" int _write(int, char *ptr, int len)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)ptr, len, HAL_MAX_DELAY);
    return len;
}

static void error_loop()
{
    while (true) {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);  // blink LED on error
        HAL_Delay(200);
    }
}

static void peripherals_init()
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {};

    // LED PC13
    gpio.Pin = GPIO_PIN_13;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &gpio);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);  // LED off (active LOW)

    // USART1: PA9 = TX, PA10 = RX
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK) error_loop();
}

int main(void)
{
    HAL_Init();
    peripherals_init();
    HAL_Delay(1000);

    FLASH_ReadSettings(&settings);
    printf("Read: %u, %u, %u, %lu\r\n", (uint8_t)settings.Parameter1, settings.Parameter2,
           settings.Parameter3, (unsigned long)settings.Parameter4);

    // Erased flash reads as 0xFF..FF -> set defaults on first run
    if (settings.Parameter4 == 0xFFFFFFFFUL) {
        settings.Parameter1 = 'A';
        settings.Parameter2 = 0;
        settings.Parameter3 = 0;
        settings.Parameter4 = 0;
    } else {
        settings.Parameter1++;
        settings.Parameter2++;
        settings.Parameter3++;
        settings.Parameter4++;
    }

    if (FLASH_WriteSettings(&settings) != HAL_OK) {
        printf("Flash write error: 0x%08lX\r\n", (unsigned long)HAL_FLASH_GetError());
        error_loop();
    }
    printf("Write: %c, %u, %u, %lu\r\n", settings.Parameter1, settings.Parameter2,
               settings.Parameter3, (unsigned long)settings.Parameter4);

    // Verify by reading back from flash
    FLASH_ReadSettings(&settings);

    while (1) {
        printf("Read: %c, %u, %u, %lu\r\n", settings.Parameter1, settings.Parameter2,
               settings.Parameter3, (unsigned long)settings.Parameter4);
        HAL_Delay(1000);
    }
}