#include "protokoll.h"
#include "devices.h"
#include "fifo.h"
#include <stm32f0xx.h>
#include "shared.h"

void wait_for_start(void);
void parse_id(void);
void parse_length(void);
void parse_data(void);
void parse_crc(void);
void parse_end(void);
void check_crc(void);
void decode_message(void);
// void reset_packet(void);

// StateFunction_t ist mein Pointer auf eine Funktion
typedef void (*StateFunction_t)(void);

// adresse der Funktion wait_for_start speichern
StateFunction_t current_state = wait_for_start;

// ersten zustand setzen
void protocol_run(void){
    current_state();
}

// wartet auf start
void wait_for_start(void){
    uint8_t byte;

    while(1){
        if (fifo_get((Fifo_t *)&usart_rx_fifo, &byte) == 0) { // aus usart_rx_fifo den byte holen und in byte speichern
            if (byte == '#') { // vergleichen mit Startbyte
                current_state = parse_id;
                break; // wenn startbyte da, raus aus der while schleife
            }
        }
    }
}

// ID lesen und abspeichern
void parse_id(void){
    uint8_t byte;
    data_id = 0;

    // für alle 3 byte machen, immer um 8 bit shiften, damit platz fürs neue ist
    for (int i=0; i<3; i++) {
        // warten bis ein Byte da ist
        while (fifo_get((Fifo_t *)&usart_rx_fifo, &byte) != 0)
            ;
        data_id = (data_id << 8) | byte; // data_id um 8 bit nach links shiften und das neue byte dazupacken
    }
    current_state = parse_length;
}

// Länge der kommenden Payload abspeichern (LED = 1Byte, Motor = 3Byte)
void parse_length(void){
    uint8_t byte;

    // warten bis LENGTH-Byte da ist
    while (fifo_get((Fifo_t *)&usart_rx_fifo, &byte) != 0)
        ;
    data_length = byte; // in data_length speichern
    
    current_state = parse_data;
}

// Data im Buffer speichern
void parse_data(void){
    uint8_t byte;

    for (int i=0; i<data_length; i++){
        // warten bis daten-Byte da ist
        while (fifo_get((Fifo_t *)&usart_rx_fifo, &byte) != 0)
            ;

        data_buffer[i] = byte; // in data_buffer speichern
    }
    current_state = parse_crc;
}

// CRC auslesen und abspeichern
void parse_crc(void) {
    uint8_t byte;
    // warten bis CRC-Byte da ist
    while (fifo_get((Fifo_t *)&usart_rx_fifo, &byte) != 0)
        ;

    data_crc = byte; // CRC speichern

    current_state = parse_end;
}

// Vergleichen ob endzeichen vom Bitstrom gekommen ist
void parse_end(void) {
    uint8_t byte;

    // warten bis ein Byte in der fifo verfügbar ist
    while (fifo_get((Fifo_t *)&usart_rx_fifo, &byte) != 0)
        ;

    // schauen ob wir letztes Zeichen haben, dann den CRC checken
    if (byte == '$') {
        // eof richtig, jetzt CRC checken
        current_state = check_crc;
    }
    else {
        // falls EOF falsch -> zurück zum Anfang
        current_state = wait_for_start;
    }
}

// CRC einrichten -> HardwareModul
void crc_init(void) {
    // Clock für CRC Peripherie
    RCC->AHBENR |= RCC_AHBENR_CRCEN; 
    
    // initial wert setzen für crc
    CRC->INIT = 0x00; 

    // CRC8 Polynom setzen -> durch was wir da dividieren
    CRC->POL = 0x07;

    // S.230 nochmal reinlesen
    CRC->CR &= ~(CRC_CR_POLYSIZE_Msk |
                 CRC_CR_REV_IN_Msk |
                 CRC_CR_REV_OUT_Msk);

    // wollen 8 bit Polynom S.230
    CRC->CR |= (0b10 << CRC_CR_POLYSIZE_Pos);

    // reset, damit nachher wieder von init gestartet werden kann
    CRC->CR |= CRC_CR_RESET;
}

// Funktion um nur ein Byte einzuleiten
void crc_feed_byte(uint8_t byte) {
    // 8 bit ins data register schreiben
    *((volatile uint8_t *)&CRC->DR) = byte;
}


