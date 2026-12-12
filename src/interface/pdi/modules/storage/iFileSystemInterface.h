/*************************** File System Interface ****************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

This interface defines the basic operations required for interacting with
a file system, such as creating, reading, writing to files or directories.

Author          : Suraj I.
Created Date    : 6th Apr 2025
******************************************************************************/

#ifndef _I_FILESYSTEM_INTERFACE_H
#define _I_FILESYSTEM_INTERFACE_H

#include <interface/interface_includes.h>
#include "iStorageInterface.h" ///< Include the iStorageInterface header


// forward declaration of derived class for this interface
class VfsFileSystemInterfaceImpl;

/**
 * @class iFileSystemInterface
 * @brief Abstract interface for file system operations.
 *
 * This interface defines the basic operations required for interacting with
 * a file system, such as creating, reading, writing, renaming, and deleting
 * files or directories. Implementations of this interface must provide
 * concrete definitions for these methods.
 */
class iFileSystemInterface {
public:

    /**
     * @brief Constructor to initialize the iFileSystemInterface.
     * @param storage Reference to an iStorageInterface implementation.
     */
    iFileSystemInterface(iStorageInterface& storage) :
        m_istorage(storage){
    }

    /**
     * @brief Destructor for the iFileSystemInterface.
     */
    virtual ~iFileSystemInterface() {
    }

    /**
     * @brief Initializes the file system interface.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t init() { return 0; }

    /**
     * @brief Creates a file and writes content to it.
     * @param path The path of the file to create.
     * @param content The content to write to the file.
     * @param size The size of the content to write. Default is -1 for full content.
     * @return The number of bytes written, or -1 on failure.
     */
    virtual int createFile(const char* path, const char* content, int64_t size=-1) = 0;

    /**
     * @brief Edit content to a file.
     * @param path The path of the file to write to.
     * @param offset Offset from where to modify the file content.
     * @param content The content to write at offset.
     * @param size The size of the content to write.
     * @return The number of bytes written, or -1 on failure.
     */
    virtual int editFile(const char* path, uint64_t offset, const char* content, uint32_t size) = 0;

    /**
     * @brief Writes content to a file.
     * @param path The path of the file to write to.
     * @param content The content to write to the file.
     * @param size The size of the content to write.
     * @param append Whether to append to the file or overwrite it. Default is false (overwrite).
     * @return The number of bytes written, or -1 on failure.
     */
    virtual int writeFile(const char* path, const char* content, uint32_t size, bool append=false) = 0;

    /**
     * @brief Reads content from a file.
     * @param path The path of the file to read.
     * @param size The maximum number of bytes to read in one loop.
     * @param readbackfn callback function for readback.
     * @param offset Offset from where to read the file content.
     * @param readUntilMatchStr Pointer to the sring match to read until.
     * @param didmatchfound Optional pointer to a boolean that will be set to true if the match string was found.
     * @return The number of bytes read, or -1 on failure.
     */
    virtual int readFile(const char* path, uint64_t size, pdiutil::function<bool(char *, uint32_t)> readbackfn, uint64_t offset = 0, const char* readUntilMatchStr=nullptr, bool *didmatchfound=nullptr) = 0;

    /**
     * @brief Find the offset in file if line number given.
     * @param path The path of the file to find in.
     * @param linenumber line number to count offset till.
     * @param yield Optional callback function to yield control during long operations.
     * @return The offset found, or -1 on failure.
     */
    virtual int64_t getOffsetFromLineNumber(const char* path, int linenumber, CallBackVoidArgFn yield = nullptr) = 0;

    /**
     * @brief Find the line in file if offset given.
     * @param path The path of the file to find in.
     * @param offset offset to find line number for.
     * @param yield Optional callback function to yield control during long operations.
     * @return The line number found, or -1 on failure.
     */
    virtual int64_t getLineNumberFromOffset(const char* path, int64_t offset, CallBackVoidArgFn yield = nullptr) = 0;

