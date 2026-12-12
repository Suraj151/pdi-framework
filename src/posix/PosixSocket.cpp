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

#include "pdi_socket.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_NETWORK_SERVICE)

#include "PosixContext.h"
#include "pdi_inet.h"
#include <interface/pdi.h>
#include <interface/pdi/middlewares/iClientInterface.h>
#include <interface/pdi/middlewares/iServerInterface.h>
#include <interface/pdi/middlewares/iUdpInterface.h>
#ifdef ENABLE_PROGRAM_EXEC
#include <interface/pdi/impl/modules/exec/ProgramProcess.h>
#endif

/**
 * @brief The address and port a pdi_sockaddr_in names, checked.
 * @param addr The address.
 * @param addrlen Its length.
 * @param ip Set to the address.
 * @param port Set to the port, in host order.
 * @return true for an IPv4 address of a fitting length, else false with the
 *         error set.
 */
static bool posixAddrIn(const struct pdi_sockaddr *addr, pdi_socklen_t addrlen, ipaddress_t &ip, uint16_t &port)
{
    if (nullptr == addr || addrlen < sizeof(struct pdi_sockaddr_in))
    {
        posixFail(EINVAL);
        return false;
    }
    const struct pdi_sockaddr_in *in = (const struct pdi_sockaddr_in *)addr;
    if (PDI_AF_INET != in->sin_family)
    {
        posixFail(EAFNOSUPPORT);
        return false;
    }
    uint32_t host = pdi_ntohl(in->sin_addr.s_addr);
    ip = ipaddress_t((uint8_t)(host >> 24), (uint8_t)(host >> 16), (uint8_t)(host >> 8), (uint8_t)host);
    port = pdi_ntohs(in->sin_port);
    return true;
}

/**
 * @brief Fills a caller's address buffer with an address and port.
 * @param ip The address.
 * @param port The port, in host order.
 * @param addr The caller's buffer, or nullptr.
 * @param addrlen In: capacity of addr; out: the address's length.
 */
static void posixAddrOut(const ipaddress_t &ip, uint16_t port, void *addr, uint32_t *addrlen)
{
    if (nullptr == addr || nullptr == addrlen)
    {
        return;
    }
    struct pdi_sockaddr_in in;
    memset(&in, 0, sizeof(in));
    in.sin_family = PDI_AF_INET;
    in.sin_port = pdi_htons(port);
    in.sin_addr.s_addr = pdi_htonl(((uint32_t)ip.ip4[0] << 24) | ((uint32_t)ip.ip4[1] << 16) | ((uint32_t)ip.ip4[2] << 8) | ip.ip4[3]);
    size_t room = (*addrlen < sizeof(in)) ? *addrlen : sizeof(in);
    memcpy(addr, &in, room);
    *addrlen = sizeof(in);
}

/**
 * @brief Closes a socket's connection, listener or datagram endpoint and frees it.
 * @param sock The socket.
 */
void posixSockFree(posix_sock_t *sock)
{
    if (nullptr == sock)
    {
        return;
    }
    if (nullptr != sock->m_client)
    {
        sock->m_client->close();
        pdiutil::safe_delete(sock->m_client);
    }
    if (nullptr != sock->m_server)
    {
        sock->m_server->close();
        pdiutil::safe_delete(sock->m_server);
    }
    if (nullptr != sock->m_udp)
    {
        sock->m_udp->close();
        pdiutil::safe_delete(sock->m_udp);
    }
    pdiutil::safe_delete(sock);
}

/**
 * @brief The socket a descriptor names for the caller.
 * @param fd The descriptor.
 * @param ofd Set to its open file.
 * @return The socket, or nullptr with EBADF or ENOTSOCK set.
 */
posix_sock_t *posixSocketOf(int fd, posix_ofd_t *&ofd)
{
    int stdio = -1;
    ofd = posixResolve(fd, stdio);
    if (nullptr == ofd && stdio < 0)
    {
        return nullptr;
    }
    if (nullptr == ofd || POSIX_OFD_SOCKET != ofd->m_kind || nullptr == ofd->m_sock)
    {
        posixFail(ENOTSOCK);
        return nullptr;
    }
    return ofd->m_sock;
}

