#include "stm32f4xx.h"

void SystemInit(void) {
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY));
    FLASH->ACR = 0x00000605;
    RCC->PLLCFGR = 0x07405408;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY));
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);
}

void UART2_Init(void) {
    // Habilita reloj GPIOA y USART2
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    // PA2 como Alternate Function (TX)
    GPIOA->MODER &= ~(0xF0);      // Limpiar PA2 y PA3
    GPIOA->MODER |= (0xA0);       // AF para PA2 y PA3
    GPIOA->AFR[0] |= 0x7700;      // AF7 (USART2) para PA2 y PA3

    USART2->BRR = 0x1117;         // 9600 baud @ 42MHz
    USART2->CR1 = USART_CR1_TE | USART_CR1_UE;  // Solo transmisor y habilita USART
}

void UART2_SendChar(char c) {
    while (!(USART2->SR & USART_SR_TXE));
    USART2->DR = c;
}

void UART2_SendString(const char* str) {
    while (*str) {
        UART2_SendChar(*str++);
    }
}

int main(void) {
    SystemInit();
    UART2_Init();

    while (1) {
        UART2_SendString("Hola\r\n");
        for (volatile int i = 0; i < 1000000; i++);  // Pequeño retardo
    }
}