    /**
     * @brief Find the string in file.
     * @param path The path of the file to find in.
     * @param findStr Pointer to the find sring.
     * @param findindices A vector to store the indices of found occurrences.
     * @param maxindices Maximum indices of found occurrences. default unlimited i.e. -1.
     * @param everynthindice Get only nth indices of found occurrences. default every i.e. 1.
     * @param offset Offset from where to read the file content.
     * @param yield Optional callback function to yield control during long operations.
     * @return The number of finding, or -1 on failure.
     */
    virtual int findInFile(const char* path, const char* findStr, pdiutil::vector<uint32_t> *findindices, int maxindices = -1, int everynthindice = 1, int64_t offset = 0, CallBackVoidArgFn yield = nullptr) = 0;

    /**
     * @brief Get the number of lines in file.
     * @param path The path of the file.
     * @param linenumberindices A vector to store the line numbers found.
     * @param maxlinenumbers Optional to provide max limit for line number indices to get in linenumbers vector.
     * @param linenumberoffset Offset from which line number to count.
     * @param yield Optional callback function to yield control during long operations.
     * @return The number of line found, or -1 on failure.
     */
    virtual int getLineNumbersInFile(const char* path, pdiutil::vector<uint32_t> &linenumberindices, int maxlinenumbers = -1, int linenumberoffset = 0, CallBackVoidArgFn yield = nullptr) = 0;

    /**
     * @brief Read the line in file.
     * @param path The path of the file.
     * @param linenumber A line number to read.
     * @param linedata A string to store the line data found.
     * @param pattern Optional pattern to match in the line.
     * @param yield Optional callback function to yield control during long operations.
     * @return number of bytes read, PDI_ERR_NO_MEM for a line the heap could not hold whole, or another negative error code.
     */
    virtual int readLineInFile(const char* path, int32_t linenumber, pdiutil::string &linedata, const char* pattern = nullptr, CallBackVoidArgFn yield = nullptr) = 0;

    /**
     * @brief Creates a directory.
     * @param path The path of the directory to create.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t createDirectory(const char* path) = 0;

    /**
     * @brief Deletes a directory.
     * @param path The path of the directory to delete.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t deleteDirectory(const char* path) = 0;

    /**
     * @brief Renames a file or directory.
     * @param oldPath The current path of the file or directory.
     * @param newPath The new path of the file or directory.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t rename(const char* oldPath, const char* newPath) = 0;

    /**
     * @brief Copies a file to a new path.
     * @param sourcePath The path of the source file.
     * @param destPath The path of the destination file.
     * @param keepgoing Optional, asked between chunks; false stops the copy and
     *        removes what it wrote, answered as PDI_ERR_ABORTED.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t copyFile(const char* sourcePath, const char* destPath, CallBackVoidArgBoolRetFn keepgoing = nullptr) = 0;

    /**
     * @brief Moves a file to a new path.
     * @param oldPath The current path of the file.
     * @param newPath The new path of the file.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t moveFile(const char* oldPath, const char* newPath) = 0;

    /**
     * @brief Puts one file in place of another: in one step where the filesystem
     *        replaces on rename, else by removing the old one first.
     * @param fromPath The file that takes the place.
     * @param toPath The path it takes, which may already hold a file.
     * @return 0 on success, or a negative error code on failure.
     */
    pdi_err_t replaceFile(const char* fromPath, const char* toPath) {
        pdi_err_t err = moveFile(fromPath, toPath);
        if (PDI_OK == err || !isFileExist(toPath)) {
            return err;
        }
        deleteFile(toPath);
        return moveFile(fromPath, toPath);
    }

    /**
     * @brief Deletes a file.
     * @param path The path of the file to delete.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t deleteFile(const char* path) = 0;

    /**
     * @brief Gets the size of a file.
     * @param path The path of the file.
     * @return The size of the file in bytes, or -1 on failure.
     */
    virtual int64_t getFileSize(const char* path) = 0;

