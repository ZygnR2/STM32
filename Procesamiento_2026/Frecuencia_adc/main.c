#include "stm32f4xx.h"

#define BANDERA_TIMER2 (TIM2->SR & 1)
#define RESET_TIMER2 TIM2->SR &= ~(1)

void SystemInit(void);

int main(void)
{

uint16_t adc_value;

SystemInit();

/* activar relojes */

RCC->AHB1ENR |= 0x01;      // GPIOA
RCC->APB1ENR |= 0x01;      // TIM2
RCC->APB1ENR |= 0x20000000; // DAC
RCC->APB2ENR |= 0x100;     // ADC1

/* GPIO configuración */

GPIOA->MODER |= 0x00000300;   // PA4 analog (DAC)
GPIOA->MODER |= 0x00000003;   // PA0 analog (ADC)

/* ADC configuración */

ADC1->CR2 = 0;
ADC1->SQR3 = 0;      // canal 0
ADC1->SMPR2 |= 0x07; // sample time
ADC1->CR2 |= 1;      // ADC enable

/* DAC configuración */

DAC->CR |= 1;

/* TIMER2 configuración */

TIM2->PSC = 83;
TIM2->ARR = 726;
TIM2->CR1 = 1;

/* LOOP PRINCIPAL */

while(1)
{

if(BANDERA_TIMER2)
{

RESET_TIMER2;

/* iniciar conversión */

ADC1->CR2 |= (1<<30);

while(!(ADC1->SR & 2));

adc_value = ADC1->DR;

/* enviar a DAC */

DAC->DHR12R1 = adc_value;

}

}

}

void SystemInit (void)
{
int a=0;
RCC -> CR |=0x10000;
while ((RCC->CR & 0x20000)==0);
RCC -> APB1ENR = 0x10000000;
RCC -> CFGR =0x00009400;
RCC -> PLLCFGR = 0x07405408;
RCC -> CR |=0x01000000;
while ((RCC -> CR & 0x02000000)==0);
FLASH -> ACR = (0x00000605);
RCC -> CFGR |=2;
for (a=0; a<=500; a++);
}