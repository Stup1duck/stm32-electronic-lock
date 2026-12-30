#include "lock_fsm.h"
#include "config.h"
#include "keypad.h"
#include "buttons.h"
#include "buzzer.h"
#include "leds.h"
#include "rhythm.h"
#include "storage.h"
#include "log.h"
#include "display.h"
#include "main.h"
#include <string.h>
#include <stdio.h>

/* ========================================================================== */
/*  Стани автомата                                                            */
/* ========================================================================== */
typedef enum {
    STATE_STAGE1_KEYPAD,    /* етап 1: PIN на калькуляторі                    */
    STATE_STAGE2_SWT,       /* етап 2: послідовність кнопок SWT1..SWT5        */
    STATE_STAGE3_RHYTHM,    /* етап 3: ритм синьої кнопки                     */
    STATE_ERROR,            /* помилка: сигнал, блимання, лічильник спроб     */
    STATE_LOCKED_OUT,       /* штрафне блокування                             */
    STATE_GRANTED,          /* доступ надано                                  */
    STATE_ENROLL_PIN,       /* зміна пароля, крок 1: новий PIN                */
    STATE_ENROLL_SWT,       /* зміна пароля, крок 2: нова послідовність SWT   */
    STATE_ENROLL_RHYTHM,    /* зміна пароля, крок 3: новий ритм               */
    STATE_ENROLL_DONE       /* новий пароль збережено                         */
} LockState;

/* ========================================================================== */
/*  Звукові послідовності {частота Гц, тривалість мс}                         */
/* ========================================================================== */
static const Note MEL_OK1[]   = { {1000, 100} };
static const Note MEL_OK2[]   = { {1200, 100}, {0, 80}, {1200, 100} };
static const Note MEL_ERR[]   = { {250, 250}, {0, 100}, {250, 250} };
static const Note MEL_GRANT[] = { {523, 150}, {659, 150}, {784, 150}, {988, 150}, {1047, 300} };
static const Note MEL_LONG[]  = { {1000, 600} };
static const Note MEL_DENY[]  = { {300, 150} };

#define PLAY(m)  Buzzer_Play((m), (uint8_t)(sizeof(m) / sizeof((m)[0])))

/* ========================================================================== */
/*  Змінні стану                                                              */
/* ========================================================================== */
static LockState state;
static uint32_t  t_enter, t_activity;
static uint8_t   fail_count;
static uint32_t  unlocked_until;        /* до цього часу дозволена зміна пароля */
static uint32_t  locked_until;
static bool      hold_latch;            /* щоб одне утримання не спрацювало двічі */

static char      key_buf[PIN_MAX_LEN + 1];
static uint8_t   key_len;
static uint8_t   swt_buf[SWT_SEQ_LEN];
static uint8_t   swt_len;

static bool      enroll_confirm;        /* false = перше введення, true = повтор для підтвердження */
static char      new_pin[PIN_MAX_LEN + 1];
static uint8_t   new_pin_len;
static uint8_t   new_swt[SWT_SEQ_LEN];
static float     new_rhythm[RHYTHM_INTERVALS];

static void enter_state(LockState s);

/* ========================================================================== */
/*  Екран LCD (16x2, лише латиниця)                                           */
/* ========================================================================== */
static bool        ui_dirty;                 /* потрібно перемалювати екран            */
static bool        enroll_flash_ok = true;
static const char *pend_l1, *pend_l2;        /* відкладене тимчасове повідомлення      */
static uint32_t    pend_ms;

/* Тимчасове повідомлення (рядки-літерали!). Показується після перемалювання екрана. */
static void post_notice(const char *l1, const char *l2, uint32_t ms)
{
    pend_l1 = l1;
    pend_l2 = l2;
    pend_ms = ms;
    ui_dirty = true;
}

static void put(char *buf, uint8_t col, const char *txt)
{
    while (*txt && col < 16) buf[col++] = *txt++;
}

static void blank(char l[17])
{
    memset(l, ' ', 16);
    l[16] = '\0';
}

