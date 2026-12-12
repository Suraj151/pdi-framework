/****************************** POSIX descriptors *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The calls on a descriptor, whatever it names: a file of the framework's file
system, a socket, or for 0 to 2 the calling session's standard streams.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include "pdi_unistd.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"
#include <service_provider/session/SessionManager.h>
#ifdef ENABLE_STORAGE_SERVICE
#include <interface/pdi/impl/modules/storage/VfsFileSystemInterfaceImpl.h>
#endif

/**
 * @brief The stream a session names for a standard descriptor: its own table's
 *        entry, or its terminal where sessions keep no table.
 * @param fd The descriptor, 0 to 2.
 * @param s The session.
 * @return The stream.
 */
static iTerminalInterface *posixSessionFd(int fd, session_t *s)
{
#ifdef ENABLE_CMD_SERVICE
    return SessionManager::getFd((uint8_t)fd, s);
#else
    return s->m_terminal;
#endif
}

/**
 * @brief The stream a standard descriptor names: on a task its own terminal unless
 *        its session names another stream for it, else the session's stream.
 * @param fd 0, 1 or 2.
 * @return The stream, or nullptr when the caller has no session.
 */
iTerminalInterface *posixStdio(int fd)
{
    session_t *s = SessionManager::current();
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    bool ontask = false;
    iTerminalInterface *own = SessionManager::taskTerminal(ontask);
    if (ontask)
    {
        iTerminalInterface *named = (nullptr != s) ? posixSessionFd(fd, s) : nullptr;
        return (nullptr != named && named != s->m_terminal) ? named : own;
    }
#endif
    if (nullptr == s || SESSION_STATE_FREE == s->m_state)
    {
        return nullptr;
    }
    return posixSessionFd(fd, s);
}

/**
 * @brief The open file a descriptor names, a standard stream for 0 to 2 held
 *        in stdio.
 * @param fd The descriptor.
 * @param stdio Set to the standard descriptor 0 to 2 the call reaches, or -1.
 * @return The open file of a descriptor from 3 up, nullptr otherwise.
 */
posix_ofd_t *posixResolve(int fd, int &stdio)
{
    stdio = -1;
    if (fd >= 0 && fd < POSIX_STDIO_FDS)
    {
        stdio = fd;
        return nullptr;
    }
    posix_ofd_t *ofd = posixFdGet(fd);
    if (nullptr != ofd && POSIX_OFD_STDIO == ofd->m_kind)
    {
        stdio = ofd->m_stdio;
    }
    return ofd;
}

/**
 * @brief Closes a descriptor. The standard streams 0 to 2 stay with the session.
 * @param fd The descriptor.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_close(int fd)
{
    if (fd >= 0 && fd < POSIX_STDIO_FDS)
    {
        return 0;
    }
    return posixFdRelease(fd);
}

#ifdef ENABLE_STORAGE_SERVICE
/**
 * @brief Reads a file of a mount that opens no handle, by its path from the
 *        descriptor's position, and moves the position by what it read.
 * @param ofd The open file.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @return The bytes read, 0 at the end, or -1 with pdi_errno set.
 */
static pdi_ssize_t posixPathRead(posix_ofd_t *ofd, void *buf, size_t count)
{
    if (0 == count)
    {
        return 0;
    }
    uint32_t want = (count > (size_t)INT32_MAX) ? (uint32_t)INT32_MAX : (uint32_t)count;
    uint32_t got = 0;
    char *out = (char *)buf;
    int rc = __i_fs.readFile(ofd->m_path.c_str(), want, [&](char *data, uint32_t size) -> bool {
        uint32_t take = (size < want - got) ? size : (want - got);
        memcpy(out + got, data, take);
        got += take;
        return got < want;
    }, (uint64_t)ofd->m_pos);
    if (rc < 0 && 0 == got)
    {
        if (PDI_ERR_NOT_FOUND == rc && __i_fs.isFileExist(ofd->m_path.c_str()))
        {
            return 0;
        }
        return pdi_set_error(rc);
    }
    ofd->m_pos += got;
    return (pdi_ssize_t)got;
}
#endif

