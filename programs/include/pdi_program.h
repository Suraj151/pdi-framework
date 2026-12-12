/******************************** pdi program *********************************
GENERATED FILE, DO NOT EDIT: run python3 scripts/gen_program_exports.py instead.

This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The one header a program loaded with exec includes: the POSIX layer's calls,
types and values in plain C, taken from the pdi_*.h headers. Every call is
declared; a call the device's build leaves out refuses the load. Referring to
pdi_abi_major_1 makes a device with other calls refuse the program.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _PDI_PROGRAM_H_
#define _PDI_PROGRAM_H_

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PDI_NAME_MAX
#define PDI_NAME_MAX 255        /* longest entry name a directory read hands back */
#endif
#ifndef PDI_POSIX_KEYS_MAX
#define PDI_POSIX_KEYS_MAX 8            /* thread specific data keys made at once */
#endif
#ifndef PDI_POSIX_MAX_FDS
#define PDI_POSIX_MAX_FDS 8     /* descriptors from 3 up a caller can hold at once */
#endif
#ifndef PDI_POSIX_MAX_SOCKETS
#define PDI_POSIX_MAX_SOCKETS 2         /* sockets every caller together may hold, so the shell, ssh and the portal keep theirs */
#endif
#ifndef PDI_POSIX_MQ_MAXMSG
#define PDI_POSIX_MQ_MAXMSG 8           /* messages a queue holds when its attributes name none */
#endif
#ifndef PDI_POSIX_MQ_MSGSIZE
#define PDI_POSIX_MQ_MSGSIZE 64         /* bytes a message may take when its attributes name none */
#endif
#ifndef PDI_POSIX_MQ_NAME_MAX
#define PDI_POSIX_MQ_NAME_MAX 15        /* characters a queue name may have after its leading slash */
#endif
#ifndef PDI_POSIX_THREAD_STACK_MIN
#define PDI_POSIX_THREAD_STACK_MIN 1024 /* the least stack a thread may be given */
#endif
#ifndef POSIX_STDIO_FDS
#define POSIX_STDIO_FDS 3       /* descriptors 0 to 2 follow the session's standard streams */
#endif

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
int pdi_fcntl(int fd, int cmd, int arg);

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
int pdi_open(const char *path, int flags, pdi_mode_t mode);

#define PDI_CLOCK_REALTIME 0    /* the wall clock, seconds since the Unix epoch */
#define PDI_CLOCK_MONOTONIC 1   /* the time since boot, never set back */

typedef int64_t pdi_time_t;
typedef int pdi_clockid_t;

struct pdi_timespec {
    int64_t tv_sec;
    int32_t tv_nsec;
};

struct pdi_tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;
    int tm_year;
    int tm_wday;
    int tm_yday;
    int tm_isdst;
};

/**
 * @brief The wall clock in seconds since the Unix epoch.
 * @param t Also set to the time when not null.
 * @return The time, or -1 with EAGAIN while the clock is not yet set.
 */
pdi_time_t pdi_time(pdi_time_t *t);

/**
 * @brief The time of a clock.
 * @param clock PDI_CLOCK_REALTIME or PDI_CLOCK_MONOTONIC.
 * @param tp Set to the time.
 * @return 0, or -1 with pdi_errno set; EAGAIN for the wall clock while it is
 *         not yet set.
 */
int pdi_clock_gettime(pdi_clockid_t clock, struct pdi_timespec *tp);

/**
 * @brief The calendar fields of a time, in UTC.
 * @param t The time.
 * @param out Filled with the fields.
 * @return out, or NULL with pdi_errno set; EOVERFLOW for a time before 1970
 *         or past what the framework's clock holds.
 */
struct pdi_tm *pdi_gmtime_r(const pdi_time_t *t, struct pdi_tm *out);

/**
 * @brief The time the calendar fields name, in UTC. The fields are taken as
 *        given and must be in their ranges.
 * @param tm The fields.
 * @return The time, or -1 with pdi_errno set.
 */
pdi_time_t pdi_timegm(struct pdi_tm *tm);

/**
 * @brief Pauses the caller: a thread sleeps, giving the loop its turn; the loop
 *        never waits, so from it the call answers at once.
 * @param req How long.
 * @param rem Set to the time not slept when not null.
 * @return 0 when slept or for a pause of nothing, else -1 with EAGAIN and all of
 *         it in rem.
 */
