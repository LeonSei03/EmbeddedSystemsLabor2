#ifndef SHARED_H
#define SHARED_H

#include <stdint.h>
#include "fifo.h"

#define BUFFER_SIZE 20 // größe aus Skript

// FIFO
extern volatile Fifo_t usart_rx_fifo;
extern Fifo_t adc_fifo;

// Parser Daten
extern volatile uint32_t data_id;
extern volatile uint8_t data_length;
extern volatile uint8_t data_buffer[BUFFER_SIZE];
extern volatile uint8_t data_crc;

#endif