/**
 * @brief Reads once from a descriptor, never waiting.
 * @param fd The descriptor.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @return The bytes read, 0 at the end, or -1 with pdi_errno set.
 */
static pdi_ssize_t posixReadOnce(int fd, void *buf, size_t count)
{
    if (nullptr == buf && count > 0)
    {
        return posixFail(EINVAL);
    }
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);

    if (stdio >= 0)
    {
        iTerminalInterface *stream = posixStdio(stdio);
        if (nullptr == stream)
        {
            return posixFail(EBADF);
        }
        int32_t ready = stream->available();
        if (ready <= 0)
        {
            return (0 == count) ? 0 : posixFail(EAGAIN);
        }
        uint32_t take = ((size_t)ready < count) ? (uint32_t)ready : (uint32_t)count;
        int32_t got = stream->read((uint8_t *)buf, take);
        return (got < 0) ? pdi_set_error(got) : (pdi_ssize_t)got;
    }
    if (nullptr == ofd)
    {
        return -1;
    }
#ifdef ENABLE_NETWORK_SERVICE
    if (POSIX_OFD_SOCKET == ofd->m_kind)
    {
        return posixSockRecv(ofd, buf, count, 0, nullptr, nullptr);
    }
#endif
    if (O_WRONLY == (ofd->m_flags & O_ACCMODE))
    {
        return posixFail(EBADF);
    }
#ifdef ENABLE_STORAGE_SERVICE
    if (POSIX_OFD_PATH == ofd->m_kind)
    {
        return posixPathRead(ofd, buf, count);
    }
    int got = __i_fs.readFileHandle(ofd->m_handle, (char *)buf, (uint32_t)count);
    return (got < 0) ? pdi_set_error(got) : (pdi_ssize_t)got;
#else
    return posixFail(EBADF);
#endif
}

/**
 * @brief Reads from a descriptor, moving its position by what it read.
 * @param fd The descriptor.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @return The bytes read, 0 at the end of a file, or -1 with pdi_errno set;
 *         EAGAIN when the standard input has nothing yet.
 */
pdi_ssize_t pdi_read(int fd, void *buf, size_t count)
{
    for (;;)
    {
        pdi_ssize_t got = posixReadOnce(fd, buf, count);
        int stdio = -1;
        posix_ofd_t *ofd = (got < 0 && EAGAIN == pdi_errno) ? posixResolve(fd, stdio) : nullptr;
        bool blocking = (stdio >= 0) || (nullptr != ofd && 0 == (ofd->m_flags & O_NONBLOCK));
        if (got >= 0 || EAGAIN != pdi_errno || !blocking || !posixInThread())
        {
            return got;
        }
        posixThreadWait(0);
    }
}

/**
 * @brief Writes to a descriptor, moving its position by what it wrote.
 * @param fd The descriptor.
 * @param buf The bytes.
 * @param count How many bytes.
 * @return The bytes written, or -1 with pdi_errno set.
 */
pdi_ssize_t pdi_write(int fd, const void *buf, size_t count)
{
    if (nullptr == buf && count > 0)
    {
        return posixFail(EINVAL);
    }
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);

    if (stdio >= 0)
    {
        iTerminalInterface *stream = posixStdio(stdio);
        if (nullptr == stream)
        {
            return posixFail(EBADF);
        }
        int32_t put = (0 == count) ? 0 : stream->write((const uint8_t *)buf, (uint32_t)count);
        return (put < 0) ? pdi_set_error(put) : (pdi_ssize_t)put;
    }
    if (nullptr == ofd)
    {
        return -1;
    }
#ifdef ENABLE_NETWORK_SERVICE
    if (POSIX_OFD_SOCKET == ofd->m_kind)
    {
        return posixSockSend(ofd, buf, count, 0, nullptr, 0);
    }