static void stars_line(char l2[17], uint8_t n)           /* введені символи PIN маскуються */
{
    blank(l2);
    for (uint8_t i = 0; i < n && i < 16; i++) l2[i] = '*';
}

static void progress_line(char l2[17], uint8_t done)     /* "**---" для послідовності SWT */
{
    blank(l2);
    for (uint8_t i = 0; i < SWT_SEQ_LEN && i < 16; i++) l2[i] = (i < done) ? '*' : '-';
}

static void taps_line(char l2[17])
{
    blank(l2);
    uint8_t n = Rhythm_Count();
    if (n == 0) {
        put(l2, 0, "Tap blue button");
    } else {
        char t[16];
        snprintf(t, sizeof(t), "Taps: %u/%u", (unsigned)n, (unsigned)RHYTHM_TAPS);
        put(l2, 0, t);
    }
}

static void fail_tail(char l2[17])                       /* праворуч у другому рядку: "Fail 2/4" */
{
    if (fail_count > 0) {
        char t[16];
        snprintf(t, sizeof(t), "Fail %u/%u", (unsigned)fail_count, (unsigned)MAX_FAILS);
        put(l2, 8, t);
    }
}

static void render(void)
{
    char l2[17];
    blank(l2);

    switch (state) {
    case STATE_STAGE1_KEYPAD:
        if (key_len == 0 && fail_count == 0) {
            put(l2, 0, "*=clear #=enter");           /* підказка по клавішах */
        } else {
            stars_line(l2, key_len);
            fail_tail(l2);
        }
        Display_Show("1/3 Enter PIN", l2);
        break;
    case STATE_STAGE2_SWT:
        progress_line(l2, swt_len);
        fail_tail(l2);
        Display_Show("2/3 SWT keys", l2);
        break;
    case STATE_STAGE3_RHYTHM:
        taps_line(l2);
        Display_Show("3/3 Rhythm", l2);
        break;
    case STATE_ERROR:
        snprintf(l2, sizeof(l2), "Attempt %u/%u", (unsigned)fail_count, (unsigned)MAX_FAILS);
        Display_Show("ACCESS DENIED", l2);
        break;
    case STATE_LOCKED_OUT: {
        int32_t left = (int32_t)(locked_until - HAL_GetTick());
        unsigned secs = (left > 0) ? (unsigned)((left + 999) / 1000) : 0u;
        snprintf(l2, sizeof(l2), "Wait %u s", secs);
        Display_Show("LOCKED OUT", l2);
        break;
    }
    case STATE_GRANTED:
        Display_Show("ACCESS GRANTED", "Door open");
        break;
    case STATE_ENROLL_PIN:
        stars_line(l2, key_len);
        Display_Show(enroll_confirm ? "REPEAT PIN, #" : "NEW PIN, then #", l2);
        break;
    case STATE_ENROLL_SWT:
        progress_line(l2, swt_len);
        Display_Show(enroll_confirm ? "REPEAT SWT keys" : "NEW SWT keys", l2);
        break;
    case STATE_ENROLL_RHYTHM:
        taps_line(l2);
        Display_Show(enroll_confirm ? "REPEAT rhythm" : "NEW rhythm", l2);
        break;
    case STATE_ENROLL_DONE:
        Display_Show("PASSWORD SAVED", enroll_flash_ok ? "Stored in Flash" : "RAM ONLY (error)");
        break;
    }
}

/* ========================================================================== */
/*  Допоміжні функції                                                         */
/* ========================================================================== */
static void clear_buffers(void)
{
    key_len = 0;
    key_buf[0] = '\0';
    swt_len = 0;
}

static void wipe_secrets(void)          /* стираємо відкритий текст нового пароля з RAM */
{
    volatile char *p = new_pin;
    for (uint8_t i = 0; i < sizeof(new_pin); i++) p[i] = 0;
    memset(new_swt, 0, sizeof(new_swt));
    new_pin_len = 0;
    clear_buffers();
}

static uint8_t fail_mask(void)
{
    return (uint8_t)((1u << fail_count) - 1u);      /* 1 помилка = 1 LED ... 4 помилки = усі */
}

