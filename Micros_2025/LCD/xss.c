#include "stm32f4xx.h"

#define LCD_DATA_PORT GPIOB
#define LCD_CTRL_PORT GPIOD
#define RS_PIN 0
#define RW_PIN 1
#define E_PIN  2

void delayMs(int delay);
void LCD_Init(void);
void LCD_Command(uint8_t cmd);
void LCD_Data(uint8_t data);
void LCD_Enable(void);
void UART2_Init(void);
char UART2_Read(void);

int main(void) {
    LCD_Init();
    UART2_Init();

    while (1) {
        char c = UART2_Read();

        if (c == '\r') {
            LCD_Command(0x01);  // Limpiar pantalla
            delayMs(2);
        } else {
            LCD_Data(c);        // Mostrar carácter
        }
    }
}

void LCD_Init(void) {
    RCC->AHB1ENR |= 0x00000002;  // GPIOB
    RCC->AHB1ENR |= 0x00000008;  // GPIOD

    GPIOB->MODER = 0x55555555;  // PB0-PB7 como salida (01 01 01 01 01 01 01 01)

    GPIOD->MODER &= ~(0x0000003F); // Limpiar bits PD0-PD2
    GPIOD->MODER |=  0x00000015;   // PD0, PD1, PD2 como salida (01 01 01)

    delayMs(300);

    GPIOD->ODR &= ~((1<<RS_PIN) | (1<<RW_PIN)); // RS=0, RW=0 (comando)
    LCD_Command(0x38);  // Modo 8 bits, 2 líneas
    LCD_Command(0x0C);  // Display ON, cursor OFF
    LCD_Command(0x06);  // Incrementar dirección
    LCD_Command(0x01);  // Limpiar pantalla
    delayMs(2);
}

void LCD_Command(uint8_t cmd) {
    GPIOD->ODR &= ~(1<<RS_PIN);       // RS = 0
    GPIOD->ODR &= ~(1<<RW_PIN);       // RW = 0
    LCD_DATA_PORT->ODR = cmd;         // Enviar comando
    LCD_Enable();
}

void LCD_Data(uint8_t data) {
    GPIOD->ODR |= (1<<RS_PIN);        // RS = 1
    GPIOD->ODR &= ~(1<<RW_PIN);       // RW = 0
    LCD_DATA_PORT->ODR = data;        // Enviar dato
    LCD_Enable();
}

void LCD_Enable(void) {
    GPIOD->ODR |= (1<<E_PIN);         // E = 1
    delayMs(2);
    GPIOD->ODR &= ~(1<<E_PIN);        // E = 0
    delayMs(2);
}

void delayMs(int delay) {
    SysTick->LOAD = 16000 - 1; // 1ms con reloj a 16MHz
    SysTick->VAL = 0;
    SysTick->CTRL = 0x00000005;
    for (int i = 0; i < delay; i++) {
        while ((SysTick->CTRL & 0x00010000) == 0);
    }
    SysTick->CTRL = 0;
}

void UART2_Init(void) {
    RCC->APB1ENR |= 0x00020000;   // USART2 clock enable
    RCC->AHB1ENR |= 0x00000001;   // GPIOA clock enable

    // Configurar PA2 y PA3 como alternate function (AF7)
    GPIOA->MODER &= ~0x000000F0;  // Borrar bits PA2, PA3
    GPIOA->MODER |=  0x000000A0;  // Alternate function (10 10)

    GPIOA->AFR[0] &= ~0xFF00;     // Borrar bits AFRL2 y AFRL3
    GPIOA->AFR[0] |=  0x7700;     // AF7 para PA2 y PA3

    USART2->BRR = 0x0683;         // Baudrate = 9600 (con 16MHz)
    USART2->CR1 = 0x000C;         // RX y TX enable
    USART2->CR1 |= 0x2000;        // USART enable
}

char UART2_Read(void) {
    while ((USART2->SR & 0x0020) == 0); // Esperar RXNE
    return USART2->DR;
}