int pdi_nanosleep(const struct pdi_timespec *req, struct pdi_timespec *rem);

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
 * @return buf, or NULL with pdi_errno set; ERANGE when buf is too small.
 */
char *pdi_getcwd(char *buf, size_t size);

/**
 * @brief Makes a directory the caller's working directory.
 * @param path The directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_chdir(const char *path);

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

typedef struct posix_dir_t PDI_DIR;

/**
 * @brief Opens a directory to read its entries.
 * @param path The path of the directory.
 * @return The open directory, or NULL with pdi_errno set.
 */
PDI_DIR *pdi_opendir(const char *path);

/**
 * @brief Reads the next entry of an open directory. The entry is held in the
 *        directory until its next read.
 * @param dirp The open directory.
 * @return The entry, or NULL at the end with pdi_errno untouched, or NULL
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

/**
 * @brief The value of an environment variable. The text is held for the caller
 *        until its next call to this function.
 * @param name The variable.
 * @return The value, or NULL when the variable is not set.
 */
const char *pdi_getenv(const char *name);

/**
 * @brief Sets an environment variable for the caller's session.
 * @param name The variable.
 * @param value Its value.
 * @param overwrite 0 to keep a value already set.
 * @return 0, or -1 with pdi_errno set; EINVAL for a name that is not one,
 *         ENOTSUP with no session, ENOMEM when the session holds no more.
 */
int pdi_setenv(const char *name, const char *value, int overwrite);

/**
 * @brief Drops an environment variable from the caller's session.
 * @param name The variable.
 * @return 0, or -1 with pdi_errno set; EINVAL for a name that is not one.
 */
int pdi_unsetenv(const char *name);

/**
 * @brief Ends the calling program with a status, from any depth of its calls.
 *        It returns only when the caller is not a loaded program.
 * @param status The status its starter reads, of which the low 8 bits count.
 */
void pdi_exit(int status);

#define PDI_LOG_EMERG 0         /* the system is unusable */
#define PDI_LOG_ALERT 1         /* action must be taken at once */
#define PDI_LOG_CRIT 2          /* a critical condition */
#define PDI_LOG_ERR 3           /* an error */
#define PDI_LOG_WARNING 4       /* a warning */
#define PDI_LOG_NOTICE 5        /* normal but worth noting */
#define PDI_LOG_INFO 6          /* information */
#define PDI_LOG_DEBUG 7         /* debugging */

/**
 * @brief Names the caller's log lines.
 * @param ident The name each line starts with; NULL for the default.
 * @param option Accepted and not used.
 * @param facility Accepted and not used.
 */
void pdi_openlog(const char *ident, int option, int facility);

/**
 * @brief Writes a line to the system log.
 * @param priority PDI_LOG_EMERG to PDI_LOG_DEBUG, a facility bit or'd in is
 *        ignored.
 * @param format A printf format, then its values.
 */
void pdi_syslog(int priority, const char *format, ...);

/**
 * @brief Lets go of the name openlog gave the caller's lines.
 */
void pdi_closelog();

#ifndef EOF
#define EOF (-1)
#endif

typedef struct posix_file_t PDI_FILE;

/**
 * @brief One of the caller's standard streams, made at its first use.
 * @param fd 0, 1 or 2.
 * @return The stream, or NULL when the heap cannot hold it.
 */
PDI_FILE *pdi_stdio_stream(int fd);

#define pdi_stdin (pdi_stdio_stream(0))     /* the caller's standard input */
#define pdi_stdout (pdi_stdio_stream(1))    /* the caller's standard output */
#define pdi_stderr (pdi_stdio_stream(2))    /* the caller's standard error */

/**
 * @brief Opens a file as a stream.
 * @param path The path of the file.
 * @param mode "r", "w", "a", "r+", "w+" or "a+", with "b" accepted and "x"
 *        refusing a file that is there.
 * @return The stream, or NULL with pdi_errno set.
 */
PDI_FILE *pdi_fopen(const char *path, const char *mode);

/**
 * @brief A stream over a descriptor the caller holds; closing the stream
 *        closes the descriptor.
 * @param fd The descriptor.
 * @param mode As for pdi_fopen, its create and truncate parts not used.
 * @return The stream, or NULL with pdi_errno set.
 */
