/******************************** POSIX dirent ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Reading a directory an entry at a time, so a directory of any size is read
without holding its whole listing. An open directory is held on the heap by
the caller's context until it is closed or the caller is gone.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_DIRENT_H_
#define _PDI_DIRENT_H_

#include "pdi_errno.h"

#ifdef ENABLE_POSIX_API

#define PDI_DT_UNKNOWN 0        /* the entry's type is not known */
#define PDI_DT_CHR 2            /* a character device */
#define PDI_DT_DIR 4            /* a directory */
#define PDI_DT_BLK 6            /* a block device */
#define PDI_DT_REG 8            /* a regular file */
#define PDI_DT_LNK 10           /* a symbolic link */

struct pdi_dirent {
    uint8_t d_type;
    char d_name[PDI_NAME_MAX + 1];
};

#ifdef ENABLE_STORAGE_SERVICE

typedef struct posix_dir_t PDI_DIR;

/**
 * @brief Opens a directory to read its entries.
 * @param path The path of the directory.
 * @return The open directory, or nullptr with pdi_errno set.
 */
PDI_DIR *pdi_opendir(const char *path);

/**
 * @brief Reads the next entry of an open directory. The entry is held in the
 *        directory until its next read.
 * @param dirp The open directory.
 * @return The entry, or nullptr at the end with pdi_errno untouched, or nullptr
 *         with pdi_errno set; EOVERFLOW for a name longer than PDI_NAME_MAX,
 *         after which the next read goes on.
 */
struct pdi_dirent *pdi_readdir(PDI_DIR *dirp);

/**
 * @brief Starts an open directory over from its first entry.
 * @param dirp The open directory.
 */
void pdi_rewinddir(PDI_DIR *dirp);

/**
 * @brief Closes an open directory.
 * @param dirp The open directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_closedir(PDI_DIR *dirp);

#endif

#endif

#endif
