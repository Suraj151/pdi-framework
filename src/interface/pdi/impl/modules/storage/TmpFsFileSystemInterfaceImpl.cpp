/********************************** TmpFS *************************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 23rd July 2026
******************************************************************************/

#include <config/Config.h>

#ifdef ENABLE_TMPFS

#include "TmpFsFileSystemInterfaceImpl.h"
#include <utility/DirList.h>
#include <interface/pdi/middlewares/iNtpInterface.h>
#include <service_provider/session/SessionManager.h>

namespace {

class TmpFsNullStorageInterfaceImpl : public iStorageInterface {
public:
    int64_t read(uint64_t, void*, uint64_t) override { return PDI_ERR_NOT_SUPPORTED; }
    int64_t write(uint64_t, const void*, uint64_t) override { return PDI_ERR_NOT_SUPPORTED; }
    bool erase(uint64_t, uint64_t) override { return false; }
    uint64_t size() const override { return 0; }
};

TmpFsNullStorageInterfaceImpl s_tmp_null_storage;

}

TmpFsFileSystemInterfaceImpl __i_tmpfs;

TmpFsFileSystemInterfaceImpl::TmpFsFileSystemInterfaceImpl() : iFileSystemInterface(s_tmp_null_storage) {
    for (uint8_t i = 0; i < VFS_MAX_OPEN_FILES; ++i) m_open[i] = nullptr;
}

TmpFsFileSystemInterfaceImpl::~TmpFsFileSystemInterfaceImpl() {
    for (uint8_t i = 0; i < VFS_MAX_OPEN_FILES; ++i) pdiutil::safe_delete(m_open[i]);
}

// ---- path helpers ---------------------------------------------------------

pdiutil::string TmpFsFileSystemInterfaceImpl::normalize(const char* path) const {
    pdiutil::string out;
    if (!path) return out;
    while (*path == PATH_SEPARATOR_CHAR) path++;
    out = path;
    while (out.length() > 0 && out[out.length() - 1] == PATH_SEPARATOR_CHAR) {
        out.erase(out.length() - 1, 1);
    }
    return out;
}

int TmpFsFileSystemInterfaceImpl::findNode(const pdiutil::string& norm) const {
    for (uint32_t i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].m_path == norm) return (int)i;
    }
    return PDI_ERR_NOT_FOUND;
}

pdiutil::string TmpFsFileSystemInterfaceImpl::parentOf(const pdiutil::string& norm) const {
    int cut = -1;
    for (int i = (int)norm.length() - 1; i >= 0; --i) {
        if (norm[i] == PATH_SEPARATOR_CHAR) { cut = i; break; }
    }
    if (cut < 0) return pdiutil::string();
    return norm.substr(0, cut);
}

bool TmpFsFileSystemInterfaceImpl::parentExists(const pdiutil::string& norm) const {
    pdiutil::string parent = parentOf(norm);
    if (parent.empty()) return true; // root always exists
    int idx = findNode(parent);
    return (idx >= 0 && m_nodes[idx].m_type == FILE_TYPE_DIR);
}

uint32_t TmpFsFileSystemInterfaceImpl::usedBytes() const {
    uint32_t total = 0;
    for (uint32_t i = 0; i < m_nodes.size(); ++i) {
        total += (uint32_t)m_nodes[i].m_data.length();
    }
    return total;
}

// ---- stamping hooks -------------------------------------------------------

uint32_t TmpFsFileSystemInterfaceImpl::nowEpoch() {
    if (!__i_ntp.is_valid_ntptime()) return 0;
    return (uint32_t)__i_ntp.get_ntp_time();
}

void TmpFsFileSystemInterfaceImpl::currentOwner(uint16_t& uid, uint16_t& gid) {
#ifdef ENABLE_AUTH_SERVICE
    session_t* s = SessionManager::current();
    if (nullptr != s) { uid = s->m_uid; gid = s->m_gid; return; }
#endif
    uid = 0;
    gid = 0;
}

uint16_t TmpFsFileSystemInterfaceImpl::currentUmask() {
    session_t* s = SessionManager::current();
    return (nullptr != s) ? s->m_umask : (uint16_t)FILE_UMASK_DEFAULT;
}

