/****************************** Fs Db Store ***********************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 22nd Aug 2026
******************************************************************************/

#include "FsDbStoreInterfaceImpl.h"

#ifdef ENABLE_STORAGE_SERVICE

#include <interface/pdi.h>

/**
 * Holds the filesystem's privileged scope while it lives: the container is the
 * database's own file, used on the system's behalf whichever session led to it.
 */
class DbStorePrivilege {
public:
    DbStorePrivilege() { __i_fs.beginPrivileged(); }
    ~DbStorePrivilege() { __i_fs.endPrivileged(); }
};

/**
 * Constructor
 */
FsDbStoreInterfaceImpl::FsDbStoreInterfaceImpl() : m_file(DB_STORE_NOT_READY)
{
}

/**
 * Destructor
 */
FsDbStoreInterfaceImpl::~FsDbStoreInterfaceImpl()
{
}

/**
 * create the container and its directory when either is missing, and bring an
 * existing container up to its full length.
 *
 * @return  pdi_err_t
 */
pdi_err_t FsDbStoreInterfaceImpl::init()
{
    DbStorePrivilege _privilege;

    flush();
    m_file = DB_STORE_NOT_READY;

    pdiutil::string _dir = CHARPTR_WRAP(DB_STORE_DIR);
    pdiutil::string _file = CHARPTR_WRAP(DB_STORE_FILE);

    if (!__i_fs.isDirExist(_dir.c_str()))
    {
        if (__i_fs.createDirectory(_dir.c_str()) < 0)
        {
            return STORAGE_ERROR_NO_PARENT;
        }

        __i_fs.setFilePermissions(_dir.c_str(), DB_STORE_DIR_PERMS);
        __i_fs.setFileOwner(_dir.c_str(), 0, 0);
    }

    if (!__i_fs.isFileExist(_file.c_str()))
    {
        if (__i_fs.createFile(_file.c_str(), "", 0) < 0)
        {
            return PDI_ERR_IO;
        }

        __i_fs.setFilePermissions(_file.c_str(), DB_STORE_FILE_PERMS);
        __i_fs.setFileOwner(_file.c_str(), 0, 0);
    }

    // a container short of its full length is grown by writing its last byte,
    // the gap ahead of it is zero filled on the way
    if (__i_fs.getFileSize(_file.c_str()) < (int64_t)DB_CONTAINER_BYTES)
    {
        const char _pad = 0;

        if (__i_fs.editFile(_file.c_str(), DB_CONTAINER_BYTES - 1, &_pad, 1) < 0)
        {
            return PDI_ERR_NO_SPACE;
        }
    }

    m_file = DB_STORE_NO_WRITE;

    return PDI_OK;
}

/**
 * copy a byte range out of the container.
 *
 * @param   uint32_t  offset
 * @param   uint8_t*  buf
 * @param   uint32_t  len
 * @return  bool
 */
bool FsDbStoreInterfaceImpl::read(uint32_t offset, uint8_t *buf, uint32_t len)
{
    DbStorePrivilege _privilege;

    if (!is_ready() || offset + len > capacity())
    {
        return false;
    }

    if (0 == len)
    {
        return true;
    }

    if (m_file >= 0)
    {
        if (__i_fs.seekFile(m_file, (int64_t)offset, FILE_SEEK_SET) < 0)
        {
            return false;
        }

        uint32_t _at = 0;

        while (_at < len)
        {
            int _part = __i_fs.readFileHandle(m_file, (char *)&buf[_at], len - _at);

            if (_part <= 0)
            {
                return false;
            }
            _at += (uint32_t)_part;
        }
        return true;
    }

    pdiutil::string _file = CHARPTR_WRAP(DB_STORE_FILE);
    uint32_t _got = 0;

    __i_fs.readFile(_file.c_str(), DB_FS_IO_CHUNK_BYTES, [&](char *_data, uint32_t _size) -> bool {

        uint32_t _take = (_got + _size) > len ? (len - _got) : _size;

        memcpy(&buf[_got], _data, _take);
        _got += _take;

        return _got < len;
    }, offset);

    return _got == len;
}

