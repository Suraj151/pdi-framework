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

#ifndef _PDI_POLL_H_
#define _PDI_POLL_H_

#include "pdi_unistd.h"

#ifdef ENABLE_POSIX_API

#define PDI_POLLIN 0x001        /* there is something to read, or the peer ended its sending */
#define PDI_POLLPRI 0x002       /* accepted; never reported */
#define PDI_POLLOUT 0x004       /* a write would be taken */
#define PDI_POLLERR 0x008       /* an error waits, such as a connect that failed */
#define PDI_POLLHUP 0x010       /* both directions closed or reset, or the socket is not connected */
#define PDI_POLLNVAL 0x020      /* not a descriptor the caller holds */

#define PDI_FD_SETSIZE (POSIX_STDIO_FDS + PDI_POSIX_MAX_FDS)    /* descriptors a set holds */

struct pdi_pollfd {
    int fd;
    short events;
    short revents;
};

typedef uint32_t pdi_nfds_t;

struct pdi_fd_set {
    uint32_t fds_bits[(PDI_FD_SETSIZE + 31) / 32];
};

struct pdi_timeval {
    int64_t tv_sec;
    int32_t tv_usec;
};

#define PDI_FD_ZERO(s) memset((s), 0, sizeof(struct pdi_fd_set))                                   /* empties a set */
#define PDI_FD_SET(fd, s) ((s)->fds_bits[(fd) / 32] |= (1u << ((fd) % 32)))                          /* adds fd to a set */
#define PDI_FD_CLR(fd, s) ((s)->fds_bits[(fd) / 32] &= ~(1u << ((fd) % 32)))                         /* takes fd out of a set */
#define PDI_FD_ISSET(fd, s) (0 != ((s)->fds_bits[(fd) / 32] & (1u << ((fd) % 32))))                  /* fd is in a set */

/**
 * @brief Marks which descriptors are ready for what they were asked.
 * @param fds The descriptors, each with the events asked; a negative fd is
 *        passed over.
 * @param nfds How many.
 * @param timeout Milliseconds a thread waits for one to be ready, -1 without
 *        end; the loop never waits.
 * @return How many have something marked, 0 when none, or -1 with pdi_errno set.
 */
int pdi_poll(struct pdi_pollfd *fds, pdi_nfds_t nfds, int timeout);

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
int pdi_select(int nfds, struct pdi_fd_set *readfds, struct pdi_fd_set *writefds, struct pdi_fd_set *exceptfds, struct pdi_timeval *timeout);

#endif

#endif
