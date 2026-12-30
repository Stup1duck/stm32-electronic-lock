#include "keypad.h"
#include "main.h"
#include "config.h"

#if KEYPAD_CALIBRATE
#include "leds.h"
#include "log.h"
#include "display.h"
#include <stdio.h>
#endif

/* У CubeMX мітки: KEY_ROW0..3 (виходи, початково HIGH) та KEY_COL0..3 (входи з Pull-up).
   Якщо в клавіатурі більше рядків/стовпців - збільште KEYPAD_ROWS/COLS і додайте
   рядки в таблиці rows[]/cols[]/keymap[][].                                          */
#define KEYPAD_ROWS  4
#define KEYPAD_COLS  4

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} KeyPin;

static const KeyPin rows[KEYPAD_ROWS] = {
    { KEY_ROW0_GPIO_Port, KEY_ROW0_Pin },
    { KEY_ROW1_GPIO_Port, KEY_ROW1_Pin },
    { KEY_ROW2_GPIO_Port, KEY_ROW2_Pin },
    { KEY_ROW3_GPIO_Port, KEY_ROW3_Pin },
};

static const KeyPin cols[KEYPAD_COLS] = {
    { KEY_COL0_GPIO_Port, KEY_COL0_Pin },
    { KEY_COL1_GPIO_Port, KEY_COL1_Pin },
    { KEY_COL2_GPIO_Port, KEY_COL2_Pin },
    { KEY_COL3_GPIO_Port, KEY_COL3_Pin },
};

/* Розкладка мембранної клавіатури 4x4 (як надруковано на плівці).
   У програмі: '*' = стерти введене, '#' = підтвердити, 0-9 та A-D = символи пароля.
   Якщо після підключення клавіші не ті - перевірте проводи через KEYPAD_CALIBRATE. */
static const char keymap[KEYPAD_ROWS][KEYPAD_COLS] = {
    { '1', '2', '3', 'A' },
    { '4', '5', '6', 'B' },
    { '7', '8', '9', 'C' },
    { '*', '0', '#', 'D' },
};

static int16_t  cand = -1, stable = -1;
static uint32_t cand_since;
static char     pending;

static void settle(void)
{
    for (volatile uint32_t i = 0; i < 100; i++) { __NOP(); }   /* кілька мкс на встановлення рівнів */
}

/* Повертає індекс (рядок*COLS + стовпець) єдиної натиснутої клавіші, інакше -1.
   Одночасне натискання кількох клавіш ігнорується (захист від "привидів"). */
static int16_t scan(void)
{
    int16_t found = -1;
    uint8_t count = 0;

    for (uint8_t r = 0; r < KEYPAD_ROWS; r++) {
        HAL_GPIO_WritePin(rows[r].port, rows[r].pin, GPIO_PIN_RESET);
        settle();
        for (uint8_t c = 0; c < KEYPAD_COLS; c++) {
            if (HAL_GPIO_ReadPin(cols[c].port, cols[c].pin) == GPIO_PIN_RESET) {
                found = (int16_t)(r * KEYPAD_COLS + c);
                count++;
            }
        }
        HAL_GPIO_WritePin(rows[r].port, rows[r].pin, GPIO_PIN_SET);
    }
    return (count == 1) ? found : (int16_t)-1;
}

void Keypad_Init(void)
{
    for (uint8_t r = 0; r < KEYPAD_ROWS; r++) {
        HAL_GPIO_WritePin(rows[r].port, rows[r].pin, GPIO_PIN_SET);
    }
    cand = stable = -1;
    pending = 0;
}

void Keypad_Update(void)
{
    uint32_t now = HAL_GetTick();
    int16_t k = scan();

    if (k != cand) {
        cand = k;
        cand_since = now;
    } else if (cand != stable && (now - cand_since) >= DEBOUNCE_MS) {
        stable = cand;
        if (stable >= 0) {
            pending = keymap[stable / KEYPAD_COLS][stable % KEYPAD_COLS];
        }
    }
}

char Keypad_GetKey(void)
{
    char k = pending;
    pending = 0;
    return k;
}

#if KEYPAD_CALIBRATE
/* Калібрування: поки клавіша натиснута, на LCD виводиться її рядок і стовпець (0..),
   а LED1-LED2 / LED3-LED4 показують ті самі номери у двійковому вигляді. */
void Keypad_CalibrationShow(void)
{
    static int16_t shown = -3;
    if (stable >= 0) {
        uint8_t r = (uint8_t)(stable / KEYPAD_COLS), c = (uint8_t)(stable % KEYPAD_COLS);
        Leds_SetMask((uint8_t)((r & 3u) | ((c & 3u) << 2)));
        if (shown != stable) {
            char l2[17];
            shown = stable;
            snprintf(l2, sizeof(l2), "Row %u  Col %u", (unsigned)r, (unsigned)c);
            Display_Show("KEY CALIBRATION", l2);
            LOG("row=%u col=%u\r\n", r, c);
        }
    } else if (shown != -2) {
        shown = -2;
        Leds_SetMask(0);
        Display_Show("KEY CALIBRATION", "Press any key");
    }
}
#endif
