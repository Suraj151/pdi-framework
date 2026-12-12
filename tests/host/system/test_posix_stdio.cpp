/****************************** POSIX stdio tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's streams over the mounted file system and the session's
standard streams: formatted text written past the stream's buffer and read back
byte for byte, lines, bytes and items read to the end, positions moved and told
with what a stream holds counted, reads and writes mixed on one stream, every
mode and its refusals, a stream over a descriptor owning it, a stream the caller
does not hold refused, and a caller whose owner is gone having what its streams
held written out.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <StringTerminal.h>
#include <pditest.h>

#include <posix/pdi_posix.h>
#include <posix/PosixContext.h>
#include <service_provider/session/SessionManager.h>

#include <stdio.h>
#include <string.h>
#include <string>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE) && defined(ENABLE_CMD_SERVICE)

using pditest::mountedVfs;

namespace
{
    /**
     * @brief Closes what a test left open and detaches every terminal it attached.
     */
    struct SessionScope
    {
        SessionScope() { reset(); }
        ~SessionScope() { reset(); }

        static void reset()
        {
            SessionManager::setCurrent(nullptr);
            posix_ctx_t *ctx = posixContext();
            while (nullptr != ctx && nullptr != ctx->m_files)
            {
                pdi_fclose(ctx->m_files);
            }
            for (int fd = POSIX_STDIO_FDS; fd < POSIX_STDIO_FDS + PDI_POSIX_MAX_FDS; fd++)
            {
                pdi_close(fd);
            }
            for (uint8_t i = 0; i < SessionManager::maxSessions(); i++)
            {
                session_t *s = SessionManager::getByIndex(i);
                if (nullptr != s && SESSION_STATE_FREE != s->m_state)
                {
                    SessionManager::detach(s->m_terminal);
                }
            }
            SessionManager::setCurrent(nullptr);
        }
    };

    /**
     * @brief The whole content of a file read through the file system.
     */
    std::string content(const char *path)
    {
        std::string out;
        char buf[64];
        pdi_fhandle_t h = __i_fs.openFile(path, FILE_OPEN_READ);
        if (h < 0)
        {
            return out;
        }
        int got = 0;
        while ((got = __i_fs.readFileHandle(h, buf, sizeof(buf))) > 0)
        {
            out.append(buf, (size_t)got);
        }
        __i_fs.closeFile(h);
        return out;
    }

    /**
     * @brief Makes a file holding exactly text.
     */
    void make(const char *path, const std::string &text)
    {
        __i_fs.deleteFile(path);
        pdi_fhandle_t h = __i_fs.openFile(path, FILE_OPEN_WRITE | FILE_OPEN_CREATE | FILE_OPEN_TRUNCATE);
        if (!text.empty())
        {
            __i_fs.writeFileHandle(h, text.data(), (uint32_t)text.size());
        }
        __i_fs.closeFile(h);
    }
}

TEST(posix_stdio, formatted_text_written_past_the_buffer_reads_back_byte_for_byte)
{
    mountedVfs();
    SessionScope scope;
    const char *paths[] = { "/px_out.txt", "/tmp/px_out.txt" };

    char expect[512];
    std::string want;
    for (int i = 0; i < 12; i++)
    {
        snprintf(expect, sizeof(expect), "row %03d|%5.2f|%-6s|%x|%%|%c\n", i, i * 1.25, "ab", i * 255, 'A' + i);
        want += expect;
    }
    want += std::string(PDI_FILE_BUFFER * 3 + 7, 'q');
    want += "!";

    for (uint32_t p = 0; p < sizeof(paths) / sizeof(paths[0]); p++)
    {
        __i_fs.deleteFile(paths[p]);
        PDI_FILE *f = pdi_fopen(paths[p], "w");
        ASSERT_TRUE(nullptr != f);
        for (int i = 0; i < 12; i++)
        {
            ASSERT_TRUE(pdi_fprintf(f, "row %03d|%5.2f|%-6s|%x|%%|%c\n", i, i * 1.25, "ab", i * 255, 'A' + i) > 0);
        }
        std::string block(PDI_FILE_BUFFER * 3 + 7, 'q');
        ASSERT_EQ(pdi_fwrite(block.data(), 1, block.size(), f), block.size());
        ASSERT_EQ(pdi_fputc('!', f), '!');
        ASSERT_EQ(pdi_ftell(f), (long)want.size());
        ASSERT_EQ(pdi_fclose(f), 0);
        ASSERT_TRUE(content(paths[p]) == want);
        __i_fs.deleteFile(paths[p]);
    }
}

