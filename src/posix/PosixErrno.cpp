/********************************* POSIX errno ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The error number of the POSIX layer. Each caller has its own: a shell session,
a task, or a caller with neither. The numbers are the toolchain's own, so code
that compares against its libc names reads them unchanged.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "pdi_errno.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"
#include <utility/ErrorText.h>

static int s_errno_unkept = 0;

/**
 * @brief The error number a LittleFS code carried through stands for.
 * @param lfs The LittleFS code, negative.
 * @return The error number.
 */
POSIX_FLASH_SWITCH static int posixFromLfs(int32_t lfs)
{
    switch (lfs)
    {
    case -2:  return ENOENT;
    case -9:  return EBADF;
    case -12: return ENOMEM;
    case -17: return EEXIST;
    case -20: return ENOTDIR;
    case -21: return EISDIR;
    case -22: return EINVAL;
    case -27: return EFBIG;
    case -28: return ENOSPC;
    case -36: return ENAMETOOLONG;
    case -39: return ENOTEMPTY;
    case -61: return ENOENT;
    default:  return EIO;
    }
}

/**
 * @brief The error number a FatFs result carried through stands for.
 * @param fat The FatFs result, positive.
 * @return The error number.
 */
POSIX_FLASH_SWITCH static int posixFromFat(int32_t fat)
{
    switch (fat)
    {
    case 4:
    case 5:  return ENOENT;
    case 6:
    case 19: return EINVAL;
    case 7:  return EACCES;
    case 8:  return EEXIST;
    case 9:  return EBADF;
    case 10: return EROFS;
    case 3:
    case 11:
    case 12:
    case 13: return ENODEV;
    case 15: return ETIMEDOUT;
    case 16: return EBUSY;
    case 17: return ENOMEM;
    case 18: return EMFILE;
    default: return EIO;
    }
}

/**
 * @brief The error number a framework code stands for.
 * @param err A pdi_err_t code, or any negative code the framework returns.
 * @return The error number, 0 for a code that is not an error.
 */
POSIX_FLASH_SWITCH int pdi_err_to_errno(int32_t err)
{
    if (err >= 0)
    {
        return 0;
    }

    switch (err)
    {
    case PDI_ERR_INVALID_ARG:
    case PDI_ERR_NULL_PTR:
    case PDI_ERR_NOT_INITIALIZED:
    case PDI_ERR_STATE:
    case STORAGE_ERROR_BAD_PATH:
    case CMD_ERROR_INVAL:
    case CMD_ERROR_ARGS_MISSING:
    case CMD_ERROR_OPT:                 return EINVAL;
    case PDI_ERR_NO_MEM:                return ENOMEM;
    case PDI_ERR_TIMEOUT:               return ETIMEDOUT;
    case PDI_ERR_NOT_FOUND:
    case STORAGE_ERROR_NO_ENTRY:
    case STORAGE_ERROR_NO_PARENT:
    case STORAGE_ERROR_ATTR_NOT_FOUND:
    case CMD_ERROR_NOENT:               return ENOENT;
    case PDI_ERR_NOT_SUPPORTED:         return ENOTSUP;
    case PDI_ERR_NOT_IMPLEMENTED:       return ENOSYS;
    case PDI_ERR_BUSY:                  return EBUSY;
    case PDI_ERR_AGAIN:
    case CMD_ERROR_AGAIN:               return EAGAIN;
    case PDI_ERR_PERM:
    case CMD_ERROR_ACCES:               return EACCES;
    case CMD_ERROR_PERM:                return EPERM;
    case PDI_ERR_EXISTS:                return EEXIST;
    case PDI_ERR_NO_SPACE:
    case PDI_ERR_FULL:                  return ENOSPC;
    case PDI_ERR_OVERFLOW:              return EOVERFLOW;
    case PDI_ERR_UNDERFLOW:
    case PDI_ERR_RANGE:                 return ERANGE;
    case PDI_ERR_ABORTED:
    case CMD_ERROR_INTR:                return EINTR;
    case CMD_ERROR_CANCELED:            return ECANCELED;
    case PDI_ERR_CLOSED:                return ECONNRESET;
    case NET_ERROR_CONNECTION_FAILED:   return ECONNREFUSED;
    case NET_ERROR_RESET:               return ECONNRESET;
    case NET_ERROR_ABORTED:             return ECONNABORTED;
    case NET_ERROR_UNREACHABLE:         return EHOSTUNREACH;
    case NET_ERROR_NOT_CONNECTED:       return ENOTCONN;
    case NET_ERROR_ALREADY_CONNECTED:   return EISCONN;
    case NET_ERROR_ADDR_IN_USE:         return EADDRINUSE;
    case NET_ERROR_IN_PROGRESS:         return EINPROGRESS;
    case NET_ERROR_ALREADY:             return EALREADY;
    case CMD_ERROR_NOTTY:               return ENOTTY;
    case STORAGE_ERROR_NAME_TOO_LONG:   return ENAMETOOLONG;
    case STORAGE_ERROR_NOT_A_FILE:      return EISDIR;
    case STORAGE_ERROR_NOT_A_DIRECTORY: return ENOTDIR;
    case STORAGE_ERROR_READ_ONLY:       return EROFS;
    case STORAGE_ERROR_NODE_LIMIT:      return EMFILE;
    case STORAGE_ERROR_NOT_MOUNTED:     return ENODEV;
    case STORAGE_ERROR_NOT_EMPTY:       return ENOTEMPTY;
    default:                            break;
    }

    if (err <= PDI_ERRBASE_FS_LITTLEFS && err > PDI_ERRBASE_FS_LITTLEFS - PDI_ERR_BAND_SIZE)
    {
        return posixFromLfs(err - PDI_ERRBASE_FS_LITTLEFS);
    }
    if (err <= PDI_ERRBASE_FS_FATFS && err > PDI_ERRBASE_FS_FATFS - PDI_ERR_BAND_SIZE)
    {
        return posixFromFat(PDI_ERRBASE_FS_FATFS - err);
    }
    if (err <= PDI_ERRBASE_NET_LWIP && err > PDI_ERRBASE_NET_LWIP - PDI_ERR_BAND_SIZE)
    {
        pdi_err_t same = ErrorEquivalent(err);
        return (same == err || PDI_ERR_FAILURE == same) ? EIO : pdi_err_to_errno(same);
    }
    return EIO;
}

