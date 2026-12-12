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

#ifndef _PDI_STDIO_H_
#define _PDI_STDIO_H_

#include "pdi_unistd.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE)

#ifndef EOF
#define EOF (-1)
#endif

typedef struct posix_file_t PDI_FILE;

/**
 * @brief One of the caller's standard streams, made at its first use.
 * @param fd 0, 1 or 2.
 * @return The stream, or nullptr when the heap cannot hold it.
 */
PDI_FILE *pdi_stdio_stream(int fd);

#define pdi_stdin (pdi_stdio_stream(0))     /* the caller's standard input */
#define pdi_stdout (pdi_stdio_stream(1))    /* the caller's standard output */
#define pdi_stderr (pdi_stdio_stream(2))    /* the caller's standard error */

/**
 * @brief Opens a file as a stream.
 * @param path The path of the file.
 * @param mode "r", "w", "a", "r+", "w+" or "a+", with "b" accepted and "x"
 *        refusing a file that is there.
 * @return The stream, or nullptr with pdi_errno set.
 */
PDI_FILE *pdi_fopen(const char *path, const char *mode);

/**
 * @brief A stream over a descriptor the caller holds; closing the stream
 *        closes the descriptor.
 * @param fd The descriptor.
 * @param mode As for pdi_fopen, its create and truncate parts not used.
 * @return The stream, or nullptr with pdi_errno set.
 */
PDI_FILE *pdi_fdopen(int fd, const char *mode);

/**
 * @brief Writes out what a stream holds and closes it.
 * @param stream The stream.
 * @return 0, or EOF with pdi_errno set.
 */
int pdi_fclose(PDI_FILE *stream);

/**
 * @brief Writes out what a stream holds.
 * @param stream The stream.
 * @return 0, or EOF with pdi_errno set.
 */
int pdi_fflush(PDI_FILE *stream);

/**
 * @brief Reads items from a stream.
 * @param ptr Destination.
 * @param size Bytes in one item.
 * @param nmemb Items wanted.
 * @param stream The stream.
 * @return The whole items read; fewer at the end or on an error.
 */
size_t pdi_fread(void *ptr, size_t size, size_t nmemb, PDI_FILE *stream);

/**
 * @brief Writes items to a stream.
 * @param ptr The items.
 * @param size Bytes in one item.
 * @param nmemb How many items.
 * @param stream The stream.
 * @return The whole items written; fewer on an error.
 */
size_t pdi_fwrite(const void *ptr, size_t size, size_t nmemb, PDI_FILE *stream);

/**
 * @brief Reads one byte from a stream.
 * @param stream The stream.
 * @return The byte, or EOF at the end or on an error; EAGAIN when the standard
 *         input has nothing yet.
 */
int pdi_fgetc(PDI_FILE *stream);

/**
 * @brief Reads a line from a stream, up to and keeping its newline.
 * @param s Destination.
 * @param n Capacity of s in bytes.
 * @param stream The stream.
 * @return s, or nullptr when nothing was read.
 */
char *pdi_fgets(char *s, int n, PDI_FILE *stream);

/**
 * @brief Writes one byte to a stream.
 * @param c The byte.
 * @param stream The stream.
 * @return The byte, or EOF on an error.
 */
int pdi_fputc(int c, PDI_FILE *stream);

/**
 * @brief Writes a text to a stream, without a newline.
 * @param s The text.
 * @param stream The stream.
 * @return A value of 0 or more, or EOF on an error.
 */
int pdi_fputs(const char *s, PDI_FILE *stream);

/**
 * @brief Writes formatted text to a stream.
 * @param stream The stream.
 * @param format A printf format, then its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_fprintf(PDI_FILE *stream, const char *format, ...);

/**
 * @brief Writes formatted text to a stream.
 * @param stream The stream.
 * @param format A printf format.
 * @param args Its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_vfprintf(PDI_FILE *stream, const char *format, va_list args);

/**
 * @brief Writes formatted text to the caller's standard output.
 * @param format A printf format, then its values.
 * @return The bytes written, or a negative value on an error.
 */
int pdi_printf(const char *format, ...);

/**
 * @brief Writes a text and a newline to the caller's standard output.
 * @param s The text.
 * @return A value of 0 or more, or EOF on an error.
 */
int pdi_puts(const char *s);

/**
 * @brief Moves the position of a stream, dropping what it read ahead.
 * @param stream The stream.
 * @param offset Where to, from whence.
 * @param whence SEEK_SET, SEEK_CUR or SEEK_END.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_fseek(PDI_FILE *stream, long offset, int whence);

/**
 * @brief The position of a stream, counting what it holds.
 * @param stream The stream.
 * @return The position, or -1 with pdi_errno set.
 */
long pdi_ftell(PDI_FILE *stream);

/**
 * @brief Moves a stream to its start and clears its end and error marks.
 * @param stream The stream.
 */
void pdi_rewind(PDI_FILE *stream);

/**
 * @brief Whether a read on a stream has met the end.
 * @param stream The stream.
 * @return Not 0 at the end.
 */
int pdi_feof(PDI_FILE *stream);

/**
 * @brief Whether a call on a stream has failed.
 * @param stream The stream.
 * @return Not 0 after an error.
 */
int pdi_ferror(PDI_FILE *stream);

/**
 * @brief Clears a stream's end and error marks.
 * @param stream The stream.
 */
void pdi_clearerr(PDI_FILE *stream);

/**
 * @brief The descriptor a stream is over.
 * @param stream The stream.
 * @return The descriptor, or -1 with EBADF.
 */
int pdi_fileno(PDI_FILE *stream);

#endif

#endif
