/********************************** POSIX files *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Descriptors over the framework's file handles, and the calls on a path. Every
call is a thin wrapper over the framework's file system; the descriptors 0 to 2
are the calling session's standard streams.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "pdi_stat.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#include "PosixContext.h"
#include <interface/pdi/impl/modules/storage/VfsFileSystemInterfaceImpl.h>
#include <service_provider/session/SessionManager.h>

/**
 * @brief Fills a status from what the framework knows of an entry.
 * @param meta The entry.
 * @param buf Filled.
 */
static void posixFillStat(const file_info_t &meta, struct pdi_stat *buf)
{
    uint32_t type = PDI_S_IFREG;
    if (FILE_TYPE_DIR == meta.m_type) type = PDI_S_IFDIR;
    else if (FILE_TYPE_CHR == meta.m_type) type = PDI_S_IFCHR;
    else if (FILE_TYPE_BLK == meta.m_type) type = PDI_S_IFBLK;
    else if (FILE_TYPE_LINK == meta.m_type) type = PDI_S_IFLNK;

    buf->st_mode = type | (uint32_t)(meta.m_perms & 07777);
    buf->st_nlink = 1;
    buf->st_uid = meta.m_uid;
    buf->st_gid = meta.m_gid;
    buf->st_size = (pdi_off_t)meta.m_size;
    buf->st_mtim.tv_sec = (int64_t)meta.m_mtime;
    buf->st_mtim.tv_nsec = 0;
    buf->st_ctim.tv_sec = (int64_t)meta.m_ctime;
    buf->st_ctim.tv_nsec = 0;
}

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
int pdi_open(const char *path, int flags, pdi_mode_t mode)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();

    uint8_t want = 0;
    int access = flags & O_ACCMODE;
    if (O_RDONLY == access || O_RDWR == access) want |= FILE_OPEN_READ;
    if (O_WRONLY == access || O_RDWR == access) want |= FILE_OPEN_WRITE;
    if (flags & O_CREAT) want |= FILE_OPEN_CREATE;
    if (flags & O_TRUNC) want |= FILE_OPEN_TRUNCATE;
    if (flags & O_APPEND) want |= FILE_OPEN_APPEND;
    if (flags & O_EXCL) want |= FILE_OPEN_EXCLUSIVE;

    bool existed = __i_fs.isFileExist(path) || __i_fs.isDirExist(path);
    if (existed && __i_fs.isDirExist(path))
    {
        return posixFail(EISDIR);
    }

    posix_ofd_t *ofd = pdiutil::safe_new<posix_ofd_t>();
    if (nullptr == ofd)
    {
        return posixFail(ENOMEM);
    }
    ofd->m_path = path;
    if (ofd->m_path.size() != strlen(path))
    {
        pdiutil::safe_delete(ofd);
        return posixFail(ENOMEM);
    }

    pdi_fhandle_t handle = __i_fs.openFile(path, want);
    if ((pdi_fhandle_t)PDI_ERR_NOT_SUPPORTED == handle && existed && O_RDONLY == access)
    {
        ofd->m_kind = POSIX_OFD_PATH;
    }
    else if ((pdi_fhandle_t)PDI_ERR_NOT_SUPPORTED == handle && !existed && !(flags & O_CREAT))
    {
        pdiutil::safe_delete(ofd);
        return posixFail(ENOENT);
    }
    else if (handle < 0)
    {
        pdiutil::safe_delete(ofd);
        return pdi_set_error(handle);
    }
    else
    {
        ofd->m_handle = handle;
    }
    ofd->m_flags = flags;

    if (!existed && (flags & O_CREAT))
    {
        __i_fs.setFilePermissions(path, (uint16_t)(mode & 0777 & ~SessionManager::getCurrentUmask()));
    }

    int fd = posixFdAdd(ofd);
    if (fd < 0)
    {
        __i_fs.closeFile(handle);
        pdiutil::safe_delete(ofd);
    }
    return fd;
}

