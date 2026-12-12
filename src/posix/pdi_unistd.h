/********************************* POSIX unistd *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Reading, writing and moving through a descriptor, and the calls on a path. The
descriptors 0 to 2 are the calling session's standard streams; a call that would
wait for input answers EAGAIN, as the loop never waits.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_UNISTD_H_
#define _PDI_UNISTD_H_

#include "pdi_fcntl.h"
#include "pdi_time.h"

#ifdef ENABLE_POSIX_API

#if defined(__has_include)
#if __has_include(<unistd.h>)
#include <unistd.h>
#endif
#endif

#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_CUR
#define SEEK_CUR 1
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif
#ifndef F_OK
#define F_OK 0
#endif
#ifndef X_OK
#define X_OK 1
#endif
#ifndef W_OK
#define W_OK 2
#endif
#ifndef R_OK
#define R_OK 4
#endif
#ifndef ESPIPE
#define ESPIPE 29
#endif

typedef int64_t pdi_off_t;
typedef int32_t pdi_ssize_t;

/**
 * @brief Closes a descriptor. The standard streams 0 to 2 stay with the session.
 * @param fd The descriptor.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_close(int fd);

/**
 * @brief Reads from a descriptor, moving its position by what it read.
 * @param fd The descriptor.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @return The bytes read, 0 at the end of a file, or -1 with pdi_errno set;
 *         EAGAIN when the standard input has nothing yet.
 */
pdi_ssize_t pdi_read(int fd, void *buf, size_t count);

/**
 * @brief Writes to a descriptor, moving its position by what it wrote.
 * @param fd The descriptor.
 * @param buf The bytes.
 * @param count How many bytes.
 * @return The bytes written, or -1 with pdi_errno set.
 */
pdi_ssize_t pdi_write(int fd, const void *buf, size_t count);

/**
 * @brief Moves the position of a descriptor.
 * @param fd The descriptor.
 * @param offset Where to, from whence.
 * @param whence SEEK_SET, SEEK_CUR or SEEK_END.
 * @return The new position, or -1 with pdi_errno set; ESPIPE on a stream,
 *         EINVAL for SEEK_END on a file read by its path.
 */
pdi_off_t pdi_lseek(int fd, pdi_off_t offset, int whence);

/**
 * @brief Pushes what a descriptor still holds out to storage.
 * @param fd The descriptor.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fsync(int fd);

/**
 * @brief Sets the size of a file open for writing, filling with zero bytes when
 *        it grows.
 * @param fd The descriptor.
 * @param length The size the file is to have.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_ftruncate(int fd, pdi_off_t length);

/**
 * @brief Names what a descriptor names with the caller's lowest free descriptor
 *        from 3 up; both share one position.
 * @param fd The descriptor.
 * @return The new descriptor, or -1 with pdi_errno set.
 */
int pdi_dup(int fd);

/**
 * @brief Names what a descriptor names with a chosen descriptor from 3 up,
 *        closing what that one named before.
 * @param fd The descriptor.
 * @param fd2 The descriptor wanted.
 * @return fd2, or -1 with pdi_errno set.
 */
int pdi_dup2(int fd, int fd2);

#endif

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

/**
 * @brief Removes a file.
 * @param path The path of the file.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_unlink(const char *path);

/**
 * @brief Removes an empty directory.
 * @param path The path of the directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_rmdir(const char *path);

/**
 * @brief Gives a file or directory a new path, replacing a file already there.
 * @param oldpath The current path.
 * @param newpath The new path.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_rename(const char *oldpath, const char *newpath);

/**
 * @brief Whether the caller may reach a path in the ways asked.
 * @param path The path.
 * @param amode F_OK, or any of R_OK, W_OK and X_OK.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_access(const char *path, int amode);

/**
 * @brief Copies the caller's working directory into buf.
 * @param buf Destination.
 * @param size Capacity of buf in bytes.
 * @return buf, or nullptr with pdi_errno set; ERANGE when buf is too small.
 */
char *pdi_getcwd(char *buf, size_t size);

/**
 * @brief Makes a directory the caller's working directory.
 * @param path The directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_chdir(const char *path);

#endif

#ifdef ENABLE_POSIX_API

typedef int32_t pdi_pid_t;
typedef uint16_t pdi_uid_t;
typedef uint16_t pdi_gid_t;

/**
 * @brief The id of the task running the caller, as ps shows it.
 * @return The id, 0 when no task is running.
 */
pdi_pid_t pdi_getpid();

/**
 * @brief The user the caller acts as; 0, root, with no session.
 * @return The user id.
 */
pdi_uid_t pdi_getuid();

/**
 * @brief The group the caller acts as; 0 with no session.
 * @return The group id.
 */
pdi_gid_t pdi_getgid();

/**
 * @brief Whether a descriptor is a terminal: a standard stream of a session.
 * @param fd The descriptor.
 * @return 1, or 0 with pdi_errno set; ENOTTY for a file, EBADF for no descriptor.
 */
int pdi_isatty(int fd);

/**
 * @brief Pauses the caller. The loop never waits, so it answers at once.
 * @param seconds How long.
 * @return The seconds not slept: all of them, or 0 for a pause of nothing.
 */
unsigned int pdi_sleep(unsigned int seconds);

/**
 * @brief Pauses the caller. The loop never waits, so it answers at once.
 * @param usec How long, in microseconds.
 * @return 0 for a pause of nothing, else -1 with EAGAIN.
 */
int pdi_usleep(uint32_t usec);

#endif

#endif
