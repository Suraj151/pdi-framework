/******************************** POSIX sockets *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

IPv4 stream and datagram sockets over the framework's network clients, servers
and datagram endpoints, sharing the descriptors of files. A call that would wait
answers EAGAIN, as the loop never waits; a connect waits at most as long as the
framework's own client does, unless the socket is non-blocking. Every caller
together holds at most PDI_POSIX_MAX_SOCKETS sockets.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#ifndef _PDI_SOCKET_H_
#define _PDI_SOCKET_H_

#include "pdi_unistd.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE)

#define PDI_AF_UNSPEC 0         /* any address family */
#define PDI_AF_INET 2           /* IPv4 */
#define PDI_SOCK_STREAM 1       /* a connection, a stream of bytes */
#define PDI_SOCK_DGRAM 2        /* datagrams */
#define PDI_IPPROTO_TCP 6       /* the stream protocol */
#define PDI_IPPROTO_UDP 17      /* the datagram protocol */
#define PDI_INADDR_ANY 0u       /* every local address */
#define PDI_INADDR_LOOPBACK 0x7F000001u /* 127.0.0.1, in host order */

#define PDI_SOL_SOCKET 0xFFFF   /* the socket level of an option */
#define PDI_SO_REUSEADDR 0x0004 /* accepted; a listener's port is free again once it is closed */
#define PDI_SO_KEEPALIVE 0x0008 /* probe an idle connection */
#define PDI_SO_ERROR 0x1007     /* the error a non-blocking connect ended with, cleared when read */
#define PDI_SO_TYPE 0x1008      /* PDI_SOCK_STREAM or PDI_SOCK_DGRAM */
#define PDI_SO_RCVBUF 0x1002    /* bytes a datagram socket holds of what it has not read */
#define PDI_TCP_NODELAY 0x0001  /* send small writes at once, at the stream level */

#define PDI_SHUT_RD 0           /* no more receiving */
#define PDI_SHUT_WR 1           /* no more sending; the connection is closed */
#define PDI_SHUT_RDWR 2         /* neither; the connection is closed */

#define PDI_MSG_DONTWAIT 0x40   /* never wait, which every call already does */

#define PDI_SOMAXCONN 4         /* the most connections a listener holds waiting */

typedef uint32_t pdi_socklen_t;

struct pdi_in_addr {
    uint32_t s_addr;
};

struct pdi_sockaddr {
    uint16_t sa_family;
    char sa_data[14];
};

struct pdi_sockaddr_in {
    uint16_t sin_family;
    uint16_t sin_port;
    struct pdi_in_addr sin_addr;
    uint8_t sin_zero[8];
};

/**
 * @brief Makes a socket as the caller's lowest free descriptor from 3 up.
 * @param domain PDI_AF_INET.
 * @param type PDI_SOCK_STREAM or PDI_SOCK_DGRAM.
 * @param protocol 0, or the protocol the type uses.
 * @return The descriptor, or -1 with pdi_errno set; ENFILE when every caller
 *         together holds PDI_POSIX_MAX_SOCKETS, ENOTSUP for a loaded program.
 */
int pdi_socket(int domain, int type, int protocol);

/**
 * @brief Gives a socket its local address and port; it listens and receives on
 *        that address, every local one for PDI_INADDR_ANY.
 * @param fd The socket.
 * @param addr A pdi_sockaddr_in.
 * @param addrlen Its length.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_bind(int fd, const struct pdi_sockaddr *addr, pdi_socklen_t addrlen);

/**
 * @brief Makes a stream socket a listener on its bound port.
 * @param fd The socket.
 * @param backlog The most connections held waiting, up to PDI_SOMAXCONN.
 * @return 0, or -1 with pdi_errno set; EADDRINUSE when the port is taken.
 */
int pdi_listen(int fd, int backlog);

/**
 * @brief Takes the next waiting connection of a listener as a new socket.
 * @param fd The listener.
 * @param addr Set to the peer's address when not null.
 * @param addrlen In: capacity of addr; out: its length.
 * @return The new descriptor, or -1 with pdi_errno set; EAGAIN with none waiting.
 */
int pdi_accept(int fd, struct pdi_sockaddr *addr, pdi_socklen_t *addrlen);