/**
 * @brief Where the calling context keeps its error number.
 * @return The error number of the caller, never null.
 */
int *pdi_errno_location()
{
    posix_ctx_t *ctx = posixContext();
    return (nullptr != ctx) ? &ctx->m_errno : &s_errno_unkept;
}

/**
 * @brief Records a failed framework call as the caller's error, keeping the
 *        code so its text names the failure in full.
 * @param err The code the framework call returned.
 * @return -1, what a failed call answers.
 */
int pdi_set_error(int32_t err)
{
    int errnum = pdi_err_to_errno(err);
    posix_ctx_t *ctx = posixContext();
    if (nullptr == ctx)
    {
        s_errno_unkept = errnum;
        return -1;
    }
    ctx->m_errno = errnum;
    ctx->m_err = err;
    return -1;
}

/**
 * @brief The framework code whose words name an error number.
 * @param errnum The error number.
 * @return The code, or 0 when the framework has no words for it.
 */
POSIX_FLASH_SWITCH static int32_t posixWordsCode(int errnum)
{
    switch (errnum)
    {
    case EPERM:
    case EACCES:       return PDI_ERR_PERM;
    case ENOENT:       return STORAGE_ERROR_NO_ENTRY;
    case EIO:          return PDI_ERR_IO;
    case ENOMEM:       return PDI_ERR_NO_MEM;
    case EBUSY:        return PDI_ERR_BUSY;
    case EEXIST:       return PDI_ERR_EXISTS;
    case ENODEV:       return STORAGE_ERROR_NOT_MOUNTED;
    case ENOTDIR:      return STORAGE_ERROR_NOT_A_DIRECTORY;
    case EISDIR:       return STORAGE_ERROR_NOT_A_FILE;
    case EINVAL:       return PDI_ERR_INVALID_ARG;
    case ENFILE:
    case EMFILE:       return STORAGE_ERROR_NODE_LIMIT;
    case EFBIG:        return PDI_ERR_FROM_LFS(-27);
    case ENOSPC:       return PDI_ERR_NO_SPACE;
    case EROFS:        return STORAGE_ERROR_READ_ONLY;
    case ERANGE:       return PDI_ERR_RANGE;
    case ENOTEMPTY:    return STORAGE_ERROR_NOT_EMPTY;
    case ENAMETOOLONG: return STORAGE_ERROR_NAME_TOO_LONG;
    case ETIMEDOUT:    return PDI_ERR_TIMEOUT;
    case ENOTSUP:      return PDI_ERR_NOT_SUPPORTED;
    case EILSEQ:       return PDI_ERR_CORRUPT;
    default:           return 0;
    }
}

/**
 * @brief The words for an error number: the framework's words for the failure
 *        the caller last recorded, else for the error number itself.
 * @param errnum The error number.
 * @return The words, empty only when the heap cannot hold them.
 */