PDI_FILE *pdi_fdopen(int fd, const char *mode);

/**
 * @brief Writes out what a stream holds and closes it.
 * @param stream The stream.
 * @return 0, or EOF with pdi_errno set.
 */
int pdi_fclose(PDI_FILE *stream);

/**
 * @brief Writes out what a stream holds.
 * @param stream The stream.
 * @return 0, or EOF with pdi_errno set.
 */
int pdi_fflush(PDI_FILE *stream);

/**
 * @brief Reads items from a stream.
 * @param ptr Destination.
 * @param size Bytes in one item.
 * @param nmemb Items wanted.
 * @param stream The stream.
 * @return The whole items read; fewer at the end or on an error.
 */
size_t pdi_fread(void *ptr, size_t size, size_t nmemb, PDI_FILE *stream);

/**
 * @brief Writes items to a stream.
 * @param ptr The items.
 * @param size Bytes in one item.
 * @param nmemb How many items.
 * @param stream The stream.
 * @return The whole items written; fewer on an error.
 */
size_t pdi_fwrite(const void *ptr, size_t size, size_t nmemb, PDI_FILE *stream);

/**
 * @brief Reads one byte from a stream.
 * @param stream The stream.
 * @return The byte, or EOF at the end or on an error; EAGAIN when the standard
 *         input has nothing yet.
 */
int pdi_fgetc(PDI_FILE *stream);

/**
 * @brief Reads a line from a stream, up to and keeping its newline.
 * @param s Destination.
 * @param n Capacity of s in bytes.
 * @param stream The stream.
 * @return s, or NULL when nothing was read.
 */
char *pdi_fgets(char *s, int n, PDI_FILE *stream);

/**
 * @brief Writes one byte to a stream.
 * @param c The byte.
 * @param stream The stream.
 * @return The byte, or EOF on an error.
 */
int pdi_fputc(int c, PDI_FILE *stream);

/**
 * @brief Writes a text to a stream, without a newline.
 * @param s The text.
 * @param stream The stream.
 * @return A value of 0 or more, or EOF on an error.
 */
int pdi_fputs(const char *s, PDI_FILE *stream);

/**
 * @brief Writes formatted text to a stream.
 * @param stream The stream.
 * @param format A printf format, then its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_fprintf(PDI_FILE *stream, const char *format, ...);

/**
 * @brief Writes formatted text to a stream.
 * @param stream The stream.
 * @param format A printf format.
 * @param args Its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_vfprintf(PDI_FILE *stream, const char *format, va_list args);

/**
 * @brief Writes formatted text to the caller's standard output.
 * @param format A printf format, then its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_printf(const char *format, ...);

/**
 * @brief Writes a text and a newline to the caller's standard output.
 * @param s The text.
 * @return A value of 0 or more, or EOF on an error.
 */
int pdi_puts(const char *s);

/**
 * @brief Moves the position of a stream, dropping what it read ahead.
 * @param stream The stream.
 * @param offset Where to, from whence.
 * @param whence SEEK_SET, SEEK_CUR or SEEK_END.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fseek(PDI_FILE *stream, long offset, int whence);

/**
 * @brief The position of a stream, counting what it holds.
 * @param stream The stream.
 * @return The position, or -1 with pdi_errno set.
 */
long pdi_ftell(PDI_FILE *stream);

/**
 * @brief Moves a stream to its start and clears its end and error marks.
 * @param stream The stream.
 */
void pdi_rewind(PDI_FILE *stream);

/**
 * @brief Whether a read on a stream has met the end.
 * @param stream The stream.
 * @return Not 0 at the end.
 */
int pdi_feof(PDI_FILE *stream);

/**
 * @brief Whether a call on a stream has failed.
 * @param stream The stream.
 * @return Not 0 after an error.
 */
int pdi_ferror(PDI_FILE *stream);

/**
 * @brief Clears a stream's end and error marks.
 * @param stream The stream.
 */
void pdi_clearerr(PDI_FILE *stream);

/**
 * @brief The descriptor a stream is over.
 * @param stream The stream.
 * @return The descriptor, or -1 with EBADF.
 */
int pdi_fileno(PDI_FILE *stream);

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
 * @param to The destination, or NULL for the connected peer.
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

#define PDI_INET_ADDRSTRLEN 16  /* bytes the longest IPv4 address takes as text, with its end */

