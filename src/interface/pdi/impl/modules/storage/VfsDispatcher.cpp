/****************************** VFS Dispatcher ********************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 20th July 2026
******************************************************************************/

#include <config/Config.h>

#ifdef ENABLE_STORAGE_SERVICE

#include "VfsDispatcher.h"
#include <utility/StringOperations.h>

#include <service_provider/session/SessionManager.h>

namespace {

class VfsNullStorage : public iStorageInterface {
public:
    int64_t read(uint64_t, void*, uint64_t) override { return PDI_ERR_NOT_SUPPORTED; }
    int64_t write(uint64_t, const void*, uint64_t) override { return PDI_ERR_NOT_SUPPORTED; }
    bool erase(uint64_t, uint64_t) override { return false; }
    uint64_t size() const override { return 0; }
};

VfsNullStorage s_null_storage;

const char* s_root_path = "/";
const pdiutil::string s_empty_string;

}

VfsDispatcher::VfsDispatcher() : iFileSystemInterface(s_null_storage), m_mount_count(0), m_priv_depth(0)
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    , m_lock(nullptr)
#endif
{}

int8_t VfsDispatcher::mount(const char* prefix, iFileSystemInterface* backend, const char* name, vfs_type_t type, bool removable) {
    if (!prefix || !backend) {
        return PDI_ERR_INVALID_ARG;
    }
    uint32_t plen = strlen(prefix);
    if (plen == 0 || plen > VFS_MOUNT_PREFIX_MAX) {
        return PDI_ERR_INVALID_ARG;
    }
    uint8_t slot = m_mount_count;
    for (uint8_t i = 0; i < m_mount_count; ++i) {
        if (nullptr == m_mounts[i].m_backend) {
            slot = (slot == m_mount_count) ? i : slot;
            continue;
        }
        if (strcmp(m_mounts[i].m_prefix, prefix) == 0) {
            return PDI_ERR_EXISTS;
        }
    }
    if (slot >= VFS_MAX_MOUNTS) {
        return PDI_ERR_NO_SPACE;
    }

    vfs_mount_t& m = m_mounts[slot];
    memset(m.m_prefix, 0, sizeof(m.m_prefix));
    memcpy(m.m_prefix, prefix, plen);
    m.m_prefix_len = (uint8_t)plen;

    memset(m.m_name, 0, sizeof(m.m_name));
    if (name) {
        uint32_t nlen = strlen(name);
        if (nlen > VFS_MOUNT_NAME_MAX) nlen = VFS_MOUNT_NAME_MAX;
        memcpy(m.m_name, name, nlen);
    }

    m.m_backend = backend;
    m.m_type = type;
    m.m_removable = removable;
    if (slot == m_mount_count) {
        ++m_mount_count;
    }
    return 0;
}

iFileSystemInterface* VfsDispatcher::resolve(const char* path, const char** relpath_out) const {
    if (!path) {
        if (relpath_out) *relpath_out = nullptr;
        return rootBackend();
    }

    uint8_t best_idx = 0xFF;
    uint8_t best_len = 0;

    for (uint8_t i = 0; i < m_mount_count; ++i) {
        const vfs_mount_t& m = m_mounts[i];
        uint8_t plen = m.m_prefix_len;
        if (plen == 0) continue;

        if (plen == 1 && m.m_prefix[0] == PATH_SEPARATOR_CHAR) {
            if (best_len == 0) { best_idx = i; best_len = 1; }
            continue;
        }
        if (strncmp(path, m.m_prefix, plen) != 0) continue;
        char after = path[plen];
        if (after != '\0' && after != PATH_SEPARATOR_CHAR) continue;
        if (plen > best_len) { best_idx = i; best_len = plen; }
    }

    if (best_idx == 0xFF) {
        if (relpath_out) *relpath_out = path;
        return nullptr;
    }

    if (relpath_out) {
        if (m_mounts[best_idx].m_prefix_len == 1 && m_mounts[best_idx].m_prefix[0] == PATH_SEPARATOR_CHAR) {
            *relpath_out = path;
        } else {
            const char* suffix = path + best_len;
            *relpath_out = (*suffix == '\0') ? s_root_path : suffix;
        }
    }
    return m_mounts[best_idx].m_backend;
}

iFileSystemInterface* VfsDispatcher::rootBackend() const {
    for (uint8_t i = 0; i < m_mount_count; ++i) {
        if (m_mounts[i].m_prefix_len == 1 && m_mounts[i].m_prefix[0] == PATH_SEPARATOR_CHAR) {
            return m_mounts[i].m_backend;
        }
    }
    return nullptr;
}

