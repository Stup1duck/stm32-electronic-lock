#ifndef LOG_H
#define LOG_H

#include "config.h"

#if LOG_ENABLE
#include "main.h"
#include <stdio.h>
#include <stdarg.h>

extern UART_HandleTypeDef LOG_UART;

/* Короткий блокуючий вивід (до ~15 мс на рядок). Викликається лише при зміні
   станів, а не під час запису ритму, щоб не спотворювати вимірювання часу.  */
static inline void Log_Write(const char *fmt, ...)
{
    char buf[192];   /* кирилиця займає 2 байти на символ */
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof(buf) - 1) n = (int)sizeof(buf) - 1;
    HAL_UART_Transmit(&LOG_UART, (uint8_t *)buf, (uint16_t)n, 30);
}
#define LOG(...) Log_Write(__VA_ARGS__)
#else
#define LOG(...) ((void)0)
#endif

#endif /* LOG_H */
