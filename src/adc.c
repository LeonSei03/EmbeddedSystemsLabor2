#include "protokoll.h"
#include "devices.h"
#include "fifo.h"
#include <stm32f0xx.h>
#include "shared.h"


// Funktion um Timer für den ADC zu intialisieren
void timer_adc_init(void) {
    // aus Bsp "adc-periodic-sampling"
    RCC->APB2ENR |= RCC_APB2ENR_TIM15EN; // Clock für TIM15 auf APB2 aktivierem

    TIM15->CR1 &= ~(0b1 << 0); // Timer stoppen vor wir ihn konfigurieren

    TIM15->PSC = 48 - 1; // Prescaler: 48MHz/48 = 1MHz Timer-Takt
    TIM15->ARR = 1000 - 1; // ARR zählen damit 1000 Takte, dh. 1ms Periode 

    TIM15->CR1 |= (0b1 << 7); // ARR-Preload aktivieren: ARR-Änderungen werden sauber beim Update übernommen
    TIM15->CR1 |= (0b1 << 2); // Nur echte Überläufe/Unterläufe erzeugen Update-Events

    TIM15->EGR |= (0b1 << 0); // Update-Event erzeugen, damit PSC und ARR sofort übernommen werden

    TIM15->CR2 |= 0x2 << 4; // TRGO auf Update-Event setzen: TIM15 triggert damit den ADC periodisch
    TIM15->SR &= ~(0b1 << 0); // Update Flag löschen
    TIM15->EGR |= (0b1 << 0);                    // Generate an update event again to apply all changes
    TIM15->CR1 |= (0b1 << 0); // Timer starten

    DBGMCU->APB2FZ |= (0b1 << 16); // Timer beim Degugging anhalten

    NVIC_EnableIRQ(TIM15_IRQn);
    NVIC_SetPriority(TIM15_IRQn, 10);

}

// ADC Init
void init_adc(void){ 

    RCC->APB2ENR |= RCC_APB2ENR_ADCEN; // Clock für ADC1  

    // PIN den wir messen wollen
    // PB0 auf Analog-Modus
    RCC->AHBENR |= RCC_AHBENR_GPIOBEN;
    GPIOB->MODER |= (0b11 << 2*0); // PB0 = Pin 0

    // ADC ConfigRegister zurücksetzen
    ADC1->CFGR1 = 0x00000000;
    ADC1->CFGR2 = 0x00000000;

    ADC1->CFGR1 &= ~ADC_CFGR1_RES; // 12Bit auflösung, Ergebnisbereich 0-4095-> nohcmal nachlesen
    ADC1->CFGR2 &= ~ADC_CFGR2_CKMODE;     // ADC Clock Mode auf Standard setzen

    ADC1->CHSELR |= ADC_CHSELR_CHSEL8; // ADC Channel 8 auswählen: PB0 = ADC_IN8
    ADC1->CFGR1  &= ~ADC_CFGR1_CONT; //Continuos Mode deaktivieren, Messung startet also durch Trigger
    ADC1->CFGR1  |= ADC_CFGR1_SCANDIR; // Scanrichtung, eig nicht so wichtig für uns?
    ADC1->CFGR1 |= ADC_CFGR1_EXTEN_0 | ADC_CFGR1_EXTSEL_2; // S.268
    // ADC_CFGR1_EXTEN_0 -> starte messung wenn externe Flanke reinkommt
    // ADC_CFGR1_EXTSEL_2 -> sagt die externe Quelle ist TIM15 TRGO, das ist TRG4, deswegen die 100 shiften

    ADC1->SMPR   |= ADC_SMPR_SMP_0; // Sampling Time setzen, also wie lange adc den Eingang abtastet
    ADC1->IER = ADC_IER_EOCIE | ADC_IER_EOSEQIE | ADC_IER_OVRIE;
    // ADC Interrupts aktivieren:
    // EOCIE   = Conversion fertig
    // EOSEQIE = Sequenz fertig
    // OVRIE   = Overrun Fehler

    // falls ADC Ready Flag noch gesetzt ist -> löschen
    if ((ADC1->ISR & ADC_ISR_ADRDY) != 0){   
        ADC1->ISR |= ADC_ISR_ADRDY; 
    }

    // ADC einschalten
    ADC1->CR |= ADC_CR_ADEN; 

    // Warten bis ADC bereit ist
    while ((ADC1->ISR & ADC_ISR_ADRDY) == 0){
    }

    // ADC starten, ADC wartet dann auf TRGO zum messen 
    ADC1->CR |= ADC_CR_ADSTART;
    
    // ADC im NVIC aktivieren
    NVIC_EnableIRQ(ADC1_COMP_IRQn);
    NVIC_SetPriority(ADC1_COMP_IRQn, 0);
}
