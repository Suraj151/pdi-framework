/******************************** AES Counter Mode *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "AesCtr.h"
#include <interface/pdi.h>
#include <interface/pdi/modules/crypto/iCryptoInterface.h>

/**
 * Starts the stream with a 16-byte key and counter, in the port's engine where it
 * runs AES-CTR; releases any engine the stream held before.
 */
void aesCtrInit(aes_ctr_t &ctx, const uint8_t *key, const uint8_t *iv)
{
    aesCtrInitWith(ctx, key, iv, __i_instance.getCryptoInstance());
}

/**
 * aesCtrInit with the engine given instead of the port's, nullptr for software only.
 */
void aesCtrInitWith(aes_ctr_t &ctx, const uint8_t *key, const uint8_t *iv, iCryptoInterface *crypto)
{
    aesCtrRelease(ctx);
    AES_init_ctx_iv(&ctx.m_soft, key, iv);
    if (nullptr != crypto && 0 != (crypto->crypto_capabilities() & CRYPTO_CAP_AES_CTR))
    {
        ctx.m_engine = crypto->aes_open(key, AES_KEYLEN);
        ctx.m_crypto = (nullptr != ctx.m_engine) ? crypto : nullptr;
    }
}

/**
 * Encrypts or decrypts len bytes of buf in place, each call starting a fresh
 * 16-byte block; in software for a call the engine refuses.
 */
void aesCtrXcrypt(aes_ctr_t &ctx, uint8_t *buf, size_t len)
{
    if (nullptr != ctx.m_crypto && ctx.m_crypto->aes_ctr(ctx.m_engine, ctx.m_soft.Iv, buf, len))
    {
        return;
    }
    AES_CTR_xcrypt_buffer(&ctx.m_soft, buf, len);
}

/**
 * Releases the engine the stream holds, leaving it to the software.
 */
void aesCtrRelease(aes_ctr_t &ctx)
{
    if (nullptr != ctx.m_crypto)
    {
        ctx.m_crypto->aes_close(ctx.m_engine);
    }
    ctx.m_crypto = nullptr;
    ctx.m_engine = nullptr;
}