const vfs_mount_t* VfsDispatcher::findMountForPath(const char* path) const {
    if (!path) return nullptr;
    uint8_t best_idx = 0xFF;
    uint8_t best_len = 0;
    for (uint8_t i = 0; i < m_mount_count; ++i) {
        const vfs_mount_t& m = m_mounts[i];
        uint8_t plen = m.m_prefix_len;
        if (plen == 0) continue;
        if (plen == 1 && m.m_prefix[0] == PATH_SEPARATOR_CHAR) {
            if (best_len == 0) { best_idx = i; best_len = 1; }
            continue;
        }
        if (strncmp(path, m.m_prefix, plen) != 0) continue;
        char after = path[plen];
        if (after != '\0' && after != PATH_SEPARATOR_CHAR) continue;
        if (plen > best_len) { best_idx = i; best_len = plen; }
    }
    return (best_idx == 0xFF) ? nullptr : &m_mounts[best_idx];
}

pdi_err_t VfsDispatcher::init() {
    int rc = 0;
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    if (nullptr == m_lock) {
        m_lock = __i_instance.getNewPreemptiveMutexInstance();
    }
#endif
    for (uint8_t i = 0; i < m_mount_count; ++i) {
        if (m_mounts[i].m_backend) {
            int r = m_mounts[i].m_backend->init();
            if (r != 0 && rc == 0) rc = r;
        }
    }
    return rc;
}

bool VfsDispatcher::checkRoot() {
    if (isPrivileged()) return true;
#ifdef ENABLE_AUTH_SERVICE
    return SessionManager::getCurrentUid() == 0;
#else
    return true;
#endif
}

bool VfsDispatcher::checkAccess(const char* path, uint8_t need_mask) {
    if (isPrivileged()) return true;
#ifdef ENABLE_AUTH_SERVICE
    uint16_t uid = SessionManager::getCurrentUid();
    if (uid == 0) return true;

    file_info_t meta;
    if (getFileMeta(path, meta) != 0) return true;

    uint8_t bits;
    if (meta.m_uid == uid) {
        bits = (meta.m_perms >> 6) & 7;
    } else if (meta.m_gid == SessionManager::getCurrentGid()) {
        bits = (meta.m_perms >> 3) & 7;
    } else {
        bits = meta.m_perms & 7;
    }
    return (bits & need_mask) == need_mask;
#else
    (void)path; (void)need_mask;
    return true;
#endif
}

/**
 * Whether the current session may write the directory holding path, or the nearest
 * one of its parents that exists.
 */
bool VfsDispatcher::checkParentAccess(const char* path) {
    if (isPrivileged()) return true;
#ifdef ENABLE_AUTH_SERVICE
    if (SessionManager::getCurrentUid() == 0) return true;
    if (nullptr == path) return true;

    size_t cut = strlen(path);
    while (cut > 1 && PATH_SEPARATOR_CHAR == path[cut - 1]) cut--;
    while (cut > 0 && PATH_SEPARATOR_CHAR != path[cut - 1]) cut--;

    if (0 == cut) {
        return checkAccess(s_root_path, VFS_ACCESS_W);
    }

    file_info_t meta;
    pdiutil::string parent(path, (1 == cut) ? 1 : cut - 1);
    while (parent.size() > 1 && 0 != getFileMeta(parent.c_str(), meta)) {
        size_t up = parent.size();
        while (up > 0 && PATH_SEPARATOR_CHAR != parent[up - 1]) up--;
        parent.resize((up > 1) ? up - 1 : 1);
    }
    return checkAccess(parent.c_str(), VFS_ACCESS_W);
#else
    (void)path;
    return true;
#endif
}

/**
 * Whether the current session may bring path into being: always when it exists,
 * else when it may write its directory.
 */
bool VfsDispatcher::checkCreateAccess(const char* path) {
    if (isPrivileged()) return true;
#ifdef ENABLE_AUTH_SERVICE
    if (SessionManager::getCurrentUid() == 0) return true;
#endif
    file_info_t meta;
    if (0 == getFileMeta(path, meta)) return true;
    return checkParentAccess(path);
}

bool VfsDispatcher::checkOwnerOrRoot(const char* path) {
    if (isPrivileged()) return true;
#ifdef ENABLE_AUTH_SERVICE
    uint16_t uid = SessionManager::getCurrentUid();
    if (uid == 0) return true;

    file_info_t meta;
    if (getFileMeta(path, meta) != 0) return true;
    return meta.m_uid == uid;
#else
    (void)path;
    return true;
#endif
}

#ifdef ENABLE_CONTEXTUAL_EXECUTION
#define VFS_GUARD() iScopedLock _vfs_guard(m_lock)   /* held for this call */
#else
#define VFS_GUARD() ((void)0)
#endif