static bool enroll_allowed(void)
{
#if ENROLL_REQUIRES_AUTH
    return unlocked_until != 0 && (int32_t)(unlocked_until - HAL_GetTick()) > 0;
#else
    return true;
#endif
}

static bool key_is_symbol(char k)
{
    return (k >= '0' && k <= '9') || (k >= 'A' && k <= 'D');   /* '*' і '#' - службові */
}

static void click(void)
{
#if KEY_CLICK
    Buzzer_Beep(2000, 20);
#endif
}

static void key_append(char k)
{
    if (key_len < PIN_MAX_LEN) {
        key_buf[key_len++] = k;
        key_buf[key_len] = '\0';
    }
    click();
}

/* Індикація кроку зміни пароля: 1/2/3 LED = крок, LED4 = "повторіть для підтвердження" */
static void enroll_leds(uint8_t base)
{
    Leds_SetMask((uint8_t)(base | (enroll_confirm ? 0x08u : 0u)));
}

static void request_enroll(void)
{
    if (enroll_allowed()) {
        LOG("[ENROLL] вхід у режим зміни пароля\r\n");
        enter_state(STATE_ENROLL_PIN);
    } else {
        LOG("[ENROLL] відмовлено: спочатку пройдіть автентифікацію\r\n");
        PLAY(MEL_DENY);
        clear_buffers();
        post_notice("LOGIN FIRST", "then try again", 2000);
    }
}

static void cancel_enroll(void)
{
    LOG("[ENROLL] скасовано (час очікування)\r\n");
    wipe_secrets();
    PLAY(MEL_ERR);
    enter_state(STATE_STAGE1_KEYPAD);
    post_notice("TIMEOUT", "Enroll cancelled", 1500);
}

/* ========================================================================== */
/*  Дії при вході в стан                                                      */
/* ========================================================================== */
static void enter_state(LockState s)
{
    state = s;
    ui_dirty = true;
    t_enter = t_activity = HAL_GetTick();
    clear_buffers();

    switch (s) {
    case STATE_STAGE1_KEYPAD:
        Leds_SetMask(fail_mask());
        hold_latch = Buttons_UserDown();
        break;

    case STATE_STAGE2_SWT:
        break;

    case STATE_STAGE3_RHYTHM:
        Rhythm_Begin();
        break;

    case STATE_ERROR:
        fail_count++;
        Leds_BlinkAll(3, 150, (fail_count < MAX_FAILS) ? fail_mask() : 0x0F);
        PLAY(MEL_ERR);
        LOG("[ERR] невдала спроба %u/%u\r\n", fail_count, MAX_FAILS);
        break;

    case STATE_LOCKED_OUT:
        locked_until = HAL_GetTick() + LOCKOUT_MS;
        Leds_SetMask(0x0F);
        Buzzer_Siren(true);
        LOG("[LOCK] блокування на %u с\r\n", (unsigned)(LOCKOUT_MS / 1000));
        break;

    case STATE_GRANTED:
        fail_count = 0;
        unlocked_until = HAL_GetTick() + ENROLL_WINDOW_MS;
        Leds_Wave(0x0F);
        PLAY(MEL_GRANT);
        LOG("[OK] ДОСТУП НАДАНО\r\n");
        /* TODO: тут можна керувати реле/електромагнітним замком */
        break;

    case STATE_ENROLL_PIN:
        enroll_confirm = false;
        enroll_leds(0x01);
        PLAY(MEL_LONG);
        LOG("[ENROLL] введіть новий PIN і натисніть '#' (потім повторіть)\r\n");
        break;

    case STATE_ENROLL_SWT:
        enroll_confirm = false;
        enroll_leds(0x03);
        PLAY(MEL_OK2);
        LOG("[ENROLL] введіть нову послідовність SWT (потім повторіть)\r\n");
        break;

    case STATE_ENROLL_RHYTHM:
        enroll_confirm = false;
        Rhythm_Begin();
        enroll_leds(0x07);
        PLAY(MEL_OK2);
        LOG("[ENROLL] відтворіть новий ритм (потім повторіть)\r\n");
        break;

    case STATE_ENROLL_DONE:
        Leds_Wave(0x00);
        PLAY(MEL_GRANT);
        break;
    }
}