/**
 * @brief A 32 bit value in network order.
 * @param v The value in the chip's order.
 * @return The value in network order.
 */
static inline uint32_t pdi_htonl(uint32_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    return v;
#else
    return ((v & 0xFFu) << 24) | ((v & 0xFF00u) << 8) | ((v >> 8) & 0xFF00u) | (v >> 24);
#endif
}

/**
 * @brief A 16 bit value in network order.
 * @param v The value in the chip's order.
 * @return The value in network order.
 */
static inline uint16_t pdi_htons(uint16_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    return v;
#else
    return (uint16_t)((v << 8) | (v >> 8));
#endif
}

/**
 * @brief A 32 bit value from network order.
 * @param v The value in network order.
 * @return The value in the chip's order.
 */
static inline uint32_t pdi_ntohl(uint32_t v)
{
    return pdi_htonl(v);
}

/**
 * @brief A 16 bit value from network order.
 * @param v The value in network order.
 * @return The value in the chip's order.
 */
static inline uint16_t pdi_ntohs(uint16_t v)
{
    return pdi_htons(v);
}

/**
 * @brief Reads an IPv4 address in dotted decimal into network order.
 * @param af PDI_AF_INET.
 * @param src The text, four numbers 0 to 255.
 * @param dst Set to the address, 4 bytes in network order.
 * @return 1, 0 for text that is not an address, or -1 with EAFNOSUPPORT.
 */
int pdi_inet_pton(int af, const char *src, void *dst);

/**
 * @brief Writes an IPv4 address in dotted decimal.
 * @param af PDI_AF_INET.
 * @param src The address, 4 bytes in network order.
 * @param dst Destination.
 * @param size Capacity of dst in bytes.
 * @return dst, or NULL with pdi_errno set; ENOSPC when dst is too small.
 */
const char *pdi_inet_ntop(int af, const void *src, char *dst, uint32_t size);

#define PDI_AI_PASSIVE 0x0001       /* with no host, the addresses to listen on */
#define PDI_AI_CANONNAME 0x0002     /* the first result carries the host's name */
#define PDI_AI_NUMERICHOST 0x0004   /* the host is an address, never looked up */
#define PDI_AI_NUMERICSERV 0x0400   /* the service is a port number */

#define PDI_EAI_BADFLAGS (-1)       /* flags that are not ones */
#define PDI_EAI_NONAME (-2)         /* no address for the host, or no host and no service */
#define PDI_EAI_FAIL (-4)           /* the lookup failed */
#define PDI_EAI_FAMILY (-6)         /* a family other than IPv4 */
#define PDI_EAI_SOCKTYPE (-7)       /* a socket type other than stream or datagram */
#define PDI_EAI_SERVICE (-8)        /* a service that is not a port number */
#define PDI_EAI_MEMORY (-10)        /* the heap could not hold the result */

struct pdi_addrinfo {
    int ai_flags;
    int ai_family;
    int ai_socktype;
    int ai_protocol;
    pdi_socklen_t ai_addrlen;
    struct pdi_sockaddr *ai_addr;
    char *ai_canonname;
    struct pdi_addrinfo *ai_next;
};

/**
 * @brief The socket addresses of a host and a port.
 * @param node The host: a name or an address, or NULL for a local address.
 * @param service The port as text, or NULL for port 0.
 * @param hints Family, socket type, protocol and flags wanted, or NULL.
 * @param res Set to the results, freed with pdi_freeaddrinfo.
 * @return 0, or one of the PDI_EAI_ values.
 */
int pdi_getaddrinfo(const char *node, const char *service, const struct pdi_addrinfo *hints, struct pdi_addrinfo **res);

/**
 * @brief Frees what pdi_getaddrinfo gave.
 * @param res The results.
 */
void pdi_freeaddrinfo(struct pdi_addrinfo *res);

/**
 * @brief The words for a pdi_getaddrinfo result. The text is held for the
 *        caller until its next call to this function or pdi_strerror.
 * @param errcode The result.
 * @return The text, never null.
 */
const char *pdi_gai_strerror(int errcode);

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
 * @param readfds Descriptors to read, or NULL.
 * @param writefds Descriptors to write, or NULL.
 * @param exceptfds Descriptors with an error waiting, or NULL.
 * @param timeout Accepted and never waited out.
 * @return How many marks the sets hold, or -1 with pdi_errno set; EBADF for a
 *         descriptor the caller does not hold.
 */
