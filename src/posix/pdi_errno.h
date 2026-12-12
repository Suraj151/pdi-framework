/********************************* POSIX errno ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The error number of the POSIX layer. Each caller has its own: a shell session,
a task, or a caller with neither. The numbers are the toolchain's own, so code
that compares against its libc names reads them unchanged.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_ERRNO_H_
#define _PDI_ERRNO_H_

#include "PosixConfig.h"

#ifdef ENABLE_POSIX_API

#include <errno.h>

#ifndef EPERM
#define EPERM 1
#endif
#ifndef ENOENT
#define ENOENT 2
#endif
#ifndef EINTR
#define EINTR 4
#endif
#ifndef EIO
#define EIO 5
#endif
#ifndef EBADF
#define EBADF 9
#endif
#ifndef EAGAIN
#define EAGAIN 11
#endif
#ifndef ENOMEM
#define ENOMEM 12
#endif
#ifndef EACCES
#define EACCES 13
#endif
#ifndef EBUSY
#define EBUSY 16
#endif
#ifndef EEXIST
#define EEXIST 17
#endif
#ifndef ENODEV
#define ENODEV 19
#endif
#ifndef ENOTDIR
#define ENOTDIR 20
#endif
#ifndef EISDIR
#define EISDIR 21
#endif
#ifndef EINVAL
#define EINVAL 22
#endif
#ifndef ENFILE
#define ENFILE 23
#endif
#ifndef EMFILE
#define EMFILE 24
#endif
#ifndef ENOTTY
#define ENOTTY 25
#endif
#ifndef EFBIG
#define EFBIG 27
#endif
#ifndef ENOSPC
#define ENOSPC 28
#endif
#ifndef EROFS
#define EROFS 30
#endif
#ifndef ERANGE
#define ERANGE 34
#endif
#ifndef ECHILD
#define ECHILD 10
#endif
#ifndef ENOEXEC
#define ENOEXEC 8
#endif
#ifndef ENOSYS
#define ENOSYS 88
#endif
#ifndef ENOTEMPTY
#define ENOTEMPTY 90
#endif
#ifndef ENAMETOOLONG
#define ENAMETOOLONG 91
#endif
#ifndef ECONNRESET
#define ECONNRESET 104
#endif
#ifndef ECONNREFUSED
#define ECONNREFUSED 111
#endif
#ifndef ETIMEDOUT
#define ETIMEDOUT 116
#endif
#ifndef EOVERFLOW
#define EOVERFLOW 139
#endif
#ifndef ECANCELED
#define ECANCELED 140
#endif
#ifndef EILSEQ
#define EILSEQ 138
#endif
#ifndef ENOTSUP
#define ENOTSUP 134
#endif
#ifndef EPIPE
#define EPIPE 32
#endif
#ifndef EOPNOTSUPP
#define EOPNOTSUPP 95
#endif
#ifndef ENOBUFS
#define ENOBUFS 105
#endif
#ifndef EAFNOSUPPORT
#define EAFNOSUPPORT 106
#endif
#ifndef EPROTOTYPE
#define EPROTOTYPE 107
#endif
#ifndef ENOTSOCK
#define ENOTSOCK 108
#endif
#ifndef ENOPROTOOPT
#define ENOPROTOOPT 109
#endif
#ifndef EADDRINUSE
#define EADDRINUSE 112
#endif
#ifndef ECONNABORTED
#define ECONNABORTED 113
#endif
#ifndef ENETUNREACH
#define ENETUNREACH 114
#endif
#ifndef EHOSTUNREACH
#define EHOSTUNREACH 118
#endif
#ifndef EINPROGRESS
#define EINPROGRESS 119
#endif
#ifndef EALREADY
#define EALREADY 120
#endif
#ifndef EDESTADDRREQ
#define EDESTADDRREQ 121
#endif
#ifndef EMSGSIZE
#define EMSGSIZE 122
#endif
#ifndef EPROTONOSUPPORT
#define EPROTONOSUPPORT 123
#endif
#ifndef EISCONN
#define EISCONN 127
#endif
#ifndef ENOTCONN
#define ENOTCONN 128
#endif
#ifndef ESRCH
#define ESRCH 3
#endif
#ifndef EDEADLK
#define EDEADLK 45
#endif

/**
 * @brief Where the calling context keeps its error number.
 * @return The error number of the caller, never null.
 */
int *pdi_errno_location();

#define pdi_errno (*pdi_errno_location())       /* the caller's error number */

/**
 * @brief The error number a framework code stands for.
 * @param err A pdi_err_t code, or any negative code the framework returns.
 * @return The error number, 0 for a code that is not an error.
 */
int pdi_err_to_errno(int32_t err);

/**
 * @brief Records a failed framework call as the caller's error, keeping the
 *        code so its text names the failure in full.
 * @param err The code the framework call returned.
 * @return -1, what a failed call answers.
 */
int pdi_set_error(int32_t err);

/**
 * @brief The words for an error number. The text is held for the caller until
 *        its next call to this function.
 * @param errnum The error number.
 * @return The text, never null.
 */
const char *pdi_strerror(int errnum);

/**
 * @brief Copies the words for an error number into the caller's buffer.
 * @param errnum The error number.
 * @param buf Destination.
 * @param len Capacity of buf in bytes.
 * @return 0, or ERANGE when buf cannot hold the whole text.
 */
int pdi_strerror_r(int errnum, char *buf, size_t len);

#endif

#endif