void TmpFsFileSystemInterfaceImpl::stampNew(tmpfs_node_t& n, uint16_t defperms) {
    uint16_t uid = 0, gid = 0;
    currentOwner(uid, gid);
    n.m_uid = uid;
    n.m_gid = gid;
    n.m_perms = defperms & ~currentUmask();
    n.m_ctime = nowEpoch();
    n.m_mtime = n.m_ctime;
}

// ---- content writers ------------------------------------------------------

int TmpFsFileSystemInterfaceImpl::putContent(const pdiutil::string& norm, const char* content, uint32_t size, bool append) {
    if (norm.empty() || norm.length() > TMPFS_MAX_PATH) return STORAGE_ERROR_BAD_PATH;

    int idx = findNode(norm);
    if (idx >= 0 && m_nodes[idx].m_type == FILE_TYPE_DIR) return STORAGE_ERROR_NOT_A_FILE;

    if (idx < 0) {
        if (!parentExists(norm)) return STORAGE_ERROR_NO_PARENT;
        if (m_nodes.size() >= TMPFS_MAX_NODES) return STORAGE_ERROR_NODE_LIMIT;
        if (usedBytes() + size > TMPFS_MAX_BYTES) return PDI_ERR_NO_SPACE;
        tmpfs_node_t n;
        n.m_path = norm;
        n.m_type = FILE_TYPE_REG;
        stampNew(n, FILE_PERM_DEFAULT_FILE);
        if (content && size > 0) n.m_data.append(content, size);
        if (n.m_data.length() != (content ? size : 0)) return PDI_ERR_NO_MEM;
        uint32_t count = (uint32_t)m_nodes.size();
        m_nodes.push_back(n);
        if (m_nodes.size() != count + 1) return PDI_ERR_NO_MEM;
        if (m_nodes.back().m_data.length() != n.m_data.length()) {
            m_nodes.pop_back();
            return PDI_ERR_NO_MEM;
        }
        return (int)size;
    }

    tmpfs_node_t& node = m_nodes[idx];
    uint32_t oldlen = (uint32_t)node.m_data.length();
    uint32_t newused = append ? (usedBytes() + size) : (usedBytes() - oldlen + size);
    if (newused > TMPFS_MAX_BYTES) return PDI_ERR_NO_SPACE;

    if (!append) node.m_data.clear();
    uint32_t kept = (uint32_t)node.m_data.length();
    if (content && size > 0) node.m_data.append(content, size);
    if (content && size > 0 && node.m_data.length() != kept + size) {
        node.m_data.resize(kept);
        return PDI_ERR_NO_MEM;
    }
    node.m_mtime = nowEpoch();
    return (int)size;
}

// ---- write-side API -------------------------------------------------------

int TmpFsFileSystemInterfaceImpl::createFile(const char* path, const char* content, int64_t size) {
    pdiutil::string norm = normalize(path);
    if (norm.empty()) return STORAGE_ERROR_BAD_PATH;
    if (findNode(norm) >= 0) return PDI_ERR_EXISTS;
    uint32_t len = (size < 0) ? (content ? (uint32_t)strlen(content) : 0) : (uint32_t)size;
    return putContent(norm, content, len, false);
}

int TmpFsFileSystemInterfaceImpl::writeFile(const char* path, const char* content, uint32_t size, bool append) {
    pdiutil::string norm = normalize(path);
    return putContent(norm, content, size, append);
}

int TmpFsFileSystemInterfaceImpl::editFile(const char* path, uint64_t offset, const char* content, uint32_t size) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (!content) return PDI_ERR_NULL_PTR;
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (m_nodes[idx].m_type != FILE_TYPE_REG) return STORAGE_ERROR_NOT_A_FILE;

    tmpfs_node_t& node = m_nodes[idx];
    uint32_t oldlen = (uint32_t)node.m_data.length();
    uint32_t end = (uint32_t)offset + size;
    if (end > oldlen) {
        if (usedBytes() - oldlen + end > TMPFS_MAX_BYTES) return PDI_ERR_NO_SPACE;
        node.m_data.resize(end, '\0');
        if (node.m_data.length() != end) {
            node.m_data.resize(oldlen);
            return PDI_ERR_NO_MEM;
        }
    }
    for (uint32_t i = 0; i < size; ++i) {
        node.m_data[(uint32_t)offset + i] = content[i];
    }
    node.m_mtime = nowEpoch();
    return (int)size;
}

