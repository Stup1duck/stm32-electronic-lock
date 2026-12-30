#ifndef KEYPAD_H
#define KEYPAD_H

#include "config.h"

void Keypad_Init(void);
void Keypad_Update(void);   /* сканування + антидребезг, викликати в кожній ітерації */
char Keypad_GetKey(void);   /* повертає символ нової натиснутої клавіші або 0          */

#if KEYPAD_CALIBRATE
void Keypad_CalibrationShow(void);
#endif

#endif