#define VFS_ROUTE_PATH(_method, _path, _fail, ...)                                  \
    do {                                                                            \
        const char* rel = nullptr;                                                  \
        iFileSystemInterface* b = resolve((_path), &rel);                           \
        if (!b) return (_fail);                                                     \
        return b->_method(rel, ##__VA_ARGS__);                                      \
    } while (0)

int VfsDispatcher::createFile(const char* path, const char* content, int64_t size) {
    VFS_GUARD();
    if (!checkCreateAccess(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(createFile, path, STORAGE_ERROR_NOT_MOUNTED, content, size);
}
int VfsDispatcher::editFile(const char* path, uint64_t offset, const char* content, uint32_t size) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_W)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(editFile, path, STORAGE_ERROR_NOT_MOUNTED, offset, content, size);
}
int VfsDispatcher::writeFile(const char* path, const char* content, uint32_t size, bool append) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkCreateAccess(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(writeFile, path, STORAGE_ERROR_NOT_MOUNTED, content, size, append);
}
int VfsDispatcher::readFile(const char* path, uint64_t size, pdiutil::function<bool(char*, uint32_t)> readbackfn, uint64_t offset, const char* readUntilMatchStr, bool* didmatchfound) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(readFile, path, STORAGE_ERROR_NOT_MOUNTED, size, readbackfn, offset, readUntilMatchStr, didmatchfound);
}
int64_t VfsDispatcher::getOffsetFromLineNumber(const char* path, int linenumber, CallBackVoidArgFn yield) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(getOffsetFromLineNumber, path, STORAGE_ERROR_NOT_MOUNTED, linenumber, yield);
}
int64_t VfsDispatcher::getLineNumberFromOffset(const char* path, int64_t offset, CallBackVoidArgFn yield) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(getLineNumberFromOffset, path, STORAGE_ERROR_NOT_MOUNTED, offset, yield);
}
int VfsDispatcher::findInFile(const char* path, const char* findStr, pdiutil::vector<uint32_t>* findindices, int maxindices, int everynthindice, int64_t offset, CallBackVoidArgFn yield) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(findInFile, path, STORAGE_ERROR_NOT_MOUNTED, findStr, findindices, maxindices, everynthindice, offset, yield);
}
int VfsDispatcher::getLineNumbersInFile(const char* path, pdiutil::vector<uint32_t>& linenumberindices, int maxlinenumbers, int linenumberoffset, CallBackVoidArgFn yield) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(getLineNumbersInFile, path, STORAGE_ERROR_NOT_MOUNTED, linenumberindices, maxlinenumbers, linenumberoffset, yield);
}
int VfsDispatcher::readLineInFile(const char* path, int32_t linenumber, pdiutil::string& linedata, const char* pattern, CallBackVoidArgFn yield) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(readLineInFile, path, STORAGE_ERROR_NOT_MOUNTED, linenumber, linedata, pattern, yield);
}
pdi_err_t VfsDispatcher::createDirectory(const char* path) {
    VFS_GUARD();
    if (!checkCreateAccess(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(createDirectory, path, STORAGE_ERROR_NOT_MOUNTED);
}

/**
 * Detaches a runtime mount; refused for a boot mount, or while it holds open files
 * or a session's working directory.
 */
pdi_err_t VfsDispatcher::umount(const char* prefix) {
    if (!prefix) {
        return PDI_ERR_INVALID_ARG;
    }

    VFS_GUARD();

    vfs_mount_t* found = nullptr;
    for (uint8_t i = 0; i < m_mount_count && nullptr == found; ++i) {
        if (nullptr != m_mounts[i].m_backend && strcmp(m_mounts[i].m_prefix, prefix) == 0) {
            found = &m_mounts[i];
        }
    }
    if (nullptr == found) {
        return PDI_ERR_NOT_FOUND;
    }
    if (!found->m_removable) {
        return PDI_ERR_PERM;
    }
    if (found->m_backend->openCount() > 0) {
        return PDI_ERR_BUSY;
    }

    for (uint8_t i = 0; i < SessionManager::maxSessions(); ++i) {
        session_t* s = SessionManager::getByIndex(i);
        if (nullptr == s || SESSION_STATE_FREE == s->m_state) continue;
        const char* cwd = s->m_cwd.c_str();
        if (0 == strncmp(cwd, found->m_prefix, found->m_prefix_len) &&
            ('\0' == cwd[found->m_prefix_len] || PATH_SEPARATOR_CHAR == cwd[found->m_prefix_len])) {
            return PDI_ERR_BUSY;
        }
    }

    iFileSystemInterface* backend = found->m_backend;
    *found = vfs_mount_t();
    backend->unmounted();
    return PDI_OK;
}

/**
 * Takes every disk mount whose disk is gone out of the namespace, as a lazy umount does;
 * one holding open files is let go when the last closes. How many were taken out.
 */
uint8_t VfsDispatcher::releaseLostMounts() {
    VFS_GUARD();

    uint8_t released = 0;
    for (uint8_t i = 0; i < m_mount_count; ++i) {
        vfs_mount_t& m = m_mounts[i];
        if (nullptr == m.m_backend || !m.m_removable || 0 == m.m_prefix_len || m.m_backend->diskPresent()) {
            continue;
        }

        for (uint8_t s = 0; s < SessionManager::maxSessions(); ++s) {
            session_t* session = SessionManager::getByIndex(s);
            if (nullptr == session || SESSION_STATE_FREE == session->m_state) continue;
            const char* cwd = session->m_cwd.c_str();
            if (0 == strncmp(cwd, m.m_prefix, m.m_prefix_len) &&
                ('\0' == cwd[m.m_prefix_len] || PATH_SEPARATOR_CHAR == cwd[m.m_prefix_len])) {
                session->m_cwd = s_root_path;
            }
        }

        m.m_prefix[0] = '\0';
        m.m_prefix_len = 0;
        finishLostMount(i);
        released++;
    }
    return released;
}

/**
 * Lets go of a mount taken out of the namespace once nothing is open on it.
 */
void VfsDispatcher::finishLostMount(uint8_t idx) {
    if (idx >= m_mount_count) {
        return;
    }
    vfs_mount_t& m = m_mounts[idx];
    if (nullptr == m.m_backend || 0 != m.m_prefix_len || m.m_backend->openCount() > 0) {
        return;
    }
    iFileSystemInterface* backend = m.m_backend;
    m = vfs_mount_t();
    backend->unmounted();
}
pdi_err_t VfsDispatcher::deleteDirectory(const char* path) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkParentAccess(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(deleteDirectory, path, STORAGE_ERROR_NOT_MOUNTED);
}
pdi_err_t VfsDispatcher::deleteFile(const char* path) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkParentAccess(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(deleteFile, path, STORAGE_ERROR_NOT_MOUNTED);
}
int64_t VfsDispatcher::getFileSize(const char* path) {
    VFS_GUARD();
    VFS_ROUTE_PATH(getFileSize, path, STORAGE_ERROR_NOT_MOUNTED);
}
int VfsDispatcher::getDirFileList(const char* path, pdiutil::vector<file_info_t>& items, const char* pattern) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_R)) return PDI_ERR_PERM;
    const char* rel = nullptr;
    iFileSystemInterface* b = resolve(path, &rel);
    if (!b) return STORAGE_ERROR_NOT_MOUNTED;
    int rc = b->getDirFileList(rel, items, pattern);
    if (rc >= 0) {
        addMountPoints(path, items, pattern);
    }
    return rc;
}