/**
 * @brief Whether a call on a socket waits: inside a thread, on a blocking socket,
 *        without PDI_MSG_DONTWAIT.
 * @param ofd The socket's open file.
 * @param flags The call's flags.
 * @return true when it waits.
 */
static bool posixSockWaits(posix_ofd_t *ofd, int flags)
{
    return 0 == (ofd->m_flags & O_NONBLOCK) && 0 == (flags & PDI_MSG_DONTWAIT) && posixInThread();
}

/**
 * @brief Moves a connect under way on to connected, or to failed once it has
 *        taken longer than PDI_POSIX_CONNECT_MS, keeping the error for SO_ERROR.
 * @param sock The socket.
 */
void posixSockSettle(posix_sock_t *sock)
{
    if (POSIX_SOCK_CONNECTING != sock->m_state || nullptr == sock->m_client)
    {
        return;
    }
    if (sock->m_client->connected())
    {
        sock->m_state = POSIX_SOCK_CONNECTED;
        sock->m_client->setNoDelay(sock->m_nodelay);
        if (sock->m_keepalive)
        {
            sock->m_client->setKeepAlive(POSIX_KEEPALIVE_IDLE_S, POSIX_KEEPALIVE_INTERVAL_S, POSIX_KEEPALIVE_COUNT);
        }
        return;
    }
    if ((uint32_t)(__i_dvc_ctrl.millis_now() - sock->m_since) > PDI_POSIX_CONNECT_MS)
    {
        sock->m_client->close();
        pdiutil::safe_delete(sock->m_client);
        sock->m_state = POSIX_SOCK_NEW;
        sock->m_error = ETIMEDOUT;
    }
}

/**
 * @brief A new socket record of a type, with its datagram endpoint and queue
 *        for a datagram socket.
 * @param type PDI_SOCK_STREAM or PDI_SOCK_DGRAM.
 * @return The socket, or nullptr with the error set.
 */
static posix_sock_t *posixSockMake(int type)
{
    posix_sock_t *sock = pdiutil::safe_new<posix_sock_t>();
    if (nullptr == sock)
    {
        posixFail(ENOMEM);
        return nullptr;
    }
    sock->m_type = (uint8_t)type;
    if (PDI_SOCK_DGRAM != type)
    {
        return sock;
    }
    sock->m_udp = __i_instance.getNewUdpInstance();
    bool noudp = (nullptr == sock->m_udp);
    if (noudp || !sock->m_udp->setReceiveQueue(PDI_POSIX_UDP_QUEUE))
    {
        posixSockFree(sock);
        posixFail(noudp ? ENOBUFS : ENOMEM);
        return nullptr;
    }
    return sock;
}

/**
 * @brief Gives a socket record the caller's lowest free descriptor.
 * @param sock The socket.
 * @return The descriptor, or -1 with the error set and the socket freed.
 */
static int posixSockAdd(posix_sock_t *sock)
{
    posix_ofd_t *ofd = pdiutil::safe_new<posix_ofd_t>();
    if (nullptr == ofd)
    {
        posixSockFree(sock);
        return posixFail(ENOMEM);
    }
    ofd->m_kind = POSIX_OFD_SOCKET;
    ofd->m_flags = O_RDWR;
    ofd->m_sock = sock;
    int fd = posixFdAdd(ofd);
    if (fd < 0)
    {
        posixSockFree(sock);
        pdiutil::safe_delete(ofd);
    }
    return fd;
}

/**
 * @brief Makes a socket as the caller's lowest free descriptor from 3 up.
 * @param domain PDI_AF_INET.
 * @param type PDI_SOCK_STREAM or PDI_SOCK_DGRAM.
 * @param protocol 0, or the protocol the type uses.
 * @return The descriptor, or -1 with pdi_errno set; ENFILE when every caller
 *         together holds PDI_POSIX_MAX_SOCKETS, ENOTSUP for a loaded program.
 */