    /**
     * @brief Get the list of files in a provided path.
     * @param path The path of the directory to list.
     * @param items A vector to store the file information.
     * @param pattern Optional pattern to filter files.
     * @return 0 on success, or negative on failure; PDI_ERR_NO_MEM, with nothing added,
     *         when the heap cannot hold the whole listing.
     */
    virtual int getDirFileList(const char* path, pdiutil::vector<file_info_t>& items, const char* pattern = nullptr) = 0;

    /**
     * @brief Checks if a file exists at the specified path.
     * @param path The path of the file to check.
     * @return True if the file exists, false otherwise.
     */
    virtual bool isFileExist(const char* path) = 0;

    /**
     * @brief Checks if a directory exists at the specified path.
     * @param path The path of the directory to check.
     * @return True if the directory exists, false otherwise.
     */
    virtual bool isDirExist(const char* path) = 0;
    
    /**
     * @brief Checks whether path is directory or not
     * @param path The path of the directory to check.
     * @return True if the type is directory, false otherwise.
     */
    virtual bool isDirectory(const char* path) = 0;

    /**
     * @brief Gets the total size of the LittleFS file system.
     * @return The total size of the file system in bytes.
     */
    virtual uint64_t getTotalSize() = 0;

    /**
     * @brief Gets the used size of the LittleFS file system.
     * @return The used size of the file system in bytes.
     */
    virtual uint64_t getUsedSize() = 0;

    /**
     * @brief Gets the free size of the LittleFS file system.
     * @return The free size of the file system in bytes.
     */
    virtual uint64_t getFreeSize() = 0;

    /**
     * @brief Gets the size of the unit the file system stores a file in.
     * @return Bytes per block, or 0 when its files take no storage.
     */
    virtual uint32_t getBlockSize() { return 0; }

    /**
     * @brief Gets the present working directory.
     * @return The present working directory.
     */
    virtual pdiutil::string getPWD() const = 0;

    /**
     * @brief Sets the present working directory.
     * @param The present working directory.
     */
    virtual bool setPWD(const char* path) = 0;

    /**
     * @brief Gets the last present working directory.
     * @return The last present working directory.
     */
    virtual pdiutil::string getLastPWD() const = 0;

    /**
     * @brief Appends a file separator to the provided path if it doesn't already end with one.
     * @param path The path to which the file separator will be appended.
     */
    virtual void appendFileSeparator(char *path) = 0;

    /**
     * @brief Appends a file separator to the provided path if it doesn't already end with one.
     * @param path The path to which the file separator will be appended.
     */
    virtual void appendFileSeparator(pdiutil::string &path) = 0;

    /**
     * @brief Get path without . and .. notations.
     * @param path The path to update.
     * @return True if the update was successful, false otherwise.
     */
    virtual bool updatePathNotations(const char* path, pdiutil::string &updatedpath) = 0;

    /**
     * @brief Changes the current working directory to the specified path.
     * @param path The new path to change to.
     * @return True if the directory change was successful, false otherwise.
     */
    virtual bool changeDirectory(const char* path) = 0;

    /**
     * @brief Gets the root directory.
     * @return The root directory.
     */
    virtual const char* getRootDirectory() const = 0;

    /**
     * @brief Gets the home directory.
     * @return The home directory.
     */
    virtual const char* getHomeDirectory() const = 0;

    /**
     * @brief Gets the temp directory.
     * @return The temp directory.
     */
    virtual const char* getTempDirectory() const = 0;

    /**
     * @brief The directory a file bound for path is staged in, on the same
     * filesystem so moving it needs no copy.
     * @param path Where the file is bound.
     * @return The directory, ending in a separator.
     */
    virtual pdiutil::string getStagingDirectory(const char* path) { return pdiutil::string(getTempDirectory()); }

    /**
     * @brief Sets the home directory.
     * @return status
     */
    virtual bool setHomeDirectory(pdiutil::string &homedir) = 0;

    /**
     * @brief Get file mime type based on file extension.
     * @param path The path of the file.
     * @return status
     */
    virtual mimetype_t getFileMimeType(const pdiutil::string &path) = 0;

