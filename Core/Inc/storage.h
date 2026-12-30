#ifndef STORAGE_H
#define STORAGE_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"

/* Усе, що зберігається у Flash. PIN та послідовність SWT - лише у вигляді
   солених хешів SHA-256. Ритм зберігається як вектор чисел (нечіткий збіг
   неможливий для хешу). Розмір структури кратний 4 (запис словами). */
typedef struct {
    uint32_t magic;                     /* ознака валідних даних                   */
    uint32_t enroll_counter;            /* лічильник змін пароля (входить у сіль)  */
    uint8_t  salt[16];                  /* сіль: UID чипа (12 Б) + лічильник (4 Б) */
    uint8_t  pin_hash[32];              /* SHA-256 від PIN калькулятора            */
    uint8_t  swt_hash[32];              /* SHA-256 від послідовності SWT           */
    float    rhythm[RHYTHM_INTERVALS];  /* нормалізований еталон ритму             */
    uint32_t checksum;                  /* контроль цілісності запису              */
} Credentials;

void         Storage_Load(void);        /* Flash -> RAM; якщо порожньо/пошкоджено - значення за замовчуванням */
Credentials *Storage_Get(void);         /* доступ до еталона ритму                                           */

bool Storage_VerifyPin(const char *pin, uint8_t len);
bool Storage_VerifySwt(const uint8_t seq[SWT_SEQ_LEN]);

/* Задати новий пароль: хешує PIN і SWT з новою сіллю, записує все у Flash.
   Повертає false, якщо запис у Flash не вдався (тоді пароль діє до перезавантаження). */
bool Storage_SetCredentials(const char *pin, uint8_t len,
                            const uint8_t seq[SWT_SEQ_LEN],
                            const float rhythm[RHYTHM_INTERVALS]);

void Storage_RhythmAdapted(void);       /* повідомити, що еталон ритму оновлено в RAM         */
bool Storage_SaveDue(void);             /* true, якщо наступний SaveIfDue справді писатиме у Flash */
void Storage_SaveIfDue(void);           /* записати у Flash, якщо накопичилось ADAPT_SAVE_EVERY */

#endif
