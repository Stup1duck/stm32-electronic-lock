#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include <stdbool.h>

/* Одна нота: частота в Гц (0 = пауза) і тривалість у мс */
typedef struct {
    uint16_t freq;
    uint16_t ms;
} Note;

void Buzzer_Init(void);                         /* запуск ШІМ на TIM3_CH3, тиша       */
void Buzzer_Update(void);                       /* викликати в кожній ітерації main   */
void Buzzer_Play(const Note *seq, uint8_t len); /* неблокуюче відтворення послідовності */
void Buzzer_Beep(uint16_t freq, uint16_t ms);   /* один сигнал                         */
void Buzzer_Siren(bool on);                     /* сирена 400/800 Гц кожні 300 мс      */
void Buzzer_Stop(void);
bool Buzzer_IsBusy(void);

#endif
