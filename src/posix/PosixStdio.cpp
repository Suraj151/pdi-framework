/********************************* POSIX stdio ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Streams over the layer's descriptors. A stream on a file gathers what it reads
and writes on the heap; a stream on a standard stream writes straight through.
Formatting is the toolchain's own, so every printf conversion is there.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "pdi_stdio.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#include "PosixContext.h"

/**
 * @brief Whether a stream belongs to the caller.
 * @param stream The stream.
 * @return The caller's link to it, or nullptr with EBADF set.
 */
static posix_file_t **posixFileLink(PDI_FILE *stream)
{
    posix_ctx_t *ctx = posixProcessContext();
    if (nullptr != ctx && nullptr != stream)
    {
        for (posix_file_t **link = &ctx->m_files; nullptr != *link; link = &(*link)->m_next)
        {
            if (*link == stream)
            {
                return link;
            }
        }
    }
    posixFail(EBADF);
    return nullptr;
}

/**
 * @brief The open flags a stream mode asks for.
 * @param mode The mode.
 * @param flags Set to the flags.
 * @return false for a mode that is not one.
 */
static bool posixModeFlags(const char *mode, int &flags)
{
    if (nullptr == mode)
    {
        return false;
    }
    bool plus = false;
    bool excl = false;
    for (const char *m = mode + 1; '\0' != *m; m++)
    {
        if ('+' == *m) plus = true;
        else if ('x' == *m) excl = true;
        else if ('b' != *m) return false;
    }
    switch (mode[0])
    {
    case 'r': flags = plus ? O_RDWR : O_RDONLY; break;
    case 'w': flags = (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC; break;
    case 'a': flags = (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND; break;
    default:  return false;
    }
    if (excl)
    {
        if ('w' != mode[0])
        {
            return false;
        }
        flags |= O_EXCL;
    }
    return true;
}

/**
 * @brief A stream over a descriptor, held by the caller's record.
 * @param fd The descriptor.
 * @param flags Its access flags.
 * @param buffered Whether it gathers what it reads and writes.
 * @return The stream, or nullptr with ENOMEM set.
 */
static posix_file_t *posixFileMake(int fd, int flags, bool buffered)
{
    posix_ctx_t *ctx = posixProcessContext();
    posix_file_t *file = (nullptr != ctx) ? pdiutil::safe_new<posix_file_t>() : nullptr;
    if (nullptr == file)
    {
        posixFail(ENOMEM);
        return nullptr;
    }
    if (buffered)
    {
        file->m_buf = pdiutil::safe_new_array<char>(PDI_FILE_BUFFER);
        if (nullptr == file->m_buf)
        {
            pdiutil::safe_delete(file);
            posixFail(ENOMEM);
            return nullptr;
        }
    }
    file->m_fd = fd;
    file->m_flags = flags;
    file->m_next = ctx->m_files;
    ctx->m_files = file;
    return file;
}

/**
 * @brief Writes bytes to a stream's descriptor until all are taken.
 * @param file The stream.
 * @param data The bytes.
 * @param len How many.
 * @return true when all were written.
 */
static bool posixFileDrain(posix_file_t *file, const char *data, size_t len)
{
    while (len > 0)
    {
        pdi_ssize_t put = pdi_write(file->m_fd, data, len);
        if (put <= 0)
        {
            file->m_err = true;
            return false;
        }
        data += put;
        len -= (size_t)put;
    }
    return true;
}

/**
 * @brief Writes out what a stream gathered to write.
 * @param file The stream.
 * @return true when it held nothing or all of it was written.
 */
static bool posixFileFlush(posix_file_t *file)
{
    if (!file->m_writing)
    {
        return true;
    }
    if (0 == file->m_len)
    {
        file->m_writing = false;
        return true;
    }
    bool whole = posixFileDrain(file, file->m_buf, file->m_len);
    file->m_len = 0;
    file->m_pos = 0;
    file->m_writing = false;
    return whole;
}

/**
 * @brief Drops what a stream read ahead, putting its descriptor back where the
 *        reader stands.
 * @param file The stream.
 */
static void posixFileUnread(posix_file_t *file)
{
    if (!file->m_writing && file->m_pos < file->m_len)
    {
        pdi_lseek(file->m_fd, -(pdi_off_t)(file->m_len - file->m_pos), SEEK_CUR);
    }
    if (!file->m_writing)
    {
        file->m_len = 0;
        file->m_pos = 0;
    }
}

/**
 * @brief Writes bytes through a stream.
 * @param file The stream.
 * @param data The bytes.
 * @param len How many.
 * @return How many were taken.
 */
static size_t posixFilePut(posix_file_t *file, const char *data, size_t len)
{
    if (O_RDONLY == (file->m_flags & O_ACCMODE))
    {
        file->m_err = true;
        posixFail(EBADF);
        return 0;
    }
    if (nullptr == file->m_buf)
    {
        return posixFileDrain(file, data, len) ? len : 0;
    }
    posixFileUnread(file);
    file->m_writing = true;

    size_t taken = 0;
    while (taken < len)
    {
        if (0 == file->m_len && (len - taken) >= PDI_FILE_BUFFER)
        {
            return posixFileDrain(file, data + taken, len - taken) ? len : taken;
        }
        size_t room = PDI_FILE_BUFFER - file->m_len;
        size_t part = ((len - taken) < room) ? (len - taken) : room;
        memcpy(file->m_buf + file->m_len, data + taken, part);
        file->m_len = (uint16_t)(file->m_len + part);
        taken += part;
        if (PDI_FILE_BUFFER == file->m_len && !posixFileFlush(file))
        {
            return taken;
        }
        file->m_writing = true;
    }
    return taken;
}

/**
 * @brief Reads one byte through a stream.
 * @param file The stream.
 * @return The byte, or EOF.
 */
static int posixFileGet(posix_file_t *file)
{
    if (O_WRONLY == (file->m_flags & O_ACCMODE))
    {
        file->m_err = true;
        posixFail(EBADF);
        return EOF;
    }
    if (file->m_writing && !posixFileFlush(file))
    {
        return EOF;
    }
    if (nullptr != file->m_buf && file->m_pos < file->m_len)
    {
        return (unsigned char)file->m_buf[file->m_pos++];
    }

    char one = 0;
    char *into = (nullptr != file->m_buf) ? file->m_buf : &one;
    size_t want = (nullptr != file->m_buf) ? PDI_FILE_BUFFER : 1;
    pdi_ssize_t got = pdi_read(file->m_fd, into, want);
    if (got == 0)
    {
        file->m_eof = true;
        return EOF;
    }
    if (got < 0)
    {
        if (EAGAIN != pdi_errno)
        {
            file->m_err = true;
        }
        return EOF;
    }
    if (nullptr == file->m_buf)
    {
        return (unsigned char)one;
    }
    file->m_len = (uint16_t)got;
    file->m_pos = 1;
    return (unsigned char)file->m_buf[0];
}

/**
 * @brief One of the caller's standard streams, made at its first use.
 * @param fd 0, 1 or 2.
 * @return The stream, or nullptr when the heap cannot hold it.
 */
PDI_FILE *pdi_stdio_stream(int fd)
{
    if (fd < 0 || fd >= POSIX_STDIO_FDS)
    {
        posixFail(EBADF);
        return nullptr;
    }
    posix_ctx_t *ctx = posixProcessContext();
    if (nullptr == ctx)
    {
        posixFail(ENOMEM);
        return nullptr;
    }
    for (posix_file_t *file = ctx->m_files; nullptr != file; file = file->m_next)
    {
        if (file->m_fd == fd)
        {
            return file;
        }
    }
    return posixFileMake(fd, (0 == fd) ? O_RDONLY : O_WRONLY, false);
}

/**
 * @brief Opens a file as a stream.
 * @param path The path of the file.
 * @param mode "r", "w", "a", "r+", "w+" or "a+", with "b" accepted and "x"
 *        refusing a file that is there.
 * @return The stream, or nullptr with pdi_errno set.
 */
PDI_FILE *pdi_fopen(const char *path, const char *mode)
{
    int flags = 0;
    if (!posixModeFlags(mode, flags))
    {
        posixFail(EINVAL);
        return nullptr;
    }
    int fd = pdi_open(path, flags, 0666);
    if (fd < 0)
    {
        return nullptr;
    }
    posix_file_t *file = posixFileMake(fd, flags, true);
    if (nullptr == file)
    {
        pdi_close(fd);
        posixFail(ENOMEM);
    }
    return file;
}

/**
 * @brief A stream over a descriptor the caller holds; closing the stream
 *        closes the descriptor.
 * @param fd The descriptor.
 * @param mode As for pdi_fopen, its create and truncate parts not used.
 * @return The stream, or nullptr with pdi_errno set.
 */
PDI_FILE *pdi_fdopen(int fd, const char *mode)
{
    int flags = 0;
    if (!posixModeFlags(mode, flags))
    {
        posixFail(EINVAL);
        return nullptr;
    }
    bool buffered = false;
    if (fd >= POSIX_STDIO_FDS)
    {
        posix_ofd_t *ofd = posixFdGet(fd);
        if (nullptr == ofd)
        {
            return nullptr;
        }
        buffered = (POSIX_OFD_FILE == ofd->m_kind || POSIX_OFD_PATH == ofd->m_kind);
    }
    else if (fd < 0)
    {
        posixFail(EBADF);
        return nullptr;
    }
    return posixFileMake(fd, flags & O_ACCMODE, buffered);
}

/**
 * @brief Writes out what a stream holds and closes it.
 * @param stream The stream.
 * @return 0, or EOF with pdi_errno set.
 */
int pdi_fclose(PDI_FILE *stream)
{
    posix_file_t **link = posixFileLink(stream);
    if (nullptr == link)
    {
        return EOF;
    }
    bool whole = posixFileFlush(stream);
    *link = stream->m_next;
    int fd = stream->m_fd;
    posix_ctx_t *ctx = posixProcessContext();
    posixFileFree(ctx, stream);
    int closed = (fd >= POSIX_STDIO_FDS) ? pdi_close(fd) : 0;
    return (whole && 0 == closed) ? 0 : EOF;
}

/**
 * @brief Writes out what a stream holds.
 * @param stream The stream.
 * @return 0, or EOF with pdi_errno set.
 */
int pdi_fflush(PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream))
    {
        return EOF;
    }
    return posixFileFlush(stream) ? 0 : EOF;
}

