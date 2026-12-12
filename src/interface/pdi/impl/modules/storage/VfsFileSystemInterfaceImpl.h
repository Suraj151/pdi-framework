/****************************** VFS Dispatcher ********************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

VfsFileSystemInterfaceImpl routes iFileSystemInterface calls to a mounted backend selected by
longest-prefix path match. The dispatcher itself owns no storage; each mount
entry points at a concrete iFileSystemInterface (LittleFS root, procfs, sysfs,
tmpfs, etc.). Step A (2026-07-20): read-only mount table, no umount, cross-mount
rename/copy/move returns -1.

Author          : Suraj I.
Created Date    : 20th July 2026
******************************************************************************/

#ifndef _VFS_DISPATCHER_H
#define _VFS_DISPATCHER_H

#include <interface/pdi/modules/storage/iFileSystemInterface.h>
#include <interface/pdi/modules/storage/iStorageInterface.h>
#include <config/VfsConfig.h>
#include <interface/pdi/threading/iMutex.h>
#include <utility/DataTypeDef.h>

class VfsFileSystemInterfaceImpl : public iFileSystemInterface {
public:
    VfsFileSystemInterfaceImpl();
    virtual ~VfsFileSystemInterfaceImpl() {
#ifdef ENABLE_CONTEXTUAL_EXECUTION
        pdiutil::safe_delete(m_lock);
#endif
    }

    int8_t mount(const char* prefix, iFileSystemInterface* backend, const char* name, vfs_type_t type, bool removable = false);

    /**
     * Detaches a runtime mount; refused for a boot mount, or while it holds open
     * files or a session's working directory.
     */
    pdi_err_t umount(const char* prefix);

    /**
     * Takes every disk mount whose disk is gone out of the namespace, as a lazy umount does;
     * one holding open files is let go when the last closes. How many were taken out.
     */
    uint8_t releaseLostMounts();

    uint8_t getMountCount() const { return m_mount_count; }
    const vfs_mount_t* getMount(uint8_t idx) const {
        return (idx < m_mount_count && nullptr != m_mounts[idx].m_backend && 0 != m_mounts[idx].m_prefix_len) ? &m_mounts[idx] : nullptr;
    }
    const vfs_mount_t* findMountForPath(const char* path) const;

    pdi_err_t init() override;

#ifdef ENABLE_CONTEXTUAL_EXECUTION
    /**
     * Makes this resource's lock now, before any task can race to make it.
     */
    void initLock();
#endif

    int createFile(const char* path, const char* content, int64_t size = -1) override;
    int editFile(const char* path, uint64_t offset, const char* content, uint32_t size) override;
    int writeFile(const char* path, const char* content, uint32_t size, bool append = false) override;
    int readFile(const char* path, uint64_t size, pdiutil::function<bool(char*, uint32_t)> readbackfn, uint64_t offset = 0, const char* readUntilMatchStr = nullptr, bool* didmatchfound = nullptr) override;

    int64_t getOffsetFromLineNumber(const char* path, int linenumber, CallBackVoidArgFn yield = nullptr) override;
    int64_t getLineNumberFromOffset(const char* path, int64_t offset, CallBackVoidArgFn yield = nullptr) override;
    int findInFile(const char* path, const char* findStr, pdiutil::vector<uint32_t>* findindices, int maxindices = -1, int everynthindice = 1, int64_t offset = 0, CallBackVoidArgFn yield = nullptr) override;
    int getLineNumbersInFile(const char* path, pdiutil::vector<uint32_t>& linenumberindices, int maxlinenumbers = -1, int linenumberoffset = 0, CallBackVoidArgFn yield = nullptr) override;
    int readLineInFile(const char* path, int32_t linenumber, pdiutil::string& linedata, const char* pattern = nullptr, CallBackVoidArgFn yield = nullptr) override;

    pdi_err_t createDirectory(const char* path) override;
    pdi_err_t deleteDirectory(const char* path) override;
    pdi_err_t rename(const char* oldPath, const char* newPath) override;
    pdi_err_t copyFile(const char* sourcePath, const char* destPath, CallBackVoidArgBoolRetFn keepgoing = nullptr) override;
    pdi_err_t moveFile(const char* oldPath, const char* newPath) override;
    pdi_err_t deleteFile(const char* path) override;

    int64_t getFileSize(const char* path) override;
    int getDirFileList(const char* path, pdiutil::vector<file_info_t>& items, const char* pattern = nullptr) override;
    bool isFileExist(const char* path) override;
    bool isDirExist(const char* path) override;
    bool isDirectory(const char* path) override;

    uint64_t getTotalSize() override;
    uint64_t getUsedSize() override;
    uint64_t getFreeSize() override;
    uint32_t getBlockSize() override;

    /**
     * The free bytes of the filesystem the path is on, the way statvfs answers
     * for a path; the root's for a path no mount covers.
     */
    uint64_t getFreeSize(const char* path);

    pdiutil::string getPWD() const override;
    bool setPWD(const char* path) override;
    pdiutil::string getLastPWD() const override;

    void appendFileSeparator(char* path) override;
    void appendFileSeparator(pdiutil::string& path) override;
    bool updatePathNotations(const char* path, pdiutil::string& updatedpath) override;
    bool changeDirectory(const char* path) override;
    const char* getRootDirectory() const override;
    const char* getHomeDirectory() const override;
    const char* getTempDirectory() const override;