static pdiutil::string posixErrorWords(int errnum)
{
    posix_ctx_t *ctx = posixContext();
    const char *ro = nullptr;
    if (nullptr != ctx && ctx->m_errno == errnum && ctx->m_err < 0)
    {
        ro = ErrorToText(ctx->m_err);
    }
    if (nullptr == ro)
    {
        int32_t code = posixWordsCode(errnum);
        ro = (0 != code) ? ErrorToText(code) : nullptr;
    }
    if (nullptr != ro)
    {
        return CHARPTR_WRAP_RO(ro);
    }

    switch (errnum)
    {
    case EAGAIN:       return CHARPTR_WRAP(POSIX_TEXT_EAGAIN);
    case EINTR:        return CHARPTR_WRAP(POSIX_TEXT_EINTR);
    case EBADF:        return CHARPTR_WRAP(POSIX_TEXT_EBADF);
    case ENOTTY:       return CHARPTR_WRAP(POSIX_TEXT_ENOTTY);
    case ENOSYS:       return CHARPTR_WRAP(POSIX_TEXT_ENOSYS);
    case EOVERFLOW:    return CHARPTR_WRAP(POSIX_TEXT_EOVERFLOW);
    case ECONNRESET:   return CHARPTR_WRAP(POSIX_TEXT_ECONNRESET);
    case ECONNREFUSED: return CHARPTR_WRAP(POSIX_TEXT_ECONNREFUSED);
    case ECANCELED:    return CHARPTR_WRAP(POSIX_TEXT_ECANCELED);
    case EPIPE:         return CHARPTR_WRAP(POSIX_TEXT_EPIPE);
    case EOPNOTSUPP:    return CHARPTR_WRAP(POSIX_TEXT_EOPNOTSUPP);
    case ENOBUFS:       return CHARPTR_WRAP(POSIX_TEXT_ENOBUFS);
    case EAFNOSUPPORT:  return CHARPTR_WRAP(POSIX_TEXT_EAFNOSUPPORT);
    case EPROTOTYPE:    return CHARPTR_WRAP(POSIX_TEXT_EPROTOTYPE);
    case ENOTSOCK:      return CHARPTR_WRAP(POSIX_TEXT_ENOTSOCK);
    case ENOPROTOOPT:   return CHARPTR_WRAP(POSIX_TEXT_ENOPROTOOPT);
    case EADDRINUSE:    return CHARPTR_WRAP(POSIX_TEXT_EADDRINUSE);
    case ECONNABORTED:  return CHARPTR_WRAP(POSIX_TEXT_ECONNABORTED);
    case ENETUNREACH:   return CHARPTR_WRAP(POSIX_TEXT_ENETUNREACH);
    case EHOSTUNREACH:  return CHARPTR_WRAP(POSIX_TEXT_EHOSTUNREACH);
    case EINPROGRESS:   return CHARPTR_WRAP(POSIX_TEXT_EINPROGRESS);
    case EALREADY:      return CHARPTR_WRAP(POSIX_TEXT_EALREADY);
    case EDESTADDRREQ:  return CHARPTR_WRAP(POSIX_TEXT_EDESTADDRREQ);
    case EMSGSIZE:      return CHARPTR_WRAP(POSIX_TEXT_EMSGSIZE);
    case EPROTONOSUPPORT:  return CHARPTR_WRAP(POSIX_TEXT_EPROTONOSUPPORT);
    case EISCONN:       return CHARPTR_WRAP(POSIX_TEXT_EISCONN);
    case ENOTCONN:      return CHARPTR_WRAP(POSIX_TEXT_ENOTCONN);
    case ESRCH:         return CHARPTR_WRAP(POSIX_TEXT_ESRCH);
    case EDEADLK:       return CHARPTR_WRAP(POSIX_TEXT_EDEADLK);
    case ECHILD:        return CHARPTR_WRAP(POSIX_TEXT_ECHILD);
    case ENOEXEC:       return CHARPTR_WRAP(POSIX_TEXT_ENOEXEC);
    default:           return CHARPTR_WRAP(POSIX_UNKNOWN_ERROR_TEXT);
    }
}

/**
 * @brief The words for an error number. The text is held for the caller until
 *        its next call to this function.
 * @param errnum The error number.
 * @return The text, never null.
 */
const char *pdi_strerror(int errnum)
{
    posix_ctx_t *ctx = posixContext();
    pdiutil::string words = posixErrorWords(errnum);
    if (nullptr == ctx || words.empty())
    {
        return "";
    }

    char *held = pdiutil::safe_new_array<char>(words.size() + 1);
    if (nullptr == held)
    {
        return "";
    }
    memcpy(held, words.c_str(), words.size() + 1);
    pdiutil::safe_delete_array(ctx->m_text);
    ctx->m_text = held;
    return held;
}

/**
 * @brief Copies the words for an error number into the caller's buffer.
 * @param errnum The error number.
 * @param buf Destination.
 * @param len Capacity of buf in bytes.
 * @return 0, or ERANGE when buf cannot hold the whole text.
 */
int pdi_strerror_r(int errnum, char *buf, size_t len)
{
    if (nullptr == buf || 0 == len)
    {
        return ERANGE;
    }

    pdiutil::string words = posixErrorWords(errnum);
    size_t keep = (words.size() < len) ? words.size() : len - 1;
    memcpy(buf, words.c_str(), keep);
    buf[keep] = '\0';
    return (words.size() < len) ? 0 : ERANGE;
}

#endif
