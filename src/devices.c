#include "devices.h"
#include <stm32f0xx.h>
#include "protokoll.h"

// Leds shield1
const uint8_t LEDred = 0; // PB0
const uint8_t LEDgreen = 5; // PC5
const uint8_t LEDblue = 10; // PB10


// Funktion um die LED GPIOs als output zu initialisieren
void devices_init(void) {

    motor_init();

    RCC->AHBENR |= RCC_AHBENR_GPIOBEN; 
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;

    GPIOB->MODER &= ~(0b11 << 2*LEDred);
    GPIOB->MODER |= (0b01 << 2*LEDred);

    GPIOC->MODER &= ~(0b11 << 2*LEDgreen);
    GPIOC->MODER |= (0b01 << 2*LEDgreen);

    GPIOB->MODER &= ~(0b11 << 2*LEDblue);
    GPIOB->MODER |= (0b01 << 2*LEDblue);

    set_blue_led(0x00);
    set_red_led(0x00);
    set_green_led(0x00);
}


// Funktion um die rote Led anzusteuern
void set_red_led(uint8_t led_state) {
    if (led_state == 0xFF) {
        // rot auf Low, dh led an
        GPIOB->BSRR |= (0b1 << (LEDred + 16)); 

    } else {
        // Led aus 
        GPIOB->BSRR |= (0b1 << LEDred);
    }
}

// Funktion um die grüne Led anzusteuern
void set_green_led(uint8_t led_state) {
    if (led_state == 0xFF) {   
        // grün auf Low, dh led an
        GPIOC->BSRR |= (0b1 << (LEDgreen + 16)); 
    } else {
        // Led aus 
        GPIOC->BSRR |= (0b1 << LEDgreen); // wieder auf High
    }
}

// Funktion um die blaue Led anzusteuern
void set_blue_led(uint8_t led_state) {
    if (led_state == 0xFF) {
        // blau auf Low, dh led an
        GPIOB->BSRR |= (0b1 << (LEDblue + 16)); 
    } else {
        // Led aus 
        GPIOB->BSRR |= (0b1 << LEDblue); // wieder auf High
    }
}


// Funktion um den Motor zu initialisieren
void motor_init(void) {
    // Clock aktivieren für Tim3
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;

    // PC6 S.43/128 für den TIM3
    GPIOC->MODER &= ~(0b11 << 2*6);
    GPIOC->MODER |= (0b10 << 2*6); // für den PIN die AF auswählen

    // PC6 auf Af0 setzen 
    GPIOC->AFR[0] &= ~(0b1111 << (4*6)); // AFR4
    // GPIOA->AFR[0] |= (0b0100 << (4*4));

    // PC9 als Output -> Für Motor Drehrichtung
    GPIOC->MODER &= ~(0b11 << (2 * 9));
    GPIOC->MODER |=  (0b01 << (2 * 9));

    // PC1 als Output für sleep
    GPIOC->MODER &= ~(0b11 << (2 * 1));
    GPIOC->MODER |=  (0b01 << (2 * 1));

    // sleep auf high, damit motor überhaupt läuft
    GPIOC->BSRR = (1 << 1);

    // Timer konfigurieren
    TIM3->PSC = 48 - 1; // PSC teilt die 48MHz somit durch 48, (fängt bei 0 an zu zählen) -> somit 1MHz
    TIM3->ARR = 1000 - 1; // 1000 = 1 kHz PWM Frequenz
    TIM3->CCR1 = 0; // start bei Motor aus, wird nachher mit dem duty cycle geändert

    // PWM Mode 1 für Channel 1
    TIM3->CCMR1 &= ~TIM_CCMR1_OC1M_Msk;
    TIM3->CCMR1 |= (0b110 << TIM_CCMR1_OC1M_Pos);

    // Preload für CCR1 aktivieren
    TIM3->CCMR1 |= TIM_CCMR1_OC1PE;

    // Auto-Reload Preload aktivieren
    TIM3->CR1 |= TIM_CR1_ARPE;

    // Channel 1 Output aktivieren
    TIM3->CCER |= TIM_CCER_CC1E;

    // Update Event erzeugen, damit PSC/ARR übernommen werden
    TIM3->EGR |= TIM_EGR_UG;

    // Timer starten
    TIM3->CR1 |= TIM_CR1_CEN;

    motor_stop();
}

// Motor ansteuern über Dutycycle und Drehrichtugn
void set_motor(uint8_t direction, uint16_t speed) {

    // 1000 Zählschritte des ARR durch max geschwindigkeit teilen, dann mal die neue Geschwindigkeit
    // -> somit haben wir die geschwindigkeit bezogen auf Zählschritte des ARR
    uint32_t duty =
        ((uint32_t)speed * (TIM3->ARR + 1)) / 0xFFFF;

    // Richtung setzen
    if(direction == 0x0F) {
        // Vorwärts
        GPIOC->BSRR = (1 << (9 + 16)); // PC9 LOW
    }
    else if(direction == 0x00) {
        // Rückwärts
        GPIOC->BSRR = (1 << 9); // PC9 HIGH
    }
    else {
        motor_stop();
        return;
    }

    // PWM setzen
    TIM3->CCR1 = duty; 
}

// Motor stoppen Funktion
void motor_stop(void){
    TIM3->CCR1 = 0; // Dutycycle 0
    GPIOC->BSRR = (1 << (9 + 16)); // PC9 LOW
}