/**
 * @brief Removes a file.
 * @param path The path of the file.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_unlink(const char *path)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    if (__i_fs.isDirExist(path))
    {
        return posixFail(EISDIR);
    }
    pdi_err_t rc = __i_fs.deleteFile(path);
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
}

/**
 * @brief Removes an empty directory.
 * @param path The path of the directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_rmdir(const char *path)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    if (!__i_fs.isDirExist(path))
    {
        return posixFail(__i_fs.isFileExist(path) ? ENOTDIR : ENOENT);
    }
    pdi_err_t rc = __i_fs.deleteDirectory(path);
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
}

/**
 * @brief Gives a file or directory a new path, replacing a file already there.
 * @param oldpath The current path.
 * @param newpath The new path.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_rename(const char *oldpath, const char *newpath)
{
    if (nullptr == oldpath || nullptr == newpath || '\0' == oldpath[0] || '\0' == newpath[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string from = posixPath(oldpath);
    pdiutil::string to = posixPath(newpath);
    oldpath = from.c_str();
    newpath = to.c_str();
    bool dir = __i_fs.isDirExist(oldpath);
    if (!dir && !__i_fs.isFileExist(oldpath))
    {
        return posixFail(ENOENT);
    }
    pdi_err_t rc = dir ? __i_fs.rename(oldpath, newpath) : __i_fs.replaceFile(oldpath, newpath);
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
}

/**
 * @brief Whether the caller may reach a path in the ways asked.
 * @param path The path.
 * @param amode F_OK, or any of R_OK, W_OK and X_OK.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_access(const char *path, int amode)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    if (0 != (amode & ~(R_OK | W_OK | X_OK)))
    {
        return posixFail(EINVAL);
    }
    if (!__i_fs.isFileExist(path) && !__i_fs.isDirExist(path))
    {
        return posixFail(ENOENT);
    }
    if (F_OK == amode)
    {
        return 0;
    }
    uint8_t need = 0;
    if (amode & R_OK) need |= VfsFileSystemInterfaceImpl::VFS_ACCESS_R;
    if (amode & W_OK) need |= VfsFileSystemInterfaceImpl::VFS_ACCESS_W;
    if (amode & X_OK) need |= VfsFileSystemInterfaceImpl::VFS_ACCESS_X;
    return __i_fs.checkAccess(path, need) ? 0 : posixFail(EACCES);
}

/**
 * @brief What a path names.
 * @param path The path.
 * @param buf Filled with what it is.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_stat(const char *path, struct pdi_stat *buf)
{
    if (nullptr == buf)
    {
        return posixFail(EINVAL);
    }
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    file_info_t meta;
    memset(&meta, 0, sizeof(meta));
    pdi_err_t rc = __i_fs.getFileMeta(path, meta);
    if (PDI_OK != rc)
    {
        return pdi_set_error(rc);
    }
    posixFillStat(meta, buf);
    return 0;
}

/**
 * @brief What a descriptor names; a standard stream is a character device, and
 *        an open file's size is its size now, written or not.
 * @param fd The descriptor.
 * @param buf Filled with what it is.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fstat(int fd, struct pdi_stat *buf)
{
    if (nullptr == buf)
    {
        return posixFail(EINVAL);
    }
    int stdio = -1;
    posix_ofd_t *ofd = posixResolve(fd, stdio);
    if (stdio >= 0)
    {
        if (nullptr == posixStdio(stdio))
        {
            return posixFail(EBADF);
        }
        memset(buf, 0, sizeof(*buf));
        buf->st_mode = PDI_S_IFCHR | 0620;
        buf->st_nlink = 1;
        return 0;
    }
    if (nullptr == ofd)
    {
        return -1;
    }
    if (POSIX_OFD_PATH == ofd->m_kind)
    {
        return pdi_stat(ofd->m_path.c_str(), buf);
    }
    if (POSIX_OFD_FILE != ofd->m_kind)
    {
        memset(buf, 0, sizeof(*buf));
        buf->st_mode = PDI_S_IFSOCK | 0666;
        buf->st_nlink = 1;
        return 0;
    }
    if (0 != pdi_stat(ofd->m_path.c_str(), buf))
    {
        return -1;
    }
    int64_t at = __i_fs.seekFile(ofd->m_handle, 0, FILE_SEEK_CUR);
    int64_t end = (at >= 0) ? __i_fs.seekFile(ofd->m_handle, 0, FILE_SEEK_END) : at;
    if (end >= 0)
    {
        __i_fs.seekFile(ofd->m_handle, at, FILE_SEEK_SET);
        buf->st_size = (pdi_off_t)end;
    }
    return 0;
}

/**
 * @brief Makes a directory.
 * @param path The path of the directory.
 * @param mode Its permissions, less the caller's umask.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_mkdir(const char *path, pdi_mode_t mode)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    if (__i_fs.isDirExist(path) || __i_fs.isFileExist(path))
    {
        return posixFail(EEXIST);
    }
    pdi_err_t rc = __i_fs.createDirectory(path);
    if (PDI_OK != rc)
    {
        return pdi_set_error(rc);
    }
    __i_fs.setFilePermissions(path, (uint16_t)(mode & 0777 & ~SessionManager::getCurrentUmask()));
    return 0;
}

/**
 * @brief Sets the permissions of a file or directory; only its owner or root may.
 * @param path The path.
 * @param mode The permissions.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_chmod(const char *path, pdi_mode_t mode)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    if (!__i_fs.isFileExist(path) && !__i_fs.isDirExist(path))
    {
        return posixFail(ENOENT);
    }
    int rc = __i_fs.setFilePermissions(path, (uint16_t)(mode & 07777));
    return (0 == rc) ? 0 : pdi_set_error(rc);
}

#endif
