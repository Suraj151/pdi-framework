/********************************* POSIX netdb ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

IPv4 addresses as text, and turning a host name and a port into socket
addresses through the framework's own name lookup: an address as text, then the
hosts file, then DNS. A service is a port number; there is no services database.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include "pdi_netdb.h"
#include "pdi_inet.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE)

#include "PosixContext.h"
#include <service_provider/network/NameResolver.h>

/**
 * @brief Reads dotted decimal text into an address, refusing an octet longer
 *        than three digits before the framework's parser reads it.
 * @param src The text.
 * @param ip Set to the address.
 * @return false for text that is not an IPv4 address.
 */
static bool posixParseIp(const char *src, ipaddress_t &ip)
{
    uint8_t digits = 0;
    for (const char *p = src; '\0' != *p; p++)
    {
        digits = ('.' == *p) ? 0 : (uint8_t)(digits + 1);
        if (digits > 3)
        {
            return false;
        }
    }
    ip = ipaddress_t(src);
    uint32_t raw = ((uint32_t)ip.ip4[0] << 24) | ((uint32_t)ip.ip4[1] << 16) | ((uint32_t)ip.ip4[2] << 8) | ip.ip4[3];
    pdiutil::string zero = CHARPTR_WRAP("0.0.0.0");
    return 0 != raw || 0 == strcmp(src, zero.c_str());
}

/**
 * @brief Reads an IPv4 address in dotted decimal into network order.
 * @param af PDI_AF_INET.
 * @param src The text, four numbers 0 to 255.
 * @param dst Set to the address, 4 bytes in network order.
 * @return 1, 0 for text that is not an address, or -1 with EAFNOSUPPORT.
 */
int pdi_inet_pton(int af, const char *src, void *dst)
{
    if (PDI_AF_INET != af)
    {
        return posixFail(EAFNOSUPPORT);
    }
    ipaddress_t ip;
    if (nullptr == src || nullptr == dst || !posixParseIp(src, ip))
    {
        return 0;
    }
    memcpy(dst, ip.ip4, 4);
    return 1;
}

/**
 * @brief Writes an IPv4 address in dotted decimal.
 * @param af PDI_AF_INET.
 * @param src The address, 4 bytes in network order.
 * @param dst Destination.
 * @param size Capacity of dst in bytes.
 * @return dst, or nullptr with pdi_errno set; ENOSPC when dst is too small.
 */
const char *pdi_inet_ntop(int af, const void *src, char *dst, uint32_t size)
{
    if (PDI_AF_INET != af)
    {
        posixFail(EAFNOSUPPORT);
        return nullptr;
    }
    if (nullptr == src || nullptr == dst)
    {
        posixFail(EINVAL);
        return nullptr;
    }
    const uint8_t *b = (const uint8_t *)src;
    char text[PDI_INET_ADDRSTRLEN];
    pdiutil::string format = CHARPTR_WRAP(POSIX_IP_TEXT_FORMAT);
    __snprintf(text, sizeof(text), format.c_str(), b[0], b[1], b[2], b[3]);
    size_t len = strlen(text);
    if (len + 1 > size)
    {
        posixFail(ENOSPC);
        return nullptr;
    }
    memcpy(dst, text, len + 1);
    return dst;
}

/**
 * @brief A port number as text, checked.
 * @param service The text, or nullptr.
 * @param port Set to the port.
 * @return false for text that is not a port number 0 to 65535.
 */
static bool posixParsePort(const char *service, uint16_t &port)
{
    port = 0;
    if (nullptr == service)
    {
        return true;
    }
    if ('\0' == service[0])
    {
        return false;
    }
    uint32_t value = 0;
    for (const char *p = service; '\0' != *p; p++)
    {
        if (*p < '0' || *p > '9' || (p - service) >= 5)
        {
            return false;
        }
        value = value * 10 + (uint32_t)(*p - '0');
    }
    if (value > UINT16_MAX)
    {
        return false;
    }
    port = (uint16_t)value;
    return true;
}

/**
 * @brief One result, its socket address and canonical name in the same block.
 */
/**
 * @brief Adds one result to the end of a list.
 * @param list The list's start.
 * @param socktype The socket type of the result.
 * @param ip The address.
 * @param port The port.
 * @param flags The flags asked for.
 * @return false when the heap cannot hold it.
 */
static bool posixAddResult(struct pdi_addrinfo **list, int socktype, const ipaddress_t &ip, uint16_t port, int flags)
{
    posix_addrinfo_t *made = pdiutil::safe_new<posix_addrinfo_t>();
    if (nullptr == made)
    {
        return false;
    }
    memset(made, 0, sizeof(*made));
    made->m_addr.sin_family = PDI_AF_INET;
    made->m_addr.sin_port = pdi_htons(port);
    memcpy(&made->m_addr.sin_addr.s_addr, ip.ip4, 4);
    made->m_info.ai_flags = flags;
    made->m_info.ai_family = PDI_AF_INET;
    made->m_info.ai_socktype = socktype;
    made->m_info.ai_protocol = (PDI_SOCK_STREAM == socktype) ? PDI_IPPROTO_TCP : PDI_IPPROTO_UDP;
    made->m_info.ai_addrlen = sizeof(struct pdi_sockaddr_in);
    made->m_info.ai_addr = (struct pdi_sockaddr *)&made->m_addr;
    while (nullptr != *list)
    {
        list = &(*list)->ai_next;
    }
    *list = &made->m_info;
    return true;
}

