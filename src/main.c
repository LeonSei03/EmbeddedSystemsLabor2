#include <stm32f0xx.h>
#include "fifo.h"
#include "protokoll.h"
#include "devices.h"
#include "shared.h"
#include "clock_.h"
#include "adc.h"

/*
Uart Bitströme 

Rot an:
23 4C 4C 52 01 FF 39 24
Rot aus:
23 4C 4C 52 01 00 CA 24

Grün an:
23 4C 4C 47 01 FF 5B 24
Grün aus:
23 4C 4C 47 01 00 A8 24

Blau an:
23 4C 4C 42 01 FF 9B 24
Blau aus:
23 4C 4C 42 01 00 68 24

Motor halb Schnell
23 4D 4D 4D 03 0F 80 00 46 24
Motor halb schnell, andere richtung
23 4D 4D 4D 03 00 80 00 01 24

Motor viertel Geschwindigkeit
23 4D 4D 4D 03 0F 40 00 AB 24
Motor viertel Geschwindigkeit andere Richtung
23 4D 4D 4D 03 00 40 00 EC 24

Motor aus
23 4D 4D 4D 03 0F 00 00 F0 24
*/

// Baudrate für die UART 
#define BAUDRATE 9600
#define FREQ 48000000 // 48MHz, damit wir genauer sampeln

const uint8_t USART_TX_PIN = 2; // PA2 
const uint8_t USART_RX_PIN = 3; // PA3 -> Schematic

volatile Fifo_t usart_rx_fifo; // schauen was das ist

volatile uint8_t data_buffer[BUFFER_SIZE]; // Buffer für die empfangenen Daten
volatile uint32_t data_id = 0;
volatile uint8_t data_length = 0;
volatile uint8_t data_crc = 0;

Fifo_t adc_fifo; // neues Fifo für ADC?

// Funktion um die UART Schnittstelle zu initialisieren und die Interrupt Quellen festzulegen
void usart_init() {

    RCC->AHBENR |= RCC_AHBENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN; // CLock für USART2 S.125 referenz manual

    GPIOA->MODER &= ~(0b11 << 2*USART_TX_PIN);
    GPIOA->MODER |= (0b10 << 2*USART_TX_PIN);
    GPIOA->AFR[0] &= ~(0b001 << 4*USART_TX_PIN); // S.41/128 AFR[0], weil das 0er register für Pins 0-7 ist
    GPIOA->AFR[0] |= 0b0001 << (4* USART_TX_PIN); // Alternate Funktion1 auswählen

    GPIOA->MODER &= ~(0b11 << 2*USART_RX_PIN);
    GPIOA->MODER |= (0b10 << 2*USART_RX_PIN);
    GPIOA->AFR[0] &= ~(0b001 << 4*USART_RX_PIN);  
    GPIOA->AFR[0] |= 0b0001 << (4*USART_RX_PIN); // USART2 Funktion liegt in Alternate Funktion1, deshalb dahin schieben, quasi die richtige AF an den PIN

    // S.716-bsp
    USART2->BRR = (FREQ / BAUDRATE); // sagen wie viele Prozessor Takte gewartet werden soll für jedes Bit 
    USART2->CR1 |= 0b1 << 2; // RX Receiver enablen S.746
    USART2->CR1 |= 0b1 << 3; // TX Transmitter enablen
    USART2->CR1 |= 0b1 << 0; // USART enablen
    USART2->CR1 |= 0b1 << 5; // Interrupt enablen, sodass wenn RXNE enablet wird, wird interrupt ausgelöst

    NVIC_SetPriorityGrouping(0);                               // Use 4 bits for priority, 0 bits for subpriority
    uint32_t uart_pri_encoding = NVIC_EncodePriority(0, 1, 0); // Encode priority: group 1, subpriority 0
    NVIC_SetPriority(USART2_IRQn, uart_pri_encoding);          // Set USART2 interrupt priority
    NVIC_EnableIRQ(USART2_IRQn);                               // Enable USART2 interrupt

    fifo_init((Fifo_t *)&usart_rx_fifo);                       // Init the FIFO

    uint32_t bytes_recv = 0;
}

// Interruption Handler für den ADC
void ADC1_COMP_IRQHandler(void){
    if (ADC1->ISR & ADC_ISR_EOC){
        uint32_t adc_val = ADC1->DR; // löscht automatisch EOC Flag

        // Zwei bytes nacheinander in die Fifo schreiben
        fifo_put(&adc_fifo, (adc_val >> 8) &0xFF);
        fifo_put(&adc_fifo, adc_val & 0xFF);
    }
    if (ADC1->ISR & ADC_ISR_EOS){
        ADC1->ISR |= ADC_ISR_EOS;
    }
}

// Interruption Handler für die UART
void USART2_IRQHandler(void) {
    static int ret; // You can do some error checking
    if (USART2->ISR & USART_ISR_RXNE) { // Check if RXNE flag is set (data received)

        uint8_t c = USART2->RDR; // Read received byte from RDR (this automatically clears the RXNE flag)
        ret = fifo_put((Fifo_t *)&usart_rx_fifo, c); // Put incoming Data into the FIFO Buffer for later handling
    }
}

int main(void){

    SystemClock_Config(); // SystemClock mit 48MHz verwenden

    init_adc();
    timer_adc_init();
    fifo_init(&adc_fifo);
    devices_init();
    usart_init();
    crc_init();

    while (1) {
        protocol_run(); // Zustandsmaschine starten
        
        // ADC Wert aus FIFO holen und per UART senden
        uint8_t byte;
        if (fifo_get(&adc_fifo, &byte) == 0) {
            while (!(USART2->ISR & USART_ISR_TXE)); // warten bis das vorherige Byte weg ist, sonst wirds überschrieben
            USART2->TDR = byte; // neues Byte über uart schicken
        }
    }
}