int pdi_select(int nfds, struct pdi_fd_set *readfds, struct pdi_fd_set *writefds, struct pdi_fd_set *exceptfds, struct pdi_timeval *timeout);

#define PDI_PTHREAD_CREATE_JOINABLE 0       /* a thread another thread or the loop joins */
#define PDI_PTHREAD_CREATE_DETACHED 1       /* a thread freed when it ends, never joined */
#define PDI_PTHREAD_MUTEX_NORMAL 0          /* a mutex its holder must not take again */
#define PDI_PTHREAD_MUTEX_RECURSIVE 1       /* a mutex its holder may take again, released as often */
#define PDI_PTHREAD_MUTEX_ERRORCHECK 2      /* a normal mutex that answers EDEADLK when taken again */
#define PDI_PTHREAD_MUTEX_DEFAULT PDI_PTHREAD_MUTEX_NORMAL  /* the type a mutex has without attributes */

#define PDI_PTHREAD_MUTEX_INITIALIZER { NULL, 0, PDI_PTHREAD_MUTEX_NORMAL }  /* a mutex ready without init */
#define PDI_PTHREAD_COND_INITIALIZER { 0, 0 }                                   /* a condition ready without init */
#define PDI_PTHREAD_ONCE_INIT { 0 }                                             /* a one time call not yet made */

typedef struct posix_thread_t *pdi_pthread_t;
typedef uint8_t pdi_pthread_key_t;

typedef struct {
    uint32_t stacksize;
    int detachstate;
} pdi_pthread_attr_t;

typedef struct {
    int type;
} pdi_pthread_mutexattr_t;

typedef struct {
    void *owner;
    uint16_t count;
    int type;
} pdi_pthread_mutex_t;

typedef struct {
    int unused;
} pdi_pthread_condattr_t;

typedef struct {
    uint32_t waiters;
    uint32_t wakeups;
} pdi_pthread_cond_t;

typedef struct {
    int done;
} pdi_pthread_once_t;

/**
 * @brief Makes a thread that runs start with arg in a cooperative context.
 * @param thread Set to the thread.
 * @param attr Its stack size and detach state, or NULL for the defaults.
 * @param start What the thread runs; what it returns is the thread's result.
 * @param arg Handed to start.
 * @return 0, or EAGAIN when the heap or the scheduler cannot hold the thread,
 *         EINVAL for bad attributes, ENOSYS where the port has no contexts.
 */
int pdi_pthread_create(pdi_pthread_t *thread, const pdi_pthread_attr_t *attr, void *(*start)(void *), void *arg);

/**
 * @brief Waits for a thread to end and takes its result, freeing it.
 * @param thread The thread.
 * @param retval Set to its result when not null.
 * @return 0, ESRCH for no such thread, EINVAL for a detached one, EDEADLK for
 *         the caller itself, EAGAIN from the loop while the thread runs.
 */
int pdi_pthread_join(pdi_pthread_t thread, void **retval);

/**
 * @brief Lets a thread be freed when it ends, never joined.
 * @param thread The thread.
 * @return 0, ESRCH for no such thread, EINVAL for one already detached.
 */
int pdi_pthread_detach(pdi_pthread_t thread);

/**
 * @brief Ends the calling thread with a result. The objects on its stack are not
 *        destroyed. From the loop it does nothing.
 * @param retval The result.
 */
void pdi_pthread_exit(void *retval);

/**
 * @brief The calling thread.
 * @return The thread, or NULL for the loop.
 */
pdi_pthread_t pdi_pthread_self();

/**
 * @brief Whether two threads are the same.
 * @param t1 A thread.
 * @param t2 A thread.
 * @return Not 0 when they are.
 */
int pdi_pthread_equal(pdi_pthread_t t1, pdi_pthread_t t2);

/**
 * @brief Gives the loop its turn from a thread; from the loop it does nothing.
 * @return 0.
 */
int pdi_sched_yield();

/**
 * @brief Sets thread attributes to the defaults.
 * @param attr The attributes.
 * @return 0, or EINVAL for NULL.
 */
int pdi_pthread_attr_init(pdi_pthread_attr_t *attr);