TEST(posix_stdio, lines_bytes_and_items_are_read_to_the_end_and_the_end_is_marked)
{
    mountedVfs();
    SessionScope scope;
    std::string text = "first line\nsecond\n" + std::string(150, 'x') + "\nlast";
    make("/px_in.txt", text);

    PDI_FILE *f = pdi_fopen("/px_in.txt", "r");
    ASSERT_TRUE(nullptr != f);
    char line[32];
    ASSERT_STREQ(pdi_fgets(line, sizeof(line), f), "first line\n");
    ASSERT_STREQ(pdi_fgets(line, sizeof(line), f), "second\n");
    ASSERT_EQ(pdi_ftell(f), (long)18);
    ASSERT_STREQ(pdi_fgets(line, 6, f), "xxxxx");

    char big[200];
    size_t got = pdi_fread(big, 1, 145, f);
    ASSERT_EQ(got, (size_t)145);
    ASSERT_EQ(big[144], 'x');
    ASSERT_EQ(pdi_fgetc(f), '\n');
    ASSERT_STREQ(pdi_fgets(line, sizeof(line), f), "last");
    ASSERT_EQ(pdi_feof(f), 1);
    ASSERT_EQ(pdi_fgetc(f), EOF);
    ASSERT_TRUE(nullptr == pdi_fgets(line, sizeof(line), f));
    ASSERT_EQ(pdi_ferror(f), 0);

    pdi_rewind(f);
    ASSERT_EQ(pdi_feof(f), 0);
    ASSERT_EQ(pdi_fgetc(f), 'f');
    ASSERT_EQ(pdi_fseek(f, -4, SEEK_END), 0);
    ASSERT_STREQ(pdi_fgets(line, sizeof(line), f), "last");
    ASSERT_EQ(pdi_fseek(f, 6, SEEK_SET), 0);
    ASSERT_EQ(pdi_fgetc(f), 'l');
    ASSERT_EQ(pdi_fseek(f, 2, SEEK_CUR), 0);
    ASSERT_EQ(pdi_fgetc(f), 'e');
    ASSERT_EQ(pdi_ftell(f), (long)10);

    uint32_t items[4];
    pdi_rewind(f);
    ASSERT_EQ(pdi_fread(items, sizeof(uint32_t), 4, f), (size_t)4);
    ASSERT_EQ(0, memcmp(items, text.data(), sizeof(items)));
    ASSERT_EQ(pdi_fclose(f), 0);
    __i_fs.deleteFile("/px_in.txt");
}

TEST(posix_stdio, reads_and_writes_mixed_on_one_stream_land_where_the_reader_stands)
{
    mountedVfs();
    SessionScope scope;
    make("/px_mix.txt", "abcdefghij");

    PDI_FILE *f = pdi_fopen("/px_mix.txt", "r+");
    ASSERT_EQ(pdi_fgetc(f), 'a');
    ASSERT_EQ(pdi_fgetc(f), 'b');
    ASSERT_EQ(pdi_fputs("XY", f), 0);
    ASSERT_EQ(pdi_ftell(f), (long)4);
    ASSERT_EQ(pdi_fgetc(f), 'e');
    ASSERT_EQ(pdi_fclose(f), 0);
    ASSERT_TRUE(content("/px_mix.txt") == "abXYefghij");

    f = pdi_fopen("/px_mix.txt", "a+");
    ASSERT_EQ(pdi_fputs("++", f), 0);
    pdi_rewind(f);
    ASSERT_EQ(pdi_fgetc(f), 'a');
    ASSERT_EQ(pdi_fclose(f), 0);
    ASSERT_TRUE(content("/px_mix.txt") == "abXYefghij++");
    __i_fs.deleteFile("/px_mix.txt");
}

TEST(posix_stdio, every_mode_opens_as_it_should_and_a_bad_one_is_refused)
{
    mountedVfs();
    SessionScope scope;
    make("/px_mode.txt", "old");

    PDI_FILE *f = pdi_fopen("/px_mode.txt", "w");
    ASSERT_EQ(pdi_fgetc(f), EOF);
    ASSERT_EQ(pdi_ferror(f), 1);
    pdi_clearerr(f);
    ASSERT_EQ(pdi_ferror(f), 0);
    pdi_fclose(f);
    ASSERT_TRUE(content("/px_mode.txt").empty());

    f = pdi_fopen("/px_mode.txt", "rb");
    ASSERT_EQ(pdi_fputc('z', f), EOF);
    ASSERT_EQ(pdi_ferror(f), 1);
    pdi_fclose(f);

    ASSERT_TRUE(nullptr == pdi_fopen("/px_mode.txt", "wx"));
    ASSERT_EQ(pdi_errno, EEXIST);
    ASSERT_TRUE(nullptr == pdi_fopen("/px_mode.txt", "q"));
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_TRUE(nullptr == pdi_fopen("/px_mode.txt", "rz"));
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_TRUE(nullptr == pdi_fopen("/px_mode.txt", "rx"));
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_TRUE(nullptr == pdi_fopen("/px_mode.txt", nullptr));
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_TRUE(nullptr == pdi_fopen("/px_mode_missing.txt", "r"));
    ASSERT_EQ(pdi_errno, ENOENT);
    __i_fs.deleteFile("/px_mode.txt");
}

