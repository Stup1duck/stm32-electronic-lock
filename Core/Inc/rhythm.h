#ifndef RHYTHM_H
#define RHYTHM_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"

typedef enum {
    RH_WAITING,     /* чекаємо перший удар                         */
    RH_RECORDING,   /* запис триває                                */
    RH_COMPLETE,    /* записано RHYTHM_TAPS ударів                 */
    RH_INCOMPLETE   /* пауза між ударами перевищила тайм-аут       */
} RhythmStatus;

void         Rhythm_Begin(void);
void         Rhythm_OnTap(uint32_t t_ms);
uint8_t      Rhythm_Count(void);          /* скільки ударів уже записано */
RhythmStatus Rhythm_Update(uint32_t now_ms);
bool         Rhythm_GetNormalized(float out[RHYTHM_INTERVALS]);
float        Rhythm_Error(const float in[RHYTHM_INTERVALS], const float ref[RHYTHM_INTERVALS]);
void         Rhythm_Adapt(float ref[RHYTHM_INTERVALS], const float in[RHYTHM_INTERVALS]);

#endif
