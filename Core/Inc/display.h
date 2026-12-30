#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

/* Символьний дисплей WH1602 (16x2), 4-бітний режим. Драйвер швидкий (~1 мс на
   рядок) і не використовує HAL_Delay, тому не заважає опитуванню кнопок і ритму. */

void Display_Init(void);                                     /* ініціалізація LCD (~70 мс, один раз)            */
void Display_Show(const char *line1, const char *line2);     /* показати екран; перемальовує лише змінені рядки */
void Display_Notice(const char *line1, const char *line2, uint32_t ms); /* тимчасове повідомлення, потім повертається екран */
void Display_Update(void);                                   /* викликати в кожній ітерації main               */

#endif