/**
 * @brief Connects a stream socket, or names a datagram socket's peer.
 * @param fd The socket.
 * @param addr A pdi_sockaddr_in.
 * @param addrlen Its length.
 * @return 0, or -1 with pdi_errno set; EINPROGRESS on a non-blocking socket,
 *         then EALREADY until it is up and EISCONN once it is.
 */
int pdi_connect(int fd, const struct pdi_sockaddr *addr, pdi_socklen_t addrlen);

/**
 * @brief Sends through a connected socket.
 * @param fd The socket.
 * @param buf The bytes.
 * @param len How many.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @return The bytes taken, or -1 with pdi_errno set.
 */
pdi_ssize_t pdi_send(int fd, const void *buf, size_t len, int flags);

/**
 * @brief Receives from a socket.
 * @param fd The socket.
 * @param buf Destination.
 * @param len Capacity of buf in bytes.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @return The bytes received, 0 once the peer ended its sending, or -1 with pdi_errno
 *         set; EAGAIN with nothing yet.
 */
pdi_ssize_t pdi_recv(int fd, void *buf, size_t len, int flags);

/**
 * @brief Sends a datagram to an address, or through a connected socket.
 * @param fd The socket.
 * @param buf The bytes.
 * @param len How many.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param to The destination, or nullptr for the connected peer.
 * @param tolen The destination's length.
 * @return The bytes taken, or -1 with pdi_errno set.
 */
pdi_ssize_t pdi_sendto(int fd, const void *buf, size_t len, int flags, const struct pdi_sockaddr *to, pdi_socklen_t tolen);

/**
 * @brief Receives a datagram with its sender's address. A datagram longer than
 *        buf is cut to it and the rest dropped.
 * @param fd The socket.
 * @param buf Destination.
 * @param len Capacity of buf in bytes.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param from Set to the sender's address when not null.
 * @param fromlen In: capacity of from; out: its length.
 * @return The bytes received, or -1 with pdi_errno set; EAGAIN with nothing yet.
 */
pdi_ssize_t pdi_recvfrom(int fd, void *buf, size_t len, int flags, struct pdi_sockaddr *from, pdi_socklen_t *fromlen);

/**
 * @brief Ends receiving, sending or both on a socket. Ending sending lets the
 *        peer read the end while this socket still reads; a connection with no
 *        half close ends whole.
 * @param fd The socket.
 * @param how PDI_SHUT_RD, PDI_SHUT_WR or PDI_SHUT_RDWR.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_shutdown(int fd, int how);

/**
 * @brief Sets a socket option.
 * @param fd The socket.
 * @param level PDI_SOL_SOCKET or PDI_IPPROTO_TCP.
 * @param optname PDI_SO_KEEPALIVE, PDI_SO_REUSEADDR, PDI_SO_RCVBUF or PDI_TCP_NODELAY.
 * @param optval An int.
 * @param optlen Its length.
 * @return 0, or -1 with pdi_errno set; ENOPROTOOPT for another option.
 */
int pdi_setsockopt(int fd, int level, int optname, const void *optval, pdi_socklen_t optlen);

/**
 * @brief Reads a socket option.
 * @param fd The socket.
 * @param level PDI_SOL_SOCKET or PDI_IPPROTO_TCP.
 * @param optname An option pdi_setsockopt takes, PDI_SO_ERROR or PDI_SO_TYPE.
 * @param optval Set to an int.
 * @param optlen In: capacity of optval; out: its length.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_getsockopt(int fd, int level, int optname, void *optval, pdi_socklen_t *optlen);

/**
 * @brief The local address of a socket.
 * @param fd The socket.
 * @param addr Set to the address.
 * @param addrlen In: capacity of addr; out: its length.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_getsockname(int fd, struct pdi_sockaddr *addr, pdi_socklen_t *addrlen);

/**
 * @brief The peer address of a connected socket.
 * @param fd The socket.
 * @param addr Set to the address.
 * @param addrlen In: capacity of addr; out: its length.
 * @return 0, or -1 with pdi_errno set; ENOTCONN with no peer.
 */
int pdi_getpeername(int fd, struct pdi_sockaddr *addr, pdi_socklen_t *addrlen);

#endif

#endif