/* ========================================================================== */
/*  Обробники станів                                                          */
/* ========================================================================== */
static void handle_stage1(char key)
{
    if (key) {
        if (key == '*') {                       /* '*' = стерти введене */
            clear_buffers();
            click();
        } else if (key == '#') {                /* '#' = підтвердити */
            if (key_len == 0) return;

            /* службова комбінація має пріоритет над перевіркою PIN */
            if (strcmp(key_buf, ENROLL_COMBO) == 0) {
                request_enroll();
                return;
            }
            if (Storage_VerifyPin(key_buf, key_len)) {
                LOG("[S1] PIN вірний\r\n");
                PLAY(MEL_OK1);
                enter_state(STATE_STAGE2_SWT);
            } else {
                LOG("[S1] PIN невірний\r\n");
                enter_state(STATE_ERROR);
            }
        } else if (key_is_symbol(key)) {
            key_append(key);
        }
    }

    /* службовий вхід: утримання синьої кнопки ENROLL_HOLD_MS */
    if (!hold_latch && Buttons_UserHeld(ENROLL_HOLD_MS)) {
        hold_latch = true;
        request_enroll();
    }
    if (hold_latch && !Buttons_UserDown()) {
        hold_latch = false;
    }
}

static void handle_stage2(uint8_t swt, uint32_t now)
{
    if (swt) {
        t_activity = now;
        click();
        swt_buf[swt_len++] = swt;
        if (swt_len == SWT_SEQ_LEN) {
            if (Storage_VerifySwt(swt_buf)) {
                LOG("[S2] послідовність вірна\r\n");
                PLAY(MEL_OK2);
                enter_state(STATE_STAGE3_RHYTHM);
            } else {
                LOG("[S2] послідовність невірна\r\n");
                enter_state(STATE_ERROR);
            }
        }
    } else if (now - t_activity >= STAGE2_TIMEOUT_MS) {
        LOG("[S2] тайм-аут, повернення на етап 1\r\n");
        enter_state(STATE_STAGE1_KEYPAD);
        post_notice("TIMEOUT", "Back to stage 1", 1200);
    }
}

static void handle_stage3(bool tap, uint32_t tap_time, uint32_t now)
{
    if (tap) Rhythm_OnTap(tap_time);

    RhythmStatus st = Rhythm_Update(now);

    if (st == RH_WAITING) {
        if (now - t_enter >= STAGE3_START_TIMEOUT_MS) {
            LOG("[S3] тайм-аут, повернення на етап 1\r\n");
            enter_state(STATE_STAGE1_KEYPAD);
            post_notice("TIMEOUT", "Back to stage 1", 1200);
        }
    } else if (st == RH_COMPLETE) {
        float in[RHYTHM_INTERVALS];
        Credentials *c = Storage_Get();
        Rhythm_GetNormalized(in);
        float err = Rhythm_Error(in, c->rhythm);
        LOG("[S3] похибка ритму %d%% (допуск %d%%)\r\n",
            (int)(err * 100.0f + 0.5f), (int)(RHYTHM_TOLERANCE * 100.0f + 0.5f));
        if (err <= RHYTHM_TOLERANCE) {
            Rhythm_Adapt(c->rhythm, in);        /* онлайн-навчання */
            Storage_RhythmAdapted();
            enter_state(STATE_GRANTED);
        } else {
            enter_state(STATE_ERROR);
        }
    } else if (st == RH_INCOMPLETE) {
        LOG("[S3] ритм неповний (тайм-аут між ударами)\r\n");
        enter_state(STATE_ERROR);
    }
}

