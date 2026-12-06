/******************************** Curve25519 **********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Curve25519 key agreement: a key pair, and the shared secret two parties reach
from one's private key and the other's public key.

Author          : Suraj I.
Created Date    : 29th Nov 2026
******************************************************************************/

#ifndef _CURVE25519_H_
#define _CURVE25519_H_

#define CURVE25519_PUBKEY_SIZE 32 /* bytes in a curve25519 public key */
#define CURVE25519_PRIVKEY_SIZE 32 /* bytes in a curve25519 private key */

/**
 * The public key q for the private key n.
 */
void crypto_scalarmult_base(unsigned char *q, const unsigned char *n);

/**
 * The shared point q from the private key n and the other party's public key p.
 */
void crypto_scalarmult(unsigned char *q, const unsigned char *n, const unsigned char *p);

/**
 * A fresh key pair from the device's random source.
 */
void curve25519_create_keypair(unsigned char *public_key, unsigned char *private_key);

#endif /* _CURVE25519_H_ */
