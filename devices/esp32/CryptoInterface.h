/****************************** Crypto Interface ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The cipher operations this device runs in its AES engine, through the SDK's
mbedtls, which drives the engine.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _ESP32_CRYPTO_INTERFACE_H_
#define _ESP32_CRYPTO_INTERFACE_H_

#include "esp32.h"
#include <interface/pdi/modules/crypto/iCryptoInterface.h>

/**
 * CryptoInterface class
 */
class CryptoInterface : public iCryptoInterface
{

public:

  /**
   * What this device's engine runs: AES in counter mode.
   */
  uint32_t crypto_capabilities() override;

  /**
   * Loads an AES key into an engine context; nullptr when the heap or the
   * engine refuses it.
   */
  void *aes_open(const uint8_t *key, uint8_t keylen) override;

  /**
   * Runs counter mode over len bytes in the engine, each call starting a fresh
   * 16-byte block; false when the engine refused.
   */
  bool aes_ctr(void *engine, uint8_t *counter, uint8_t *buf, size_t len) override;

  /**
   * Frees an engine context aes_open gave.
   */
  void aes_close(void *engine) override;
};

extern CryptoInterface __i_crypto;

#endif
