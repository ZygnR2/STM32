#include "stm32f4xx.h"

// Definiciones
#define SETPOINT_MIN     20.0f
#define SETPOINT_MAX     60.0f    // Rango ajustado 20…60 °C
#define UART_BUFFER_SIZE 6        // Para "XX.X\0"

// Pines LCD (modo 4 bits, mapeo personalizado)
// RS ? PB5
// RW ? PB7
// E  ? PB9
// D4 ? PD0
// D5 ? PD1
// D6 ? PD5
// D7 ? PD7

#define LCD_RS_PORT      GPIOB
#define LCD_RS_PIN       5   // PB5
#define LCD_RW_PORT      GPIOB
#define LCD_RW_PIN       7   // PB7
#define LCD_E_PORT       GPIOB
#define LCD_E_PIN        9   // PB9

#define LCD_DATA_PORT    GPIOD
#define LCD_D4_PIN       0   // PD0
#define LCD_D5_PIN       1   // PD1
#define LCD_D6_PIN       5   // PD5
#define LCD_D7_PIN       7   // PD7

// Variables globales
volatile uint16_t adc_temp_val = 0;   // Valor ADC canal 1 (PA1), temperatura
volatile float ref_temp = 30.0f;      // Setpoint en °C
volatile float temp_actual = 0.0f;
volatile char uart_rx_buf[UART_BUFFER_SIZE];
volatile uint8_t uart_rx_idx = 0;
volatile uint8_t espera_ref = 0;
volatile uint8_t salida_encendida = 1; // 1 = ON, 0 = OFF

// Prototipos LCD
void lcd_pins_init(void);
void lcd_enable_pulse(void);
void lcd_send_nibble(uint8_t nib);
void lcd_send_byte(uint8_t byte, uint8_t rs);
void lcd_send_cmd(uint8_t cmd);
void lcd_send_data(uint8_t data);
void lcd_clear(void);
void lcd_set_cursor(uint8_t row, uint8_t col);
void lcd_print(const char* str);
void lcd_print_int(uint8_t num);
void lcd_print_float(float val);
void lcd_init(void);

// Prototipos sistema y periféricos
void SystemInit(void);
void SysTick_Init(void);
void delay_ms(uint32_t ms);
void uart2_init(uint32_t baud);
void uart_send_char(char c);
void uart_send_string(const char* str);
void uart_send_num(uint8_t num);
void adc_init(void);
float leer_temperatura(void);
uint16_t leer_potenciometro(void);
void show_menu(void);
void dac_init(void);
void dac_set_value(float setpoint);

// ---------------------------------
// Implementaciones
// ---------------------------------

// Inicializa pines LCD
void lcd_pins_init(void) {
    // Habilitar reloj para GPIOB y GPIOD
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIODEN;
    __NOP(); __NOP();

    // PB5, PB7, PB9 como salidas
    GPIOB->MODER &= ~((3 << (LCD_RS_PIN*2)) | (3 << (LCD_RW_PIN*2)) | (3 << (LCD_E_PIN*2)));
    GPIOB->MODER |=  ((1 << (LCD_RS_PIN*2)) | (1 << (LCD_RW_PIN*2)) | (1 << (LCD_E_PIN*2)));
    GPIOB->OTYPER &= ~((1<<LCD_RS_PIN) | (1<<LCD_RW_PIN) | (1<<LCD_E_PIN));
    GPIOB->PUPDR &= ~((3 << (LCD_RS_PIN*2)) | (3 << (LCD_RW_PIN*2)) | (3 << (LCD_E_PIN*2)));
    GPIOB->OSPEEDR |= ((3 << (LCD_RS_PIN*2)) | (3 << (LCD_RW_PIN*2)) | (3 << (LCD_E_PIN*2)));

    // PD0, PD1, PD5, PD7 como salidas
    GPIOD->MODER &= ~((3 << (LCD_D4_PIN*2)) | (3 << (LCD_D5_PIN*2)) | (3 << (LCD_D6_PIN*2)) | (3 << (LCD_D7_PIN*2)));
    GPIOD->MODER |=  ((1 << (LCD_D4_PIN*2)) | (1 << (LCD_D5_PIN*2)) | (1 << (LCD_D6_PIN*2)) | (1 << (LCD_D7_PIN*2)));
    GPIOD->OTYPER &= ~((1<<LCD_D4_PIN) | (1<<LCD_D5_PIN) | (1<<LCD_D6_PIN) | (1<<LCD_D7_PIN));
    GPIOD->PUPDR &= ~((3 << (LCD_D4_PIN*2)) | (3 << (LCD_D5_PIN*2)) | (3 << (LCD_D6_PIN*2)) | (3 << (LCD_D7_PIN*2)));
    GPIOD->OSPEEDR |= ((3 << (LCD_D4_PIN*2)) | (3 << (LCD_D5_PIN*2)) | (3 << (LCD_D6_PIN*2)) | (3 << (LCD_D7_PIN*2)));
}

