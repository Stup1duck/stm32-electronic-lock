#include "buzzer.h"
#include "main.h"

/* Пасивний п'єзо на TIM3_CH3. Лічильник тактується 1 МГц (PSC = 83),
   тому для частоти F: ARR = 1 000 000 / F - 1, CCR = (ARR + 1) / 2 (скважність 50 %). */
extern TIM_HandleTypeDef htim3;
#define BUZZ_TIM      (&htim3)
#define BUZZ_CHANNEL  TIM_CHANNEL_3

typedef enum { BZ_IDLE, BZ_MELODY, BZ_SIREN } BzMode;

static BzMode       mode = BZ_IDLE;
static const Note  *seq;
static uint8_t      seq_len, idx;
static uint32_t     note_end;
static uint8_t      siren_high;
static Note         single_note;

static void set_freq(uint16_t f)
{
    if (f == 0) {                                   /* пауза: ШІМ з нульовою скважністю = тиша */
        __HAL_TIM_SET_COMPARE(BUZZ_TIM, BUZZ_CHANNEL, 0);
        return;
    }
    uint32_t arr = 1000000UL / f - 1UL;
    __HAL_TIM_SET_AUTORELOAD(BUZZ_TIM, arr);
    __HAL_TIM_SET_COMPARE(BUZZ_TIM, BUZZ_CHANNEL, (arr + 1UL) / 2UL);
    __HAL_TIM_SET_COUNTER(BUZZ_TIM, 0);             /* щоб не чекати завершення довгого попереднього періоду */
}

void Buzzer_Init(void)
{
    HAL_TIM_PWM_Start(BUZZ_TIM, BUZZ_CHANNEL);
    set_freq(0);
    mode = BZ_IDLE;
}

void Buzzer_Stop(void)
{
    mode = BZ_IDLE;
    set_freq(0);
}

void Buzzer_Play(const Note *s, uint8_t len)
{
    if (len == 0) { Buzzer_Stop(); return; }
    seq = s;
    seq_len = len;
    idx = 0;
    mode = BZ_MELODY;
    set_freq(seq[0].freq);
    note_end = HAL_GetTick() + seq[0].ms;
}

void Buzzer_Beep(uint16_t freq, uint16_t ms)
{
    single_note.freq = freq;
    single_note.ms = ms;
    Buzzer_Play(&single_note, 1);
}

void Buzzer_Siren(bool on)
{
    if (!on) { Buzzer_Stop(); return; }
    mode = BZ_SIREN;
    siren_high = 0;
    set_freq(400);
    note_end = HAL_GetTick() + 300;
}

bool Buzzer_IsBusy(void)
{
    return mode != BZ_IDLE;
}

void Buzzer_Update(void)
{
    if (mode == BZ_IDLE) return;

    uint32_t now = HAL_GetTick();
    if ((int32_t)(now - note_end) < 0) return;

    if (mode == BZ_SIREN) {
        siren_high ^= 1u;
        set_freq(siren_high ? 800 : 400);
        note_end = now + 300;
        return;
    }

    if (++idx >= seq_len) {
        Buzzer_Stop();
        return;
    }
    set_freq(seq[idx].freq);
    note_end = now + seq[idx].ms;
}