/**
 * @brief Lets go of thread attributes.
 * @param attr The attributes.
 * @return 0, or EINVAL for NULL.
 */
int pdi_pthread_attr_destroy(pdi_pthread_attr_t *attr);

/**
 * @brief Sets the stack a thread made with these attributes gets.
 * @param attr The attributes.
 * @param stacksize Bytes, at least PDI_POSIX_THREAD_STACK_MIN.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_setstacksize(pdi_pthread_attr_t *attr, uint32_t stacksize);

/**
 * @brief The stack a thread made with these attributes gets.
 * @param attr The attributes.
 * @param stacksize Set to the bytes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_getstacksize(const pdi_pthread_attr_t *attr, uint32_t *stacksize);

/**
 * @brief Sets whether a thread made with these attributes starts detached.
 * @param attr The attributes.
 * @param state PDI_PTHREAD_CREATE_JOINABLE or PDI_PTHREAD_CREATE_DETACHED.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_setdetachstate(pdi_pthread_attr_t *attr, int state);

/**
 * @brief Whether a thread made with these attributes starts detached.
 * @param attr The attributes.
 * @param state Set to the state.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_getdetachstate(const pdi_pthread_attr_t *attr, int *state);

/**
 * @brief Readies a mutex.
 * @param mutex The mutex.
 * @param attr Its type, or NULL for a normal mutex.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutex_init(pdi_pthread_mutex_t *mutex, const pdi_pthread_mutexattr_t *attr);

/**
 * @brief Lets go of a mutex.
 * @param mutex The mutex.
 * @return 0, EBUSY while it is held, or EINVAL.
 */
int pdi_pthread_mutex_destroy(pdi_pthread_mutex_t *mutex);

/**
 * @brief Takes a mutex, waiting in a thread while another holds it.
 * @param mutex The mutex.
 * @return 0, EDEADLK for a normal or error checking mutex the caller holds,
 *         EAGAIN from the loop while another holds it, or EINVAL.
 */
int pdi_pthread_mutex_lock(pdi_pthread_mutex_t *mutex);

/**
 * @brief Takes a mutex when it is free.
 * @param mutex The mutex.
 * @return 0, EBUSY while another holds it or a normal mutex the caller holds, or EINVAL.
 */
int pdi_pthread_mutex_trylock(pdi_pthread_mutex_t *mutex);

/**
 * @brief Releases a mutex the caller holds.
 * @param mutex The mutex.
 * @return 0, EPERM when the caller does not hold it, or EINVAL.
 */
int pdi_pthread_mutex_unlock(pdi_pthread_mutex_t *mutex);

/**
 * @brief Sets mutex attributes to the defaults.
 * @param attr The attributes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_init(pdi_pthread_mutexattr_t *attr);

/**
 * @brief Lets go of mutex attributes.
 * @param attr The attributes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_destroy(pdi_pthread_mutexattr_t *attr);

/**
 * @brief Sets the type of mutex made with these attributes.
 * @param attr The attributes.
 * @param type PDI_PTHREAD_MUTEX_NORMAL, _RECURSIVE or _ERRORCHECK.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_settype(pdi_pthread_mutexattr_t *attr, int type);

/**
 * @brief The type of mutex made with these attributes.
 * @param attr The attributes.
 * @param type Set to the type.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_gettype(const pdi_pthread_mutexattr_t *attr, int *type);

/**
 * @brief Readies a condition variable.
 * @param cond The condition.
 * @param attr Accepted and not used.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_init(pdi_pthread_cond_t *cond, const pdi_pthread_condattr_t *attr);

/**
 * @brief Lets go of a condition variable.
 * @param cond The condition.
 * @return 0, EBUSY while a thread waits on it, or EINVAL.
 */
int pdi_pthread_cond_destroy(pdi_pthread_cond_t *cond);

/**
 * @brief Releases a mutex and waits in a thread to be signalled, then takes the
 *        mutex again.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @return 0, EPERM when the caller does not hold the mutex, EAGAIN from the loop,
 *         or EINVAL.
 */
int pdi_pthread_cond_wait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex);

/**
 * @brief As pdi_pthread_cond_wait, until a wall clock time.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @param abstime The wall clock time to stop waiting at.
 * @return 0, ETIMEDOUT when the time came first, or as pdi_pthread_cond_wait.
 */