int pdi_socket(int domain, int type, int protocol)
{
#ifdef ENABLE_PROGRAM_EXEC
    if (programIsCaller())
    {
        return posixFail(ENOTSUP);
    }
#endif
    if (PDI_AF_INET != domain)
    {
        return posixFail(EAFNOSUPPORT);
    }
    if (PDI_SOCK_STREAM != type && PDI_SOCK_DGRAM != type)
    {
        return posixFail(EPROTOTYPE);
    }
    if (0 != protocol && protocol != ((PDI_SOCK_STREAM == type) ? PDI_IPPROTO_TCP : PDI_IPPROTO_UDP))
    {
        return posixFail(EPROTONOSUPPORT);
    }
    if (posixSocketCount() >= PDI_POSIX_MAX_SOCKETS)
    {
        return posixFail(ENFILE);
    }
    posix_sock_t *sock = posixSockMake(type);
    return (nullptr != sock) ? posixSockAdd(sock) : -1;
}

/**
 * @brief Gives a socket its local address and port; it listens and receives on
 *        that address, every local one for PDI_INADDR_ANY.
 * @param fd The socket.
 * @param addr A pdi_sockaddr_in.
 * @param addrlen Its length.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_bind(int fd, const struct pdi_sockaddr *addr, pdi_socklen_t addrlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    ipaddress_t ip;
    uint16_t port = 0;
    if (!posixAddrIn(addr, addrlen, ip, port))
    {
        return -1;
    }
    if (POSIX_SOCK_NEW != sock->m_state)
    {
        return posixFail(EINVAL);
    }
    if (PDI_SOCK_DGRAM == sock->m_type && !sock->m_udp->bind(ip, port))
    {
        return posixFail(EADDRINUSE);
    }
    sock->m_local = ip;
    sock->m_port = port;
    sock->m_state = POSIX_SOCK_BOUND;
    return 0;
}

/**
 * @brief Makes a stream socket a listener on its bound port.
 * @param fd The socket.
 * @param backlog The most connections held waiting, up to PDI_SOMAXCONN.
 * @return 0, or -1 with pdi_errno set; EADDRINUSE when the port is taken.
 */
int pdi_listen(int fd, int backlog)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    if (PDI_SOCK_STREAM != sock->m_type)
    {
        return posixFail(EOPNOTSUPP);
    }
    if (POSIX_SOCK_LISTENING == sock->m_state)
    {
        return 0;
    }
    if (POSIX_SOCK_BOUND != sock->m_state || 0 == sock->m_port)
    {
        return posixFail(EINVAL);
    }
    sock->m_server = __i_instance.getNewTcpServerInstance();
    if (nullptr == sock->m_server)
    {
        return posixFail(ENOBUFS);
    }
    int waiting = (backlog < 1) ? 1 : (backlog > PDI_SOMAXCONN) ? PDI_SOMAXCONN : backlog;
    int32_t rc = sock->m_server->listen(sock->m_local, sock->m_port, (uint8_t)waiting);
    if (rc < 0)
    {
        pdiutil::safe_delete(sock->m_server);
        return (PDI_ERR_FAILURE == rc) ? posixFail(EADDRINUSE) : pdi_set_error(rc);
    }
    sock->m_state = POSIX_SOCK_LISTENING;
    return 0;
}

/**
 * @brief Takes the next waiting connection of a listener as a new socket.
 * @param fd The listener.
 * @param addr Set to the peer's address when not null.
 * @param addrlen In: capacity of addr; out: its length.
 * @return The new descriptor, or -1 with pdi_errno set; EAGAIN with none waiting.
 */
