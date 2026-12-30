#include "leds.h"
#include "main.h"

/* У CubeMX світлодіодам PD12..PD15 потрібно дати мітки LED1..LED4 */
static const struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} leds[4] = {
    { LED1_GPIO_Port, LED1_Pin },
    { LED2_GPIO_Port, LED2_Pin },
    { LED3_GPIO_Port, LED3_Pin },
    { LED4_GPIO_Port, LED4_Pin },
};

typedef enum { EFF_NONE, EFF_BLINK, EFF_WAVE } Effect;

static const uint8_t wave[] = { 0x01, 0x02, 0x04, 0x08, 0x04, 0x02 };
#define WAVE_LEN   (sizeof(wave) / sizeof(wave[0]))

static Effect   eff = EFF_NONE;
static uint8_t  phase, phases, final_mask;
static uint32_t next_t, period;

void Leds_SetMask(uint8_t mask)
{
    for (uint8_t i = 0; i < 4; i++) {
        HAL_GPIO_WritePin(leds[i].port, leds[i].pin,
                          ((mask >> i) & 1u) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

static void start(Effect e, uint8_t ph, uint32_t per, uint8_t fin)
{
    eff = e;
    phase = 0;
    phases = ph;
    period = per;
    final_mask = fin;
    next_t = HAL_GetTick();
}

void Leds_BlinkAll(uint8_t times, uint32_t half_period_ms, uint8_t fin)
{
    start(EFF_BLINK, (uint8_t)(times * 2u), half_period_ms, fin);   /* вкл/викл на кожну фазу */
}

void Leds_Wave(uint8_t fin)
{
    start(EFF_WAVE, (uint8_t)(WAVE_LEN * 2u), 100, fin);            /* два проходи по 100 мс/крок */
}

bool Leds_IsBusy(void)
{
    return eff != EFF_NONE;
}

void Leds_Update(void)
{
    if (eff == EFF_NONE) return;

    uint32_t now = HAL_GetTick();
    if ((int32_t)(now - next_t) < 0) return;

    if (phase >= phases) {
        eff = EFF_NONE;
        Leds_SetMask(final_mask);
        return;
    }

    if (eff == EFF_BLINK) Leds_SetMask((phase % 2u == 0u) ? 0x0F : 0x00);
    else                  Leds_SetMask(wave[phase % WAVE_LEN]);

    phase++;
    next_t = now + period;
}
