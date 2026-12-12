/********************************* POSIX netdb ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Turning a host name and a port into socket addresses, through the framework's
own name lookup: an address as text, then the hosts file, then DNS. A service
is a port number; there is no services database.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#ifndef _PDI_NETDB_H_
#define _PDI_NETDB_H_

#include "pdi_socket.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE)

#define PDI_AI_PASSIVE 0x0001       /* with no host, the addresses to listen on */
#define PDI_AI_CANONNAME 0x0002     /* the first result carries the host's name */
#define PDI_AI_NUMERICHOST 0x0004   /* the host is an address, never looked up */
#define PDI_AI_NUMERICSERV 0x0400   /* the service is a port number */

#define PDI_EAI_BADFLAGS (-1)       /* flags that are not ones */
#define PDI_EAI_NONAME (-2)         /* no address for the host, or no host and no service */
#define PDI_EAI_FAIL (-4)           /* the lookup failed */
#define PDI_EAI_FAMILY (-6)         /* a family other than IPv4 */
#define PDI_EAI_SOCKTYPE (-7)       /* a socket type other than stream or datagram */
#define PDI_EAI_SERVICE (-8)        /* a service that is not a port number */
#define PDI_EAI_MEMORY (-10)        /* the heap could not hold the result */

struct pdi_addrinfo {
    int ai_flags;
    int ai_family;
    int ai_socktype;
    int ai_protocol;
    pdi_socklen_t ai_addrlen;
    struct pdi_sockaddr *ai_addr;
    char *ai_canonname;
    struct pdi_addrinfo *ai_next;
};

/**
 * @brief The socket addresses of a host and a port.
 * @param node The host: a name or an address, or nullptr for a local address.
 * @param service The port as text, or nullptr for port 0.
 * @param hints Family, socket type, protocol and flags wanted, or nullptr.
 * @param res Set to the results, freed with pdi_freeaddrinfo.
 * @return 0, or one of the PDI_EAI_ values.
 */
int pdi_getaddrinfo(const char *node, const char *service, const struct pdi_addrinfo *hints, struct pdi_addrinfo **res);

/**
 * @brief Frees what pdi_getaddrinfo gave.
 * @param res The results.
 */
void pdi_freeaddrinfo(struct pdi_addrinfo *res);

/**
 * @brief The words for a pdi_getaddrinfo result. The text is held for the
 *        caller until its next call to this function or pdi_strerror.
 * @param errcode The result.
 * @return The text, never null.
 */
const char *pdi_gai_strerror(int errcode);

#endif

#endif