int pdi_pthread_cond_timedwait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex, const struct pdi_timespec *abstime);

/**
 * @brief Wakes one thread waiting on a condition.
 * @param cond The condition.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_signal(pdi_pthread_cond_t *cond);

/**
 * @brief Wakes every thread waiting on a condition.
 * @param cond The condition.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_broadcast(pdi_pthread_cond_t *cond);

/**
 * @brief Calls a routine the first time and never again for the same control.
 * @param once The control.
 * @param routine The routine.
 * @return 0, or EINVAL.
 */
int pdi_pthread_once(pdi_pthread_once_t *once, void (*routine)());

/**
 * @brief Makes a key each thread keeps its own value under.
 * @param key Set to the key.
 * @param destructor Called with a thread's value when it ends with one, or NULL.
 * @return 0, EAGAIN when PDI_POSIX_KEYS_MAX keys are made, or ENOMEM.
 */
int pdi_pthread_key_create(pdi_pthread_key_t *key, void (*destructor)(void *));

/**
 * @brief Lets go of a key; values under it are left to their owners.
 * @param key The key.
 * @return 0, or EINVAL for a key not made.
 */
int pdi_pthread_key_delete(pdi_pthread_key_t key);

/**
 * @brief The caller's value under a key.
 * @param key The key.
 * @return The value, NULL when none is set.
 */
void *pdi_pthread_getspecific(pdi_pthread_key_t key);

/**
 * @brief Sets the caller's value under a key.
 * @param key The key.
 * @param value The value.
 * @return 0, EINVAL for a key not made, or ENOMEM.
 */
int pdi_pthread_setspecific(pdi_pthread_key_t key, const void *value);

#define PDI_SEM_VALUE_MAX 0x7FFF        /* the highest count a semaphore holds */

typedef struct {
    int32_t value;
    uint32_t magic;
} pdi_sem_t;

/**
 * @brief Readies a semaphore with a count.
 * @param sem The semaphore.
 * @param pshared Accepted; every caller of the layer shares memory.
 * @param value The count, at most PDI_SEM_VALUE_MAX.
 * @return 0, or -1 with pdi_errno set; EINVAL for a count too high.
 */
int pdi_sem_init(pdi_sem_t *sem, int pshared, uint32_t value);

/**
 * @brief Lets go of a semaphore.
 * @param sem The semaphore.
 * @return 0, or -1 with EINVAL for one not readied.
 */
int pdi_sem_destroy(pdi_sem_t *sem);

/**
 * @brief Takes one from the count, waiting in a thread while it is 0.
 * @param sem The semaphore.
 * @return 0, or -1 with pdi_errno set; EAGAIN from the loop while it is 0.
 */
int pdi_sem_wait(pdi_sem_t *sem);

/**
 * @brief Takes one from the count when it is above 0.
 * @param sem The semaphore.
 * @return 0, or -1 with EAGAIN while it is 0.
 */
int pdi_sem_trywait(pdi_sem_t *sem);

/**
 * @brief As pdi_sem_wait, until a wall clock time.
 * @param sem The semaphore.
 * @param abstime The wall clock time to stop waiting at.
 * @return 0, or -1 with pdi_errno set; ETIMEDOUT when the time came first.
 */
int pdi_sem_timedwait(pdi_sem_t *sem, const struct pdi_timespec *abstime);

/**
 * @brief Adds one to the count, letting a waiting thread go on.
 * @param sem The semaphore.
 * @return 0, or -1 with pdi_errno set; EOVERFLOW at PDI_SEM_VALUE_MAX.
 */
int pdi_sem_post(pdi_sem_t *sem);

/**
 * @brief The count.
 * @param sem The semaphore.
 * @param value Set to the count.
 * @return 0, or -1 with EINVAL.
 */
int pdi_sem_getvalue(pdi_sem_t *sem, int *value);

#define PDI_MQ_PRIO_MAX 32      /* priorities are 0 to one less than this */

typedef struct posix_mqd_t *pdi_mqd_t;

#define PDI_MQD_FAILED ((pdi_mqd_t)-1)  /* what a failed pdi_mq_open answers */

struct pdi_mq_attr {
    long mq_flags;
    long mq_maxmsg;
    long mq_msgsize;
    long mq_curmsgs;
};