void lcd_enable_pulse(void) {
    LCD_E_PORT->ODR |=  (1 << LCD_E_PIN);
    delay_ms(1);
    LCD_E_PORT->ODR &= ~(1 << LCD_E_PIN);
    delay_ms(1);
}

void lcd_send_nibble(uint8_t nib) {
    // Limpiar pines D4–D7
    GPIOD->ODR &= ~((1<<LCD_D4_PIN) | (1<<LCD_D5_PIN) | (1<<LCD_D6_PIN) | (1<<LCD_D7_PIN));
    // Cargar nibble
    if (nib & 0x01) GPIOD->ODR |= (1<<LCD_D4_PIN);
    if (nib & 0x02) GPIOD->ODR |= (1<<LCD_D5_PIN);
    if (nib & 0x04) GPIOD->ODR |= (1<<LCD_D6_PIN);
    if (nib & 0x08) GPIOD->ODR |= (1<<LCD_D7_PIN);
    // Pulso Enable
    lcd_enable_pulse();
}

void lcd_send_byte(uint8_t byte, uint8_t rs) {
    if (rs) LCD_RS_PORT->ODR |=  (1<<LCD_RS_PIN);
    else    LCD_RS_PORT->ODR &= ~(1<<LCD_RS_PIN);

    LCD_RW_PORT->ODR &= ~(1<<LCD_RW_PIN);

    lcd_send_nibble((byte >> 4) & 0x0F);
    lcd_send_nibble(byte & 0x0F);
}

void lcd_send_cmd(uint8_t cmd) {
    lcd_send_byte(cmd, 0);
}

void lcd_send_data(uint8_t data) {
    lcd_send_byte(data, 1);
}

void lcd_clear(void) {
    lcd_send_cmd(0x01);
    delay_ms(2);
}

void lcd_set_cursor(uint8_t row, uint8_t col) {
    uint8_t addr = (row == 0) ? (0x00 + col) : (0x40 + col);
    lcd_send_cmd(0x80 | addr);
}

void lcd_print(const char* str) {
    while (*str) {
        lcd_send_data((uint8_t)(*str++));
    }
}

void lcd_print_int(uint8_t num) {
    if (num >= 100) {
        lcd_send_data('1');
        lcd_send_data('0' + ((num - 100) / 10));
        lcd_send_data('0' + ((num - 100) % 10));
    } else if (num >= 10) {
        lcd_send_data('0' + (num / 10));
        lcd_send_data('0' + (num % 10));
    } else {
        lcd_send_data('0');
        lcd_send_data('0' + num);
    }
}

void lcd_print_float(float val) {
    // Imprimir un solo decimal, asumiendo val entre 0.0 y 99.9
    int int_part = (int)val;
    int dec_part = (int)((val - int_part) * 10.0f + 0.5f);  // redondeo al decimal más cercano
    lcd_print_int((uint8_t)int_part);
    lcd_send_data('.');
    lcd_send_data('0' + (dec_part % 10));
}

void lcd_init(void) {
    lcd_pins_init();
    delay_ms(50);
    lcd_send_nibble(0x03);
    delay_ms(5);
    lcd_send_nibble(0x03);
    delay_ms(1);
    lcd_send_nibble(0x03);
    lcd_send_nibble(0x02);
    lcd_send_cmd(0x28); // 4 bits, 2 líneas, 5×8
    lcd_send_cmd(0x0C); // Display ON, cursor OFF
    lcd_send_cmd(0x06); // Incrementar cursor
    lcd_clear();
    delay_ms(2);
}

// ---------------------------------
// SysTick y Delay
// ---------------------------------
void SysTick_Init(void) {
    SysTick->LOAD = 16000 - 1; // 1 ms @16MHz
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
}

void delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        while (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk));
    }
}

// ---------------------------------
// SystemInit (modo por defecto HSI 16 MHz)
// ---------------------------------
void SystemInit(void) {
    // Se asume HSI a 16 MHz sin PLL adicional
}

// ---------------------------------
// UART2 (PA2 = TX, PA3 = RX)
// ---------------------------------
void uart2_init(uint32_t baud) {
    // Habilitar reloj para GPIOA y USART2
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    // PA2, PA3 en AF7
    GPIOA->MODER &= ~((3 << (2*2)) | (3 << (3*2)));
    GPIOA->MODER |=  ((2 << (2*2)) | (2 << (3*2)));
    GPIOA->AFR[0] |= (7 << (2*4)) | (7 << (3*4));

    // Configurar BRR con PCLK = 16 MHz
    USART2->BRR = 16000000 / baud;
    USART2->CR1 |= USART_CR1_RE | USART_CR1_TE | USART_CR1_RXNEIE | USART_CR1_UE;
    NVIC_EnableIRQ(USART2_IRQn);
}