/**
 * hand a byte range to fn through one open of the container, in its own chunks.
 *
 * @param   uint32_t  offset
 * @param   uint32_t  len
 * @param   function  fn
 * @return  bool
 */
bool FsDbStoreInterfaceImpl::read_each(uint32_t offset, uint32_t len, uint8_t *window, uint16_t window_len,
                          pdiutil::function<void(const uint8_t *, uint32_t)> fn)
{
    DbStorePrivilege _privilege;

    if (!is_ready() || offset + len > capacity())
    {
        return false;
    }

    if (0 == len)
    {
        return true;
    }

    if (m_file >= 0)
    {
        if (nullptr == window || 0 == window_len || __i_fs.seekFile(m_file, (int64_t)offset, FILE_SEEK_SET) < 0)
        {
            return false;
        }

        uint32_t _at = 0;

        while (_at < len)
        {
            uint32_t _want = (len - _at) > window_len ? window_len : (len - _at);
            int _part = __i_fs.readFileHandle(m_file, (char *)window, _want);

            if (_part <= 0)
            {
                return false;
            }
            fn(window, (uint32_t)_part);
            _at += (uint32_t)_part;
        }
        return true;
    }

    pdiutil::string _file = CHARPTR_WRAP(DB_STORE_FILE);
    uint32_t _got = 0;

    __i_fs.readFile(_file.c_str(), DB_FS_IO_CHUNK_BYTES, [&](char *_data, uint32_t _size) -> bool {

        uint32_t _take = (_got + _size) > len ? (len - _got) : _size;

        fn((const uint8_t *)_data, _take);
        _got += _take;

        return _got < len;
    }, offset);

    return _got == len;
}

/**
 * write a byte range into the container, in place at its offset.
 *
 * @param   uint32_t        offset
 * @param   const uint8_t*  buf
 * @param   uint32_t        len
 * @return  bool
 */
bool FsDbStoreInterfaceImpl::write(uint32_t offset, const uint8_t *buf, uint32_t len)
{
    DbStorePrivilege _privilege;

    if (!is_ready() || offset + len > capacity())
    {
        return false;
    }

    if (0 == len)
    {
        return true;
    }

    if (!open_for_write() || __i_fs.seekFile(m_file, (int64_t)offset, FILE_SEEK_SET) < 0)
    {
        return false;
    }

    return __i_fs.writeFileHandle(m_file, (const char *)buf, len) == (int)len;
}

/**
 * @brief The container opened once for the writes up to the next flush, so they
 *        reach it together; false when it cannot be opened.
 */
bool FsDbStoreInterfaceImpl::open_for_write()
{
    if (m_file >= 0)
    {
        return true;
    }

    pdiutil::string _file = CHARPTR_WRAP(DB_STORE_FILE);
    pdi_fhandle_t _handle = __i_fs.openFile(_file.c_str(), FILE_OPEN_READ | FILE_OPEN_WRITE);

    if (_handle < 0)
    {
        return false;
    }

    m_file = _handle;
    return true;
}

/**
 * closes the container the writes since the last flush were made through, which
 * puts all of them in it at once.
 *
 * @return  bool
 */
bool FsDbStoreInterfaceImpl::flush()
{
    DbStorePrivilege _privilege;

    if (m_file < 0)
    {
        return is_ready();
    }

    pdi_err_t _closed = __i_fs.closeFile(m_file);
    m_file = DB_STORE_NO_WRITE;

    return PDI_OK == _closed;
}

/**
 * total bytes the container holds.
 *
 * @return  uint32_t
 */
uint32_t FsDbStoreInterfaceImpl::capacity()
{
    return DB_CONTAINER_BYTES;
}

FsDbStoreInterfaceImpl __i_fs_dbstore;

#endif
