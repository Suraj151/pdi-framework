/****************************** Crypto Interface ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "CryptoInterface.h"
#include "mbedtls/aes.h"

/**
 * What this device's engine runs: AES in counter mode.
 */
uint32_t CryptoInterface::crypto_capabilities()
{
  return CRYPTO_CAP_AES_CTR;
}

/**
 * Loads an AES key into an engine context; nullptr when the heap or the
 * engine refuses it.
 */
void *CryptoInterface::aes_open(const uint8_t *key, uint8_t keylen)
{
  mbedtls_aes_context *ctx = pdiutil::safe_new<mbedtls_aes_context>();
  if (nullptr == ctx)
  {
    return nullptr;
  }
  mbedtls_aes_init(ctx);
  if (0 != mbedtls_aes_setkey_enc(ctx, key, (unsigned int)keylen * 8))
  {
    mbedtls_aes_free(ctx);
    pdiutil::safe_delete(ctx);
    return nullptr;
  }
  return ctx;
}

/**
 * Runs counter mode over len bytes in the engine, each call starting a fresh
 * 16-byte block; false when the engine refused.
 */
bool CryptoInterface::aes_ctr(void *engine, uint8_t *counter, uint8_t *buf, size_t len)
{
  if (nullptr == engine)
  {
    return false;
  }
  uint8_t before[16];
  memcpy(before, counter, sizeof(before));
  uint8_t stream[16];
  size_t offset = 0;
  if (0 != mbedtls_aes_crypt_ctr((mbedtls_aes_context *)engine, len, &offset, counter, stream, buf, buf))
  {
    memcpy(counter, before, sizeof(before));
    return false;
  }
  return true;
}

/**
 * Frees an engine context aes_open gave.
 */
void CryptoInterface::aes_close(void *engine)
{
  mbedtls_aes_context *ctx = (mbedtls_aes_context *)engine;
  if (nullptr == ctx)
  {
    return;
  }
  mbedtls_aes_free(ctx);
  pdiutil::safe_delete(ctx);
}

CryptoInterface __i_crypto;
