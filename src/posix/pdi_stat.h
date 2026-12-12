/********************************* POSIX stat *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

What a file or directory is, and making directories and changing permissions.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_STAT_H_
#define _PDI_STAT_H_

#include "pdi_unistd.h"
#include "pdi_time.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#define PDI_S_IFMT 0170000      /* the type bits of a mode */
#define PDI_S_IFDIR 0040000     /* a directory */
#define PDI_S_IFCHR 0020000     /* a character device */
#define PDI_S_IFBLK 0060000     /* a block device */
#define PDI_S_IFREG 0100000     /* a regular file */
#define PDI_S_IFLNK 0120000     /* a symbolic link */
#define PDI_S_IFSOCK 0140000    /* a socket */

#define PDI_S_ISDIR(m) (PDI_S_IFDIR == ((m) & PDI_S_IFMT))     /* the mode is a directory's */
#define PDI_S_ISREG(m) (PDI_S_IFREG == ((m) & PDI_S_IFMT))     /* the mode is a regular file's */
#define PDI_S_ISCHR(m) (PDI_S_IFCHR == ((m) & PDI_S_IFMT))     /* the mode is a character device's */

#ifndef st_mtime
#define st_mtime st_mtim.tv_sec     /* seconds of the last change to the content */
#endif
#ifndef st_ctime
#define st_ctime st_ctim.tv_sec     /* seconds of the last change to the entry */
#endif

struct pdi_stat {
    uint32_t st_mode;
    uint16_t st_nlink;
    uint16_t st_uid;
    uint16_t st_gid;
    pdi_off_t st_size;
    struct pdi_timespec st_mtim;
    struct pdi_timespec st_ctim;
};

/**
 * @brief What a path names.
 * @param path The path.
 * @param buf Filled with what it is.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_stat(const char *path, struct pdi_stat *buf);

/**
 * @brief What a descriptor names; a standard stream is a character device, and
 *        an open file's size is its size now, written or not.
 * @param fd The descriptor.
 * @param buf Filled with what it is.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fstat(int fd, struct pdi_stat *buf);

/**
 * @brief Makes a directory.
 * @param path The path of the directory.
 * @param mode Its permissions, less the caller's umask.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_mkdir(const char *path, pdi_mode_t mode);

/**
 * @brief Sets the permissions of a file or directory; only its owner or root may.
 * @param path The path.
 * @param mode The permissions.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_chmod(const char *path, pdi_mode_t mode);

/**
 * @brief Sets the permissions the caller's new files and directories leave out.
 * @param mask The bits to leave out.
 * @return The mask before.
 */
pdi_mode_t pdi_umask(pdi_mode_t mask);

#endif

#endif
