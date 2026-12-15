.
 #include "stm32f4xx.h"   // Cabecera CMSIS con definiciones de registros para STM32F4
 #include <stdio.h>
 #include <string.h>
 // Definición de constantes y macros
 #define VREF       3.0f        // Voltaje de referencia ADC/DAC (ej. 3.0 V o 3.3 V según hardware)
 #define KP         0.1f        // Constante proporcional para el control (ajustable)
 #define ON         1
 #define OFF        0
 // Variables globales compartidas (marcadas volatile si se modifican en ISRs)
 volatile char Estado_Sys = OFF;    // Estado del sistema (ON/OFF)
 volatile float Setpoint = 0.0f;    // Setpoint de temperatura en °C (con 1 decimal)
 volatile char FlagDato = 0;        // Indicador de dato nuevo recibido por USART
 volatile char RxChar = 0;          // Último carácter recibido por USART2
 volatile char flag100ms = 0;       // Indicador de evento 100ms (Timer3)
 volatile char flag500ms = 0;       // Indicador de evento 500ms (Timer2)
 // Prototipos de funciones
 void SystemClock_Config(void);
 void GPIO_Config(void);
 void ADC1_Config(void);
 void DAC1_Config(void);
 void USART2_Config(void);
 void TIM2_TIM3_Config(void);
 void LCD_Init(void);
 void LCD_Clear(void);
 void LCD_DisplayOff(void);
 void LCD_Command(uint8_t cmd);
 void LCD_Data(uint8_t data);
 void delay_ms(uint32_t ms);
 void USART2_SendChar(char c);
 void USART2_SendString(const char *str);
 // Interrupciones (handlers) - definidas con los nombres por defecto del vector de interrupciones
 void TIM2_IRQHandler(void) {
    if (TIM2->SR & 0x1) {              // Verifica flag de actualización (UIF)
        TIM2->SR &= ~0x1;              // Limpia flag UIF
        flag500ms = 1;                 // Señala evento de 500 ms
    }
 }
 void TIM3_IRQHandler(void) {
    if (TIM3->SR & 0x1) {              // Flag de actualización Timer3
        TIM3->SR &= ~0x1;
        flag100ms = 1;                 // Señala evento de 100 ms
    }
 }
 void USART2_IRQHandler(void) {
    if (USART2->SR & 0x20) {           // RXNE = 1, dato recibido disponible
        char c = USART2->DR;           // Leer dato recibido (lectura limpia el flag RXNE)
        if (!FlagDato) {
            RxChar = c;
            FlagDato = 1;             // Indica que hay un nuevo carácter por procesar
        } else {
            // Si aún no se procesó el carácter anterior y llega otro, se descarta para evitar overflow
            // (Ya se leyó del DR para limpiar RXNE, simplemente no lo usamos)
        }
    }
 }
 // Función de configuración del sistema de reloj a 168 MHz usando PLL (HSE = 8MHz)
 void SystemClock_Config(void) {
    // Habilitar el oscilador externo HSE y activar el circuito PLL para 168MHz
    RCC->APB1ENR |= (1 << 28);            // Habilitar reloj del módulo de potencia PWR (necesario para regulación de voltaje)
    PWR->CR |= (1 << 14);                // Escala de voltaje a Scale1 (VOS=1) para permitir 168 MHz :contentReference[oaicite:0]{index=0}
    RCC->CR |= (1 << 16);                // HSEON: Encender oscilador externo de 8MHz
    while (!(RCC->CR & (1 << 17)));      // Esperar hasta que HSE esté listo (HSERDY=1)
    // Configurar los prescalers: AHB = /1, APB1 = /4, APB2 = /2  :contentReference[oaicite:1]{index=1}:contentReference[oaicite:2]
 {index=2}
    RCC->CFGR &= ~(0xF << 4);            // AHB prescaler a /1 (HPRE = 0000)
    RCC->CFGR |= (5 << 10);             // APB1 prescaler a /4 (PPRE1 = 101, valor 5 en bit 10) -> 42 MHz
    RCC->CFGR |= (4 << 13);             // APB2 prescaler a /2 (PPRE2 = 100, valor 4 en bit 13) -> 84 MHz
    // Configurar PLL: fuente HSE, PLLM=8, PLLN=336, PLLP=2, PLLQ=7 para USB (168MHz sys, 48MHz USB) :contentReference[oaicite:3]
 {index=3}
    RCC->PLLCFGR = 0;                   // Reiniciar registro PLLCFGR
    RCC->PLLCFGR |= (8 << 0);           // PLLM = 8   (8 MHz / 8 = 1 MHz de entrada a VCO)
    RCC->PLLCFGR |= (336 << 6);         // PLLN = 336 (VCO = 1 MHz * 336 = 336 MHz)
    RCC->PLLCFGR |= (0 << 16);          // PLLP = 2   (336 MHz / 2 = 168 MHz sistema) -> bits PLLP = 00 para /2
    RCC->PLLCFGR |= (1 << 22);          // Fuente PLL = HSE (PLLSRC = 1)
    RCC->PLLCFGR |= (7 << 24);          // PLLQ = 7   (para obtener 48 MHz para USB, 336/7 = 48)
    RCC->CR |= (1 << 24);                // Activar PLL (PLLON=1)
    while (!(RCC->CR & (1 << 25)));      // Esperar PLL listo (PLLRDY=1)
    // Configurar latencia de Flash y activar caches para 168MHz  :contentReference[oaicite:4]{index=4}
    FLASH->ACR |= (5 << 0);             // Latencia 5 wait states (WS = 5 para 168MHz @ 3.3V)
    FLASH->ACR |= (1 << 8);             // Prefetch enable
    FLASH->ACR |= (1 << 9);             // Instruction cache enable
    FLASH->ACR |= (1 << 10);            // Data cache enable
    // Seleccionar PLL como fuente de reloj del sistema  :contentReference[oaicite:5]{index=5}
    RCC->CFGR |= (2 << 0);              // SW = 10: PLL seleccionado como SYSCLK
    while (!(RCC->CFGR & (2 << 2)));    // Esperar hasta que el PLL sea usado como SYSCLK (SWS = 10)
 }
 // Configuración de GPIOs para ADC, DAC, USART2 y LCD
 void GPIO_Config(void) {
    // 1. Habilitar relojes de puertos A, B y D (donde se conectan periféricos)
    RCC->AHB1ENR |= (1 << 0);  // GPIOA EN
    RCC->AHB1ENR |= (1 << 1);  // GPIOB EN
    RCC->AHB1ENR |= (1 << 3);  // GPIOD EN
    // 2. Configurar PA1 (ADC1_IN1) en modo analógico
    GPIOA->MODER |= (3 << (1 * 2));   // PA1: MODER = 11 (modo analógico)
    // 3. Configurar PA4 (DAC1_OUT1) en modo analógico
    GPIOA->MODER |= (3 << (4 * 2));   // PA4: MODER = 11 (analógico)
    // 4. Configurar PA2 (USART2_TX) y PA3 (USART2_RX) en modo AF7 (Alternate Function USART2)
    GPIOA->MODER |= (2 << (2 * 2));   // PA2: MODER = 10 (AF mode)
    GPIOA->MODER |= (2 << (3 * 2));   // PA3: MODER = 10 (AF mode)
    GPIOA->AFR[0] |= (7 << (2 * 4));  // PA2: AFRL bits 8-11 = AF7 (USART2_TX)
    GPIOA->AFR[0] |= (7 << (3 * 4));  // PA3: AFRL bits 12-15 = AF7 (USART2_RX)
    GPIOA->OTYPER &= ~((1 << 2) | (1 << 3)); // PA2, PA3 tipo push-pull (0)
    GPIOA->OSPEEDR |= (2 << (2 * 2)); // PA2: velocidad alta (10) para salidas USART
    GPIOA->OSPEEDR |= (2 << (3 * 2)); // PA3: velocidad alta (10)
    GPIOA->PUPDR &= ~((3 << (2 * 2)) | (3 << (3 * 2))); // limpiar PUPDR de PA2 y PA3
    GPIOA->PUPDR |= (1 << (3 * 2));   // PA3: pull-up (01) para RX (mantener línea alta en reposo)
    // (PA2 TX no necesita pull-up ya que es controlado por USART)
    // 5. Configurar pines del LCD en modo salida digital
    // LCD 8 bits: PD0-PD7 = D0-D7, PB0 = RS, PB1 = E. RW está a GND por hardware.
    // Configurar PD0-PD7 como salida push-pull
    GPIOD->MODER |= 0x5555;      // PD0-7: MODER = 01 (salida) para cada pin (0x5555 = 0101... pattern para 8 pines)
    GPIOD->OTYPER &= ~0xFF;      // PD0-7: salida push-pull (0)
    GPIOD->OSPEEDR |= 0x5555;    // PD0-7: velocidad media/alta
    GPIOD->PUPDR &= ~0xFFFF;     // PD0-7: sin resistencias pull-up/down
    // Configurar PB0, PB1 como salida (RS y E del LCD)
    GPIOB->MODER |= (1 << (0 * 2));  // PB0: salida (01)
    GPIOB->MODER |= (1 << (1 * 2));  // PB1: salida (01)
    GPIOB->OTYPER &= ~((1 << 0) | (1 << 1)); // PB0, PB1 push-pull
    GPIOB->OSPEEDR |= (1 << (0 * 2)) | (1 << (1 * 2)); // PB0, PB1 velocidad media
    GPIOB->PUPDR &= ~((3 << (0 * 2)) | (3 << (1 * 2))); // sin pull-up/down
 }
 // Configuración del ADC1 (canal 1 en PA1) para lectura de temperatura
 void ADC1_Config(void) {
    RCC->APB2ENR |= (1 << 8);       // Habilitar reloj ADC1 (ADC1EN bit 8):contentReference[oaicite:6]{index=6}
    ADC1->CR2 = 0;                  // Reiniciar CR2
    // Seleccionar canal 1 como única conversión en secuencia regular
    ADC1->SQR1 = 0;                 // L = 0 => 1 conversión en secuencia
    ADC1->SQR3 = 1;                 // Rank 1 = canal 1 (ADC1_IN1)
    // Configurar tiempo de muestreo del canal 1 (SMPR2, 3 bits por canal).
    // Ej: 84 ciclos de muestreo para estabilidad (codigo 100b en SMPR2 bits[5:
 3] para canal1).
    ADC1->SMPR2 |= (4 << (1 * 3));  // Canal 1 sample time = 84 ciclos (SMPR2[5:
 3] = 100)
    ADC1->CR2 |= (1 << 0);          // Encender ADC1 (ADON = 1, CR2 bit0):contentReference[oaicite:7]{index=7}
    // (El ADC tarda unos microsegundos en estabilizar después de ADON)
 }
 // Configuración del DAC1 (canal 1 en PA4)
 void DAC1_Config(void) {
    RCC->APB1ENR |= (1 << 29);      // Habilitar reloj DAC (DACEN bit 29 en APB1ENR)
    DAC->CR &= ~(1 << 2);           // Deshabilitar trigger DAC ch1 (TEN1 = 0, modo normal)
    DAC->CR |= (1 << 0);            // Habilitar DAC canal 1 (EN1 = 1)
    // (Por defecto, la salida buffer permanece habilitada BOFF1=0, y sin generación de onda)
 }
 // Configuración del USART2 (9600 8N1 por PA2, PA3)
 void USART2_Config(void) {
    RCC->APB1ENR |= (1 << 17);      // Habilitar reloj USART2 (bit17 APB1ENR)
    USART2->CR1 = 0x0000;           // Reset CR1
    // Configurar baudrate = 9600 baudios. 
    // Suponiendo PCLK1 = 42 MHz (APB1 a 42MHz), con OVER8=0: 
    // USARTDIV = 42MHz/(16*9600) = 273.4375 -> Mantisa 273, Fracción 0.4375*16 = 7 ?15†output?.
    USART2->BRR = (273 << 4) | 7;   // Ajustar mantisa y fracción (BRR = 0x1117 aproximadamente)
    // Configuración 8N1: M=0 (8 bits), PCE=0 (sin paridad), STOP=00 (1 stop bit por defecto en CR2)
    USART2->CR1 |= (1 << 2);        // RE = 1 (habilitar receptor)
    USART2->CR1 |= (1 << 3);        // TE = 1 (habilitar transmisor)
    USART2->CR1 |= (1 << 5);        // RXNEIE = 1 (habilitar interrupción por RX lleno)
    USART2->CR1 |= (1 << 13);       // UE = 1 (habilitar USART)
    // Activar línea NVIC para USART2 (IRQ38)
    NVIC_EnableIRQ(USART2_IRQn);
 }
 // Configuración de los timers 2 y 3 con interrupciones (Timer2: 500ms, Timer3: 100ms)
 void TIM2_TIM3_Config(void) {
    RCC->APB1ENR |= (1 << 0);   // Habilitar reloj TIM2 (bit0 APB1ENR)
    RCC->APB1ENR |= (1 << 1);   // Habilitar reloj TIM3 (bit1 APB1ENR)
    // Para 100ms y 500ms se eligen PSC y ARR según frecuencia del timer.
    // Timer3 (APB1 timer clk = 84 MHz con APB1 prescaler /4): configurar 100ms:
    TIM3->PSC = 8399;          // Prescaler = 8399 -> reloj del timer = 84MHz/8400 = 10 kHz
    TIM3->ARR = 999;           // Auto-reload = 999 -> período = 1000 ticks @10kHz = 0.1 s (100 ms)
    TIM3->EGR |= 1;            // Generar evento de actualización para cargar PSC/ARR
    TIM3->SR &= ~0x1;          // Limpiar flag de actualización
    TIM3->DIER |= 0x1;         // UIE = 1, habilitar interrupción por update
    TIM3->CR1 |= (1 << 0);     // CEN = 1, arrancar conteo de TIM3
    // Timer2 (APB1 timer clk = 84 MHz): configurar 500ms:
    TIM2->PSC = 8399;          // Prescaler = 8399 (igual que TIM3 para 10 kHz)
    TIM2->ARR = 4999;          // Auto-reload = 4999 -> 5000 ticks @10kHz = 0.5 s (500 ms)
    TIM2->EGR |= 1;            // Evento de actualización (carga inmediata de registros)
    TIM2->SR &= ~0x1;          // Limpiar flag update
    TIM2->DIER |= 0x1;         // Habilitar interrupción update
    TIM2->CR1 |= (1 << 0);     // CEN = 1, iniciar TIM2
    // Configurar NVIC para Timer2 y Timer3 IRQs
    NVIC_EnableIRQ(TIM2_IRQn);
    NVIC_EnableIRQ(TIM3_IRQn);
 }
