#include "stm32f4xx.h"

void SystemInit(void) {
    RCC->CR |= 0x00000001;       // HSI ON
    while((RCC->CR & 0x00000002) == 0);  // Espera HSI listo
    FLASH->ACR = 0x00000605;     // 2 wait states
    RCC->PLLCFGR = 0x07405408;   // PLL config
    RCC->CR |= 0x01000000;       // PLL ON
    while((RCC->CR & 0x02000000) == 0);
    RCC->CFGR |= 0x00000002;     // PLL como reloj del sistema
    while((RCC->CFGR & 0x0000000C) != 0x08);  // Verifica que el PLL esté listo
}

int main(void) {
    SystemInit();
    
    // Habilitar reloj para GPIOD (puerto D)
    RCC->AHB1ENR |= (1 << 3);       // Habilita reloj para GPIOD
    
    // Configurar PD12 como salida
    GPIOD->MODER |= (1 << (12 * 2)); // Configurar PD12 como salida
    
    // Encender el LED verde (PD12)
    GPIOD->ODR |= (1 << 12); // Enciende el LED verde

    while (1); // Bucle infinito
}
