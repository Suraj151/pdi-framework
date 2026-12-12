/********************************** POSIX poll ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Which descriptors are ready: a file always is, a standard stream and a socket
when the framework's own stream, client, listener or datagram queue says so.
The loop never waits, so a timeout is never waited out: with nothing ready the
call answers at once that nothing is.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include "pdi_poll.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"
#include <interface/pdi.h>
#include <utility/iIOInterface.h>
#ifdef ENABLE_NETWORK_SERVICE
#include "pdi_socket.h"
#include <interface/pdi/middlewares/iClientInterface.h>
#include <interface/pdi/middlewares/iServerInterface.h>
#endif

/**
 * @brief What a standard stream is ready for.
 * @param stdio 0, 1 or 2.
 * @return The ready marks, PDI_POLLNVAL when the caller has no session.
 */
static short posixStdioReady(int stdio)
{
    iTerminalInterface *stream = posixStdio(stdio);
    if (nullptr == stream)
    {
        return PDI_POLLNVAL;
    }
    if (0 == stdio)
    {
        return (stream->poll(IO_READY_READ) & IO_READY_READ) ? PDI_POLLIN : 0;
    }
    return PDI_POLLOUT;
}

#ifdef ENABLE_NETWORK_SERVICE
/**
 * @brief What a socket is ready for.
 * @param sock The socket.
 * @return The ready marks.
 */
static short posixSocketReady(posix_sock_t *sock)
{
    if (PDI_SOCK_DGRAM == sock->m_type)
    {
        return (short)(PDI_POLLOUT | ((sock->m_udp->poll(IO_READY_READ) & IO_READY_READ) ? PDI_POLLIN : 0));
    }
    posixSockSettle(sock);
    switch (sock->m_state)
    {
    case POSIX_SOCK_LISTENING:
        return (nullptr != sock->m_server && sock->m_server->hasClient()) ? PDI_POLLIN : 0;
    case POSIX_SOCK_CONNECTING:
        return 0;
    case POSIX_SOCK_CONNECTED:
    {
        io_ready_t io = sock->m_client->poll(IO_READY_READ | IO_READY_WRITE);
        short ready = ((io & IO_READY_READ) || sock->m_rdshut) ? PDI_POLLIN : 0;
        if (io & IO_READY_WRITE) ready |= PDI_POLLOUT;
        if (io & IO_READY_HANGUP) ready |= PDI_POLLHUP;
        if (io & IO_READY_ERROR) ready |= PDI_POLLERR;
        return ready;
    }
    default:
        return (0 != sock->m_error) ? (short)(PDI_POLLOUT | PDI_POLLERR | PDI_POLLHUP) : PDI_POLLHUP;
    }
}
#endif

/**
 * @brief What a descriptor is ready for.
 * @param fd The descriptor.
 * @return The ready marks, PDI_POLLNVAL for one the caller does not hold.
 */
static short posixReady(int fd)
{
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (stdio >= 0)
    {
        return posixStdioReady(stdio);
    }
    if (nullptr == ofd)
    {
        return PDI_POLLNVAL;
    }
#ifdef ENABLE_NETWORK_SERVICE
    if (POSIX_OFD_SOCKET == ofd->m_kind)
    {
        return posixSocketReady(ofd->m_sock);
    }
#endif
    return (short)(PDI_POLLIN | PDI_POLLOUT);
}

/**
 * @brief Marks which descriptors are ready for what they were asked.
 * @param fds The descriptors, each with the events asked; a negative fd is
 *        passed over.
 * @param nfds How many.
 * @param timeout Milliseconds a thread waits for one to be ready, -1 without
 *        end; the loop never waits.
 * @return How many have something marked, 0 when none, or -1 with pdi_errno set.
 */
int pdi_poll(struct pdi_pollfd *fds, pdi_nfds_t nfds, int timeout)
{
    if (nullptr == fds && nfds > 0)
    {
        return posixFail(EINVAL);
    }
    uint32_t start = __i_dvc_ctrl.millis_now();
    for (;;)
    {
        int marked = 0;
        for (pdi_nfds_t i = 0; i < nfds; i++)
        {
            fds[i].revents = 0;
            if (fds[i].fd < 0)
            {
                continue;
            }
            short ready = posixReady(fds[i].fd);
            short always = (short)(PDI_POLLERR | PDI_POLLHUP | PDI_POLLNVAL);
            fds[i].revents = (short)(ready & (fds[i].events | always));
            marked += (0 != fds[i].revents) ? 1 : 0;
        }
        bool expired = (timeout >= 0) && ((uint32_t)(__i_dvc_ctrl.millis_now() - start) >= (uint32_t)timeout);
        if (0 != marked || 0 == timeout || expired || !posixInThread())
        {
            return marked;
        }
        posixThreadWait(0);
    }
}

/**
 * @brief Keeps in each set only the descriptors ready for it.
 * @param nfds One more than the highest descriptor in any set.
 * @param readfds Descriptors to read, or nullptr.
 * @param writefds Descriptors to write, or nullptr.
 * @param exceptfds Descriptors with an error waiting, or nullptr.
 * @param timeout Accepted and never waited out.
 * @return How many marks the sets hold, or -1 with pdi_errno set; EBADF for a
 *         descriptor the caller does not hold.
 */
int pdi_select(int nfds, struct pdi_fd_set *readfds, struct pdi_fd_set *writefds, struct pdi_fd_set *exceptfds, struct pdi_timeval *timeout)
{
    if (nfds < 0 || nfds > PDI_FD_SETSIZE)
    {
        return posixFail(EINVAL);
    }
    struct pdi_fd_set rd, wr, ex;
    PDI_FD_ZERO(&rd);
    PDI_FD_ZERO(&wr);
    PDI_FD_ZERO(&ex);
    int marks = 0;
    for (int fd = 0; fd < nfds; fd++)
    {
        bool r = nullptr != readfds && PDI_FD_ISSET(fd, readfds);
        bool w = nullptr != writefds && PDI_FD_ISSET(fd, writefds);
        bool e = nullptr != exceptfds && PDI_FD_ISSET(fd, exceptfds);
        if (!r && !w && !e)
        {
            continue;
        }
        short ready = posixReady(fd);
        if (0 != (ready & PDI_POLLNVAL))
        {
            return posixFail(EBADF);
        }
        if (r && 0 != (ready & (PDI_POLLIN | PDI_POLLHUP | PDI_POLLERR)))
        {
            PDI_FD_SET(fd, &rd);
            marks++;
        }
        if (w && 0 != (ready & (PDI_POLLOUT | PDI_POLLERR)))
        {
            PDI_FD_SET(fd, &wr);
            marks++;
        }
        if (e && 0 != (ready & PDI_POLLERR))
        {
            PDI_FD_SET(fd, &ex);
            marks++;
        }
    }
    if (nullptr != readfds) *readfds = rd;
    if (nullptr != writefds) *writefds = wr;
    if (nullptr != exceptfds) *exceptfds = ex;
    return marks;
}

#endif