int pdi_accept(int fd, struct pdi_sockaddr *addr, pdi_socklen_t *addrlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    if (POSIX_SOCK_LISTENING != sock->m_state)
    {
        return posixFail(EINVAL);
    }
    while (!sock->m_server->hasClient())
    {
        if (!posixSockWaits(ofd, 0))
        {
            return posixFail(EAGAIN);
        }
        posixThreadWait(0);
    }
    iClientInterface *taken = sock->m_server->accept();
    if (nullptr == taken)
    {
        return posixFail(EAGAIN);
    }
    iTcpClientInterface *client = static_cast<iTcpClientInterface *>(taken);
    if (posixSocketCount() >= PDI_POSIX_MAX_SOCKETS)
    {
        client->close();
        pdiutil::safe_delete(client);
        return posixFail(ENFILE);
    }
    posix_sock_t *peer = posixSockMake(PDI_SOCK_STREAM);
    if (nullptr == peer)
    {
        client->close();
        pdiutil::safe_delete(client);
        return -1;
    }
    peer->m_client = client;
    peer->m_state = POSIX_SOCK_CONNECTED;
    peer->m_port = sock->m_port;
    int got = posixSockAdd(peer);
    if (got >= 0)
    {
        posixAddrOut(client->getRemoteIp(), client->getRemotePort(), addr, addrlen);
    }
    return got;
}

/**
 * @brief Connects a stream socket, or names a datagram socket's peer.
 * @param fd The socket.
 * @param addr A pdi_sockaddr_in.
 * @param addrlen Its length.
 * @return 0, or -1 with pdi_errno set; EINPROGRESS on a non-blocking socket,
 *         then EALREADY until it is up and EISCONN once it is.
 */
int pdi_connect(int fd, const struct pdi_sockaddr *addr, pdi_socklen_t addrlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    ipaddress_t ip;
    uint16_t port = 0;
    if (!posixAddrIn(addr, addrlen, ip, port))
    {
        return -1;
    }

    if (PDI_SOCK_DGRAM == sock->m_type)
    {
        sock->m_peer = ip;
        sock->m_peerport = port;
        sock->m_haspeer = true;
        return 0;
    }

    posixSockSettle(sock);
    if (POSIX_SOCK_CONNECTED == sock->m_state)
    {
        return posixFail(EISCONN);
    }
    if (POSIX_SOCK_CONNECTING == sock->m_state)
    {
        return posixFail(EALREADY);
    }
    if (POSIX_SOCK_LISTENING == sock->m_state)
    {
        return posixFail(EINVAL);
    }
    if (0 != sock->m_error)
    {
        int failed = sock->m_error;
        sock->m_error = 0;
        return posixFail(failed);
    }
    if (0 == port)
    {
        return posixFail(EINVAL);
    }

    sock->m_client = __i_instance.getNewTcpClientInstance();
    if (nullptr == sock->m_client)
    {
        return posixFail(ENOBUFS);
    }
    char host[16];
    pdiutil::string format = CHARPTR_WRAP(POSIX_IP_TEXT_FORMAT);
    __snprintf(host, sizeof(host), format.c_str(), ip.ip4[0], ip.ip4[1], ip.ip4[2], ip.ip4[3]);
    bool nonblock = 0 != (ofd->m_flags & O_NONBLOCK);
    bool waits = posixSockWaits(ofd, 0);
    sock->m_client->setTimeout((nonblock || waits) ? 0 : PDI_POSIX_CONNECT_MS);
    int16_t rc = sock->m_client->connect((const uint8_t *)host, port);

    if (PDI_ERR_AGAIN == rc)
    {
        sock->m_state = POSIX_SOCK_CONNECTING;
        sock->m_since = __i_dvc_ctrl.millis_now();
        if (!waits)
        {
            return posixFail(EINPROGRESS);
        }
        while (POSIX_SOCK_CONNECTING == sock->m_state)
        {
            posixThreadWait(0);
            posixSockSettle(sock);
        }
        if (POSIX_SOCK_CONNECTED == sock->m_state)
        {
            return 0;
        }
        int failed = sock->m_error;
        sock->m_error = 0;
        return posixFail(failed);
    }
    if (rc >= 0 && sock->m_client->connected())
    {
        sock->m_state = POSIX_SOCK_CONNECTING;
        posixSockSettle(sock);
        return 0;
    }
    sock->m_client->close();
    pdiutil::safe_delete(sock->m_client);
    if (PDI_ERR_TIMEOUT == rc)
    {
        return posixFail(ETIMEDOUT);
    }
    return (rc < 0 && PDI_ERR_FAILURE != rc) ? pdi_set_error(rc) : posixFail(ECONNREFUSED);
}