static void handle_enroll_pin(char key, uint32_t now)
{
    if (!key) {
        if (now - t_activity >= ENROLL_TIMEOUT_MS) cancel_enroll();
        return;
    }
    t_activity = now;

    if (key == '*') {
        clear_buffers();
        click();
    } else if (key == '#') {
        if (key_len < PIN_MIN_LEN || strcmp(key_buf, ENROLL_COMBO) == 0) {
            LOG("[ENROLL] PIN закороткий або збігається зі службовою комбінацією\r\n");
            PLAY(MEL_ERR);
            post_notice((key_len < PIN_MIN_LEN) ? "PIN too short" : "PIN not allowed", "Try again", 1500);
            clear_buffers();
        } else if (!enroll_confirm) {
            memcpy(new_pin, key_buf, (size_t)key_len + 1u);
            new_pin_len = key_len;
            enroll_confirm = true;
            clear_buffers();
            enroll_leds(0x01);
            PLAY(MEL_OK1);
        } else if (key_len == new_pin_len && strcmp(key_buf, new_pin) == 0) {
            enter_state(STATE_ENROLL_SWT);
        } else {
            LOG("[ENROLL] PIN не збігся, почніть спочатку\r\n");
            PLAY(MEL_ERR);
            post_notice("PIN mismatch", "Start again", 1500);
            enroll_confirm = false;
            clear_buffers();
            enroll_leds(0x01);
        }
    } else if (key_is_symbol(key)) {
        key_append(key);
    }
}

static void handle_enroll_swt(uint8_t swt, uint32_t now)
{
    if (!swt) {
        if (now - t_activity >= ENROLL_TIMEOUT_MS) cancel_enroll();
        return;
    }
    t_activity = now;
    click();
    swt_buf[swt_len++] = swt;
    if (swt_len < SWT_SEQ_LEN) return;

    if (!enroll_confirm) {
        memcpy(new_swt, swt_buf, SWT_SEQ_LEN);
        enroll_confirm = true;
        swt_len = 0;
        enroll_leds(0x03);
        PLAY(MEL_OK1);
    } else if (memcmp(new_swt, swt_buf, SWT_SEQ_LEN) == 0) {
        enter_state(STATE_ENROLL_RHYTHM);
    } else {
        LOG("[ENROLL] послідовність не збіглась, почніть спочатку\r\n");
        PLAY(MEL_ERR);
        post_notice("SWT mismatch", "Start again", 1500);
        enroll_confirm = false;
        swt_len = 0;
        enroll_leds(0x03);
    }
}

static void commit_enrollment(const float final_rhythm[RHYTHM_INTERVALS])
{
    Display_Show("SAVING...", "Do not unplug");          /* запис у Flash блокує ~1 с */
    bool ok = Storage_SetCredentials(new_pin, new_pin_len, new_swt, final_rhythm);
    enroll_flash_ok = ok;
    if (ok) LOG("[ENROLL] новий пароль збережено у Flash\r\n");
    else    LOG("[ENROLL] ПОМИЛКА запису у Flash: пароль діє лише до перезавантаження\r\n");
    wipe_secrets();
    unlocked_until = 0;                 /* вікно зміни пароля закрито */
    enter_state(STATE_ENROLL_DONE);
}

static void handle_enroll_rhythm(bool tap, uint32_t tap_time, uint32_t now)
{
    if (tap) {
        t_activity = now;
        Rhythm_OnTap(tap_time);
    }

    RhythmStatus st = Rhythm_Update(now);

    if (st == RH_COMPLETE) {
        float in[RHYTHM_INTERVALS];
        Rhythm_GetNormalized(in);

        if (!enroll_confirm) {
            memcpy(new_rhythm, in, sizeof(new_rhythm));
            enroll_confirm = true;
            Rhythm_Begin();
            enroll_leds(0x07);
            PLAY(MEL_OK1);
        } else if (Rhythm_Error(in, new_rhythm) <= ENROLL_RHYTHM_TOLERANCE) {
            float avg[RHYTHM_INTERVALS];
            for (uint8_t i = 0; i < RHYTHM_INTERVALS; i++) {
                avg[i] = 0.5f * (new_rhythm[i] + in[i]);     /* еталон = середнє двох записів */
            }
            commit_enrollment(avg);
        } else {
            LOG("[ENROLL] ритм не збігся, почніть спочатку\r\n");
            PLAY(MEL_ERR);
            post_notice("Rhythm mismatch", "Start again", 1500);
            enroll_confirm = false;
            Rhythm_Begin();
            enroll_leds(0x07);
        }
    } else if (st == RH_INCOMPLETE) {
        LOG("[ENROLL] ритм неповний, почніть спочатку\r\n");
        PLAY(MEL_ERR);
        post_notice("Pause too long", "Start again", 1500);
        enroll_confirm = false;
        Rhythm_Begin();
        enroll_leds(0x07);
    } else if (now - t_activity >= ENROLL_TIMEOUT_MS) {
        cancel_enroll();
    }
}

