#ifndef PROTOKOLL_H
#define PROTOKOLL_H

#include <stm32f0xx.h>

void protocol_run(void);
void crc_init(void);

typedef enum{
    WAIT_FOR_START,
    PARSE_ID,
    PARSE_LENGTH,
    PARSE_DATA,
    PARSE_CRC,
    PARSE_END
} State_t;

#endif