TEST(posix_stdio, the_standard_streams_write_through_to_the_session_and_reading_never_waits)
{
    mountedVfs();
    SessionScope scope;
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 9001;
    SessionManager::setCurrent(s);

    ASSERT_EQ(pdi_printf("n=%d %s", 7, "ok"), 6);
    ASSERT_TRUE(term.captured().find("n=7 ok") != std::string::npos);
    ASSERT_EQ(pdi_puts("line"), 0);
    ASSERT_TRUE(term.captured().find("line\n") != std::string::npos);
    ASSERT_EQ(pdi_fputs("err", pdi_stderr), 0);
    ASSERT_TRUE(term.captured().find("err") != std::string::npos);
    ASSERT_EQ(pdi_fileno(pdi_stdout), 1);
    ASSERT_TRUE(pdi_stdout == pdi_stdout);

    ASSERT_EQ(pdi_fgetc(pdi_stdin), EOF);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_EQ(pdi_ferror(pdi_stdin), 0);
    term.feed("ab\n");
    ASSERT_EQ(pdi_fgetc(pdi_stdin), 'a');
    char line[8];
    ASSERT_STREQ(pdi_fgets(line, sizeof(line), pdi_stdin), "b\n");

    ASSERT_EQ(pdi_fclose(pdi_stdout), 0);
    ASSERT_EQ(pdi_puts("again"), 0);
    ASSERT_TRUE(term.captured().find("again") != std::string::npos);
}

TEST(posix_stdio, a_stream_over_a_descriptor_owns_it_and_one_the_caller_does_not_hold_is_refused)
{
    mountedVfs();
    SessionScope scope;
    make("/px_fd.txt", "fd text");

    int fd = pdi_open("/px_fd.txt", O_RDONLY);
    PDI_FILE *f = pdi_fdopen(fd, "r");
    ASSERT_TRUE(nullptr != f);
    ASSERT_EQ(pdi_fileno(f), fd);
    char line[16];
    ASSERT_STREQ(pdi_fgets(line, sizeof(line), f), "fd text");
    ASSERT_EQ(pdi_fclose(f), 0);
    ASSERT_EQ(pdi_close(fd), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    ASSERT_TRUE(nullptr == pdi_fdopen(fd, "r"));
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_TRUE(nullptr == pdi_fdopen(-3, "r"));
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_fclose(f), EOF);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_fgetc(nullptr), EOF);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_fflush(nullptr), EOF);
    ASSERT_EQ(pdi_ftell(nullptr), -1L);
    ASSERT_EQ(pdi_fileno(nullptr), -1);

    PDI_FILE *mine = pdi_fopen("/px_fd.txt", "r");
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 9002;
    SessionManager::setCurrent(s);
    ASSERT_EQ(pdi_fgetc(mine), EOF);
    ASSERT_EQ(pdi_errno, EBADF);
    SessionManager::setCurrent(nullptr);
    ASSERT_EQ(pdi_fclose(mine), 0);
    __i_fs.deleteFile("/px_fd.txt");
}

TEST(posix_stdio, what_a_stream_held_is_written_out_when_its_session_ends)
{
    mountedVfs();
    SessionScope scope;
    __i_fs.deleteFile("/px_held.txt");
    uint16_t before = __i_rootfs.openCount();

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 9003;
    SessionManager::setCurrent(s);
    PDI_FILE *f = pdi_fopen("/px_held.txt", "w");
    ASSERT_EQ(pdi_fputs("pending", f), 0);
    ASSERT_TRUE(content("/px_held.txt").empty());

    SessionManager::detach(&term);
    pditest::StringTerminal other;
    session_t *o = SessionManager::attach(&other);
    o->m_loginAt = 9004;
    SessionManager::setCurrent(o);
    pdi_errno = 0;

    ASSERT_EQ(__i_rootfs.openCount(), before);
    ASSERT_TRUE(content("/px_held.txt") == "pending");
    SessionManager::setCurrent(nullptr);
    __i_fs.deleteFile("/px_held.txt");
}

TEST(posix_stdio, a_stream_the_heap_cannot_hold_is_refused_and_leaves_nothing_open)
{
    mountedVfs();
    SessionScope scope;
    make("/px_squeeze.txt", "x");
    pdi_errno = 0;
    uint16_t before = __i_rootfs.openCount();

    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(32);
    PDI_FILE *f = pdi_fopen("/px_squeeze.txt", "r");
    int err = pdi_errno;
    __i_dvc_ctrl.capMaxFreeBlock(0);

    ASSERT_TRUE(nullptr == f);
    ASSERT_EQ(err, ENOMEM);
    ASSERT_EQ(__i_rootfs.openCount(), before);
    __i_fs.deleteFile("/px_squeeze.txt");
}

#endif