int TmpFsFileSystemInterfaceImpl::readFile(const char* path, uint64_t size, pdiutil::function<bool(char*, uint32_t)> readbackfn, uint64_t offset, const char* readUntilMatchStr, bool* didmatchfound) {
    if (!path || !readbackfn) return PDI_ERR_INVALID_ARG;
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (m_nodes[idx].m_type != FILE_TYPE_REG) return STORAGE_ERROR_NOT_A_FILE;

    pdiutil::string& data = m_nodes[idx].m_data;
    if (offset >= data.length()) return 0;

    // `size` is the per-iteration chunk limit — loop until content is drained.
    uint32_t total = (uint32_t)data.length() - (uint32_t)offset;

    // the count returned stops short of the match, so a caller stepping line by
    // line adds the length of what it matched on to reach the next one
    if (nullptr != readUntilMatchStr && '\0' != readUntilMatchStr[0]) {
        int32_t at = __strstr(data.c_str() + offset, total, readUntilMatchStr,
                              (uint32_t)strlen(readUntilMatchStr), 0);
        if (at >= 0) {
            total = (uint32_t)at;
            if (nullptr != didmatchfound) *didmatchfound = true;
            if (0 == total) return 0;
        }
    }

    uint32_t chunk = (size > 0 && size < total) ? (uint32_t)size : total;
    uint32_t done = 0;
    while (done < total) {
        uint32_t n = total - done;
        if (n > chunk) n = chunk;
        if (!readbackfn((char*)data.c_str() + offset + done, n)) break;
        done += n;
    }
    return (int)done;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::createDirectory(const char* path) {
    pdiutil::string norm = normalize(path);
    if (norm.empty() || norm.length() > TMPFS_MAX_PATH) return STORAGE_ERROR_BAD_PATH;
    if (findNode(norm) >= 0) return PDI_ERR_EXISTS;
    if (!parentExists(norm)) return STORAGE_ERROR_NO_PARENT;
    if (m_nodes.size() >= TMPFS_MAX_NODES) return STORAGE_ERROR_NODE_LIMIT;

    tmpfs_node_t n;
    n.m_path = norm;
    n.m_type = FILE_TYPE_DIR;
    stampNew(n, FILE_PERM_DEFAULT_DIR);
    m_nodes.push_back(n);
    return 0;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::deleteFile(const char* path) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (m_nodes[idx].m_type != FILE_TYPE_REG) return STORAGE_ERROR_NOT_A_FILE;
    m_nodes.erase(m_nodes.begin() + idx);
    return 0;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::deleteDirectory(const char* path) {
    pdiutil::string norm = normalize(path);
    if (norm.empty()) return STORAGE_ERROR_BAD_PATH;
    int idx = findNode(norm);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (m_nodes[idx].m_type != FILE_TYPE_DIR) return STORAGE_ERROR_NOT_A_DIRECTORY;

    // Remove the directory and every descendant (prefix "norm/").
    pdiutil::string prefix = norm;
    prefix += "/";
    for (int i = (int)m_nodes.size() - 1; i >= 0; --i) {
        const pdiutil::string& p = m_nodes[i].m_path;
        if (p == norm || (p.length() > prefix.length() && p.compare(0, prefix.length(), prefix) == 0)) {
            m_nodes.erase(m_nodes.begin() + i);
        }
    }
    return 0;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::rename(const char* oldPath, const char* newPath) {
    pdiutil::string oldn = normalize(oldPath);
    pdiutil::string newn = normalize(newPath);
    if (oldn.empty() || newn.empty()) return STORAGE_ERROR_BAD_PATH;
    int oidx = findNode(oldn);
    if (oidx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (findNode(newn) >= 0) return PDI_ERR_EXISTS;
    if (!parentExists(newn)) return STORAGE_ERROR_NO_PARENT;
    if (newn.length() > TMPFS_MAX_PATH) return STORAGE_ERROR_NAME_TOO_LONG;

    bool isdir = (m_nodes[oidx].m_type == FILE_TYPE_DIR);
    m_nodes[oidx].m_path = newn;

    pdiutil::string oldprefix = oldn; oldprefix += "/";
    pdiutil::string newprefix = newn; newprefix += "/";
    for (uint8_t i = 0; i < VFS_MAX_OPEN_FILES; ++i) {
        if (nullptr == m_open[i]) continue;
        pdiutil::string& p = m_open[i]->m_path;
        if (p == oldn) {
            p = newn;
        } else if (isdir && p.length() > oldprefix.length() && p.compare(0, oldprefix.length(), oldprefix) == 0) {
            p = newprefix + p.substr(oldprefix.length());
        }
    }

    if (isdir) {
        for (uint32_t i = 0; i < m_nodes.size(); ++i) {
            pdiutil::string& p = m_nodes[i].m_path;
            if (p.length() > oldprefix.length() && p.compare(0, oldprefix.length(), oldprefix) == 0) {
                p = newprefix + p.substr(oldprefix.length());
            }
        }
    }
    return 0;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::moveFile(const char* oldPath, const char* newPath) {
    return rename(oldPath, newPath);
}

pdi_err_t TmpFsFileSystemInterfaceImpl::copyFile(const char* sourcePath, const char* destPath, CallBackVoidArgBoolRetFn keepgoing) {
    pdiutil::string src = normalize(sourcePath);
    pdiutil::string dst = normalize(destPath);
    int sidx = findNode(src);
    if (sidx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (m_nodes[sidx].m_type != FILE_TYPE_REG) return STORAGE_ERROR_NOT_A_FILE;
    if (dst.empty()) return STORAGE_ERROR_BAD_PATH;
    if (findNode(dst) >= 0) return PDI_ERR_EXISTS;
    if (!parentExists(dst)) return STORAGE_ERROR_NO_PARENT;
    if (dst.length() > TMPFS_MAX_PATH) return STORAGE_ERROR_NAME_TOO_LONG;
    if (m_nodes.size() >= TMPFS_MAX_NODES) return STORAGE_ERROR_NODE_LIMIT;
    uint32_t len = (uint32_t)m_nodes[sidx].m_data.length();
    if (usedBytes() + len > TMPFS_MAX_BYTES) return PDI_ERR_NO_SPACE;

    tmpfs_node_t n;
    n.m_path = dst;
    n.m_type = FILE_TYPE_REG;
    n.m_data = m_nodes[sidx].m_data;
    if (n.m_data.length() != len) return PDI_ERR_NO_MEM;
    stampNew(n, FILE_PERM_DEFAULT_FILE);
    uint32_t count = (uint32_t)m_nodes.size();
    m_nodes.push_back(n);
    if (m_nodes.size() != count + 1) return PDI_ERR_NO_MEM;
    if (m_nodes.back().m_data.length() != len) {
        m_nodes.pop_back();
        return PDI_ERR_NO_MEM;
    }
    return 0;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::setFileTime(const char* path, uint32_t mtime) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    m_nodes[idx].m_mtime = mtime;
    return 0;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::touch(const char* path) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx >= 0) {
        m_nodes[idx].m_mtime = nowEpoch();
        return 0;
    }
    return createFile(path, nullptr, 0);
}

/**
 * The open file a handle names, or null when the handle is out of range or
 * names no open file.
 */
tmpfs_open_t* TmpFsFileSystemInterfaceImpl::openSlot(pdi_fhandle_t handle) const {
    if (handle < 0 || handle >= VFS_MAX_OPEN_FILES) return nullptr;
    return m_open[handle];
}

pdi_fhandle_t TmpFsFileSystemInterfaceImpl::openFile(const char* path, uint8_t flags) {
    pdiutil::string norm = normalize(path);
    if (norm.empty() || norm.length() > TMPFS_MAX_PATH) return STORAGE_ERROR_BAD_PATH;

    int8_t slot = -1;
    for (uint8_t i = 0; i < VFS_MAX_OPEN_FILES && slot < 0; ++i) {
        if (nullptr == m_open[i]) slot = (int8_t)i;
    }
    if (slot < 0) return STORAGE_ERROR_NODE_LIMIT;

    int idx = findNode(norm);
    if (idx >= 0 && m_nodes[idx].m_type != FILE_TYPE_REG) return STORAGE_ERROR_NOT_A_FILE;
    if (idx < 0 && !(flags & FILE_OPEN_CREATE)) return STORAGE_ERROR_NO_ENTRY;

    tmpfs_open_t* entry = pdiutil::safe_new<tmpfs_open_t>();
    if (nullptr == entry) return PDI_ERR_NO_MEM;
    entry->m_path = norm;
    entry->m_pos = 0;
    entry->m_flags = flags;
    if (entry->m_path.length() != norm.length()) {
        pdiutil::safe_delete(entry);
        return PDI_ERR_NO_MEM;
    }

    bool writes = (0 != (flags & (FILE_OPEN_WRITE | FILE_OPEN_APPEND)));
    if (idx < 0 || (writes && (flags & FILE_OPEN_TRUNCATE))) {
        int put = putContent(norm, nullptr, 0, false);
        if (put < 0) {
            pdiutil::safe_delete(entry);
            return put;
        }
    }

    m_open[slot] = entry;
    return (pdi_fhandle_t)slot;
}

int TmpFsFileSystemInterfaceImpl::readFileHandle(pdi_fhandle_t handle, char* buffer, uint32_t size) {
    tmpfs_open_t* entry = openSlot(handle);
    if (nullptr == entry || nullptr == buffer) return PDI_ERR_INVALID_ARG;
    if (!(entry->m_flags & FILE_OPEN_READ) && (entry->m_flags & (FILE_OPEN_WRITE | FILE_OPEN_APPEND))) return PDI_ERR_INVALID_ARG;

    int idx = findNode(entry->m_path);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;

    const pdiutil::string& data = m_nodes[idx].m_data;
    uint32_t len = (uint32_t)data.length();
    if (entry->m_pos >= len) return 0;

    uint32_t n = len - entry->m_pos;
    if (n > size) n = size;
    memcpy(buffer, data.c_str() + entry->m_pos, n);
    entry->m_pos += n;
    return (int)n;
}

int TmpFsFileSystemInterfaceImpl::writeFileHandle(pdi_fhandle_t handle, const char* content, uint32_t size) {
    tmpfs_open_t* entry = openSlot(handle);
    if (nullptr == entry || nullptr == content) return PDI_ERR_INVALID_ARG;
    if (!(entry->m_flags & (FILE_OPEN_WRITE | FILE_OPEN_APPEND))) return PDI_ERR_INVALID_ARG;

    int idx = findNode(entry->m_path);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (entry->m_flags & FILE_OPEN_APPEND) entry->m_pos = (uint32_t)m_nodes[idx].m_data.length();

    int wrote = editFile(entry->m_path.c_str(), entry->m_pos, content, size);
    if (wrote > 0) entry->m_pos += (uint32_t)wrote;
    return wrote;
}

int64_t TmpFsFileSystemInterfaceImpl::seekFile(pdi_fhandle_t handle, int64_t offset, file_seek_t whence) {
    tmpfs_open_t* entry = openSlot(handle);
    if (nullptr == entry) return PDI_ERR_INVALID_ARG;

    int64_t base = 0;
    if (FILE_SEEK_CUR == whence) {
        base = entry->m_pos;
    } else if (FILE_SEEK_END == whence) {
        int idx = findNode(entry->m_path);
        if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
        base = (int64_t)m_nodes[idx].m_data.length();
    }

    int64_t pos = base + offset;
    if (pos < 0 || pos > TMPFS_MAX_BYTES) return PDI_ERR_INVALID_ARG;
    entry->m_pos = (uint32_t)pos;
    return pos;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::syncFile(pdi_fhandle_t handle) {
    return (nullptr == openSlot(handle)) ? (pdi_err_t)PDI_ERR_INVALID_ARG : (pdi_err_t)PDI_OK;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::truncateFile(pdi_fhandle_t handle, int64_t size) {
    tmpfs_open_t* entry = openSlot(handle);
    if (nullptr == entry) return PDI_ERR_INVALID_ARG;
    if (!(entry->m_flags & (FILE_OPEN_WRITE | FILE_OPEN_APPEND))) return PDI_ERR_INVALID_ARG;
    if (size < 0 || size > TMPFS_MAX_BYTES) return PDI_ERR_RANGE;

    int idx = findNode(entry->m_path);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    tmpfs_node_t& node = m_nodes[idx];
    if ((uint32_t)size > (uint32_t)node.m_data.length()) {
        int grew = editFile(entry->m_path.c_str(), (uint64_t)size, "", 0);
        return (grew < 0) ? (pdi_err_t)grew : (pdi_err_t)PDI_OK;
    }
    node.m_data.resize((uint32_t)size);
    node.m_mtime = nowEpoch();
    return PDI_OK;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::closeFile(pdi_fhandle_t handle) {
    if (nullptr == openSlot(handle)) return PDI_ERR_INVALID_ARG;
    pdiutil::safe_delete(m_open[handle]);
    return PDI_OK;
}

uint16_t TmpFsFileSystemInterfaceImpl::openCount() const {
    uint16_t count = 0;
    for (uint8_t i = 0; i < VFS_MAX_OPEN_FILES; ++i) {
        count += (nullptr != m_open[i]) ? 1 : 0;
    }
    return count;
}

// ---- query API ------------------------------------------------------------

int64_t TmpFsFileSystemInterfaceImpl::getFileSize(const char* path) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return STORAGE_ERROR_NO_ENTRY;
    if (m_nodes[idx].m_type != FILE_TYPE_REG) return STORAGE_ERROR_NOT_A_FILE;
    return (int64_t)m_nodes[idx].m_data.length();
}

bool TmpFsFileSystemInterfaceImpl::isFileExist(const char* path) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    return (idx >= 0 && m_nodes[idx].m_type == FILE_TYPE_REG);
}

bool TmpFsFileSystemInterfaceImpl::isDirExist(const char* path) {
    pdiutil::string norm = normalize(path);
    if (norm.empty()) return true; // root
    int idx = findNode(norm);
    return (idx >= 0 && m_nodes[idx].m_type == FILE_TYPE_DIR);
}

bool TmpFsFileSystemInterfaceImpl::isDirectory(const char* path) {
    return isDirExist(path);
}

int TmpFsFileSystemInterfaceImpl::getDirFileList(const char* path, pdiutil::vector<file_info_t>& items, const char* pattern) {
    pdiutil::string norm = normalize(path);
    if (!norm.empty() && findNode(norm) < 0) return STORAGE_ERROR_NO_ENTRY;
    if (!isDirExist(path)) return STORAGE_ERROR_NOT_A_DIRECTORY;

    uint32_t first = (uint32_t)items.size();
    for (uint32_t i = 0; i < m_nodes.size(); ++i) {
        const tmpfs_node_t& node = m_nodes[i];
        if (parentOf(node.m_path) != norm) continue;

        pdiutil::string base = basename(node.m_path.c_str());
        file_info_t info;
        memset(&info, 0, sizeof(info));
        info.m_type  = node.m_type;
        info.m_size  = (node.m_type == FILE_TYPE_REG) ? (int64_t)node.m_data.length() : 0;
        info.m_perms = node.m_perms;
        info.m_uid   = node.m_uid;
        info.m_gid   = node.m_gid;
        info.m_ctime = node.m_ctime;
        info.m_mtime = node.m_mtime;
        // Callers (ls) delete[] m_name — hand them a heap copy.
        uint32_t nlen = (uint32_t)base.length();
        info.m_name = (0 == nlen && !node.m_path.empty()) ? nullptr : pdiutil::safe_new_array<char>(nlen + 1);
        if (nullptr == info.m_name) {
            dirListDrop(items, first);
            return PDI_ERR_NO_MEM;
        }
        memcpy(info.m_name, base.c_str(), nlen);
        info.m_name[nlen] = '\0';
        if (!dirListAdd(items, info)) {
            dirListDrop(items, first);
            return PDI_ERR_NO_MEM;
        }
    }
    return (int)items.size();
}

pdiutil::string TmpFsFileSystemInterfaceImpl::basename(const char* path) {
    if (!path) return pdiutil::string();
    const char* last = path;
    for (const char* p = path; *p; ++p) {
        if (*p == PATH_SEPARATOR_CHAR) last = p + 1;
    }
    return pdiutil::string(last);
}

// ---- attribute API --------------------------------------------------------

int TmpFsFileSystemInterfaceImpl::getFileAttr(const char* path, uint8_t type, void* buffer, uint32_t size) {
    if (!buffer || size == 0) return PDI_ERR_INVALID_ARG;
    pdiutil::string norm = normalize(path);

    uint16_t perms, uid, gid;
    uint32_t ctime, mtime;
    if (norm.empty()) {
        perms = 0777; uid = 0; gid = 0; ctime = 0; mtime = 0;
    } else {
        int idx = findNode(norm);
        if (idx < 0) return PDI_ERR_NOT_FOUND;
        perms = m_nodes[idx].m_perms; uid = m_nodes[idx].m_uid; gid = m_nodes[idx].m_gid;
        ctime = m_nodes[idx].m_ctime; mtime = m_nodes[idx].m_mtime;
    }

    if (type == FILE_ATTR_PERMS && size >= sizeof(uint16_t)) { *(uint16_t*)buffer = perms; return sizeof(uint16_t); }
    if (type == FILE_ATTR_UID && size >= sizeof(uint16_t))   { *(uint16_t*)buffer = uid;   return sizeof(uint16_t); }
    if (type == FILE_ATTR_GID && size >= sizeof(uint16_t))   { *(uint16_t*)buffer = gid;   return sizeof(uint16_t); }
    if (type == FILE_ATTR_CTIME && size >= sizeof(uint32_t)) { *(uint32_t*)buffer = ctime; return sizeof(uint32_t); }
    if (type == FILE_ATTR_MTIME && size >= sizeof(uint32_t)) { *(uint32_t*)buffer = mtime; return sizeof(uint32_t); }
    return STORAGE_ERROR_ATTR_NOT_FOUND;
}

int TmpFsFileSystemInterfaceImpl::setFileAttr(const char* path, uint8_t type, const void* buffer, uint32_t size) {
    if (!buffer || size == 0) return PDI_ERR_INVALID_ARG;
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return PDI_ERR_NOT_FOUND;
    tmpfs_node_t& node = m_nodes[idx];

    if (type == FILE_ATTR_PERMS && size >= sizeof(uint16_t)) { node.m_perms = *(const uint16_t*)buffer; return (int)size; }
    if (type == FILE_ATTR_UID && size >= sizeof(uint16_t))   { node.m_uid   = *(const uint16_t*)buffer; return (int)size; }
    if (type == FILE_ATTR_GID && size >= sizeof(uint16_t))   { node.m_gid   = *(const uint16_t*)buffer; return (int)size; }
    if (type == FILE_ATTR_CTIME && size >= sizeof(uint32_t)) { node.m_ctime = *(const uint32_t*)buffer; return (int)size; }
    if (type == FILE_ATTR_MTIME && size >= sizeof(uint32_t)) { node.m_mtime = *(const uint32_t*)buffer; return (int)size; }
    return STORAGE_ERROR_ATTR_NOT_FOUND;
}

pdi_err_t TmpFsFileSystemInterfaceImpl::getFileMeta(const char* path, file_info_t& out) {
    pdiutil::string norm = normalize(path);
    // m_name is left untouched per the interface contract.

    if (norm.empty()) {
        out.m_type = FILE_TYPE_DIR; out.m_size = 0; out.m_perms = 0777;
        out.m_uid = 0; out.m_gid = 0; out.m_ctime = 0; out.m_mtime = 0;
        return 0;
    }

    int idx = findNode(norm);
    if (idx < 0) return PDI_ERR_NOT_FOUND;
    const tmpfs_node_t& node = m_nodes[idx];
    out.m_type  = node.m_type;
    out.m_size  = (node.m_type == FILE_TYPE_REG) ? (int64_t)node.m_data.length() : 0;
    out.m_perms = node.m_perms;
    out.m_uid   = node.m_uid;
    out.m_gid   = node.m_gid;
    out.m_ctime = node.m_ctime;
    out.m_mtime = node.m_mtime;
    return 0;
}

int TmpFsFileSystemInterfaceImpl::setFilePermissions(const char* path, uint16_t perms) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return PDI_ERR_NOT_FOUND;
    m_nodes[idx].m_perms = perms;
    return 0;
}

int TmpFsFileSystemInterfaceImpl::setFileOwner(const char* path, uint16_t uid, uint16_t gid) {
    pdiutil::string norm = normalize(path);
    int idx = findNode(norm);
    if (idx < 0) return PDI_ERR_NOT_FOUND;
    m_nodes[idx].m_uid = uid;
    m_nodes[idx].m_gid = gid;
    return 0;
}

#endif
