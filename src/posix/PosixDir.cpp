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

#include "pdi_dirent.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#include "PosixContext.h"
#include <interface/pdi/impl/modules/storage/VfsFileSystemInterfaceImpl.h>

/**
 * @brief Whether an open directory belongs to the caller.
 * @param dirp The open directory.
 * @return The caller's link to it, or nullptr with EBADF set.
 */
static posix_dir_t **posixDirLink(PDI_DIR *dirp)
{
    posix_ctx_t *ctx = posixProcessContext();
    if (nullptr != ctx && nullptr != dirp)
    {
        for (posix_dir_t **link = &ctx->m_dirs; nullptr != *link; link = &(*link)->m_next)
        {
            if (*link == dirp)
            {
                return link;
            }
        }
    }
    posixFail(EBADF);
    return nullptr;
}

/**
 * @brief The type an entry shows as.
 * @param type The framework's type of the entry.
 * @return One of the PDI_DT_ values.
 */
POSIX_FLASH_SWITCH static uint8_t posixDirType(file_type_t type)
{
    switch (type)
    {
    case FILE_TYPE_REG:  return PDI_DT_REG;
    case FILE_TYPE_DIR:  return PDI_DT_DIR;
    case FILE_TYPE_LINK: return PDI_DT_LNK;
    case FILE_TYPE_CHR:  return PDI_DT_CHR;
    case FILE_TYPE_BLK:  return PDI_DT_BLK;
    default:             return PDI_DT_UNKNOWN;
    }
}

/**
 * @brief Opens a directory to read its entries.
 * @param path The path of the directory.
 * @return The open directory, or nullptr with pdi_errno set.
 */
PDI_DIR *pdi_opendir(const char *path)
{
    if (nullptr == path || '\0' == path[0])
    {
        posixFail(ENOENT);
        return nullptr;
    }
    pdiutil::string full = posixPath(path);
    path = full.c_str();
    if (!__i_fs.isDirExist(path))
    {
        posixFail(__i_fs.isFileExist(path) ? ENOTDIR : ENOENT);
        return nullptr;
    }
    posix_ctx_t *ctx = posixProcessContext();
    posix_dir_t *dir = (nullptr != ctx) ? pdiutil::safe_new<posix_dir_t>() : nullptr;
    if (nullptr == dir)
    {
        posixFail(ENOMEM);
        return nullptr;
    }
    dir->m_path = path;
    if (dir->m_path.size() != strlen(path))
    {
        posixDirFree(dir);
        posixFail(ENOMEM);
        return nullptr;
    }
    pdi_err_t rc = __i_fs.openDir(path, dir->m_dir);
    if (PDI_OK != rc)
    {
        dir->m_dir = nullptr;
        posixDirFree(dir);
        pdi_set_error(rc);
        return nullptr;
    }
    dir->m_next = ctx->m_dirs;
    ctx->m_dirs = dir;
    return dir;
}

/**
 * @brief Reads the next entry of an open directory. The entry is held in the
 *        directory until its next read.
 * @param dirp The open directory.
 * @return The entry, or nullptr at the end with pdi_errno untouched, or nullptr
 *         with pdi_errno set; EOVERFLOW for a name longer than PDI_NAME_MAX,
 *         after which the next read goes on.
 */
struct pdi_dirent *pdi_readdir(PDI_DIR *dirp)
{
    if (nullptr == posixDirLink(dirp))
    {
        return nullptr;
    }
    if (nullptr == dirp->m_dir)
    {
        posixFail(EBADF);
        return nullptr;
    }

    file_info_t entry;
    memset(&entry, 0, sizeof(entry));
    int got = __i_fs.readDir(dirp->m_dir, entry);
    if (got <= 0)
    {
        if (got < 0)
        {
            pdi_set_error(got);
        }
        return nullptr;
    }

    size_t len = (nullptr != entry.m_name) ? strlen(entry.m_name) : 0;
    if (len > PDI_NAME_MAX)
    {
        pdiutil::safe_delete_array(entry.m_name);
        posixFail(EOVERFLOW);
        return nullptr;
    }
    if (len > 0)
    {
        memcpy(dirp->m_entry.d_name, entry.m_name, len);
    }
    dirp->m_entry.d_name[len] = '\0';
    dirp->m_entry.d_type = posixDirType(entry.m_type);
    pdiutil::safe_delete_array(entry.m_name);
    return &dirp->m_entry;
}

/**
 * @brief Starts an open directory over from its first entry.
 * @param dirp The open directory.
 */
void pdi_rewinddir(PDI_DIR *dirp)
{
    if (nullptr == posixDirLink(dirp))
    {
        return;
    }
    if (nullptr != dirp->m_dir)
    {
        __i_fs.closeDir(dirp->m_dir);
        dirp->m_dir = nullptr;
    }
    void *again = nullptr;
    if (PDI_OK == __i_fs.openDir(dirp->m_path.c_str(), again))
    {
        dirp->m_dir = again;
    }
}

/**
 * @brief Closes an open directory.
 * @param dirp The open directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_closedir(PDI_DIR *dirp)
{
    posix_dir_t **link = posixDirLink(dirp);
    if (nullptr == link)
    {
        return -1;
    }
    *link = dirp->m_next;
    int32_t rc = posixDirFree(dirp);
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
}

#endif