#endif
    if (O_RDONLY == (ofd->m_flags & O_ACCMODE))
    {
        return posixFail(EBADF);
    }
    if (0 == count)
    {
        return 0;
    }
#ifdef ENABLE_STORAGE_SERVICE
    int put = __i_fs.writeFileHandle(ofd->m_handle, (const char *)buf, (uint32_t)count);
    return (put < 0) ? pdi_set_error(put) : (pdi_ssize_t)put;
#else
    return posixFail(EBADF);
#endif
}

/**
 * @brief Moves the position of a descriptor.
 * @param fd The descriptor.
 * @param offset Where to, from whence.
 * @param whence SEEK_SET, SEEK_CUR or SEEK_END.
 * @return The new position, or -1 with pdi_errno set; ESPIPE on a stream,
 *         EINVAL for SEEK_END on a file read by its path.
 */
pdi_off_t pdi_lseek(int fd, pdi_off_t offset, int whence)
{
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (stdio >= 0)
    {
        return posixFail(ESPIPE);
    }
    if (nullptr == ofd)
    {
        return -1;
    }

    file_seek_t from = FILE_SEEK_SET;
    if (SEEK_CUR == whence) from = FILE_SEEK_CUR;
    else if (SEEK_END == whence) from = FILE_SEEK_END;
    else if (SEEK_SET != whence) return posixFail(EINVAL);

    if (POSIX_OFD_PATH == ofd->m_kind)
    {
        int64_t base = (FILE_SEEK_SET == from) ? 0 : ofd->m_pos;
        if (FILE_SEEK_END == from || (offset > 0 && base > INT64_MAX - offset) || base + offset < 0)
        {
            return posixFail(EINVAL);
        }
        ofd->m_pos = base + offset;
        return (pdi_off_t)ofd->m_pos;
    }
    if (POSIX_OFD_FILE != ofd->m_kind)
    {
        return posixFail(ESPIPE);
    }
#ifdef ENABLE_STORAGE_SERVICE
    int64_t at = __i_fs.seekFile(ofd->m_handle, offset, from);
    return (at < 0) ? (pdi_off_t)pdi_set_error((int32_t)at) : (pdi_off_t)at;
#else
    return posixFail(ESPIPE);
#endif
}

/**
 * @brief Pushes what a descriptor still holds out to storage.
 * @param fd The descriptor.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fsync(int fd)
{
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (stdio >= 0)
    {
        iTerminalInterface *stream = posixStdio(stdio);
        if (nullptr == stream)
        {
            return posixFail(EBADF);
        }
        stream->flush();
        return 0;
    }
    if (nullptr == ofd)
    {
        return -1;
    }
    if (POSIX_OFD_FILE != ofd->m_kind)
    {
        return posixFail(EINVAL);
    }
#ifdef ENABLE_STORAGE_SERVICE
    pdi_err_t rc = __i_fs.syncFile(ofd->m_handle);
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
#else
    return posixFail(EINVAL);
#endif
}

/**
 * @brief Sets the size of a file open for writing, filling with zero bytes when
 *        it grows.
 * @param fd The descriptor.
 * @param length The size the file is to have.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_ftruncate(int fd, pdi_off_t length)
{
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (stdio >= 0)
    {
        return posixFail(EINVAL);
    }
    if (nullptr == ofd)
    {
        return -1;
    }
    if (length < 0)
    {
        return posixFail(EINVAL);
    }
    if (POSIX_OFD_FILE != ofd->m_kind)
    {
        return posixFail(EINVAL);
    }
#ifdef ENABLE_STORAGE_SERVICE
    pdi_err_t rc = __i_fs.truncateFile(ofd->m_handle, length);
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
#else
    return posixFail(EINVAL);
#endif
}

/**
 * @brief The open file a descriptor names, made for a standard descriptor 0 to 2.
 * @param fd The descriptor.
 * @return The open file with one more holder, or nullptr with pdi_errno set.
 */
