
#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

/* Initialize Timer2 and start the clock. */
void Clock_Init(void);

/* Timer2 interrupt handler. */
void Timer2_ISR(void) __interrupt (5);

/* Clock menu operations. */
void Clock_Menu(void);
void Clock_Start(void);
void Clock_Stop(void);
void Clock_Reset(void);

/* Read the current time. */
void Clock_GetTime(uint8_t *minutes,
                   uint8_t *seconds,
                   uint8_t *tenths);

#endif
