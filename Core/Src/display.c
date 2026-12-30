#include "display.h"
#include "main.h"
#include <string.h>
#include <stdbool.h>

/* У CubeMX виводи дисплея PE7, PE10..PE15 налаштовуються як GPIO_Output з мітками:
   DISP_RS, DISP_RW, DISP_ENA, DISP_DB4, DISP_DB5, DISP_DB6, DISP_DB7.
   Дисплей має лише латинські символи, тому всі тексти англійською.            */

#define LCD_COLS  16

#ifdef HOST_SIM
void sim_lcd_write(uint8_t v, int rs);      /* емулятор дисплея для тестів на комп'ютері */
#endif

/* ---------- низький рівень ---------- */

static void delay_us(uint32_t us)
{
#ifndef HOST_SIM
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000u);
    while ((DWT->CYCCNT - start) < ticks) { }
#else
    (void)us;
#endif
}

#ifndef HOST_SIM
static void lcd_pin(GPIO_TypeDef *port, uint16_t pin, uint8_t v)
{
    HAL_GPIO_WritePin(port, pin, v ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void lcd_nibble(uint8_t n)
{
    lcd_pin(DISP_DB4_GPIO_Port, DISP_DB4_Pin, n & 0x01);
    lcd_pin(DISP_DB5_GPIO_Port, DISP_DB5_Pin, n & 0x02);
    lcd_pin(DISP_DB6_GPIO_Port, DISP_DB6_Pin, n & 0x04);
    lcd_pin(DISP_DB7_GPIO_Port, DISP_DB7_Pin, n & 0x08);
    lcd_pin(DISP_ENA_GPIO_Port, DISP_ENA_Pin, 1);     /* імпульс E (потрібно >= 0.45 мкс) */
    delay_us(2);
    lcd_pin(DISP_ENA_GPIO_Port, DISP_ENA_Pin, 0);
    delay_us(2);
}
#endif

/* rs = 0 команда, rs = 1 дані. Виконання команди ~37 мкс, беремо з запасом. */
static void lcd_write(uint8_t v, uint8_t rs)
{
#ifdef HOST_SIM
    sim_lcd_write(v, rs);
#else
    lcd_pin(DISP_RS_GPIO_Port, DISP_RS_Pin, rs);
    lcd_pin(DISP_RW_GPIO_Port, DISP_RW_Pin, 0);       /* RW = 0: лише запис */
    lcd_nibble((uint8_t)(v >> 4));
    lcd_nibble((uint8_t)(v & 0x0F));
    delay_us(50);
#endif
}

static void lcd_clear(void)
{
    lcd_write(0x01, 0);
    delay_us(2000);                                   /* очищення триває ~1.5 мс */
}

/* ---------- кеш екрана: пишемо тільки те, що змінилось ---------- */

static char     shown[2][LCD_COLS];
static char     want[2][LCD_COLS];
static char     note[2][LCD_COLS];
static bool     note_active;
static uint32_t note_until;

static void pad(char dst[LCD_COLS], const char *s)
{
    size_t i = 0;
    while (s && s[i] && i < LCD_COLS) { dst[i] = s[i]; i++; }
    while (i < LCD_COLS) dst[i++] = ' ';
}

static void draw(char buf[2][LCD_COLS])
{
    for (uint8_t row = 0; row < 2; row++) {
        if (memcmp(shown[row], buf[row], LCD_COLS) == 0) continue;
        lcd_write((uint8_t)(0x80 | (row ? 0x40 : 0x00)), 0);   /* адреса початку рядка */
        for (uint8_t c = 0; c < LCD_COLS; c++) lcd_write((uint8_t)buf[row][c], 1);
        memcpy(shown[row], buf[row], LCD_COLS);
    }
}

/* ---------- публічний інтерфейс ---------- */

void Display_Init(void)
{
#ifndef HOST_SIM
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;   /* лічильник тактів для затримок у мкс */
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    HAL_Delay(50);                                    /* стабілізація живлення LCD */
    lcd_pin(DISP_RS_GPIO_Port,  DISP_RS_Pin,  0);
    lcd_pin(DISP_RW_GPIO_Port,  DISP_RW_Pin,  0);
    lcd_pin(DISP_ENA_GPIO_Port, DISP_ENA_Pin, 0);

    lcd_nibble(0x03); HAL_Delay(5);                   /* стандартна послідовність HD44780 */
    lcd_nibble(0x03); delay_us(150);
    lcd_nibble(0x03); delay_us(150);
    lcd_nibble(0x02); delay_us(150);                  /* перехід у 4-бітний режим */
#endif
    lcd_write(0x28, 0);                               /* 4 біти, 2 рядки, шрифт 5x8 */
    lcd_write(0x0C, 0);                               /* дисплей увімкнено, курсор вимкнено */
    lcd_write(0x06, 0);                               /* курсор рухається вправо */
    lcd_clear();

    memset(shown, ' ', sizeof(shown));
    memset(want, ' ', sizeof(want));
    note_active = false;
}

void Display_Show(const char *line1, const char *line2)
{
    pad(want[0], line1);
    pad(want[1], line2);
    note_active = false;
    draw(want);
}

void Display_Notice(const char *line1, const char *line2, uint32_t ms)
{
    pad(note[0], line1);
    pad(note[1], line2);
    note_active = true;
    note_until = HAL_GetTick() + ms;
    draw(note);
}

void Display_Update(void)
{
    if (note_active && (int32_t)(HAL_GetTick() - note_until) >= 0) {
        note_active = false;
        draw(want);                                   /* повертаємо основний екран */
    }
}
