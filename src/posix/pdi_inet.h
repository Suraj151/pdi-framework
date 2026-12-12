/********************************* POSIX inet *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

IPv4 addresses as text and the byte order of a socket address: network order is
most significant byte first, whatever the chip's own order.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#ifndef _PDI_INET_H_
#define _PDI_INET_H_

#include "pdi_errno.h"

#ifdef ENABLE_POSIX_API

#define PDI_INET_ADDRSTRLEN 16  /* bytes the longest IPv4 address takes as text, with its end */

/**
 * @brief A 32 bit value in network order.
 * @param v The value in the chip's order.
 * @return The value in network order.
 */
static inline uint32_t pdi_htonl(uint32_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    return v;
#else
    return ((v & 0xFFu) << 24) | ((v & 0xFF00u) << 8) | ((v >> 8) & 0xFF00u) | (v >> 24);
#endif
}

/**
 * @brief A 16 bit value in network order.
 * @param v The value in the chip's order.
 * @return The value in network order.
 */
static inline uint16_t pdi_htons(uint16_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    return v;
#else
    return (uint16_t)((v << 8) | (v >> 8));
#endif
}

/**
 * @brief A 32 bit value from network order.
 * @param v The value in network order.
 * @return The value in the chip's order.
 */
static inline uint32_t pdi_ntohl(uint32_t v)
{
    return pdi_htonl(v);
}

/**
 * @brief A 16 bit value from network order.
 * @param v The value in network order.
 * @return The value in the chip's order.
 */
static inline uint16_t pdi_ntohs(uint16_t v)
{
    return pdi_htons(v);
}

#ifdef ENABLE_NETWORK_SERVICE

/**
 * @brief Reads an IPv4 address in dotted decimal into network order.
 * @param af PDI_AF_INET.
 * @param src The text, four numbers 0 to 255.
 * @param dst Set to the address, 4 bytes in network order.
 * @return 1, 0 for text that is not an address, or -1 with EAFNOSUPPORT.
 */
int pdi_inet_pton(int af, const char *src, void *dst);

/**
 * @brief Writes an IPv4 address in dotted decimal.
 * @param af PDI_AF_INET.
 * @param src The address, 4 bytes in network order.
 * @param dst Destination.
 * @param size Capacity of dst in bytes.
 * @return dst, or nullptr with pdi_errno set; ENOSPC when dst is too small.
 */
const char *pdi_inet_ntop(int af, const void *src, char *dst, uint32_t size);

#endif

#endif

#endif