    /**
     * @brief Gets the file/dir name from the path.
     * @param path The path of the file/dir.
     * @return The file/dir name.
     */
    virtual pdiutil::string basename(const char* path) = 0;

    /**
     * @brief Apply file size limit on filename.
     * @param name The name of the file/dir.
     */
    virtual void applyFileSizeLimit(pdiutil::string &name, uint32_t sizelimit = FILE_NAME_MAX_SIZE) = 0;

    /**
     * @brief Set a custom attribute on a file or directory.
     * @param path The path of the file or directory.
     * @param type User-defined attribute identifier (0-255).
     * @param buffer Pointer to the attribute data to write.
     * @param size Size of the attribute data in bytes.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual int setFileAttr(const char *path, uint8_t type, const void *buffer, uint32_t size) = 0;

    /**
     * @brief Get a custom attribute from a file or directory.
     * @param path The path of the file or directory.
     * @param type User-defined attribute identifier (0-255).
     * @param buffer Pointer to the buffer to receive the attribute data.
     * @param size Capacity of the buffer in bytes.
     * @return The size of the attribute on success, or a negative error code on failure.
     */
    virtual int getFileAttr(const char *path, uint8_t type, void *buffer, uint32_t size) = 0;

    /**
     * @brief Remove a custom attribute from a file or directory.
     * @param path The path of the file or directory.
     * @param type User-defined attribute identifier (0-255).
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t removeFileAttr(const char *path, uint8_t type) = 0;

    /**
     * @brief Get metadata (type, size, ctime, mtime, perms) for a single path.
     * @param path The path of the file or directory.
     * @param out file_info_t populated on success; `m_name` is left untouched.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t getFileMeta(const char *path, file_info_t &out) = 0;

    /**
     * @brief Set POSIX-style permission bits on a file or directory (advisory).
     * @param path The path of the file or directory.
     * @param perms Permission bit mask (e.g. 0644).
     * @return 0 on success, or a negative error code on failure.
     */
    virtual int setFilePermissions(const char *path, uint16_t perms) = 0;

    /**
     * @brief Set the owning uid + gid on a file or directory.
     * @param path The path of the file or directory.
     * @param uid Owning user id.
     * @param gid Owning group id.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual int setFileOwner(const char *path, uint16_t uid, uint16_t gid) = 0;

    /**
     * @brief POSIX touch: create the file empty (with default perms) if it
     *        does not exist; otherwise bump its mtime to the current epoch.
     * @param path The path of the file.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t touch(const char *path) = 0;

    /**
     * @brief Sets the modification time of an existing file or directory.
     * @param path The path of the entry.
     * @param mtime Seconds since the Unix epoch, UTC.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t setFileTime(const char *path, uint32_t mtime) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Opens a file and returns a handle for repeated reads or writes.
     *        Additive: every path-based call above keeps working unchanged, and
     *        a backend that does not implement handles is emulated by the
     *        dispatcher over its path calls.
     * @param path The path of the file to open.
     * @param flags Combination of file_open_flag_t values.
     * @return A handle of 0 or above, or a negative error code on failure.
     */
    virtual pdi_fhandle_t openFile(const char *path, uint8_t flags) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Reads from an open handle, advancing its position by what it read.
     * @param handle Handle returned by openFile.
     * @param buffer Destination for the bytes read.
     * @param size Capacity of the buffer in bytes.
     * @return The number of bytes read, 0 at end of file, or a negative error code.
     */
    virtual int readFileHandle(pdi_fhandle_t handle, char *buffer, uint32_t size) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Writes to an open handle, advancing its position by what it wrote.
     * @param handle Handle returned by openFile.
     * @param content The bytes to write.
     * @param size The number of bytes to write.
     * @return The number of bytes written, or a negative error code on failure.
     */
    virtual int writeFileHandle(pdi_fhandle_t handle, const char *content, uint32_t size) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Moves the position of an open handle.
     * @param handle Handle returned by openFile.
     * @param offset Offset to move by, relative to whence.
     * @param whence Reference point for the offset.
     * @return The new position, or a negative error code on failure.
     */
    virtual int64_t seekFile(pdi_fhandle_t handle, int64_t offset, file_seek_t whence) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Pushes anything an open handle still holds out to storage, leaving
     *        the handle open. Without this a backend that caches writes only
     *        makes them visible at close.
     * @param handle Handle returned by openFile.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t syncFile(pdi_fhandle_t handle) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Sets the size of a file open for writing, dropping what lies past
     *        the size or filling up to it with zero bytes.
     * @param handle Handle returned by openFile.
     * @param size The size the file is to have.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t truncateFile(pdi_fhandle_t handle, int64_t size) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Closes an open handle, committing anything still buffered.
     * @param handle Handle returned by openFile.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t closeFile(pdi_fhandle_t handle) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Opens a directory to read its entries one at a time, so a directory
     *        of any size is read without holding its whole listing. Additive:
     *        getDirFileList keeps working unchanged.
     * @param path The path of the directory to open.
     * @param dir Set to the open directory on success.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t openDir(const char *path, void *&dir) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Reads the next entry of an open directory. The entry's name is the
     *        caller's to free with pdiutil::safe_delete_array, as in a listing.
     * @param dir Directory returned by openDir.
     * @param entry Filled with the next entry.
     * @return 1 when an entry was read, 0 at the end, or a negative error code.
     */
    virtual int readDir(void *dir, file_info_t &entry) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief Closes a directory opened by openDir.
     * @param dir Directory returned by openDir.
     * @return 0 on success, or a negative error code on failure.
     */
    virtual pdi_err_t closeDir(void *dir) { return PDI_ERR_NOT_SUPPORTED; }

