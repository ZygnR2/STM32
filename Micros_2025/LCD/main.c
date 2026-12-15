#include "stm32f4xx.h"

/* Prototipos de funciones */
static void Timer2_Init(void);
static void Timer2_DelayMs(int tiempo);
static void LCD_Send4Bits(int data);
static void LCD_Pulse(void);
static void LCD_Write(int value, int isData);  // Cambiado a int
static void LCD_Init(void);
static void GPIO_Init(void);
static void UART_Init_Interrupt(void);
void USART2_IRQHandler(void);
void SystemInit(void);

/* Inicializar Timer2 para retardos en milisegundos */
static void Timer2_Init(void) {
    RCC->APB1ENR |= 0x00000001;
    TIM2->PSC = 8399;
    TIM2->CR1 = 0;
}

static void Timer2_DelayMs(int tiempo) {
    TIM2->ARR = tiempo * 10;
    TIM2->CNT = 0;
    TIM2->SR &= ~0x01;
    TIM2->CR1 |= 0x01;
    while (!(TIM2->SR & 0x01));
    TIM2->CR1 &= ~0x01;
}

/* Pulso de habilitación */
static void LCD_Pulse(void) {
    GPIOD->ODR |= 0x00000004; // E = 1
    Timer2_DelayMs(1);
    GPIOD->ODR &= ~0x00000004; // E = 0
    Timer2_DelayMs(1);
}

/* Enviar 4 bits al LCD usando PE0–PE3 */
static void LCD_Send4Bits(int data) {
    GPIOE->ODR &= ~0x0F;
    GPIOE->ODR |= (data & 0x0F);
}

/* Escribir comando o dato en modo 4 bits */
static void LCD_Write(int value, int isData) {  // Cambiado a int
    if (isData)
        GPIOD->ODR |= 0x00000001;  // RS = 1 (datos)
    else
        GPIOD->ODR &= ~0x00000001; // RS = 0 (comando)

    GPIOD->ODR &= ~0x00000002; // RW = 0 (escritura)
    LCD_Send4Bits(value >> 4);
    LCD_Pulse();
    LCD_Send4Bits(value & 0x0F);
    LCD_Pulse();
    Timer2_DelayMs(2);
}

static void LCD_Init(void) {
    Timer2_DelayMs(300);
    GPIOD->ODR &= ~0x00000004; // E = 0
    LCD_Write(0x33, 0);
    LCD_Write(0x32, 0);
    LCD_Write(0x28, 0); // 4-bit, 2 lines, 5x8 font
    LCD_Write(0x0C, 0); // Display ON, cursor OFF
    LCD_Write(0x06, 0); // Entry mode
    LCD_Write(0x01, 0); // Clear display
}

void LCD_Print(const char *msg) {
    while (*msg) {
        LCD_Write(*msg++, 1);
    }
}

static void GPIO_Init(void) {
    RCC->AHB1ENR |= 0x00000019; // GPIOA, GPIOD, GPIOE

    GPIOD->MODER &= ~0x000000FF;
    GPIOD->MODER |=  0x00000055; // PD0, PD1, PD2 salida

    GPIOE->MODER &= ~0x000000FF;
    GPIOE->MODER |=  0x00000055; // PE0–PE3 como salidas

    GPIOA->MODER &= ~0x000000F0;
    GPIOA->MODER |=  0x000000A0; // PA2, PA3 en modo alternativo
    GPIOA->AFR[0] |= 0x00007700;
}

static void UART_Init_Interrupt(void) {
    RCC->APB1ENR |= 0x00020000;
    USART2->BRR = 0x446;   // 38400
    USART2->CR1 = 0x200C;
    USART2->CR1 |= 0x0020;
    NVIC_EnableIRQ(USART2_IRQn);
}

void USART2_IRQHandler(void) {
    if (USART2->SR & 0x20) {
        char c = (char)(USART2->DR & 0xFF);
        if (c == '\r') {
            LCD_Write(0x01, 0); // borrar pantalla
            LCD_Print(" /*");
        } else {
            LCD_Write(c, 1);
        }
    }
}

void SystemInit(void) {
    int a = 0;
    RCC->CR |= 0x00010000;
    while (!(RCC->CR & 0x00020000));
    RCC->APB1ENR = 0x10000000;
    RCC->CFGR = 0x00009400;
    RCC->PLLCFGR = 0x07405408;
    RCC->CR |= 0x01000000;
    while (!(RCC->CR & 0x02000000));
    FLASH->ACR = 0x00000605;
    RCC->CFGR |= 0x00000002;
    for (a = 0; a <= 500; a++);
}

int main(void) {
    SystemInit();
    GPIO_Init();
    Timer2_Init();
    LCD_Init();
    UART_Init_Interrupt();
    LCD_Print("  ->");
    while (1);
}