// Función de retardo simple en milisegundos (bloqueante)
 // **Nota**: Usa bucle ocupado, ajustado para ~1 ms a 168 MHz (aproximado).
 void delay_ms(uint32_t ms) {
    for(uint32_t i = 0; i < ms * 30000; ++i) {
        __NOP(); // bucle vacío
    }
 }
 // Funciones básicas de LCD (modo 8 bits, RS=PB0, E=PB1, D0-D7 = PD0-7)
 void LCD_Command(uint8_t cmd) {
    GPIOB->BSRR = (1 << 16);         // RS = 0 (BSRR parte alta bit16 para reset PB0)
    // Colocar comando en bus D0-D7 (PD0-7)
    GPIOD->ODR &= ~0xFF;             // limpiar bits D0-D7
    GPIOD->ODR |= cmd;               // colocar valor del comando en D0-D7
    // Pulso de habilitación E
    GPIOB->BSRR = (1 << 1);          // E = 1 (BSRR bit1 para set PB1)
    delay_ms(1);                     // pequeño retardo para que el LCD capture el dato (>= 450 ns)
    GPIOB->BSRR = (1 << (1 + 16));   // E = 0 (reset PB1)
    delay_ms(2);                     // retardo para comando (algunos comandos necesitan >37 µs, usamos 2 ms por simplicidad)
 }
 void LCD_Data(uint8_t data) {
    GPIOB->BSRR = (1 << 0);          // RS = 1 (PB0) para indicar datos
    // Colocar byte de datos en D0-D7
    GPIOD->ODR &= ~0xFF;
    GPIOD->ODR |= data;
    // Pulso de E
    GPIOB->BSRR = (1 << 1);          // E = 1
    delay_ms(1);
    GPIOB->BSRR = (1 << (1 + 16));   // E = 0
    delay_ms(2);                     // retardo para que el caracter se procese (~43 µs mínimo)
 }
 // Inicialización del LCD 16x2 en modo 8 bits
 void LCD_Init(void) {
    // Esperar tiempo de inicialización (>40 ms después de energizar) 
    delay_ms(50);
    // Modo 8 bits, función set (enviar 0x30 tres veces como recomienda la hoja de datos)
    LCD_Command(0x30);
    delay_ms(5);    // >4.1 ms
    LCD_Command(0x30);
    delay_ms(1);    // >100 µs
    LCD_Command(0x30);
    delay_ms(1);
    // Configurar función: 8 bits, 2 líneas, 5x8 font (0x38)
    LCD_Command(0x38);
    // Display ON/OFF: pantalla ON, sin cursor, sin parpadeo (0x0C)
    LCD_Command(0x0C);
    // Entry Mode Set: Incrementar DDRAM y sin desplazamiento (0x06)
    LCD_Command(0x06);
    // Limpiar display
    LCD_Command(0x01);
    delay_ms(2);   // espera de 1.5 ms para clear
 }
 // Limpia la pantalla LCD y pone el cursor al inicio
 void LCD_Clear(void) {
    LCD_Command(0x01);   // instrucción de clear display
    delay_ms(2);
 }
 // Apaga el display LCD (sin modificar DDRAM). También se puede usar Clear si se desea borrar contenido.
 void LCD_DisplayOff(void) {
    LCD_Command(0x08);   // Display OFF (D=0, C=0, B=0)
    // Nota: Para reactivar el LCD, se usará LCD_Command(0x0C) para Display ON.
 }
 // Funciones auxiliares para enviar datos por USART2
 void USART2_SendChar(char c) {
    while (!(USART2->SR & 0x80));  // Esperar a que TXE=1 (buffer de transmisión vacío)
    USART2->DR = c;               // Escribir carácter en DR para enviarlo
 }
 void USART2_SendString(const char *str) {
    while (*str) {
        USART2_SendChar(*str++);
    }
 }
 // Programa principal
 int main(void) {
    // Inicializaciones de hardware
    SystemClock_Config();
    GPIO_Config();
    ADC1_Config();
    DAC1_Config();
    USART2_Config();
    TIM2_TIM3_Config();
    LCD_Init();
    // Variables locales para cálculos
    uint16_t adc_value = 0;
    float temperatura = 0.0f;
    float error = 0.0f;
    float control_voltage = 0.0f;
    char buffer[100];
    // Mensaje inicial por serial (opcional)
    USART2_SendString("Sistema de Control de Temperatura STM32F4 - Iniciado\r\n");
    USART2_SendString("Use ENTER para ON, ESPACIO para OFF, 'F' para finalizar.\r\n");
    // Bucle principal
    while (1) {
        // Procesar entrada serial (comandos del usuario)
        if (FlagDato) {
            char dato = RxChar;
            FlagDato = 0;  // limpiar flag de dato pendiente
            // Maquina de estados para comandos y setpoint
            static char estadoEntrada = 1;        // S1 = 1 (esperando comando o decena)
            static int decena_temp = 0;
            static int unidad_temp = 0;
            if (estadoEntrada == 1) {
                // Estado S1: esperando comando (A, B, F) o primer dígito de setpoint
                if (dato == 'A' || dato == '\r' || dato == '\n') {
                    // Comando de ENCENDER sistema (tecla 'A' o ENTER)
                    Estado_Sys = ON;
                    // Enciende display LCD de nuevo por si estaba apagado
                    LCD_Command(0x0C);  // Display ON
                    // (Opcional: notificar por serial) 
                    USART2_SendString("Sistema ENCENDIDO\r\n");
                } else if (dato == 'B' || dato == ' ') {
                    // Comando de APAGAR sistema (tecla 'B' o ESPACIO)
                    Estado_Sys = OFF;
                    // Poner salida DAC a 0V
                    DAC->DHR12R1 = 0;  
                    // Apagar/limpiar LCD
                    LCD_Clear();
                    LCD_DisplayOff();
                    // Mensaje de sistema apagado
                    USART2_SendString("Sistema APAGADO\r\n");
                } else if (dato == 'F' || dato == 'f') {
                    // Comando de Finalizar programa
                    // Asegurar que el sistema se apaga completamente antes de salir
                    Estado_Sys = OFF;
                    DAC->DHR12R1 = 0;
                    LCD_Clear();
                    LCD_DisplayOff();
                    USART2_SendString("Finalizando programa...\r\n");
                    break;  // salir del while(1) principal
                } else if (dato >= '0' && dato <= '9') {
                    // Primer dígito del setpoint recibido
                    decena_temp = dato - '0';   // guardar decena
                    estadoEntrada = 2;          // pasar a estado S2 (esperar segundo dígito)
                } else {
                    // Carácter no válido en este estado: ignorar o indicar error
                    USART2_SendString("X\r\n"); // Enviar 'X' indicando entrada inválida
                    // Permanecer en estado 1
                }
            } 
            else if (estadoEntrada == 2) {
                // Estado S2: esperando segundo dígito (unidad) del setpoint
                if (dato >= '0' && dato <= '9') {
                    unidad_temp = dato - '0';    // guardar unidad
                    estadoEntrada = 3;           // ahora esperar tercer dígito (decimal)
                } else {
                    // Entrada inválida (no es número) mientras se esperaba número
                    USART2_SendString("X\r\n");  // señal de error
                    estadoEntrada = 1;           // resetear al estado inicial
                }
            } 
            else if (estadoEntrada == 3) {
                // Estado S3: esperando tercer dígito (decimal) del setpoint
                if (dato >= '0' && dato <= '9') {
                    int decimal_temp = dato - '0';
                    // Calcular setpoint con un decimal: ejemplo si decena_temp=2, unidad_temp=5, decimal_temp=3 => 25.3
                    Setpoint = decena_temp * 10.0f + unidad_temp + (decimal_temp / 10.0f);
                    // Enviar confirmación (por ejemplo '0' indicando OK)
                    USART2_SendString("0\r\n");
                } else {
                    // Carácter no numérico donde se esperaba decimal
                    USART2_SendString("X\r\n");
                }
                estadoEntrada = 1;  // regresar al estado inicial tras completar o error
            }
        }
        // Cada 100 ms: tomar lectura ADC, ejecutar control y actualizar DAC
        if (flag100ms) {
            flag100ms = 0;
            // Leer ADC1 (iniciar conversión por software y esperar resultado)
            ADC1->CR2 |= (1 << 30);                  // SWSTART: comenzar conversión ADC regular
            while (!(ADC1->SR & (1 << 1)));          // Esperar EOC (End of Conversion)
            adc_value = ADC1->DR;                    // Leer valor convertido (12 bits)
            // Convertir ADC a temperatura (°C)
            // **Suponer** sensor lineal tipo LM35: 10 mV/°C, ADC 12-bit con VREF=VREF (ej.3.0V) => 4095 = VREF
            // Temp = (ADC_value / 4095 * VREF) / 0.01V/°C = ADC_value * (VREF/4095) * 100°C/V  (convierte voltaje a °C)
            temperatura = ((float)adc_value * VREF / 4095.0f) * 100.0f;
            // Cálculo de error = Setpoint - Temperatura
            error = Setpoint - temperatura;
            // Calcular señal de control proporcional
            if (Estado_Sys == ON) {
                control_voltage = KP * error;
                // Saturar control_voltage entre 0 y VREF (no se permite voltaje negativo ni superior al máximo DAC)
                if (control_voltage < 0.0f) control_voltage = 0.0f;
                if (control_voltage > VREF) control_voltage = VREF;
            } else {
                // Sistema OFF: forzar salida 0
                control_voltage = 0.0f;
            }
            // Escribir al DAC el voltaje de control calculado
            // Convertir voltage a código DAC (12-bit): code = voltage/VREF * 4095
            uint16_t dac_code = (uint16_t)((control_voltage / VREF) * 4095.0f);
            DAC->DHR12R1 = dac_code;  // cargar valor de 12 bits en registro de salida DAC1 (derecha alineado)
        }
        // Cada 500 ms: refrescar LCD y enviar datos por serial
        if (flag500ms) {
            flag500ms = 0;
            // Formatear y enviar estado por USART2
            // Calcular error porcentual relativo al setpoint
            float error_pct = 0.0f;
            if (Setpoint != 0.0f) {
                error_pct = (error / Setpoint) * 100.0f;
            }
            // Estado en texto
            const char *estado_txt = (Estado_Sys == ON) ? "ON" : "OFF";
            // Preparar mensaje (Temperatura, SP, VDAC, Error%, Estado)
            snprintf(buffer, sizeof(buffer), "T=%.1fC SP=%.1fC VDAC=%.2fV Error=%.1f%% Estado=%s\r\n",
                     temperatura, Setpoint, control_voltage, error_pct, estado_txt);
            USART2_SendString(buffer);
            // Actualizar display LCD 16x2 solo si el sistema está encendido
            if (Estado_Sys == ON) {
                // Mostrar en LCD:
                // Línea 1: "SP=xx.x T=yy.y"
                // Línea 2: "Error=zz.z%"
                // Posicionar cursor al inicio de la línea 1 (dirección DDRAM 0x00)
                LCD_Command(0x80 | 0x00);
                // Construir la cadena para línea 1
                char line1[17];
                snprintf(line1, sizeof(line1), "SP=%5.1f T=%5.1f", Setpoint, temperatura);
                // Enviar caracteres de la línea 1 al LCD
                for (int i = 0; i < 16; ++i) {
                    LCD_Data(line1[i] ? line1[i] : ' ');  // si la cadena es más corta, rellenar con espacios
                }
                // Línea 2: posicionar cursor (dirección DDRAM 0x40 para línea 2)
                LCD_Command(0x80 | 0x40);
                char line2[17];
                snprintf(line2, sizeof(line2), "Error=%5.1f%%   ", error_pct);
                for (int i = 0; i < 16; ++i) {
                    LCD_Data(line2[i] ? line2[i] : ' ');
                }
            }
        }
    }  // end while(1)
    // Si se sale del bucle (por comando 'F'), detener el sistema (podría entrar en bajo consumo o loop infinito)
    // Aquí simplemente entramos en un loop inactivo.
    while (1) {
        __NOP();
    }
 }