static posix_ofd_t *posixHold(int fd)
{
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (nullptr != ofd)
    {
        PDI_LOCK_GUARD(posixLock());
        ofd->m_refs++;
        return ofd;
    }
    if (stdio < 0)
    {
        return nullptr;
    }
    if (nullptr == posixStdio(stdio))
    {
        posixFail(EBADF);
        return nullptr;
    }
    ofd = pdiutil::safe_new<posix_ofd_t>();
    if (nullptr == ofd)
    {
        posixFail(ENOMEM);
        return nullptr;
    }
    ofd->m_kind = POSIX_OFD_STDIO;
    ofd->m_stdio = (uint8_t)stdio;
    ofd->m_flags = (0 == stdio) ? O_RDONLY : O_WRONLY;
    return ofd;
}

/**
 * @brief Gives back a hold taken by posixHold when no descriptor took it.
 * @param ofd The open file.
 */
static void posixUnhold(posix_ofd_t *ofd)
{
    PDI_LOCK_GUARD(posixLock());
    if (POSIX_OFD_STDIO == ofd->m_kind && 1 == ofd->m_refs)
    {
        pdiutil::safe_delete(ofd);
        return;
    }
    ofd->m_refs--;
}

/**
 * @brief Names what a descriptor names with the caller's lowest free descriptor
 *        from 3 up; both share one position.
 * @param fd The descriptor.
 * @return The new descriptor, or -1 with pdi_errno set.
 */
int pdi_dup(int fd)
{
    posix_ofd_t *ofd = posixHold(fd);
    if (nullptr == ofd)
    {
        return -1;
    }
    int copy = posixFdAdd(ofd);
    if (copy < 0)
    {
        posixUnhold(ofd);
    }
    return copy;
}

/**
 * @brief Names what a descriptor names with a chosen descriptor from 3 up,
 *        closing what that one named before.
 * @param fd The descriptor.
 * @param fd2 The descriptor wanted.
 * @return fd2, or -1 with pdi_errno set.
 */
int pdi_dup2(int fd, int fd2)
{
    if (fd2 >= 0 && fd2 < POSIX_STDIO_FDS)
    {
        return posixFail(ENOTSUP);
    }
    if (fd == fd2)
    {
        int stdio = -1;
        return (nullptr != posixResolve(fd, stdio)) ? fd2 : -1;
    }
    posix_ofd_t *ofd = posixHold(fd);
    if (nullptr == ofd)
    {
        return -1;
    }
    int copy = posixFdShare(ofd, fd2);
    if (copy < 0)
    {
        posixUnhold(ofd);
    }
    return copy;
}

/**
 * @brief Reads or sets a descriptor's status flags.
 * @param fd The descriptor.
 * @param cmd F_GETFL, or F_SETFL with the flags as arg; only O_NONBLOCK and
 *        O_APPEND are taken, the access mode stays as opened.
 * @param arg The flags for F_SETFL.
 * @return The flags for F_GETFL, 0 for F_SETFL, or -1 with pdi_errno set.
 */
int pdi_fcntl(int fd, int cmd, int arg)
{
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (nullptr == ofd)
    {
        if (stdio < 0)
        {
            return -1;
        }
        if (F_GETFL == cmd)
        {
            return (0 == stdio) ? O_RDONLY : O_WRONLY;
        }
        return (F_SETFL == cmd) ? posixFail(ENOTSUP) : posixFail(EINVAL);
    }
    if (F_GETFL == cmd)
    {
        return ofd->m_flags;
    }
    if (F_SETFL == cmd)
    {
        int keep = ofd->m_flags & ~(O_NONBLOCK | O_APPEND);
        ofd->m_flags = keep | (arg & (O_NONBLOCK | O_APPEND));
        return 0;
    }
    return posixFail(EINVAL);
}

#endif