/**
 * @brief Sends once through a socket, never waiting.
 * @param ofd The socket's open file.
 * @param buf The bytes.
 * @param count How many.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param to The destination, or nullptr for the connected peer.
 * @param tolen The destination's length.
 * @return The bytes taken, or -1 with pdi_errno set.
 */
static int32_t posixSockSendOnce(posix_ofd_t *ofd, const void *buf, size_t count, int flags, const void *to, uint32_t tolen)
{
    posix_sock_t *sock = ofd->m_sock;
    if (0 != (flags & ~PDI_MSG_DONTWAIT))
    {
        return posixFail(EOPNOTSUPP);
    }
    if (nullptr == buf && count > 0)
    {
        return posixFail(EINVAL);
    }

    if (PDI_SOCK_DGRAM == sock->m_type)
    {
        ipaddress_t ip = sock->m_peer;
        uint16_t port = sock->m_peerport;
        if (nullptr != to)
        {
            if (!posixAddrIn((const struct pdi_sockaddr *)to, tolen, ip, port))
            {
                return -1;
            }
        }
        else if (!sock->m_haspeer)
        {
            return posixFail(EDESTADDRREQ);
        }
        if (count > POSIX_UDP_MAX)
        {
            return posixFail(EMSGSIZE);
        }
        if (POSIX_SOCK_NEW == sock->m_state)
        {
            if (!sock->m_udp->begin(0))
            {
                return posixFail(EADDRINUSE);
            }
            sock->m_state = POSIX_SOCK_BOUND;
        }
        int32_t sent = sock->m_udp->send((const uint8_t *)buf, (uint16_t)count, ip, port);
        return (sent < 0) ? pdi_set_error(sent) : sent;
    }

    posixSockSettle(sock);
    if (POSIX_SOCK_CONNECTING == sock->m_state)
    {
        return posixFail(EAGAIN);
    }
    if (POSIX_SOCK_CONNECTED != sock->m_state || nullptr == sock->m_client)
    {
        return posixFail(ENOTCONN);
    }
    if (sock->m_wrshut || (IO_READY_HANGUP & sock->m_client->poll(IO_READY_WRITE)))
    {
        return posixFail(EPIPE);
    }
    if (0 == count)
    {
        return 0;
    }
    int32_t sent = sock->m_client->write((const uint8_t *)buf, (uint32_t)count);
    if (sent < 0)
    {
        return pdi_set_error(sent);
    }
    return (0 == sent) ? posixFail(EAGAIN) : sent;
}

/**
 * @brief Receives once from a socket, never waiting.
 * @param ofd The socket's open file.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param from Set to the sender's address when not null.
 * @param fromlen In: capacity of from; out: its length.
 * @return The bytes received, 0 once the peer ended its sending, or -1 with pdi_errno set.
 */
static int32_t posixSockRecvOnce(posix_ofd_t *ofd, void *buf, size_t count, int flags, void *from, uint32_t *fromlen)
{
    posix_sock_t *sock = ofd->m_sock;
    if (0 != (flags & ~PDI_MSG_DONTWAIT))
    {
        return posixFail(EOPNOTSUPP);
    }
    if (nullptr == buf && count > 0)
    {
        return posixFail(EINVAL);
    }

    if (PDI_SOCK_DGRAM == sock->m_type)
    {
        if (0 != sock->m_udp->droppedCount() && !sock->m_logged)
        {
            sock->m_logged = true;
            SysLogW("POSIX: a datagram socket's queue was full, datagrams dropped\n");
        }
        ipaddress_t ip;
        uint16_t port = 0;
        uint16_t room = (count < UINT16_MAX) ? (uint16_t)count : UINT16_MAX;
        int32_t got = sock->m_udp->recvFrom((uint8_t *)buf, room, &ip, &port);
        if (PDI_ERR_AGAIN == got)
        {
            return posixFail(EAGAIN);
        }
        if (got < 0)
        {
            return pdi_set_error(got);
        }
        posixAddrOut(ip, port, from, fromlen);
        return got;
    }

    if (sock->m_rdshut)
    {
        return 0;
    }
    posixSockSettle(sock);
    if (POSIX_SOCK_CONNECTING == sock->m_state)
    {
        return posixFail(EAGAIN);
    }
    if (POSIX_SOCK_CONNECTED != sock->m_state || nullptr == sock->m_client)
    {
        return posixFail(ENOTCONN);
    }
    int32_t ready = sock->m_client->available();
    if (ready <= 0)
    {
        return sock->m_client->connected() ? ((0 == count) ? 0 : posixFail(EAGAIN)) : 0;
    }
    uint32_t take = ((size_t)ready < count) ? (uint32_t)ready : (uint32_t)count;
    int32_t got = sock->m_client->read((uint8_t *)buf, take);
    if (got < 0)
    {
        return pdi_set_error(got);
    }
    posixAddrOut(sock->m_client->getRemoteIp(), sock->m_client->getRemotePort(), from, fromlen);
    return got;
}

