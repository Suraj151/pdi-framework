/********************************* POSIX fcntl ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Opening a file of the framework's file system as a descriptor. The flag values
are the toolchain's own where it has them.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_FCNTL_H_
#define _PDI_FCNTL_H_

#include "pdi_errno.h"

#ifdef ENABLE_POSIX_API

#if defined(__has_include)
#if __has_include(<fcntl.h>)
#include <fcntl.h>
#endif
#endif

#ifndef O_RDONLY
#define O_RDONLY 0
#endif
#ifndef O_WRONLY
#define O_WRONLY 1
#endif
#ifndef O_RDWR
#define O_RDWR 2
#endif
#ifndef O_ACCMODE
#define O_ACCMODE 3
#endif
#ifndef O_APPEND
#define O_APPEND 0x0008
#endif
#ifndef O_CREAT
#define O_CREAT 0x0200
#endif
#ifndef O_TRUNC
#define O_TRUNC 0x0400
#endif
#ifndef O_EXCL
#define O_EXCL 0x0800
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x4000
#endif

#ifndef F_GETFL
#define F_GETFL 3
#endif
#ifndef F_SETFL
#define F_SETFL 4
#endif

typedef uint16_t pdi_mode_t;

/**
 * @brief Reads or sets a descriptor's status flags.
 * @param fd The descriptor.
 * @param cmd F_GETFL, or F_SETFL with the flags as arg; only O_NONBLOCK and
 *        O_APPEND are taken, the access mode stays as opened.
 * @param arg The flags for F_SETFL.
 * @return The flags for F_GETFL, 0 for F_SETFL, or -1 with pdi_errno set.
 */
int pdi_fcntl(int fd, int cmd, int arg = 0);

#ifdef ENABLE_STORAGE_SERVICE

/**
 * @brief Opens a file as the caller's lowest free descriptor from 3 up.
 * @param path The path of the file.
 * @param flags O_RDONLY, O_WRONLY or O_RDWR with O_CREAT, O_EXCL, O_TRUNC,
 *        O_APPEND or O_NONBLOCK.
 * @param mode With O_CREAT, the permissions a file made here gets, less the
 *        caller's umask.
 * @return The descriptor, or -1 with pdi_errno set. A file of a mount that
 *         opens no handle, such as /proc, opens O_RDONLY only and is read by
 *         its path; any other mode answers ENOTSUP.
 */
int pdi_open(const char *path, int flags, pdi_mode_t mode = 0666);

#endif

#endif

#endif
