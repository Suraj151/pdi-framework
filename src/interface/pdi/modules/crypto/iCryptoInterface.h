/****************************** Crypto Interface ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The cipher operations a port can run in its own engine. A port with an engine
answers its CRYPTO_CAP_* bits; the framework uses the engine for what they name
and its own software for everything else.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _I_CRYPTO_INTERFACE_H_
#define _I_CRYPTO_INTERFACE_H_

#include <utility/DataTypeDef.h>

/**
 * @class iCryptoInterface
 * @brief Cipher operations run in a port's own engine.
 */
class iCryptoInterface
{

public:

  /**
   * Destructor.
   */
  virtual ~iCryptoInterface() {}

  /**
   * What this port's engine runs, as CRYPTO_CAP_* bits.
   */
  virtual uint32_t crypto_capabilities() = 0;

  /**
   * Prepares the engine for an AES key of keylen bytes; a handle for aes_ctr and
   * aes_close, or nullptr when the engine cannot take the key.
   */
  virtual void *aes_open(const uint8_t *key, uint8_t keylen) = 0;

  /**
   * Encrypts or decrypts len bytes of buf in place in counter mode from the
   * 16-byte counter, which it moves on by one for each 16-byte block it starts;
   * false when the engine refused, buf and counter then as they were.
   */
  virtual bool aes_ctr(void *engine, uint8_t *counter, uint8_t *buf, size_t len) = 0;

  /**
   * Releases a handle aes_open gave.
   */
  virtual void aes_close(void *engine) = 0;
};

#endif