/**
 * @brief Sends through a socket, to an address for a datagram socket.
 * @param ofd The socket's open file.
 * @param buf The bytes.
 * @param count How many.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param to The destination, or nullptr for the connected peer.
 * @param tolen The destination's length.
 * @return The bytes taken, or -1 with pdi_errno set.
 */
int32_t posixSockSend(posix_ofd_t *ofd, const void *buf, size_t count, int flags, const void *to, uint32_t tolen)
{
    for (;;)
    {
        int32_t sent = posixSockSendOnce(ofd, buf, count, flags, to, tolen);
        if (sent >= 0 || EAGAIN != pdi_errno || !posixSockWaits(ofd, flags))
        {
            return sent;
        }
        posixThreadWait(0);
    }
}

/**
 * @brief Receives from a socket, with the sender's address when asked.
 * @param ofd The socket's open file.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param from Set to the sender's address when not null.
 * @param fromlen In: capacity of from; out: its length.
 * @return The bytes received, 0 once the peer ended its sending, or -1 with pdi_errno set.
 */
int32_t posixSockRecv(posix_ofd_t *ofd, void *buf, size_t count, int flags, void *from, uint32_t *fromlen)
{
    for (;;)
    {
        int32_t got = posixSockRecvOnce(ofd, buf, count, flags, from, fromlen);
        if (got >= 0 || EAGAIN != pdi_errno || !posixSockWaits(ofd, flags))
        {
            return got;
        }
        posixThreadWait(0);
    }
}

/**
 * @brief Sends through a connected socket.
 * @param fd The socket.
 * @param buf The bytes.
 * @param len How many.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @return The bytes taken, or -1 with pdi_errno set.
 */
pdi_ssize_t pdi_send(int fd, const void *buf, size_t len, int flags)
{
    posix_ofd_t *ofd = nullptr;
    return (nullptr != posixSocketOf(fd, ofd)) ? posixSockSend(ofd, buf, len, flags, nullptr, 0) : -1;
}

/**
 * @brief Receives from a socket.
 * @param fd The socket.
 * @param buf Destination.
 * @param len Capacity of buf in bytes.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @return The bytes received, 0 once the peer ended its sending, or -1 with pdi_errno
 *         set; EAGAIN with nothing yet.
 */
pdi_ssize_t pdi_recv(int fd, void *buf, size_t len, int flags)
{
    posix_ofd_t *ofd = nullptr;
    return (nullptr != posixSocketOf(fd, ofd)) ? posixSockRecv(ofd, buf, len, flags, nullptr, nullptr) : -1;
}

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
pdi_ssize_t pdi_sendto(int fd, const void *buf, size_t len, int flags, const struct pdi_sockaddr *to, pdi_socklen_t tolen)
{
    posix_ofd_t *ofd = nullptr;
    return (nullptr != posixSocketOf(fd, ofd)) ? posixSockSend(ofd, buf, len, flags, to, tolen) : -1;
}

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
pdi_ssize_t pdi_recvfrom(int fd, void *buf, size_t len, int flags, struct pdi_sockaddr *from, pdi_socklen_t *fromlen)
{
    posix_ofd_t *ofd = nullptr;
    return (nullptr != posixSocketOf(fd, ofd)) ? posixSockRecv(ofd, buf, len, flags, from, fromlen) : -1;
}