/**
 * @brief Reads items from a stream.
 * @param ptr Destination.
 * @param size Bytes in one item.
 * @param nmemb Items wanted.
 * @param stream The stream.
 * @return The whole items read; fewer at the end or on an error.
 */
size_t pdi_fread(void *ptr, size_t size, size_t nmemb, PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream) || nullptr == ptr || 0 == size || 0 == nmemb)
    {
        return 0;
    }
    char *out = (char *)ptr;
    size_t want = size * nmemb;
    size_t got = 0;
    while (got < want)
    {
        int c = posixFileGet(stream);
        if (EOF == c)
        {
            break;
        }
        out[got++] = (char)c;
        if (nullptr != stream->m_buf && stream->m_pos < stream->m_len)
        {
            size_t left = stream->m_len - stream->m_pos;
            size_t part = ((want - got) < left) ? (want - got) : left;
            memcpy(out + got, stream->m_buf + stream->m_pos, part);
            stream->m_pos = (uint16_t)(stream->m_pos + part);
            got += part;
        }
    }
    return got / size;
}

/**
 * @brief Writes items to a stream.
 * @param ptr The items.
 * @param size Bytes in one item.
 * @param nmemb How many items.
 * @param stream The stream.
 * @return The whole items written; fewer on an error.
 */