/*
// crc berechnen um dann zu vergleichen
uint8_t crc_update(uint8_t crc, uint8_t data) {
    uint8_t crc = 0; 
    crc ^= data;
    
    // über die 8 bit iterieren
    for(int i=0; i<8; i++){
        if(crc & 0x80) { // schauen ob MSB eine 1 ist 
            crc = (crc << 1) ^ 0x07; // wenn ja, dann mit 0x07 verXORen
        } else { // wenn nicht, nur den shift um 1 stelle, um ans nächste Bit zu kommen
            crc = (crc << 1);
        }
    }
    return crc; 
}

// Funktion um den crc zu berechnen aus der ID, Length und Data
uint8_t calculate_crc(void) {
    uint8_t crc = 0; 

    // id bytes holen aus data_id
    uint8_t id_byte_1 = (data_id >> 16) & 0xFF; // bits in andere richtung raus schieben als wie rein und durhc maske(0xFF) nur diese nehemn
    uint8_t id_byte_2 = (data_id >> 8) & 0xFF;
    uint8_t id_byte_3 = data_id & 0xFF; // steht nun nur noch der letze drin, sicherheitshalber trz Maske

    // crc immer erweitern um den id byte durch die polynom teilung und xorung
    crc = crc_update(crc, id_byte_1);
    crc = crc_update(crc, id_byte_2);
    crc = crc_update(crc, id_byte_3);

    // data length
    crc = crc_update(crc, data_length);

    // datenbytes 
    for (int i=0; i<data_length; i++){
        crc = crc_update(crc, data_buffer[i]);
    }
    return crc;
}
*/

// CRC berechnen aus dem Empfangenen Bitstrom, über id, length und data
uint8_t calculate_crc(void) {
    
    // CRC resetten vor neuer Bitstrom kommt S.230
    CRC->CR |= CRC_CR_RESET;

    // ID byte 1
    crc_feed_byte((data_id >> 16) & 0xFF);

    // ID byte 2
    crc_feed_byte((data_id >> 8) & 0xFF);
    
    // ID byte 3
    crc_feed_byte(data_id & 0xFF);

    // length byte
    crc_feed_byte(data_length);

    // datenbytes 
    for (int i=0; i<data_length; i++){
        crc_feed_byte(data_buffer[i]);
    }
    // ergebnis vom register holen
    uint32_t crc_result = CRC->DR;
    // aber nur die untersten 8 bit nehmen
    uint8_t final_crc = crc_result & 0xFF;

    return final_crc;
}

// prüfen ob das berechnete CRC gleich dem empfangenen CRC ist
void check_crc(void) {

    // crc berechnen
    uint8_t calculated_crc = calculate_crc(); 

    if (calculated_crc == data_crc) { // vergleichen mit empfangenen crc
        // wenn richtig, message verarbeiten
        current_state = decode_message;
    } else {
        // wenn nicht warten für neuen Bitstrom
        current_state = wait_for_start; 
    } 

}

/* Die funktion hat mega viele Bugs erzeugt warum auch immer 
// Bitstrom resetten, falls ein fehler bei der CRC Kontrolle passiert ist
void reset_packet(void) {
    data_id = 0;
    data_length = 0;
    data_crc = 0;

    for (int i = 0; i < BUFFER_SIZE; i++) {
        data_buffer[i] = 0;
    }
}
*/

// Funktion um auszulesen ob der Motor angesteurt werden soll oder die LEDs 
void decode_message(void) {
    if(data_id == 0x4D4D4D) { // MMM

        uint8_t direction = data_buffer[0];

        // 2 byte für die Geschwindigkeit, also erst das erste byte um 8 bit nach links shiften und dann das zweite byte dazupacken 
        uint16_t speed = (data_buffer[1] << 8) | data_buffer[2]; 
        
        // Motor ansteuern -> Motorfunktion aufrufen
        set_motor(direction, speed);

    } else if(data_id == 0x4C4C52) { // LLR Rot 
        uint8_t led_state = data_buffer[0];
        // LEDs ansteuern -> Led Funktion
        set_red_led(led_state);

    } else if (data_id == 0x4C4C47) { // LLG Grün
        uint8_t led_state = data_buffer[0];
        set_green_led(led_state);

    } else if (data_id == 0x4C4C42) { // LLB Blau  
        uint8_t led_state = data_buffer[0];
        set_blue_led(led_state);
    }
    current_state = wait_for_start;
}