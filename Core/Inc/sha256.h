#ifndef SHA256_H
#define SHA256_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t  buf[64];
    uint32_t buflen;
} Sha256Ctx;

void Sha256_Init(Sha256Ctx *c);
void Sha256_Update(Sha256Ctx *c, const uint8_t *data, size_t len);
void Sha256_Final(Sha256Ctx *c, uint8_t out[32]);

#endif