size_t pdi_fwrite(const void *ptr, size_t size, size_t nmemb, PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream) || nullptr == ptr || 0 == size || 0 == nmemb)
    {
        return 0;
    }
    return posixFilePut(stream, (const char *)ptr, size * nmemb) / size;
}

/**
 * @brief Reads one byte from a stream.
 * @param stream The stream.
 * @return The byte, or EOF at the end or on an error; EAGAIN when the standard
 *         input has nothing yet.
 */
int pdi_fgetc(PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream))
    {
        return EOF;
    }
    return posixFileGet(stream);
}

/**
 * @brief Reads a line from a stream, up to and keeping its newline.
 * @param s Destination.
 * @param n Capacity of s in bytes.
 * @param stream The stream.
 * @return s, or nullptr when nothing was read.
 */
char *pdi_fgets(char *s, int n, PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream) || nullptr == s || n <= 0)
    {
        return nullptr;
    }
    int i = 0;
    while (i < n - 1)
    {
        int c = posixFileGet(stream);
        if (EOF == c)
        {
            break;
        }
        s[i++] = (char)c;
        if ('\n' == c)
        {
            break;
        }
    }
    s[i] = '\0';
    return (0 == i) ? nullptr : s;
}

/**
 * @brief Writes one byte to a stream.
 * @param c The byte.
 * @param stream The stream.
 * @return The byte, or EOF on an error.
 */
int pdi_fputc(int c, PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream))
    {
        return EOF;
    }
    char one = (char)c;
    return (1 == posixFilePut(stream, &one, 1)) ? (unsigned char)one : EOF;
}

/**
 * @brief Writes a text to a stream, without a newline.
 * @param s The text.
 * @param stream The stream.
 * @return A value of 0 or more, or EOF on an error.
 */
int pdi_fputs(const char *s, PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream) || nullptr == s)
    {
        return EOF;
    }
    size_t len = strlen(s);
    return (posixFilePut(stream, s, len) == len) ? 0 : EOF;
}

