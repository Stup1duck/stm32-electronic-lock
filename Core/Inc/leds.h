#ifndef LEDS_H
#define LEDS_H

#include <stdint.h>
#include <stdbool.h>

void Leds_SetMask(uint8_t mask);   /* bit0 = LED1 ... bit3 = LED4 */
void Leds_BlinkAll(uint8_t times, uint32_t half_period_ms, uint8_t final_mask);
void Leds_Wave(uint8_t final_mask);/* "біжуча хвиля", після неї - final_mask */
void Leds_Update(void);
bool Leds_IsBusy(void);

#endif