/**
 * @brief Makes the root filesystem empty, as a first flash leaves it, and mounts it again.
 * @return PDI_OK when it is empty and mounted, PDI_ERR_NOT_SUPPORTED where it cannot be made so.
 */
pdi_err_t VfsDispatcher::wipe() {
    VFS_GUARD();
    iFileSystemInterface* root = rootBackend();
    if (nullptr == root) {
        return PDI_ERR_NOT_SUPPORTED;
    }
    return root->wipe();
}

/**
 * Adds an entry for each mount whose mount point sits directly in the listed
 * directory, so a mount point lists as a directory.
 */
void VfsDispatcher::addMountPoints(const char* path, pdiutil::vector<file_info_t>& items, const char* pattern) {
    if (nullptr == path) {
        return;
    }
    uint32_t dirlen = (uint32_t)strlen(path);
    while (dirlen > 1 && PATH_SEPARATOR_CHAR == path[dirlen - 1]) dirlen--;

    for (uint8_t i = 0; i < m_mount_count; ++i) {
        const vfs_mount_t& m = m_mounts[i];
        if (nullptr == m.m_backend || m.m_prefix_len <= 1) continue;

        uint32_t cut = m.m_prefix_len;
        while (cut > 0 && PATH_SEPARATOR_CHAR != m.m_prefix[cut - 1]) cut--;
        uint32_t parentlen = (cut > 1) ? cut - 1 : 1;
        if (parentlen != dirlen || 0 != strncmp(m.m_prefix, path, dirlen)) continue;

        const char* name = m.m_prefix + cut;
        uint32_t namelen = (uint32_t)m.m_prefix_len - cut;
        if (0 == namelen) continue;
        if (nullptr != pattern && !__glob_match(pattern, (uint32_t)strlen(pattern), name, namelen)) continue;

        bool listed = false;
        for (uint16_t j = 0; j < items.size() && !listed; j++) {
            listed = (nullptr != items[j].m_name && strlen(items[j].m_name) == namelen &&
                      0 == strncmp(items[j].m_name, name, namelen));
        }
        if (listed) continue;

        file_info_t entry;
        memset(&entry, 0, sizeof(entry));
        if (0 != m.m_backend->getFileMeta(s_root_path, entry)) {
            memset(&entry, 0, sizeof(entry));
            entry.m_perms = FILE_PERM_DEFAULT_DIR;
        }
        entry.m_type = FILE_TYPE_DIR;
        entry.m_size = 0;
        entry.m_name = pdiutil::safe_new_array<char>(namelen + 1);
        if (nullptr == entry.m_name) continue;
        memcpy(entry.m_name, name, namelen);
        entry.m_name[namelen] = '\0';
        uint32_t count = (uint32_t)items.size();
        items.push_back(entry);
        if (items.size() != count + 1) {
            pdiutil::safe_delete_array(entry.m_name);
        }
    }
}
bool VfsDispatcher::isFileExist(const char* path) {
    VFS_GUARD();
    const char* rel = nullptr;
    iFileSystemInterface* b = resolve(path, &rel);
    return b ? b->isFileExist(rel) : false;
}
bool VfsDispatcher::isDirExist(const char* path) {
    VFS_GUARD();
    const char* rel = nullptr;
    iFileSystemInterface* b = resolve(path, &rel);
    return b ? b->isDirExist(rel) : false;
}
bool VfsDispatcher::isDirectory(const char* path) {
    VFS_GUARD();
    const char* rel = nullptr;
    iFileSystemInterface* b = resolve(path, &rel);
    return b ? b->isDirectory(rel) : false;
}
int VfsDispatcher::setFileAttr(const char* path, uint8_t type, const void* buffer, uint32_t size) {
    VFS_GUARD();
    if (!checkOwnerOrRoot(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(setFileAttr, path, STORAGE_ERROR_NOT_MOUNTED, type, buffer, size);
}
int VfsDispatcher::getFileAttr(const char* path, uint8_t type, void* buffer, uint32_t size) {
    VFS_GUARD();
    VFS_ROUTE_PATH(getFileAttr, path, STORAGE_ERROR_NOT_MOUNTED, type, buffer, size);
}
pdi_err_t VfsDispatcher::removeFileAttr(const char* path, uint8_t type) {
    VFS_GUARD();
    if (!checkOwnerOrRoot(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(removeFileAttr, path, STORAGE_ERROR_NOT_MOUNTED, type);
}
pdi_err_t VfsDispatcher::getFileMeta(const char* path, file_info_t& out) {
    VFS_GUARD();
    VFS_ROUTE_PATH(getFileMeta, path, STORAGE_ERROR_NOT_MOUNTED, out);
}
int VfsDispatcher::setFilePermissions(const char* path, uint16_t perms) {
    VFS_GUARD();
    if (!checkOwnerOrRoot(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(setFilePermissions, path, STORAGE_ERROR_NOT_MOUNTED, perms);
}
int VfsDispatcher::setFileOwner(const char* path, uint16_t uid, uint16_t gid) {
    VFS_GUARD();
    if (!checkRoot()) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(setFileOwner, path, STORAGE_ERROR_NOT_MOUNTED, uid, gid);
}
pdi_err_t VfsDispatcher::touch(const char* path) {
    VFS_GUARD();
    if (!checkAccess(path, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkCreateAccess(path)) return PDI_ERR_PERM;
    VFS_ROUTE_PATH(touch, path, STORAGE_ERROR_NOT_MOUNTED);
}

#undef VFS_ROUTE_PATH

iFileSystemInterface* VfsDispatcher::resolveHandle(pdi_fhandle_t handle, pdi_fhandle_t& backend_handle) const {

    if (handle < 0) {
        return nullptr;
    }

    uint8_t mount_id = (uint8_t)((handle >> VFS_HANDLE_MOUNT_SHIFT) & VFS_HANDLE_MOUNT_MAX);
    if (0 == mount_id || mount_id > m_mount_count) {
        return nullptr;
    }

    backend_handle = handle & VFS_HANDLE_BACKEND_MASK;
    return m_mounts[mount_id - 1].m_backend;
}

/**
 * @brief Opens a file on whichever mount owns the path. The backend keeps the
 *        open file; the handle handed back only records which mount it came
 *        from, so nothing is tracked here.
 * @param path The path of the file to open.
 * @param flags Combination of file_open_flag_t values.
 * @return A handle of 0 or above, or a negative error code on failure. A mount
 *         whose backend has no handles answers PDI_ERR_NOT_SUPPORTED, and the
 *         caller falls back to the path based calls.
 */
pdi_fhandle_t VfsDispatcher::openFile(const char* path, uint8_t flags) {

    if (!path || '\0' == path[0]) {
        return (pdi_fhandle_t)STORAGE_ERROR_BAD_PATH;
    }

    VFS_GUARD();

    uint8_t need = 0;
    if (flags & FILE_OPEN_READ) need |= VFS_ACCESS_R;
    if (flags & (FILE_OPEN_WRITE | FILE_OPEN_CREATE | FILE_OPEN_TRUNCATE | FILE_OPEN_APPEND)) need |= VFS_ACCESS_W;
    if (need && !checkAccess(path, need)) {
        return (pdi_fhandle_t)PDI_ERR_PERM;
    }
    if ((flags & FILE_OPEN_CREATE) && !checkCreateAccess(path)) {
        return (pdi_fhandle_t)PDI_ERR_PERM;
    }

    const char* rel = nullptr;
    iFileSystemInterface* backend = resolve(path, &rel);
    if (!backend) {
        return (pdi_fhandle_t)STORAGE_ERROR_NOT_MOUNTED;
    }

    uint8_t mount_id = 0;
    for (uint8_t i = 0; i < m_mount_count; ++i) {
        if (m_mounts[i].m_backend == backend) {
            mount_id = (uint8_t)(i + 1);
            break;
        }
    }

    if (0 == mount_id) {
        return (pdi_fhandle_t)STORAGE_ERROR_NOT_MOUNTED;
    }

    pdi_fhandle_t handle = backend->openFile(rel, flags);
    if (handle < 0) {
        return handle;
    }

    if (handle > VFS_HANDLE_BACKEND_MASK) {
        backend->closeFile(handle);
        return (pdi_fhandle_t)PDI_ERR_RANGE;
    }

    return (pdi_fhandle_t)(((pdi_fhandle_t)mount_id << VFS_HANDLE_MOUNT_SHIFT) | handle);
}

/**
 * @brief Reads from an open handle, advancing its position by what it read.
 * @param handle Handle returned by openFile.
 * @param buffer Destination for the bytes read.
 * @param size Capacity of the buffer in bytes.
 * @return The number of bytes read, 0 at end of file, or a negative error code.
 */
int VfsDispatcher::readFileHandle(pdi_fhandle_t handle, char* buffer, uint32_t size) {

    VFS_GUARD();
    pdi_fhandle_t bh = 0;
    iFileSystemInterface* backend = resolveHandle(handle, bh);
    if (!backend) {
        return PDI_ERR_INVALID_ARG;
    }

    return backend->readFileHandle(bh, buffer, size);
}

/**
 * @brief Writes to an open handle, advancing its position by what it wrote.
 * @param handle Handle returned by openFile.
 * @param content The bytes to write.
 * @param size The number of bytes to write.
 * @return The number of bytes written, or a negative error code on failure.
 */
int VfsDispatcher::writeFileHandle(pdi_fhandle_t handle, const char* content, uint32_t size) {

    VFS_GUARD();
    pdi_fhandle_t bh = 0;
    iFileSystemInterface* backend = resolveHandle(handle, bh);
    if (!backend) {
        return PDI_ERR_INVALID_ARG;
    }

    return backend->writeFileHandle(bh, content, size);
}

/**
 * @brief Moves the position of an open handle.
 * @param handle Handle returned by openFile.
 * @param offset Offset to move by, relative to whence.
 * @param whence Reference point for the offset.
 * @return The new position, or a negative error code on failure.
 */
int64_t VfsDispatcher::seekFile(pdi_fhandle_t handle, int64_t offset, file_seek_t whence) {

    VFS_GUARD();
    pdi_fhandle_t bh = 0;
    iFileSystemInterface* backend = resolveHandle(handle, bh);
    if (!backend) {
        return PDI_ERR_INVALID_ARG;
    }

    return backend->seekFile(bh, offset, whence);
}

/**
 * @brief Pushes anything an open handle still holds out to storage, leaving the
 *        handle open.
 * @param handle Handle returned by openFile.
 * @return 0 on success, or a negative error code on failure.
 */
pdi_err_t VfsDispatcher::syncFile(pdi_fhandle_t handle) {

    VFS_GUARD();
    pdi_fhandle_t bh = 0;
    iFileSystemInterface* backend = resolveHandle(handle, bh);
    if (!backend) {
        return PDI_ERR_INVALID_ARG;
    }

    return backend->syncFile(bh);
}

/**
 * @brief Closes an open handle, committing anything the backend still holds.
 * @param handle Handle returned by openFile.
 * @return 0 on success, or a negative error code on failure.
 */
pdi_err_t VfsDispatcher::closeFile(pdi_fhandle_t handle) {

    VFS_GUARD();
    pdi_fhandle_t bh = 0;
    iFileSystemInterface* backend = resolveHandle(handle, bh);
    if (!backend) {
        return PDI_ERR_INVALID_ARG;
    }

    pdi_err_t closed = backend->closeFile(bh);
    finishLostMount((uint8_t)(((handle >> VFS_HANDLE_MOUNT_SHIFT) & VFS_HANDLE_MOUNT_MAX) - 1));
    return closed;
}

int VfsDispatcher::crossCopy(iFileSystemInterface* sb, const char* srel, iFileSystemInterface* db, const char* drel,
                             CallBackVoidArgBoolRetFn keepgoing) {
    // Only regular files stream across a mount boundary.
    if (!sb->isFileExist(srel) || sb->isDirectory(srel)) return STORAGE_ERROR_NOT_A_FILE;
    if (db->isFileExist(drel) || db->isDirExist(drel)) return PDI_ERR_EXISTS;

    // Deliver source content in chunks; the first chunk creates/truncates the
    // destination, the rest append. `size` here is the per-callback chunk cap.
    pdi_fhandle_t out = db->openFile(drel, FILE_OPEN_WRITE | FILE_OPEN_CREATE | FILE_OPEN_TRUNCATE);
    bool first = true;
    bool ok = true;
    bool stopped = false;
    int rc = sb->readFile(srel, 128, [&](char* data, uint32_t n)->bool {
        int w = (out >= 0) ? db->writeFileHandle(out, data, n) : db->writeFile(drel, data, n, !first);
        first = false;
        if (w < 0 || (uint32_t)w != n) { ok = false; return false; }
        stopped = (nullptr != keepgoing) && !keepgoing();
        return !stopped;
    });
    if (out >= 0 && PDI_OK != db->closeFile(out)) {
        ok = false;
    }
    if (stopped) {
        db->deleteFile(drel);
        return PDI_ERR_ABORTED;
    }
    if (rc < 0 || !ok) {
        db->deleteFile(drel);
        return STORAGE_ERROR_BACKEND;
    }
    // Empty source: no chunk was delivered. A zero-byte writeFile does not
    // create the file on every backend (LittleFS opens without O_CREAT for an
    // empty write), so materialise the empty destination with createFile.
    if (first && out < 0 && db->createFile(drel, "", 0) < 0) return STORAGE_ERROR_BACKEND;
    return 0;
}

pdi_err_t VfsDispatcher::rename(const char* oldPath, const char* newPath) {
    VFS_GUARD();
    if (!checkAccess(newPath, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkParentAccess(oldPath) || !checkParentAccess(newPath)) return PDI_ERR_PERM;
    const char *orel = nullptr, *nrel = nullptr;
    iFileSystemInterface* ob = resolve(oldPath, &orel);
    iFileSystemInterface* nb = resolve(newPath, &nrel);
    if (!ob || !nb) return STORAGE_ERROR_NOT_MOUNTED;
    if (ob == nb) return ob->rename(orel, nrel);
    // Cross-mount rename == copy to the new backend then drop the source.
    int rc = crossCopy(ob, orel, nb, nrel);
    if (rc < 0) return rc;
    return ob->deleteFile(orel);
}
pdi_err_t VfsDispatcher::copyFile(const char* sourcePath, const char* destPath, CallBackVoidArgBoolRetFn keepgoing) {
    VFS_GUARD();
    if (!checkAccess(sourcePath, VFS_ACCESS_R)) return PDI_ERR_PERM;
    if (!checkAccess(destPath, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkCreateAccess(destPath)) return PDI_ERR_PERM;
    const char *srel = nullptr, *drel = nullptr;
    iFileSystemInterface* sb = resolve(sourcePath, &srel);
    iFileSystemInterface* db = resolve(destPath, &drel);
    if (!sb || !db) return STORAGE_ERROR_NOT_MOUNTED;
    if (sb == db) return sb->copyFile(srel, drel, keepgoing);
    return crossCopy(sb, srel, db, drel, keepgoing);
}
pdi_err_t VfsDispatcher::moveFile(const char* oldPath, const char* newPath) {
    VFS_GUARD();
    if (!checkAccess(newPath, VFS_ACCESS_W)) return PDI_ERR_PERM;
    if (!checkParentAccess(oldPath) || !checkParentAccess(newPath)) return PDI_ERR_PERM;
    const char *orel = nullptr, *nrel = nullptr;
    iFileSystemInterface* ob = resolve(oldPath, &orel);
    iFileSystemInterface* nb = resolve(newPath, &nrel);
    if (!ob || !nb) return STORAGE_ERROR_NOT_MOUNTED;
    if (ob == nb) return ob->moveFile(orel, nrel);
    int rc = crossCopy(ob, orel, nb, nrel);
    if (rc < 0) return rc;
    return ob->deleteFile(orel);
}

uint64_t VfsDispatcher::getTotalSize() {
    VFS_GUARD();
    iFileSystemInterface* r = rootBackend();
    return r ? r->getTotalSize() : 0;
}
uint32_t VfsDispatcher::getBlockSize() {
    VFS_GUARD();
    iFileSystemInterface* r = rootBackend();
    return r ? r->getBlockSize() : 0;
}
uint64_t VfsDispatcher::getUsedSize() {
    VFS_GUARD();
    iFileSystemInterface* r = rootBackend();
    return r ? r->getUsedSize() : 0;
}
uint64_t VfsDispatcher::getFreeSize() {
    VFS_GUARD();
    iFileSystemInterface* r = rootBackend();
    return r ? r->getFreeSize() : 0;
}

/**
 * The free bytes of the filesystem the path is on, the way statvfs answers
 * for a path; the root's for a path no mount covers.
 */
uint64_t VfsDispatcher::getFreeSize(const char* path) {
    VFS_GUARD();
    iFileSystemInterface* b = resolve(path, nullptr);
    return b ? b->getFreeSize() : 0;
}

pdiutil::string VfsDispatcher::getPWD() const {
    iFileSystemInterface* r = rootBackend();
    return r ? r->getPWD() : s_empty_string;
}
bool VfsDispatcher::setPWD(const char* path) {
    iFileSystemInterface* r = rootBackend();
    return r ? r->setPWD(path) : false;
}
pdiutil::string VfsDispatcher::getLastPWD() const {
    iFileSystemInterface* r = rootBackend();
    return r ? r->getLastPWD() : s_empty_string;
}
void VfsDispatcher::appendFileSeparator(char* path) {
    iFileSystemInterface* r = rootBackend();
    if (r) r->appendFileSeparator(path);
}
void VfsDispatcher::appendFileSeparator(pdiutil::string& path) {
    iFileSystemInterface* r = rootBackend();
    if (r) r->appendFileSeparator(path);
}
bool VfsDispatcher::updatePathNotations(const char* path, pdiutil::string& updatedpath) {
    iFileSystemInterface* r = rootBackend();
    return r ? r->updatePathNotations(path, updatedpath) : false;
}
bool VfsDispatcher::changeDirectory(const char* path) {
    VFS_GUARD();
    iFileSystemInterface* r = rootBackend();
    return r ? r->changeDirectory(path) : false;
}
const char* VfsDispatcher::getRootDirectory() const {
    iFileSystemInterface* r = rootBackend();
    return r ? r->getRootDirectory() : s_root_path;
}
const char* VfsDispatcher::getHomeDirectory() const {
    iFileSystemInterface* r = rootBackend();
    return r ? r->getHomeDirectory() : s_root_path;
}
/**
 * Where a file bound for path is written first: the staging directory of the disk
 * mounted there, else the root's temp.
 */
pdiutil::string VfsDispatcher::getStagingDirectory(const char* path) {
    VFS_GUARD();
    const vfs_mount_t* m = (nullptr == path) ? nullptr : findMountForPath(path);
    if (nullptr == m || !m->m_removable) {
        return pdiutil::string(getTempDirectory());
    }
    pdiutil::string dir = m->m_prefix;
    dir += PATH_SEPARATOR_CHAR;
    dir += CHARPTR_WRAP(VFS_STAGING_DIR_NAME);
    dir += PATH_SEPARATOR_CHAR;
    return dir;
}

const char* VfsDispatcher::getTempDirectory() const {
    iFileSystemInterface* r = rootBackend();
    return r ? r->getTempDirectory() : s_root_path;
}
bool VfsDispatcher::setHomeDirectory(pdiutil::string& homedir) {
    iFileSystemInterface* r = rootBackend();
    return r ? r->setHomeDirectory(homedir) : false;
}
mimetype_t VfsDispatcher::getFileMimeType(const pdiutil::string& path) {
    iFileSystemInterface* r = rootBackend();
    return r ? r->getFileMimeType(path) : MIME_TYPE_APPLICATION_OCTET_STREAM;
}
pdiutil::string VfsDispatcher::basename(const char* path) {
    iFileSystemInterface* r = rootBackend();
    return r ? r->basename(path) : s_empty_string;
}
void VfsDispatcher::applyFileSizeLimit(pdiutil::string& name, uint32_t sizelimit) {
    iFileSystemInterface* r = rootBackend();
    if (r) r->applyFileSizeLimit(name, sizelimit);
}

VfsDispatcher __i_fs;

#endif
