#include "buttons.h"
#include "config.h"
#include "main.h"

/* У CubeMX мітки пінів: SWT1..SWT5 та USER_BTN (PA0) */
#define BTN_COUNT  6
#define BTN_USER   5

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
    GPIO_PinState idle;        /* рівень, коли кнопка НЕ натиснута (визначається на старті) */
    uint8_t       raw;         /* поточне "сире" значення (1 = натиснута)                   */
    uint8_t       stable;      /* стабільний (після антидребезгу) стан                      */
    uint8_t       evt;         /* прапорець події "натиснуто"                               */
    uint32_t      raw_since;   /* момент останньої зміни "сирого" значення = час фронту     */
    uint32_t      evt_time;    /* мітка часу натискання                                     */
    uint32_t      down_since;  /* момент початку утримання                                  */
} Btn;

static Btn btns[BTN_COUNT] = {
    { .port = SWT1_GPIO_Port,     .pin = SWT1_Pin     },
    { .port = SWT2_GPIO_Port,     .pin = SWT2_Pin     },
    { .port = SWT3_GPIO_Port,     .pin = SWT3_Pin     },
    { .port = SWT4_GPIO_Port,     .pin = SWT4_Pin     },
    { .port = SWT5_GPIO_Port,     .pin = SWT5_Pin     },
    { .port = USER_BTN_GPIO_Port, .pin = USER_BTN_Pin },
};

void Buttons_Init(void)
{
    /* Полярність кнопок невідома заздалегідь, тому "натиснута" = рівень, що
       відрізняється від рівня при старті. Не тримайте кнопки під час ввімкнення! */
    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        btns[i].idle = HAL_GPIO_ReadPin(btns[i].port, btns[i].pin);
        btns[i].raw = btns[i].stable = 0;
        btns[i].evt = 0;
        btns[i].raw_since = HAL_GetTick();
    }
}

void Buttons_Update(void)
{
    uint32_t now = HAL_GetTick();
    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        Btn *b = &btns[i];
        uint8_t raw = (HAL_GPIO_ReadPin(b->port, b->pin) != b->idle) ? 1u : 0u;

        if (raw != b->raw) {
            b->raw = raw;
            b->raw_since = now;                       /* змінилось - запускаємо відлік */
        } else if (raw != b->stable && (now - b->raw_since) >= DEBOUNCE_MS) {
            b->stable = raw;
            if (raw) {
                b->evt = 1;
                b->evt_time = b->raw_since;           /* час самого фронту, а не кінця антидребезгу */
                b->down_since = b->raw_since;
            }
        }
    }
}

uint8_t Buttons_PopSwt(void)
{
    for (uint8_t i = 0; i < BTN_USER; i++) {
        if (btns[i].evt) {
            btns[i].evt = 0;
            return (uint8_t)(i + 1u);
        }
    }
    return 0;
}

bool Buttons_PopUser(uint32_t *edge_time)
{
    if (!btns[BTN_USER].evt) return false;
    btns[BTN_USER].evt = 0;
    if (edge_time) *edge_time = btns[BTN_USER].evt_time;
    return true;
}

bool Buttons_UserDown(void)
{
    return btns[BTN_USER].stable != 0;
}

bool Buttons_UserHeld(uint32_t ms)
{
    return btns[BTN_USER].stable && (HAL_GetTick() - btns[BTN_USER].down_since) >= ms;
}
