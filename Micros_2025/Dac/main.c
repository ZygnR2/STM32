#include "stm32f4xx.h"

// Prototipos de funciones
void Timer2_Init(void);
void Delay(uint32_t delay_ms);

int main(void) {
    SystemInit();  // Si ya tienes el SystemInit() habilitado, no lo cambies

    // Habilitar GPIOA
    RCC->AHB1ENR |= 0x00000001;      
    GPIOA->MODER |= 0x00000003;       // PA0 modo analógico
    GPIOA->PUPDR &= ~0x00000003;

    // Habilitar ADC1
    RCC->APB2ENR |= 0x00000100;       
    ADC1->CR1 = 0x00000000;
    ADC1->CR2 = 0x00000003;           // Modo continuo + ON
    ADC1->SQR3 = 0x00000000;          // Canal 0
    ADC1->SMPR2 = 0x00000007;         // 480 ciclos

    // Habilitar USART2
    RCC->APB1ENR |= 0x00020000;
    GPIOA->MODER |= 0x000000A0;       // PA2 y PA3 como alternativo
    GPIOA->AFR[0] |= 0x00007700;      // AF7 para USART2

    USART2->BRR = 0x0683;             // 9600 baudios
    USART2->CR1 = 0x200C;             // USART enable, TX enable

    // Enviar mensaje inicial
    const char *msg = "Lectura ADC 0-5V\r\n";
    while (*msg) {
        while (!(USART2->SR & 0x80));  // Esperar hasta que TX esté listo
        USART2->DR = *msg++;
    }

    // Inicializar Timer2 para delay
    Timer2_Init();

    while (1) {
        // Iniciar conversión
        ADC1->CR2 |= 0x40000000;
        while (!(ADC1->SR & 0x02));  // Esperar fin de conversión

        uint16_t adc_val = ADC1->DR; // Valor de 0 a 4095

        // Convertir a voltaje usando enteros (mV)
        uint32_t mV = (adc_val * 5000) / 4095; // en milivoltios
        uint8_t volts = mV / 1000;
        uint8_t dec1 = (mV % 1000) / 100;
        uint8_t dec2 = (mV % 100) / 10;

        // Convertir a caracteres
        char buf[11];
        buf[0] = (adc_val / 1000) + '0';
        buf[1] = ((adc_val % 1000) / 100) + '0';
        buf[2] = ((adc_val % 100) / 10) + '0';
        buf[3] = (adc_val % 10) + '0';
        buf[4] = ' ';
        buf[5] = volts + '0';
        buf[6] = '.';
        buf[7] = dec1 + '0';
        buf[8] = dec2 + '0';
        buf[9] = 'V';
        buf[10] = '\0';

        // Enviar voltaje por USART
        for (int i = 0; i < 10; i++) {
            while (!(USART2->SR & 0x80)); // Esperar hasta que TX esté listo
            USART2->DR = buf[i];
        }

        // Salto de línea
        while (!(USART2->SR & 0x80));
				USART2->DR = '\r';
        while (!(USART2->SR & 0x80));
				USART2->DR = '\n';

        // Llamar al delay usando el temporizador (sin bloqueos, solo espera que el temporizador termine)
        Delay(500);  // 500 ms de delay
    }
}

// Configuración del Timer2 para generar un retraso
void Timer2_Init(void) {
    // Habilitar reloj para el Timer 2
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    // Configuración del Timer 2: modo de conteo ascendente, 1 ms por tick
    TIM2->PSC = 15999;  // Preescalador para que el timer cuente a 1 ms (16 MHz / 16000 = 1 kHz)
    TIM2->ARR = 999;    // Arriba para contar 1000 ticks, es decir, 1 segundo

    // Limpiar bandera de actualización si está activada
    TIM2->SR &= ~TIM_SR_UIF;

    // Habilitar el temporizador
    TIM2->CR1 |= TIM_CR1_CEN;
}

// Función de delay basada solo en el temporizador, sin bloqueos ni ciclos de espera
void Delay(uint32_t delay_ms) {
    // Iniciar el temporizador para que cuente
    TIM2->CNT = 0;  // Resetear el contador

    // Esperar hasta que se alcance el tiempo requerido
    while (TIM2->CNT < (delay_ms * 1000));  // Espera hasta que se cuente el tiempo en milisegundos
}