/**
 * @brief Opens a named queue, making it with O_CREAT.
 * @param name "/" and up to PDI_POSIX_MQ_NAME_MAX characters, no other "/".
 * @param oflag O_RDONLY, O_WRONLY or O_RDWR, with O_CREAT, O_EXCL and O_NONBLOCK.
 * @param mode Accepted and not used.
 * @param attr Its size when made, or NULL for PDI_POSIX_MQ_MAXMSG messages of
 *        PDI_POSIX_MQ_MSGSIZE bytes.
 * @return The queue descriptor, or PDI_MQD_FAILED with pdi_errno set.
 */
pdi_mqd_t pdi_mq_open(const char *name, int oflag, pdi_mode_t mode, const struct pdi_mq_attr *attr);

/**
 * @brief Closes a queue descriptor; an unlinked queue goes with its last one.
 * @param mqdes The descriptor.
 * @return 0, or -1 with EBADF.
 */
int pdi_mq_close(pdi_mqd_t mqdes);

/**
 * @brief Removes a queue's name; it goes once no descriptor names it.
 * @param name The name.
 * @return 0, or -1 with pdi_errno set; ENOENT for no such queue.
 */
int pdi_mq_unlink(const char *name);

/**
 * @brief Sends a message.
 * @param mqdes A descriptor open for writing.
 * @param msg The message.
 * @param len Its length, at most the queue's message size.
 * @param prio Its priority, below PDI_MQ_PRIO_MAX.
 * @return 0, or -1 with pdi_errno set; EAGAIN when full and the caller cannot
 *         wait, EMSGSIZE for a message too long.
 */
int pdi_mq_send(pdi_mqd_t mqdes, const char *msg, size_t len, unsigned prio);

/**
 * @brief Receives the oldest message of the highest priority.
 * @param mqdes A descriptor open for reading.
 * @param msg Destination, at least the queue's message size.
 * @param len Capacity of msg in bytes.
 * @param prio Set to the message's priority when not null.
 * @return The message's length, or -1 with pdi_errno set; EAGAIN when empty and
 *         the caller cannot wait, EMSGSIZE for a buffer below the message size.
 */
int32_t pdi_mq_receive(pdi_mqd_t mqdes, char *msg, size_t len, unsigned *prio);

/**
 * @brief A queue's size, its descriptor's flags and how many messages it holds.
 * @param mqdes The descriptor.
 * @param attr Set to the attributes.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_mq_getattr(pdi_mqd_t mqdes, struct pdi_mq_attr *attr);

#define PDI_WNOHANG 1   /* waitpid answers 0 at once while the program runs */
#define PDI_WIFEXITED(status) (0 == ((status) & 0x7f))   /* the program ended by returning or by exit */
#define PDI_WEXITSTATUS(status) (((status) >> 8) & 0xff)   /* the status it returned or exited with */

/**
 * @brief Starts the program at a path on a task of its own.
 * @param pid Set to the program's id, when not NULL.
 * @param path The program file.
 * @param argv Its arguments, ending with NULL; NULL gives it its path alone.
 * @return 0, or an error number: ENOENT for no file, ENOEXEC for a file that is
 *         not a program, ENOSYS without program loading.
 */
int pdi_spawn(pdi_pid_t *pid, const char *path, char *const argv[]);

/**
 * @brief Waits for a program the caller started to end. Off a context of its
 *        own the caller does not wait: it answers EAGAIN while the program runs.
 * @param pid The program's id.
 * @param status Set to its status, read with PDI_WEXITSTATUS, when not NULL.
 * @param options PDI_WNOHANG to answer 0 at once while it runs.
 * @return The pid, 0 with PDI_WNOHANG while it runs, else -1 with pdi_errno
 *         set; ECHILD for no such program of the caller's, EINVAL for a pid
 *         that names no single program.
 */
pdi_pid_t pdi_waitpid(pdi_pid_t pid, int *status, int options);

/**
 * @brief The version of the calls the device offers a loaded program, the major
 *        in the upper 16 bits and the minor in the lower.
 */

#define PDI_ABI_MAJOR 1   /* the calls' major version this header was written for */
#define PDI_ABI_MINOR 0   /* the calls' minor version this header was written for */

extern const uint32_t pdi_abi_version;
extern const uint32_t pdi_abi_major_1;

#ifdef __cplusplus
}
#endif

#endif
