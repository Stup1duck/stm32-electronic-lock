#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>
#include <stdbool.h>

void    Buttons_Init(void);                    /* запам'ятати стан "у спокої" (кнопки не натиснуті!) */
void    Buttons_Update(void);                  /* антидребезг, викликати в кожній ітерації           */
uint8_t Buttons_PopSwt(void);                  /* 1..5 = нове натискання SWT1..SWT5, 0 = немає       */
bool    Buttons_PopUser(uint32_t *edge_time);  /* нове натискання синьої кнопки + мітка часу фронту  */
bool    Buttons_UserDown(void);                /* синя кнопка зараз утримується                      */
bool    Buttons_UserHeld(uint32_t ms);         /* синя кнопка утримується не менше ms мс             */

#endif