/**
 * @brief The socket addresses of a host and a port.
 * @param node The host: a name or an address, or nullptr for a local address.
 * @param service The port as text, or nullptr for port 0.
 * @param hints Family, socket type, protocol and flags wanted, or nullptr.
 * @param res Set to the results, freed with pdi_freeaddrinfo.
 * @return 0, or one of the PDI_EAI_ values.
 */
int pdi_getaddrinfo(const char *node, const char *service, const struct pdi_addrinfo *hints, struct pdi_addrinfo **res)
{
    if (nullptr == res)
    {
        return PDI_EAI_FAIL;
    }
    *res = nullptr;
    int flags = (nullptr != hints) ? hints->ai_flags : 0;
    int family = (nullptr != hints) ? hints->ai_family : PDI_AF_UNSPEC;
    int socktype = (nullptr != hints) ? hints->ai_socktype : 0;
    if (0 != (flags & ~(PDI_AI_PASSIVE | PDI_AI_CANONNAME | PDI_AI_NUMERICHOST | PDI_AI_NUMERICSERV)))
    {
        return PDI_EAI_BADFLAGS;
    }
    if (PDI_AF_UNSPEC != family && PDI_AF_INET != family)
    {
        return PDI_EAI_FAMILY;
    }
    if (0 != socktype && PDI_SOCK_STREAM != socktype && PDI_SOCK_DGRAM != socktype)
    {
        return PDI_EAI_SOCKTYPE;
    }
    if (nullptr == node && nullptr == service)
    {
        return PDI_EAI_NONAME;
    }
    uint16_t port = 0;
    if (!posixParsePort(service, port))
    {
        return PDI_EAI_SERVICE;
    }

    ipaddress_t ip;
    if (nullptr == node)
    {
        uint32_t local = (0 != (flags & PDI_AI_PASSIVE)) ? PDI_INADDR_ANY : PDI_INADDR_LOOPBACK;
        ip = ipaddress_t((uint8_t)(local >> 24), (uint8_t)(local >> 16), (uint8_t)(local >> 8), (uint8_t)local);
    }
    else if (!posixParseIp(node, ip))
    {
        if (0 != (flags & PDI_AI_NUMERICHOST) || !NameResolver::resolve(node, ip))
        {
            return PDI_EAI_NONAME;
        }
    }

    bool whole = true;
    if (0 == socktype || PDI_SOCK_STREAM == socktype)
    {
        whole = posixAddResult(res, PDI_SOCK_STREAM, ip, port, flags);
    }
    if (whole && (0 == socktype || PDI_SOCK_DGRAM == socktype))
    {
        whole = posixAddResult(res, PDI_SOCK_DGRAM, ip, port, flags);
    }
    if (whole && nullptr != node && 0 != (flags & PDI_AI_CANONNAME))
    {
        size_t len = strlen(node);
        (*res)->ai_canonname = pdiutil::safe_new_array<char>(len + 1);
        whole = (nullptr != (*res)->ai_canonname);
        if (whole)
        {
            memcpy((*res)->ai_canonname, node, len + 1);
        }
    }
    if (!whole)
    {
        pdi_freeaddrinfo(*res);
        *res = nullptr;
        return PDI_EAI_MEMORY;
    }
    return 0;
}

/**
 * @brief Frees what pdi_getaddrinfo gave.
 * @param res The results.
 */
void pdi_freeaddrinfo(struct pdi_addrinfo *res)
{
    while (nullptr != res)
    {
        struct pdi_addrinfo *next = res->ai_next;
        pdiutil::safe_delete_array(res->ai_canonname);
        posix_addrinfo_t *block = (posix_addrinfo_t *)res;
        pdiutil::safe_delete(block);
        res = next;
    }
}

/**
 * @brief The words for a pdi_getaddrinfo result. The text is held for the
 *        caller until its next call to this function or pdi_strerror.
 * @param errcode The result.
 * @return The text, never null.
 */
POSIX_FLASH_SWITCH const char *pdi_gai_strerror(int errcode)
{
    pdiutil::string words;
    switch (errcode)
    {
    case 0:                 words = CHARPTR_WRAP(POSIX_TEXT_EAI_OK); break;
    case PDI_EAI_BADFLAGS:  words = CHARPTR_WRAP(POSIX_TEXT_EAI_BADFLAGS); break;
    case PDI_EAI_NONAME:    words = CHARPTR_WRAP(POSIX_TEXT_EAI_NONAME); break;
    case PDI_EAI_FAIL:      words = CHARPTR_WRAP(POSIX_TEXT_EAI_FAIL); break;
    case PDI_EAI_FAMILY:    words = CHARPTR_WRAP(POSIX_TEXT_EAI_FAMILY); break;
    case PDI_EAI_SOCKTYPE:  words = CHARPTR_WRAP(POSIX_TEXT_EAI_SOCKTYPE); break;
    case PDI_EAI_SERVICE:   words = CHARPTR_WRAP(POSIX_TEXT_EAI_SERVICE); break;
    case PDI_EAI_MEMORY:    words = CHARPTR_WRAP(POSIX_TEXT_EAI_MEMORY); break;
    default:                words = CHARPTR_WRAP(POSIX_UNKNOWN_ERROR_TEXT); break;
    }
    posix_ctx_t *ctx = posixContext();
    const char *held = (nullptr != ctx) ? posixKeepText(ctx->m_text, words.c_str(), words.size()) : nullptr;
    return (nullptr != held) ? held : "";
}

#endif
