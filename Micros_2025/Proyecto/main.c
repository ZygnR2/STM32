#include "stm32f4xx.h"

// Configuración del sistema corregida
void SystemInit(void)
{
    // 1. Habilitar HSE y esperar que esté listo
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY));

    // 2. Configurar PLL para 168 MHz
    // PLLM = 8, PLLN = 336, PLLP = 2, PLLQ = 7
    RCC->PLLCFGR = (8 << 0) | (336 << 6) | (0 << 16) | (7 << 24);
    
    // 3. Habilitar PLL y esperar que esté listo
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY));

    // 4. Configurar latencias de FLASH (5 wait states para 168 MHz)
    FLASH->ACR = FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_LATENCY_5WS;

    // 5. Configurar prescalers
    RCC->CFGR |= RCC_CFGR_HPRE_DIV1   |  // AHB = 168 MHz
                 RCC_CFGR_PPRE1_DIV4  |  // APB1 = 42 MHz
                 RCC_CFGR_PPRE2_DIV2;    // APB2 = 84 MHz

    // 6. Seleccionar PLL como fuente de reloj
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

    // 7. Habilitar TIM5 (usado para delays)
    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN;
}

// Prototipos
void GPIO_Config(void);
void ADC1_Config(void);
void DAC1_Config(void);
void USART2_Config(void);
void TIM2_TIM3_Config(void);
void DelayTimer_Init(void);
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);
uint16_t ADC1_Read(void);
void DAC1_Write(uint16_t value);
void USART2_SendChar(char c);
void USART2_SendString(const char *str);
void USART2_SendNumber(uint32_t num);

// Variables globales
volatile uint8_t flag100ms = 0, flag500ms = 0;
volatile char rxChar;
volatile uint8_t newRx = 0;
float Setpoint = 25.0f;

// Interrupciones
void TIM3_IRQHandler(void) {
    if (TIM3->SR & TIM_SR_UIF) {
        TIM3->SR &= ~TIM_SR_UIF;
        flag100ms = 1;
    }
}

void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;
        flag500ms = 1;
    }
}

void USART2_IRQHandler(void) {
    if (USART2->SR & USART_SR_RXNE) {
        rxChar = USART2->DR;
        newRx = 1;
    }
}

// Función principal
int main(void) {
    SystemInit(); // Ahora se llama correctamente
    DelayTimer_Init();
    GPIO_Config();
    ADC1_Config();
    DAC1_Config();
    USART2_Config();
    TIM2_TIM3_Config();

    float temp = 0, error = 0;
    uint16_t control = 0;

    while (1) {
        if (newRx) {
            newRx = 0;
            if (rxChar >= '0' && rxChar <= '9') {
                Setpoint = (rxChar - '0') * 10.0f;
                USART2_SendString("Setpoint actualizado\r\n");
            }
        }

        if (flag100ms) {
            flag100ms = 0;
            temp = ((float)ADC1_Read() * 3.0f / 4095.0f) * 100.0f;
            error = Setpoint - temp;

            if      (temp < Setpoint - 5) control = 4095;
            else if (temp < Setpoint)     control = 2860;
            else if (temp < Setpoint + 2) control = 2048;
            else if (temp < Setpoint + 5) control = 615;
            else                          control = 0;

            DAC1_Write(control);
        }

        if (flag500ms) {
            flag500ms = 0;
            USART2_SendString("T=");
            USART2_SendNumber((uint32_t)temp);
            USART2_SendString(" SP=");
            USART2_SendNumber((uint32_t)Setpoint);
            USART2_SendString(" E=");
            USART2_SendNumber((uint32_t)error);
            USART2_SendString("\r\n");
        }
    }
}

// Delay con TIM5
void DelayTimer_Init(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN; // Asegurar que TIM5 está habilitado
    TIM5->PSC = 83; // 84 MHz / 84 = 1 MHz ? 1 us por tick
    TIM5->ARR = 0xFFFFFFFF;
    TIM5->CR1 |= TIM_CR1_CEN;
}

void delay_us(uint32_t us) {
    TIM5->CNT = 0;
    while (TIM5->CNT < us);
}

void delay_ms(uint32_t ms) {
    while (ms--) delay_us(1000);
}

// ADC lectura
uint16_t ADC1_Read(void) {
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while (!(ADC1->SR & ADC_SR_EOC));
    return ADC1->DR;
}

// DAC escritura
void DAC1_Write(uint16_t value) {
    DAC->DHR12R1 = value;
}

// USART funciones
void USART2_SendChar(char c) {
    while (!(USART2->SR & USART_SR_TXE));
    USART2->DR = c;
}

void USART2_SendString(const char *str) {
    while (*str) USART2_SendChar(*str++);
}

void USART2_SendNumber(uint32_t num) {
    char buffer[10];
    uint8_t i = 0;
    if (num == 0) {
        USART2_SendChar('0');
        return;
    }
    while (num > 0) {
        buffer[i++] = (num % 10) + '0';
        num /= 10;
    }
    while (i--) USART2_SendChar(buffer[i]);
}

// Configuraciones
void GPIO_Config(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    // PA1: ADC, PA4: DAC
    GPIOA->MODER |= (3 << (1 * 2)) | (3 << (4 * 2));

    // USART2 PA2(TX)/PA3(RX)
    GPIOA->MODER |= (2 << (2 * 2)) | (2 << (3 * 2));
    GPIOA->AFR[0] |= (7 << (2 * 4)) | (7 << (3 * 4)); // AF7 para USART2
}

void ADC1_Config(void) {
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    ADC1->SQR3 = 1; // Canal 1
    ADC1->SMPR2 |= (4 << 3); // Sample time canal 1 (56 ciclos)
    ADC1->CR2 |= ADC_CR2_ADON;
    delay_ms(1); // Pequeño delay para estabilización
}

void DAC1_Config(void) {
    RCC->APB1ENR |= RCC_APB1ENR_DACEN;
    DAC->CR |= DAC_CR_EN1;
}

void USART2_Config(void) {
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    // 42 MHz / (16 * 273.4375) = 9600 baudios
    USART2->BRR = (273 << 4) | 7; 
    USART2->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;
    NVIC_EnableIRQ(USART2_IRQn);
}

void TIM2_TIM3_Config(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN | RCC_APB1ENR_TIM3EN;

    // TIM3 para 100ms (42 MHz / 8400 = 5 kHz, 500 ticks = 100ms)
    TIM3->PSC = 8399; 
    TIM3->ARR = 499; 
    TIM3->DIER |= TIM_DIER_UIE; 
    TIM3->CR1 |= TIM_CR1_CEN;
    NVIC_EnableIRQ(TIM3_IRQn);

    // TIM2 para 500ms (42 MHz / 8400 = 5 kHz, 2500 ticks = 500ms)
    TIM2->PSC = 8399; 
    TIM2->ARR = 2499; 
    TIM2->DIER |= TIM_DIER_UIE; 
    TIM2->CR1 |= TIM_CR1_CEN;
    NVIC_EnableIRQ(TIM2_IRQn);
}