#include "rhythm.h"
#include "config.h"

static uint32_t     taps[RHYTHM_TAPS];
static uint8_t      count;
static RhythmStatus status = RH_WAITING;

void Rhythm_Begin(void)
{
    count = 0;
    status = RH_WAITING;
}

void Rhythm_OnTap(uint32_t t_ms)
{
    if (status == RH_COMPLETE || status == RH_INCOMPLETE) return;
    taps[count++] = t_ms;
    status = (count >= RHYTHM_TAPS) ? RH_COMPLETE : RH_RECORDING;
}

uint8_t Rhythm_Count(void)
{
    return count;
}

RhythmStatus Rhythm_Update(uint32_t now_ms)
{
    /* запас DEBOUNCE_MS: мітка удару - це час фронту, а подія приходить із запізненням */
    if (status == RH_RECORDING &&
        (now_ms - taps[count - 1]) > (RHYTHM_TAP_TIMEOUT_MS + DEBOUNCE_MS)) {
        status = RH_INCOMPLETE;
    }
    return status;
}

/* Нормалізація: T_norm[i] = t_i / сума(t_1..t_n). Загальний темп не має значення. */
bool Rhythm_GetNormalized(float out[RHYTHM_INTERVALS])
{
    if (count < RHYTHM_TAPS) return false;
    uint32_t total = taps[RHYTHM_TAPS - 1] - taps[0];
    if (total == 0) return false;
    for (uint8_t i = 0; i < RHYTHM_INTERVALS; i++) {
        out[i] = (float)(taps[i + 1] - taps[i]) / (float)total;
    }
    return true;
}

/* Нечіткий збіг: Error = (1/N) * сума(|in - ref| / ref) */
float Rhythm_Error(const float in[RHYTHM_INTERVALS], const float ref[RHYTHM_INTERVALS])
{
    float sum = 0.0f;
    for (uint8_t i = 0; i < RHYTHM_INTERVALS; i++) {
        float r = ref[i];
        if (r < 0.001f) r = 0.001f;
        float d = in[i] - ref[i];
        if (d < 0.0f) d = -d;
        sum += d / r;
    }
    return sum / (float)RHYTHM_INTERVALS;
}

/* Адаптивне навчання (експоненційне ковзне середнє): ref = 0.85*ref + 0.15*in */
void Rhythm_Adapt(float ref[RHYTHM_INTERVALS], const float in[RHYTHM_INTERVALS])
{
    for (uint8_t i = 0; i < RHYTHM_INTERVALS; i++) {
        ref[i] = RHYTHM_OLD_WEIGHT * ref[i] + (1.0f - RHYTHM_OLD_WEIGHT) * in[i];
    }
}