    /**
     * @brief How many files and directories the filesystem holds open, so it is not unmounted under them.
     * @return The number of open files and directories.
     */
    virtual uint16_t openCount() const { return 0; }

    /**
     * @brief Told once its mount point is gone, so it can let go of what the mount held.
     */
    virtual void unmounted() {}

    /**
     * @brief Whether the disk the filesystem was read from is still there.
     * @return True while the disk answers, and always for a filesystem with no disk.
     */
    virtual bool diskPresent() { return true; }

    /**
     * @brief Makes the filesystem empty, as a first flash leaves it, and mounts it again.
     * @return PDI_OK when it is empty and mounted, PDI_ERR_NOT_SUPPORTED where it cannot be made so.
     */
    virtual pdi_err_t wipe() { return PDI_ERR_NOT_SUPPORTED; }
protected:
    /**
     * @brief Get current wall-clock time as seconds since Unix epoch, or 0
     *        when the time source is not yet valid. Implemented by the policy
     *        layer (e.g. FileSystemInterfaceImpl) since it depends on the
     *        active time provider (NTP, RTC, etc.).
     */
    virtual uint32_t nowEpoch() = 0;

    /**
     * @brief Get the owning uid + gid to stamp on freshly created entries.
     *        Default is root (0/0). Implemented by the policy layer
     *        (FileSystemInterfaceImpl) to pull the current session's uid/gid.
     */
    virtual void currentOwner(uint16_t &uid, uint16_t &gid) { uid = 0; gid = 0; }

    /**
     * @brief Get the current session's umask applied at file/dir creation
     *        (perms &= ~umask). Default is 0 (no bits cleared). Implemented by
     *        the policy layer to pull the current session's umask.
     */
    virtual uint16_t currentUmask() { return 0; }

    iStorageInterface& m_istorage; ///< Reference to the storage interface used for file operations.
};

/**
 * @brief Global instance of the VFS dispatcher.
 * Every filesystem call throughout the PDI stack goes through this dispatcher,
 * which resolves the target mount by longest-prefix match and forwards to the
 * backend (LittleFS root, procfs, sysfs, tmpfs, etc.).
 */
extern VfsFileSystemInterfaceImpl __i_fs;

#endif // _I_FILESYSTEM_INTERFACE_H