void uart_send_char(char c) {
    while (!(USART2->SR & USART_SR_TXE));
    USART2->DR = c;
}

void uart_send_string(const char* str) {
    while (*str) {
        uart_send_char(*str++);
    }
}

void uart_send_num(uint8_t num) {
    if (num >= 100) {
        uart_send_char('1');
        uart_send_char('0' + ((num - 100) / 10));
        uart_send_char('0' + ((num - 100) % 10));
    } else if (num >= 10) {
        uart_send_char('0' + (num / 10));
        uart_send_char('0' + (num % 10));
    } else {
        uart_send_char('0');
        uart_send_char('0' + num);
    }
}

void show_menu(void) {
    uart_send_string("\r\n=== MENU ===\r\n");
    uart_send_string("1: Cambiar setpoint (con decimales)\r\n");
    uart_send_string("2: Mostrar temperatura actual\r\n");
    uart_send_string("3: ON/OFF salida\r\n");
    uart_send_string("Ingrese opcion y presione ENTER:\r\n> ");
}

void USART2_IRQHandler(void) {
    if (USART2->SR & USART_SR_RXNE) {
        char c = (char)(USART2->DR & 0xFF);

        if (espera_ref) {
            // Aceptar dígitos y punto decimal
            if (((c >= '0' && c <= '9') || c == '.') && uart_rx_idx < UART_BUFFER_SIZE - 1) {
                uart_rx_buf[uart_rx_idx++] = c;
                uart_send_char(c); // eco
            } else if (c == '\r') {
                uart_rx_buf[uart_rx_idx] = '\0';
                // Parsear float manualmente: formato "XX.X" o "XX"
                float val = 0.0f;
                int i = 0;
                int int_part = 0;
                while (uart_rx_buf[i] && uart_rx_buf[i] != '.') {
                    if (uart_rx_buf[i] >= '0' && uart_rx_buf[i] <= '9') {
                        int_part = int_part * 10 + (uart_rx_buf[i] - '0');
                    }
                    i++;
                }
                val = (float)int_part;
                if (uart_rx_buf[i] == '.') {
                    // Hay decimal
                    i++;
                    if (uart_rx_buf[i] >= '0' && uart_rx_buf[i] <= '9') {
                        val += (uart_rx_buf[i] - '0') / 10.0f;
                    }
                }
                if (val < SETPOINT_MIN) val = SETPOINT_MIN;
                if (val > SETPOINT_MAX) val = SETPOINT_MAX;
                ref_temp = val;
                uart_rx_idx = 0;
                espera_ref = 0;

                uart_send_string("\r\nSetpoint actualizado a ");
                // Imprimir float en UART: "XX.X"
                int ip = (int)ref_temp;
                int dp = (int)((ref_temp - ip) * 10.0f + 0.5f);
                uart_send_num(ip);
                uart_send_char('.');
                uart_send_char('0' + (dp % 10));
                uart_send_string(" C\r\n");
                show_menu();
            }
        } else {
            if (c == '1') {
                uart_send_string("\r\nIngrese nuevo setpoint (20.0 a 60.0) y ENTER:\r\n> ");
                espera_ref = 1;
                uart_rx_idx = 0;
            } else if (c == '2') {
                // Mostrar temperatura actual SOLO cuando se elige la opción 2
                temp_actual = leer_temperatura();
                uart_send_string("\r\nTemperatura actual: ");
                int ip = (int)temp_actual;
                int dp = (int)((temp_actual - ip) * 10.0f + 0.5f);
                uart_send_num(ip);
                uart_send_char('.');
                uart_send_char('0' + (dp % 10));
                uart_send_string(" C\r\n");
                show_menu();
            } else if (c == '3') {
                salida_encendida = !salida_encendida;
                if (salida_encendida) {
                    uart_send_string("\r\nSalida ENCENDIDA\r\n");
                } else {
                    uart_send_string("\r\nSalida APAGADA\r\n");
                }
                show_menu();
            }
        }
    }
}