/**
 * @brief Writes formatted text to a stream.
 * @param stream The stream.
 * @param format A printf format.
 * @param args Its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_vfprintf(PDI_FILE *stream, const char *format, va_list args)
{
    if (nullptr == posixFileLink(stream) || nullptr == format)
    {
        return -1;
    }
    va_list measure;
    va_copy(measure, args);
    int len = vsnprintf(nullptr, 0, format, measure);
    va_end(measure);
    if (len < 0)
    {
        posixFail(EINVAL);
        return -1;
    }
    char *text = pdiutil::safe_new_array<char>((uint32_t)len + 1);
    if (nullptr == text)
    {
        stream->m_err = true;
        posixFail(ENOMEM);
        return -1;
    }
    vsnprintf(text, (size_t)len + 1, format, args);
    size_t put = posixFilePut(stream, text, (size_t)len);
    pdiutil::safe_delete_array(text);
    return (put == (size_t)len) ? len : -1;
}

/**
 * @brief Writes formatted text to a stream.
 * @param stream The stream.
 * @param format A printf format, then its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_fprintf(PDI_FILE *stream, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int put = pdi_vfprintf(stream, format, args);
    va_end(args);
    return put;
}

/**
 * @brief Writes formatted text to the caller's standard output.
 * @param format A printf format, then its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_printf(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int put = pdi_vfprintf(pdi_stdout, format, args);
    va_end(args);
    return put;
}

/**
 * @brief Writes a text and a newline to the caller's standard output.
 * @param s The text.
 * @return A value of 0 or more, or EOF on an error.
 */
int pdi_puts(const char *s)
{
    PDI_FILE *out = pdi_stdout;
    if (EOF == pdi_fputs(s, out))
    {
        return EOF;
    }
    return (EOF == pdi_fputc('\n', out)) ? EOF : 0;
}

/**
 * @brief Moves the position of a stream, dropping what it read ahead.
 * @param stream The stream.
 * @param offset Where to, from whence.
 * @param whence SEEK_SET, SEEK_CUR or SEEK_END.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fseek(PDI_FILE *stream, long offset, int whence)
{
    if (nullptr == posixFileLink(stream))
    {
        return -1;
    }
    if (!posixFileFlush(stream))
    {
        return -1;
    }
    posixFileUnread(stream);
    if (pdi_lseek(stream->m_fd, (pdi_off_t)offset, whence) < 0)
    {
        return -1;
    }
    stream->m_eof = false;
    return 0;
}

/**
 * @brief The position of a stream, counting what it holds.
 * @param stream The stream.
 * @return The position, or -1 with pdi_errno set.
 */
long pdi_ftell(PDI_FILE *stream)
{
    if (nullptr == posixFileLink(stream))
    {
        return -1;
    }
    pdi_off_t at = pdi_lseek(stream->m_fd, 0, SEEK_CUR);
    if (at < 0)
    {
        return -1;
    }
    if (stream->m_writing)
    {
        at += stream->m_len;
    }
    else
    {
        at -= (stream->m_len - stream->m_pos);
    }
    return (long)at;
}

/**
 * @brief Moves a stream to its start and clears its end and error marks.
 * @param stream The stream.
 */
void pdi_rewind(PDI_FILE *stream)
{
    if (0 == pdi_fseek(stream, 0, SEEK_SET))
    {
        stream->m_err = false;
    }
}

/**
 * @brief Whether a read on a stream has met the end.
 * @param stream The stream.
 * @return Not 0 at the end.
 */
int pdi_feof(PDI_FILE *stream)
{
    return (nullptr != posixFileLink(stream) && stream->m_eof) ? 1 : 0;
}

/**
 * @brief Whether a call on a stream has failed.
 * @param stream The stream.
 * @return Not 0 after an error.
 */
int pdi_ferror(PDI_FILE *stream)
{
    return (nullptr != posixFileLink(stream) && stream->m_err) ? 1 : 0;
}

/**
 * @brief Clears a stream's end and error marks.
 * @param stream The stream.
 */
void pdi_clearerr(PDI_FILE *stream)
{
    if (nullptr != posixFileLink(stream))
    {
        stream->m_eof = false;
        stream->m_err = false;
    }
}

/**
 * @brief The descriptor a stream is over.
 * @param stream The stream.
 * @return The descriptor, or -1 with EBADF.
 */
int pdi_fileno(PDI_FILE *stream)
{
    return (nullptr != posixFileLink(stream)) ? stream->m_fd : -1;
}

#endif
