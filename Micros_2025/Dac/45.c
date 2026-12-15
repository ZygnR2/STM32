#include "stm32f4xx.h"

void SystemInit(void);
void delay_ms(uint32_t ms);
void ConfigurarGPIO_ADC(void);
void ConfigurarADC(void);
void ConfigurarUSART(void);
void EnviarDatoUSART(char* str);
char* ConvertirEnteroACadena(uint16_t num);

int main(void) {
    SystemInit();
    ConfigurarGPIO_ADC();
    ConfigurarADC();
    ConfigurarUSART();

    while (1) {
        // Verificar si se recibió un carácter por USART
        if (USART2->SR & USART_SR_RXNE) {
            char recibido = USART2->DR;
            if (recibido == '\r' || recibido == '\n') {
                // Borrar pantalla y mover cursor arriba (código ANSI)
                EnviarDatoUSART("\033[2J\033[H");
            }
        }

        // Iniciar conversión del ADC
        ADC1->CR2 |= ADC_CR2_SWSTART;
        while (!(ADC1->SR & ADC_SR_EOC));
        uint16_t valor_adc = ADC1->DR;

        // Enviar el valor por USART
        EnviarDatoUSART("Valor ADC: ");
        EnviarDatoUSART(ConvertirEnteroACadena(valor_adc));
        EnviarDatoUSART("\r\n");

        // Esperar 1 segundo
        delay_ms(1000);
    }
}

// ---- Configuración del Sistema ----
void SystemInit(void) {
    RCC->CR |= 0x10000;
    while (!(RCC->CR & 0x20000));
    RCC->APB1ENR = 0x10000000;
    RCC->CFGR = 0x00009400;
    RCC->PLLCFGR = 0x07405408;
    RCC->CR |= 0x01000000;
    while (!(RCC->CR & 0x02000000));
    FLASH->ACR = 0x00000605;
    RCC->CFGR |= 2;
}

// ---- Configuración GPIO y ADC ----
void ConfigurarGPIO_ADC(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    GPIOA->MODER |= 3U;
    GPIOA->PUPDR &= ~3U;
}

void ConfigurarADC(void) {
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    ADC1->CR2 &= ~ADC_CR2_ADON;
    ADC1->SQR3 = 0;
    ADC1->SMPR2 |= (3U << 0);
    ADC1->CR2 |= ADC_CR2_ADON;
    ADC1->CR2 |= ADC_CR2_CONT;
}

// ---- Configuración USART2 ----
void ConfigurarUSART(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    GPIOA->MODER &= ~((3U << 4) | (3U << 6));
    GPIOA->MODER |= ((2U << 4) | (2U << 6));
    GPIOA->AFR[0] |= (7U << 8) | (7U << 12);
    USART2->BRR = 0x1117;
    USART2->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

// ---- Envío de datos por USART ----
void EnviarDatoUSART(char* str) {
    while (*str) {
        while (!(USART2->SR & USART_SR_TXE));
        USART2->DR = *str++;
    }
}

// ---- Conversión de entero a cadena ----
char* ConvertirEnteroACadena(uint16_t num) {
    static char buffer[6];
    int i = 0;

    if (num == 0) {
        buffer[i++] = '0';
    } else {
        while (num > 0) {
            buffer[i++] = (num % 10) + '0';
            num /= 10;
        }
    }

    buffer[i] = '\0';

    // Invertir la cadena
    for (int j = 0; j < i / 2; ++j) {
        char temp = buffer[j];
        buffer[j] = buffer[i - 1 - j];
        buffer[i - 1 - j] = temp;
    }

    return buffer;
}

// ---- Delay en milisegundos usando TIM2 ----
void delay_ms(uint32_t ms) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->PSC = 16000 - 1;
    TIM2->ARR = ms - 1;
    TIM2->CNT = 0;
    TIM2->SR = 0;
    TIM2->CR1 |= TIM_CR1_CEN;
    while (!(TIM2->SR & TIM_SR_UIF));
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->SR = 0;
}
