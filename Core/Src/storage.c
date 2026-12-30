#include "storage.h"
#include "sha256.h"
#include "main.h"
#include <string.h>

#define STORAGE_MAGIC   0x4C4F434BUL      /* "LOCK" */
#ifndef STORAGE_ADDR
#define STORAGE_ADDR    0x080E0000UL      /* початок сектора 11 (останні 128 КБ Flash) */
#endif
#define STORAGE_SECTOR  FLASH_SECTOR_11

_Static_assert(sizeof(Credentials) % 4 == 0, "Credentials має бути кратною 4 байтам");

static Credentials g_cred;
static uint8_t     adapt_count;

/* ---------- службові функції ---------- */

static uint32_t calc_checksum(const Credentials *c)
{
    uint32_t w[sizeof(Credentials) / 4];
    memcpy(w, c, sizeof(w));
    uint32_t x = 0x5A5A5A5Au;
    for (size_t i = 0; i < (sizeof(w) / sizeof(w[0])) - 1; i++) {   /* без останнього слова (checksum) */
        x = ((x << 1) | (x >> 31)) ^ w[i];
    }
    return x;
}

/* Порівняння за сталий час (не залежить від позиції першої відмінності) */
static bool equal_ct(const uint8_t *a, const uint8_t *b, size_t n)
{
    uint8_t diff = 0;
    for (size_t i = 0; i < n; i++) diff |= (uint8_t)(a[i] ^ b[i]);
    return diff == 0;
}

static void secure_zero(void *p, size_t n)
{
    volatile uint8_t *v = (volatile uint8_t *)p;
    while (n--) *v++ = 0;
}

/* Солений хеш із розтягуванням: H0 = SHA256(tag | salt | data),
   Hi = SHA256(H(i-1) | salt). tag розділяє хеші PIN і SWT. */
static void hash_secret(uint8_t tag, const uint8_t *data, size_t len,
                        const uint8_t salt[16], uint8_t out[32])
{
    Sha256Ctx c;
    Sha256_Init(&c);
    Sha256_Update(&c, &tag, 1);
    Sha256_Update(&c, salt, 16);
    Sha256_Update(&c, data, len);
    Sha256_Final(&c, out);
    for (uint32_t i = 0; i < HASH_ITERATIONS; i++) {
        Sha256_Init(&c);
        Sha256_Update(&c, out, 32);
        Sha256_Update(&c, salt, 16);
        Sha256_Final(&c, out);
    }
    secure_zero(&c, sizeof(c));
}

/* Сіль = унікальний ID чипа (96 біт) + лічильник змін пароля */
static void make_salt(uint8_t salt[16], uint32_t counter)
{
    uint32_t w[4] = { HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2(), counter };
    memcpy(salt, w, 16);
}

static void apply_secrets(const char *pin, uint8_t len,
                          const uint8_t seq[SWT_SEQ_LEN],
                          const float rhythm[RHYTHM_INTERVALS])
{
    make_salt(g_cred.salt, g_cred.enroll_counter);
    hash_secret('P', (const uint8_t *)pin, len, g_cred.salt, g_cred.pin_hash);
    hash_secret('S', seq, SWT_SEQ_LEN, g_cred.salt, g_cred.swt_hash);
    memcpy(g_cred.rhythm, rhythm, sizeof(g_cred.rhythm));
}

static void set_defaults(void)
{
    static const uint8_t seq[SWT_SEQ_LEN]        = DEFAULT_SWT_SEQ;
    static const float   rhythm[RHYTHM_INTERVALS] = DEFAULT_RHYTHM;
    const char *pin = DEFAULT_PIN;

    memset(&g_cred, 0, sizeof(g_cred));
    g_cred.magic = STORAGE_MAGIC;
    g_cred.enroll_counter = 0;
    apply_secrets(pin, (uint8_t)strlen(pin), seq, rhythm);
}

static bool flash_write(void)
{
#if USE_FLASH_STORAGE
    Credentials c = g_cred;
    c.magic = STORAGE_MAGIC;
    c.checksum = calc_checksum(&c);

    uint32_t words[sizeof(Credentials) / 4];
    memcpy(words, &c, sizeof(c));

    FLASH_EraseInitTypeDef er;
    memset(&er, 0, sizeof(er));
    er.TypeErase    = FLASH_TYPEERASE_SECTORS;
    er.Sector       = STORAGE_SECTOR;
    er.NbSectors    = 1;
    er.VoltageRange = FLASH_VOLTAGE_RANGE_3;      /* 2.7..3.6 В, запис 32-бітними словами */

    uint32_t sector_error = 0;
    bool ok;

    HAL_FLASH_Unlock();
    ok = (HAL_FLASHEx_Erase(&er, &sector_error) == HAL_OK);   /* блокує CPU приблизно на 1 с */
    for (uint32_t i = 0; ok && i < sizeof(words) / 4; i++) {
        ok = (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, STORAGE_ADDR + 4u * i, words[i]) == HAL_OK);
    }
    HAL_FLASH_Lock();
    return ok;
#else
    return true;
#endif
}

/* ---------- публічний інтерфейс ---------- */

void Storage_Load(void)
{
#if USE_FLASH_STORAGE
    Credentials tmp;
    memcpy(&tmp, (const void *)STORAGE_ADDR, sizeof(tmp));
    if (tmp.magic == STORAGE_MAGIC && tmp.checksum == calc_checksum(&tmp)) {
        g_cred = tmp;
        adapt_count = 0;
        return;
    }
#endif
    set_defaults();
    adapt_count = 0;
}

Credentials *Storage_Get(void)
{
    return &g_cred;
}

bool Storage_VerifyPin(const char *pin, uint8_t len)
{
    uint8_t h[32];
    hash_secret('P', (const uint8_t *)pin, len, g_cred.salt, h);
    bool ok = equal_ct(h, g_cred.pin_hash, 32);
    secure_zero(h, sizeof(h));
    return ok;
}

bool Storage_VerifySwt(const uint8_t seq[SWT_SEQ_LEN])
{
    uint8_t h[32];
    hash_secret('S', seq, SWT_SEQ_LEN, g_cred.salt, h);
    bool ok = equal_ct(h, g_cred.swt_hash, 32);
    secure_zero(h, sizeof(h));
    return ok;
}

bool Storage_SetCredentials(const char *pin, uint8_t len,
                            const uint8_t seq[SWT_SEQ_LEN],
                            const float rhythm[RHYTHM_INTERVALS])
{
    g_cred.enroll_counter++;                       /* нова сіль при кожній зміні пароля */
    apply_secrets(pin, len, seq, rhythm);
    adapt_count = 0;
    return flash_write();
}

void Storage_RhythmAdapted(void)
{
    if (adapt_count < 255) adapt_count++;
}

bool Storage_SaveDue(void)
{
#if ADAPT_SAVE_EVERY > 0
    return adapt_count >= ADAPT_SAVE_EVERY;
#else
    return false;
#endif
}

void Storage_SaveIfDue(void)
{
#if ADAPT_SAVE_EVERY > 0
    if (adapt_count >= ADAPT_SAVE_EVERY) {
        adapt_count = 0;
        flash_write();
    }
#endif
}
