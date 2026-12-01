/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <string.h>
#include "protocols/DMR/DmrCrypt.h"

void dmrCrypt_rc4(const uint8_t *key, unsigned keyLen, unsigned drop,
                  uint8_t *out, unsigned n)
{
    uint8_t s[256];
    unsigned i, j;

    for (i = 0; i < 256; i++)
        s[i] = (uint8_t)i;
    for (i = j = 0; i < 256; i++) {
        j = (j + s[i] + key[i % keyLen]) & 0xff;
        uint8_t t = s[i];
        s[i] = s[j];
        s[j] = t;
    }

    i = j = 0;
    for (unsigned count = 0; count < drop + n; count++) {
        i = (i + 1) & 0xff;
        j = (j + s[i]) & 0xff;
        uint8_t t = s[i];
        s[i] = s[j];
        s[j] = t;
        if (count >= drop)
            out[count - drop] = s[(s[i] + s[j]) & 0xff];
    }
}

uint32_t dmrCrypt_nextMi(uint32_t mi)
{
    for (int k = 0; k < 32; k++) {
        uint32_t bit = ((mi >> 31) ^ (mi >> 3) ^ (mi >> 1)) & 1;
        mi = (mi << 1) | bit;
    }
    return mi;
}

void dmrCrypt_frame(const uint8_t key[DMR_CRYPT_KEY_BYTES], uint32_t mi,
                    unsigned frame, char ambeD[49])
{
    uint8_t rc4Key[DMR_CRYPT_KEY_BYTES + 4];
    uint8_t ks[7];

    memcpy(rc4Key, key, DMR_CRYPT_KEY_BYTES);
    rc4Key[5] = (uint8_t)(mi >> 24);
    rc4Key[6] = (uint8_t)(mi >> 16);
    rc4Key[7] = (uint8_t)(mi >> 8);
    rc4Key[8] = (uint8_t)mi;
    dmrCrypt_rc4(rc4Key, sizeof(rc4Key), DMR_CRYPT_DROP + 7 * frame, ks, 7);

    /* Bit n of the frame is bit 7 - n % 8 of byte n / 8 */
    for (unsigned n = 0; n < 49; n++)
        ambeD[n] ^= (char)((ks[n / 8] >> (7 - n % 8)) & 1);
}

bool dmrCrypt_parseKey(const char *text, uint8_t key[DMR_CRYPT_KEY_BYTES])
{
    uint64_t v = 0;
    unsigned digits = 0;

    for (const char *p = text; *p != '\0'; p++, digits++) {
        int d;
        if (*p >= '0' && *p <= '9')
            d = *p - '0';
        else if (*p >= 'a' && *p <= 'f')
            d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'F')
            d = *p - 'A' + 10;
        else
            return false;
        v = (v << 4) | (uint64_t)d;
    }
    if (digits == 0 || digits > 2 * DMR_CRYPT_KEY_BYTES)
        return false;

    for (int i = 0; i < DMR_CRYPT_KEY_BYTES; i++)
        key[i] = (uint8_t)(v >> (8 * (DMR_CRYPT_KEY_BYTES - 1 - i)));
    return true;
}