/**
 * @brief Ends receiving, sending or both on a socket. Ending sending lets the
 *        peer read the end while this socket still reads; a connection with no
 *        half close ends whole.
 * @param fd The socket.
 * @param how PDI_SHUT_RD, PDI_SHUT_WR or PDI_SHUT_RDWR.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_shutdown(int fd, int how)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    if (PDI_SHUT_RD != how && PDI_SHUT_WR != how && PDI_SHUT_RDWR != how)
    {
        return posixFail(EINVAL);
    }
    posixSockSettle(sock);
    if (PDI_SOCK_STREAM == sock->m_type && POSIX_SOCK_CONNECTED != sock->m_state)
    {
        return posixFail(ENOTCONN);
    }
    if (PDI_SHUT_WR != how)
    {
        sock->m_rdshut = true;
    }
    if (PDI_SHUT_RD != how)
    {
        sock->m_wrshut = true;
    }
    if (nullptr != sock->m_client)
    {
        io_shut_t side = (PDI_SHUT_RDWR == how) ? IO_SHUT_BOTH : ((PDI_SHUT_WR == how) ? IO_SHUT_WRITE : IO_SHUT_READ);
        pdi_err_t rc = sock->m_client->shutdown(side);
        if (PDI_ERR_NOT_SUPPORTED == rc && PDI_SHUT_RD != how)
        {
            sock->m_client->disconnect();
        }
        else if (PDI_OK != rc && PDI_ERR_NOT_SUPPORTED != rc)
        {
            return posixFail(pdi_err_to_errno(rc));
        }
    }
    return 0;
}

/**
 * @brief The int an option's value holds, checked.
 * @param optval The value.
 * @param optlen Its length.
 * @param out Set to the int.
 * @return false with EINVAL set for a value too short.
 */
static bool posixOptInt(const void *optval, pdi_socklen_t optlen, int &out)
{
    if (nullptr == optval || optlen < sizeof(int))
    {
        posixFail(EINVAL);
        return false;
    }
    memcpy(&out, optval, sizeof(int));
    return true;
}

/**
 * @brief Sets a socket option.
 * @param fd The socket.
 * @param level PDI_SOL_SOCKET or PDI_IPPROTO_TCP.
 * @param optname PDI_SO_KEEPALIVE, PDI_SO_REUSEADDR, PDI_SO_RCVBUF or PDI_TCP_NODELAY.
 * @param optval An int.
 * @param optlen Its length.
 * @return 0, or -1 with pdi_errno set; ENOPROTOOPT for another option.
 */
int pdi_setsockopt(int fd, int level, int optname, const void *optval, pdi_socklen_t optlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    int value = 0;
    if (nullptr == sock || !posixOptInt(optval, optlen, value))
    {
        return -1;
    }
    if (PDI_IPPROTO_TCP == level && PDI_TCP_NODELAY == optname && PDI_SOCK_STREAM == sock->m_type)
    {
        sock->m_nodelay = (0 != value);
        if (nullptr != sock->m_client)
        {
            sock->m_client->setNoDelay(sock->m_nodelay);
        }
        return 0;
    }
    if (PDI_SOL_SOCKET != level)
    {
        return posixFail(ENOPROTOOPT);
    }
    switch (optname)
    {
    case PDI_SO_REUSEADDR:
        return 0;
    case PDI_SO_KEEPALIVE:
        if (PDI_SOCK_STREAM != sock->m_type)
        {
            return posixFail(ENOPROTOOPT);
        }
        sock->m_keepalive = (0 != value);
        if (nullptr != sock->m_client && sock->m_keepalive)
        {
            sock->m_client->setKeepAlive(POSIX_KEEPALIVE_IDLE_S, POSIX_KEEPALIVE_INTERVAL_S, POSIX_KEEPALIVE_COUNT);
        }
        return 0;
    case PDI_SO_RCVBUF:
        if (PDI_SOCK_DGRAM != sock->m_type)
        {
            return posixFail(ENOPROTOOPT);
        }
        if (value <= (int)UDP_QUEUE_HEADER || value > UINT16_MAX)
        {
            return posixFail(EINVAL);
        }
        return sock->m_udp->setReceiveQueue((uint16_t)value) ? 0 : posixFail(ENOMEM);
    default:
        return posixFail(ENOPROTOOPT);
    }
}

