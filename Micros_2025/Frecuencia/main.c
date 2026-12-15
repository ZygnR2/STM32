#include "stm32f4xx.h"

void SystemInit(void);
void print(char *s);
void write(char c);
void print_num(uint8_t n);
void print_ascii_parts(uint8_t n);

int main(void)
{
    RCC->APB1ENR |= 0x20000;    // USART2
    RCC->AHB1ENR  |= 0x1;       // GPIOA

    GPIOA->MODER |= 0xA0;       // PA2, PA3 AF
    GPIOA->AFR[0] |= 0x7700;    // AF7
    GPIOA->PUPDR |= 0x50;

    USART2->BRR = 0x466;       
    USART2->CR1 = 0x200C;       // UE, TE, RE

    while (1)
    {
        while (!(USART2->SR & 0x20));
        uint8_t c = USART2->DR;

        write(c);
        print("\r\nASCII decimal: ");
        print_num(c);
        print("\r\n");
        print_ascii_parts(c);
        print("\r\n");
    }
}

void write(char c) { while (!(USART2->SR & 0x80)); USART2->DR = c; }

void print(char *s) { while (*s) write(*s++); }

void print_num(uint8_t n) {
    write((n / 100) + '0');
    write(((n / 10) % 10) + '0');
    write((n % 10) + '0');
}

void print_ascii_parts(uint8_t n) {
    print("Centena: "); write((n / 100) + '0'); print("\r\n");
    print("Decena: ");  write(((n / 10) % 10) + '0'); print("\r\n");
    print("Unidad: ");  write((n % 10) + '0'); print("\r\n");
}

void SystemInit(void)
{
    int a = 0;
    RCC->CR |= 0x10000;
    while (!(RCC->CR & 0x20000));
    RCC->APB1ENR = 0x10000000;
    RCC->CFGR = 0x00009400;
    RCC->PLLCFGR = 0x07405408;
    RCC->CR |= 0x01000000;
    while (!(RCC->CR & 0x02000000));
    FLASH->ACR = 0x00000605;
    RCC->CFGR |= 2;
    for (a = 0; a <= 500; a++);
}