/* ========================================================================== */
/*  Публічний інтерфейс                                                       */
/* ========================================================================== */
void LockFsm_Init(void)
{
    Storage_Load();
    fail_count = 0;
    unlocked_until = 0;
    enter_state(STATE_STAGE1_KEYPAD);
    LOG("\r\n=== Електронний замок запущено ===\r\n");
    post_notice("ELECTRONIC LOCK", "Starting...", 1200);
}

void LockFsm_Update(void)
{
    uint32_t now = HAL_GetTick();

    /* Усі події забираємо щоразу: ті, що не потрібні поточному стану, відкидаються.
       Саме так "блокуються" входи під час помилки, блокування та індикації. */
    char     key = Keypad_GetKey();
    uint8_t  swt = Buttons_PopSwt();
    uint32_t tap_time = 0;
    bool     tap = Buttons_PopUser(&tap_time);

    if (key || swt || tap) ui_dirty = true;       /* будь-який ввід -> перемалювати екран */

    switch (state) {
    case STATE_STAGE1_KEYPAD:  handle_stage1(key);                         break;
    case STATE_STAGE2_SWT:     handle_stage2(swt, now);                    break;
    case STATE_STAGE3_RHYTHM:  handle_stage3(tap, tap_time, now);          break;

    case STATE_ERROR:
        if (!Leds_IsBusy() && !Buzzer_IsBusy()) {
            enter_state((fail_count >= MAX_FAILS) ? STATE_LOCKED_OUT : STATE_STAGE1_KEYPAD);
        }
        break;

    case STATE_LOCKED_OUT:
        {
            static uint32_t last_secs;                 /* зворотний відлік оновлюємо раз на секунду */
            int32_t left = (int32_t)(locked_until - now);
            uint32_t secs = (left > 0) ? (uint32_t)((left + 999) / 1000) : 0u;
            if (secs != last_secs) { last_secs = secs; ui_dirty = true; }
        }
        if ((int32_t)(now - locked_until) >= 0) {
            Buzzer_Stop();
            fail_count = 0;
            LOG("[LOCK] блокування знято\r\n");
            enter_state(STATE_STAGE1_KEYPAD);
        }
        break;

    case STATE_GRANTED:
        if (now - t_enter >= GRANT_TOTAL_MS && !Leds_IsBusy() && !Buzzer_IsBusy()) {
            if (Storage_SaveDue()) Display_Show("SAVING...", "Do not unplug");
            Storage_SaveIfDue();        /* періодично зберігаємо адаптований ритм у Flash */
            enter_state(STATE_STAGE1_KEYPAD);
        }
        break;

    case STATE_ENROLL_PIN:     handle_enroll_pin(key, now);                break;
    case STATE_ENROLL_SWT:     handle_enroll_swt(swt, now);                break;
    case STATE_ENROLL_RHYTHM:  handle_enroll_rhythm(tap, tap_time, now);   break;

    case STATE_ENROLL_DONE:
        if (!Leds_IsBusy() && !Buzzer_IsBusy()) {
            enter_state(STATE_STAGE1_KEYPAD);
        }
        break;
    }

    if (ui_dirty) {
        ui_dirty = false;
        render();
        if (pend_l1) {
            Display_Notice(pend_l1, pend_l2, pend_ms);   /* повідомлення поверх екрана */
            pend_l1 = NULL;
        }
    }
}