// ---------------------------------
// ADC para temperatura (PA1, canal 1) con DMA
// ---------------------------------
void adc_init(void) {
    // Habilitar reloj para GPIOA y DMA2
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    // PA1 configurada como entrada analógica
    GPIOA->MODER |= (3 << (1*2)); // PA1 = modo analógico

    // Configura ADC1 en modo continuo con DMA (Stream0, Channel 0)
    DMA2_Stream0->CR   = DMA_SxCR_CHSEL_0   // channel 0 (ADC1)
                      | DMA_SxCR_MINC      // incremento memoria
                      | DMA_SxCR_CIRC      // modo circular
                      | DMA_SxCR_PL_1;     // prioridad media
    DMA2_Stream0->PAR  = (uint32_t)&ADC1->DR;
    DMA2_Stream0->M0AR = (uint32_t)&adc_temp_val;
    DMA2_Stream0->NDTR = 1;
    DMA2_Stream0->CR  |= DMA_SxCR_EN;       // habilitar DMA

    // Configurar ADC1
    ADC1->CR2 |= ADC_CR2_ADON   // encender ADC
              | ADC_CR2_DMA     // habilitar DMA
              | ADC_CR2_DDS;    // DMA en modo continuo

    ADC1->SQR3  = 1;                // canal 1 (PA1)
    ADC1->CR2 |= ADC_CR2_SWSTART;   // iniciar conversión
}

float leer_temperatura(void) {
    // Convierte valor ADC (0–4095) a voltaje (0–3.3 V) y luego a temperatura LM35 (10 mV/°C)
    float volt = (adc_temp_val * 3.3f) / 4095.0f;
    return volt * 100.0f; // LM35: 10 mV por °C
}

// Leer potenciómetro en PA0 (canal 0), conversión puntual
uint16_t leer_potenciometro(void) {
    // Cambiar canal a 0, hacer conversión puntual
    ADC1->SQR3 = 0;
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while (!(ADC1->SR & ADC_SR_EOC));
    uint16_t val = ADC1->DR & 0xFFF;

    // Restaurar canal 1 (PA1) y continuar DMA
    ADC1->SQR3 = 1;
    ADC1->CR2 |= ADC_CR2_SWSTART;
    return val;
}

// ---------------------------------
// DAC en PA4 (canal 1)
// ---------------------------------
void dac_init(void) {
    // Habilitar reloj para GPIOA y DAC
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_DACEN;

    // PA4 modo analógico (DAC_OUT1)
    GPIOA->MODER |= (3 << (4*2));

    // Habilitar DAC canal 1
    DAC->CR |= DAC_CR_EN1;
}

void dac_set_value(float setpoint) {
    // Mapear setpoint (20.0–60.0) a salida invertida:
    // 20 ? código máximo (4095), 60 ? 0
    float norm = (setpoint - SETPOINT_MIN) / (SETPOINT_MAX - SETPOINT_MIN); // 0.0–1.0
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    float inv_norm = 1.0f - norm;
    // inv_norm = 1 ? DAC = 4095; inv_norm = 0 ? DAC = 0
    uint16_t dac_val = (uint16_t)(inv_norm * 4095.0f + 0.5f);
    DAC->DHR12R1 = dac_val;
}

// ---------------------------------
// Main
// ---------------------------------
int main(void) {
    SystemInit();
    SysTick_Init();
    lcd_init();
    uart2_init(9600);
    adc_init();
    dac_init();

    // Mostrar encabezado en pantalla LCD
    lcd_set_cursor(0, 0);
    lcd_print("Temp:      Err:%  ");
    lcd_set_cursor(1, 0);
    lcd_print("Ref:      Pot:%    ");

    show_menu();

    while (1) {
        // Leer temperatura desde ADC (PA1 ? canal 1)
        temp_actual = leer_temperatura();

        // Leer potenciómetro en PA0 (canal 0)
        uint16_t pot_raw = leer_potenciometro();
        uint8_t pot_pct = (pot_raw * 100) / 4095;

        // Calcular error porcentual entre temp_actual y ref_temp
        float diff = ref_temp - temp_actual;
        float error_f = (diff / ref_temp) * 100.0f;
        uint8_t error_pct = (error_f < 0.0f) ? (uint8_t)(-error_f + 0.5f) : (uint8_t)(error_f + 0.5f);

        // Actualizar DAC con el setpoint solo si la salida está encendida
        if (salida_encendida) {
            dac_set_value(ref_temp);
        } else {
            DAC->DHR12R1 = 0; // Apagar salida (0 V)
        }

        // Mostrar en LCD línea 1: "T:XX.XC Err:YY%"
        lcd_set_cursor(0, 5);
        lcd_print_float(temp_actual);
        lcd_send_data('C');
        lcd_set_cursor(0, 13);
        lcd_print_int(error_pct);
        lcd_send_data('%');

        // Mostrar en LCD línea 2: "Ref:XX.XC Pot:PP%"
        lcd_set_cursor(1, 4);
        lcd_print_float(ref_temp);
        lcd_send_data('C');
        lcd_set_cursor(1, 12);
        lcd_print_int(pot_pct);
        lcd_send_data('%');

        // El UART solo envía la temperatura cuando el usuario elige la opción 2

        delay_ms(500);
    }
}
