#ifndef DEVICES_H
#define DEVICES_H

#include <stm32f0xx.h>

// Header für die Led und Motoren ansteuerung
void devices_init(void);

void set_red_led(uint8_t led_state);
void set_green_led(uint8_t led_state);
void set_blue_led(uint8_t led_state);

void motor_init(void);
void set_motor(uint8_t direction, uint16_t speed);
void motor_stop(void);

#endif