/**
 * @brief Reads a socket option.
 * @param fd The socket.
 * @param level PDI_SOL_SOCKET or PDI_IPPROTO_TCP.
 * @param optname An option pdi_setsockopt takes, PDI_SO_ERROR or PDI_SO_TYPE.
 * @param optval Set to an int.
 * @param optlen In: capacity of optval; out: its length.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_getsockopt(int fd, int level, int optname, void *optval, pdi_socklen_t *optlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    if (nullptr == optval || nullptr == optlen || *optlen < sizeof(int))
    {
        return posixFail(EINVAL);
    }
    int value = 0;
    if (PDI_IPPROTO_TCP == level && PDI_TCP_NODELAY == optname && PDI_SOCK_STREAM == sock->m_type)
    {
        value = sock->m_nodelay ? 1 : 0;
    }
    else if (PDI_SOL_SOCKET != level)
    {
        return posixFail(ENOPROTOOPT);
    }
    else if (PDI_SO_ERROR == optname)
    {
        posixSockSettle(sock);
        value = sock->m_error;
        sock->m_error = 0;
    }
    else if (PDI_SO_TYPE == optname)
    {
        value = sock->m_type;
    }
    else if (PDI_SO_KEEPALIVE == optname && PDI_SOCK_STREAM == sock->m_type)
    {
        value = sock->m_keepalive ? 1 : 0;
    }
    else if (PDI_SO_RCVBUF == optname && PDI_SOCK_DGRAM == sock->m_type)
    {
        value = sock->m_udp->receiveQueueSize();
    }
    else if (PDI_SO_REUSEADDR == optname)
    {
        value = 0;
    }
    else
    {
        return posixFail(ENOPROTOOPT);
    }
    memcpy(optval, &value, sizeof(int));
    *optlen = sizeof(int);
    return 0;
}

/**
 * @brief The local address of a socket.
 * @param fd The socket.
 * @param addr Set to the address.
 * @param addrlen In: capacity of addr; out: its length.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_getsockname(int fd, struct pdi_sockaddr *addr, pdi_socklen_t *addrlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    if (nullptr == addr || nullptr == addrlen)
    {
        return posixFail(EINVAL);
    }
    posixSockSettle(sock);
    if (nullptr != sock->m_client && POSIX_SOCK_CONNECTED == sock->m_state)
    {
        posixAddrOut(sock->m_client->getLocalIp(), sock->m_client->getLocalPort(), addr, addrlen);
    }
    else
    {
        posixAddrOut(ipaddress_t(), sock->m_port, addr, addrlen);
    }
    return 0;
}

/**
 * @brief The peer address of a connected socket.
 * @param fd The socket.
 * @param addr Set to the address.
 * @param addrlen In: capacity of addr; out: its length.
 * @return 0, or -1 with pdi_errno set; ENOTCONN with no peer.
 */
int pdi_getpeername(int fd, struct pdi_sockaddr *addr, pdi_socklen_t *addrlen)
{
    posix_ofd_t *ofd = nullptr;
    posix_sock_t *sock = posixSocketOf(fd, ofd);
    if (nullptr == sock)
    {
        return -1;
    }
    if (nullptr == addr || nullptr == addrlen)
    {
        return posixFail(EINVAL);
    }
    posixSockSettle(sock);
    if (nullptr != sock->m_client && POSIX_SOCK_CONNECTED == sock->m_state)
    {
        posixAddrOut(sock->m_client->getRemoteIp(), sock->m_client->getRemotePort(), addr, addrlen);
        return 0;
    }
    if (PDI_SOCK_DGRAM == sock->m_type && sock->m_haspeer)
    {
        posixAddrOut(sock->m_peer, sock->m_peerport, addr, addrlen);
        return 0;
    }
    return posixFail(ENOTCONN);
}

#endif
