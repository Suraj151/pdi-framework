/******************************** AES Counter Mode *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

AES in counter mode for the framework: run in the port's engine where it has
one, in the framework's own software otherwise, with the same bytes either way.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _AES_CTR_H_
#define _AES_CTR_H_

#include "aes.h"

class iCryptoInterface;

/**
 * An AES-CTR stream: the software key schedule and the counter, and the port
 * engine's handle while one is open. A copy carries its own counter and shares
 * the engine, so it can run ahead without moving the original; only the original
 * is released.
 */
struct aes_ctr_t {
    AES_ctx m_soft;
    iCryptoInterface *m_crypto = nullptr;
    void *m_engine = nullptr;
};

/**
 * Starts the stream with a 16-byte key and counter, in the port's engine where it
 * runs AES-CTR; releases any engine the stream held before.
 */
void aesCtrInit(aes_ctr_t &ctx, const uint8_t *key, const uint8_t *iv);

/**
 * aesCtrInit with the engine given instead of the port's, nullptr for software only.
 */
void aesCtrInitWith(aes_ctr_t &ctx, const uint8_t *key, const uint8_t *iv, iCryptoInterface *crypto);

/**
 * Encrypts or decrypts len bytes of buf in place, each call starting a fresh
 * 16-byte block; in software for a call the engine refuses.
 */
void aesCtrXcrypt(aes_ctr_t &ctx, uint8_t *buf, size_t len);

/**
 * Releases the engine the stream holds, leaving it to the software.
 */
void aesCtrRelease(aes_ctr_t &ctx);

#endif