    /**
     * Where a file bound for path is written first: the staging directory of the
     * disk mounted there, else the root's temp.
     */
    pdiutil::string getStagingDirectory(const char* path) override;
    bool setHomeDirectory(pdiutil::string& homedir) override;

    mimetype_t getFileMimeType(const pdiutil::string& path) override;
    pdiutil::string basename(const char* path) override;
    void applyFileSizeLimit(pdiutil::string& name, uint32_t sizelimit = FILE_NAME_MAX_SIZE) override;

    int setFileAttr(const char* path, uint8_t type, const void* buffer, uint32_t size) override;
    int getFileAttr(const char* path, uint8_t type, void* buffer, uint32_t size) override;
    pdi_err_t removeFileAttr(const char* path, uint8_t type) override;
    pdi_err_t getFileMeta(const char* path, file_info_t& out) override;
    int setFilePermissions(const char* path, uint16_t perms) override;
    int setFileOwner(const char* path, uint16_t uid, uint16_t gid) override;
    pdi_err_t touch(const char* path) override;
    pdi_err_t setFileTime(const char* path, uint32_t mtime) override;

    pdi_fhandle_t openFile(const char* path, uint8_t flags) override;
    int readFileHandle(pdi_fhandle_t handle, char* buffer, uint32_t size) override;
    int writeFileHandle(pdi_fhandle_t handle, const char* content, uint32_t size) override;
    int64_t seekFile(pdi_fhandle_t handle, int64_t offset, file_seek_t whence) override;
    pdi_err_t syncFile(pdi_fhandle_t handle) override;
    pdi_err_t truncateFile(pdi_fhandle_t handle, int64_t size) override;
    pdi_err_t closeFile(pdi_fhandle_t handle) override;
    pdi_err_t openDir(const char* path, void*& dir) override;
    int readDir(void* dir, file_info_t& entry) override;
    pdi_err_t closeDir(void* dir) override;

    /**
     * @brief Makes the root filesystem empty, as a first flash leaves it, and mounts it again.
     * @return PDI_OK when it is empty and mounted, PDI_ERR_NOT_SUPPORTED where it cannot be made so.
     */
    pdi_err_t wipe() override;

    // POSIX-style access-mode bits accepted by checkAccess.
    static constexpr uint8_t VFS_ACCESS_R = 4;
    static constexpr uint8_t VFS_ACCESS_W = 2;
    static constexpr uint8_t VFS_ACCESS_X = 1;

    // Returns true if the current session has all bits in need_mask on path.
    // Missing files are allowed (creation defer). Root (uid=0) always allowed.
    bool checkAccess(const char* path, uint8_t need_mask);

    // Returns true if the current session is the file's owner OR is root.
    // Missing files are allowed (creation defer).
    bool checkOwnerOrRoot(const char* path);

    // Returns true if the current session is root.
    bool checkRoot();

    // Privileged-scope pair. All three check* helpers bypass while depth > 0.
    // Auth-critical reads (e.g. /etc/shadow during su/login/passwd) enter this
    // scope for the smallest window possible — analogous to setuid on POSIX.
    // Uses depth counter so nested scopes compose correctly.
    void beginPrivileged() { m_priv_depth++; }
    void endPrivileged() { if (m_priv_depth > 0) m_priv_depth--; }
    bool isPrivileged() const { return m_priv_depth > 0; }

protected:
    uint32_t nowEpoch() override { return 0; }

    iFileSystemInterface* resolve(const char* path, const char** relpath_out) const;
    iFileSystemInterface* rootBackend() const;

    /**
     * Whether the current session may write the directory holding path, or the
     * nearest one of its parents that exists.
     */
    bool checkParentAccess(const char* path);

    /**
     * Whether the current session may bring path into being: always when it exists,
     * else when it may write its directory.
     */
    bool checkCreateAccess(const char* path);

    /**
     * Streams a regular file across mounts; keepgoing can stop it between chunks,
     * removing the copy with PDI_ERR_ABORTED.
     */
    int crossCopy(iFileSystemInterface* sb, const char* srel,
                  iFileSystemInterface* db, const char* drel,
                  CallBackVoidArgBoolRetFn keepgoing = nullptr);

    // The backend owns every open file; the dispatcher only carries which mount
    // a handle came from, packed into the handle itself. Returns nullptr when
    // the handle names no mounted backend.
    iFileSystemInterface* resolveHandle(pdi_fhandle_t handle, pdi_fhandle_t& backend_handle) const;

    /**
     * Lets go of a mount taken out of the namespace once nothing is open on it.
     */
    void finishLostMount(uint8_t idx);

    /**
     * Adds an entry for each mount whose mount point sits directly in the listed
     * directory, so a mount point lists as a directory; false when the heap refuses one.
     */
    bool addMountPoints(const char* path, pdiutil::vector<file_info_t>& items, const char* pattern);

    /**
     * Whether mount idx has its mount point directly in the directory path, and
     * the name it shows there.
     */
    bool mountChild(const char* path, uint8_t idx, const char*& name, uint32_t& namelen) const;

    /**
     * Fills the entry a mount point shows as in its parent directory; false when
     * the heap refuses its name.
     */
    bool mountEntry(uint8_t idx, const char* name, uint32_t namelen, file_info_t& entry);

    vfs_mount_t m_mounts[VFS_MAX_MOUNTS];
    uint8_t m_mount_count;
    uint8_t m_priv_depth;

#ifdef ENABLE_CONTEXTUAL_EXECUTION
    mutable iMutex *m_lock;
#endif
};

#endif
