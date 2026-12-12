/****************************** POSIX file tests ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's descriptors and path calls over the mounted file
system: a file written, read back, moved through and cut on every mount kind,
every refusal naming the error a POSIX caller expects, the limits answering
EMFILE, a duplicate sharing one position, permissions taken from the mode less
the umask, the session's standard streams as 0 to 2, a caller whose owner is
gone having its files closed, and the files of /proc, /sys and /dev read
through a descriptor by their path.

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

#include <string.h>
#include <string>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_STORAGE_SERVICE) && defined(ENABLE_CMD_SERVICE)

using pditest::mountedVfs;

namespace
{
    /**
     * @brief Detach every terminal a test attached and leave no caller current.
     */
    struct SessionScope
    {
        SessionScope() { reset(); }
        ~SessionScope() { reset(); }

        static void reset()
        {
            SessionManager::setCurrent(nullptr);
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
     * @brief Removes a file or empty directory when it is there.
     */
    void gone(const char *path)
    {
        if (__i_fs.isDirExist(path))
        {
            __i_fs.deleteDirectory(path);
        }
        else if (__i_fs.isFileExist(path))
        {
            __i_fs.deleteFile(path);
        }
    }

    /**
     * @brief The whole content of a file read through its own descriptor.
     */
    std::string slurp(const char *path)
    {
        std::string out;
        char buf[16];
        int fd = pdi_open(path, O_RDONLY);
        if (fd < 0)
        {
            return out;
        }
        pdi_ssize_t got = 0;
        while ((got = pdi_read(fd, buf, sizeof(buf))) > 0)
        {
            out.append(buf, (size_t)got);
        }
        pdi_close(fd);
        return out;
    }
}

TEST(posix_file, a_file_is_written_read_back_moved_through_and_cut_on_every_mount_kind)
{
    mountedVfs();
    SessionScope scope;
    const char *paths[] = { "/px_round.txt", "/tmp/px_round.txt" };

    for (uint32_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++)
    {
        gone(paths[i]);
        int fd = pdi_open(paths[i], O_CREAT | O_RDWR);
        ASSERT_TRUE(fd >= POSIX_STDIO_FDS);
        ASSERT_EQ(pdi_write(fd, "hello world", 11), 11);
        ASSERT_EQ(pdi_lseek(fd, 0, SEEK_CUR), (pdi_off_t)11);
        ASSERT_EQ(pdi_lseek(fd, 0, SEEK_SET), (pdi_off_t)0);

        char buf[16];
        memset(buf, 0, sizeof(buf));
        ASSERT_EQ(pdi_read(fd, buf, 5), 5);
        ASSERT_EQ(0, memcmp(buf, "hello", 5));
        ASSERT_EQ(pdi_lseek(fd, 0, SEEK_END), (pdi_off_t)11);
        ASSERT_EQ(pdi_read(fd, buf, sizeof(buf)), 0);

        ASSERT_EQ(pdi_ftruncate(fd, 5), 0);
        struct pdi_stat st;
        ASSERT_EQ(pdi_fstat(fd, &st), 0);
        ASSERT_TRUE(PDI_S_ISREG(st.st_mode));
        ASSERT_EQ(st.st_size, (pdi_off_t)5);
        ASSERT_EQ(pdi_fsync(fd), 0);
        ASSERT_EQ(pdi_close(fd), 0);
        ASSERT_TRUE(slurp(paths[i]) == "hello");

        int ro = pdi_open(paths[i], O_RDONLY);
        ASSERT_EQ(pdi_write(ro, "x", 1), -1);
        ASSERT_EQ(pdi_errno, EBADF);
        ASSERT_EQ(pdi_close(ro), 0);
        int wo = pdi_open(paths[i], O_WRONLY | O_APPEND);
        ASSERT_EQ(pdi_read(wo, buf, 1), -1);
        ASSERT_EQ(pdi_errno, EBADF);
        ASSERT_EQ(pdi_write(wo, "!", 1), 1);
        ASSERT_EQ(pdi_close(wo), 0);
        ASSERT_TRUE(slurp(paths[i]) == "hello!");

        ASSERT_EQ(pdi_unlink(paths[i]), 0);
        ASSERT_EQ(pdi_access(paths[i], F_OK), -1);
        ASSERT_EQ(pdi_errno, ENOENT);
    }
}

TEST(posix_file, every_refusal_names_the_error_a_posix_caller_expects)
{
    mountedVfs();
    SessionScope scope;
    gone("/px_err.txt");
    gone("/px_err_dir");
    char buf[4];

    ASSERT_EQ(pdi_open("/px_err.txt", O_RDONLY), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_STREQ(pdi_strerror(ENOENT), "No such file or directory");
    ASSERT_EQ(pdi_open(nullptr, O_RDONLY), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_open("", O_RDONLY), -1);
    ASSERT_EQ(pdi_errno, ENOENT);

    int fd = pdi_open("/px_err.txt", O_CREAT | O_WRONLY);
    ASSERT_TRUE(fd >= 0);
    ASSERT_EQ(pdi_close(fd), 0);
    ASSERT_EQ(pdi_open("/px_err.txt", O_CREAT | O_EXCL | O_WRONLY), -1);
    ASSERT_EQ(pdi_errno, EEXIST);
    ASSERT_EQ(pdi_close(fd), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_read(fd, buf, sizeof(buf)), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_read(-1, buf, sizeof(buf)), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_read(99, buf, sizeof(buf)), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    fd = pdi_open("/px_err.txt", O_RDWR);
    ASSERT_EQ(pdi_lseek(fd, 0, 7), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_ftruncate(fd, -1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_read(fd, nullptr, 3), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_close(fd), 0);
    ASSERT_EQ(pdi_lseek(1, 0, SEEK_SET), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, ESPIPE);

    ASSERT_EQ(pdi_mkdir("/px_err_dir", 0755), 0);
    ASSERT_EQ(pdi_mkdir("/px_err_dir", 0755), -1);
    ASSERT_EQ(pdi_errno, EEXIST);
    ASSERT_EQ(pdi_open("/px_err_dir", O_RDONLY), -1);
    ASSERT_EQ(pdi_errno, EISDIR);
    ASSERT_EQ(pdi_unlink("/px_err_dir"), -1);
    ASSERT_EQ(pdi_errno, EISDIR);
    ASSERT_EQ(pdi_rmdir("/px_err.txt"), -1);
    ASSERT_EQ(pdi_errno, ENOTDIR);
    ASSERT_EQ(pdi_rmdir("/px_err_missing"), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_unlink("/px_err_missing"), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_rename("/px_err_missing", "/px_err_other"), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_access("/px_err.txt", 0x40), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    struct pdi_stat st;
    ASSERT_EQ(pdi_stat("/px_err_missing", &st), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_stat("/px_err.txt", nullptr), -1);
    ASSERT_EQ(pdi_errno, EINVAL);

    ASSERT_EQ(pdi_rmdir("/px_err_dir"), 0);
    ASSERT_EQ(pdi_unlink("/px_err.txt"), 0);
}

TEST(posix_file, a_rename_moves_a_file_or_directory_and_replaces_a_file_already_there)
{
    mountedVfs();
    SessionScope scope;
    gone("/px_ren_a.txt");
    gone("/px_ren_b.txt");
    gone("/px_ren_d1");
    gone("/px_ren_d2");

    int fd = pdi_open("/px_ren_a.txt", O_CREAT | O_WRONLY);
    pdi_write(fd, "new", 3);
    pdi_close(fd);
    fd = pdi_open("/px_ren_b.txt", O_CREAT | O_WRONLY);
    pdi_write(fd, "old", 3);
    pdi_close(fd);

    ASSERT_EQ(pdi_rename("/px_ren_a.txt", "/px_ren_b.txt"), 0);
    ASSERT_TRUE(slurp("/px_ren_b.txt") == "new");
    ASSERT_EQ(pdi_access("/px_ren_a.txt", F_OK), -1);

    ASSERT_EQ(pdi_mkdir("/px_ren_d1", 0755), 0);
    ASSERT_EQ(pdi_rename("/px_ren_d1", "/px_ren_d2"), 0);
    struct pdi_stat st;
    ASSERT_EQ(pdi_stat("/px_ren_d2", &st), 0);
    ASSERT_TRUE(PDI_S_ISDIR(st.st_mode));

    ASSERT_EQ(pdi_rmdir("/px_ren_d2"), 0);
    ASSERT_EQ(pdi_unlink("/px_ren_b.txt"), 0);
}

TEST(posix_file, a_full_file_system_or_a_full_table_answers_emfile)
{
    mountedVfs();
    SessionScope scope;
    char path[32];
    int fds[VFS_MAX_OPEN_FILES + 1];
    int opened = 0;

    for (int i = 0; i <= VFS_MAX_OPEN_FILES; i++)
    {
        snprintf(path, sizeof(path), "/px_cap%d.txt", i);
        fds[i] = pdi_open(path, O_CREAT | O_RDWR);
        opened += (fds[i] >= 0) ? 1 : 0;
    }
    int err = pdi_errno;
    ASSERT_EQ(opened, VFS_MAX_OPEN_FILES);
    ASSERT_EQ(fds[VFS_MAX_OPEN_FILES], -1);
    ASSERT_EQ(err, EMFILE);

    int dups = 0;
    int last = 0;
    while ((last = pdi_dup(fds[0])) >= 0)
    {
        dups++;
    }
    ASSERT_EQ(pdi_errno, EMFILE);
    ASSERT_EQ(dups, PDI_POSIX_MAX_FDS - VFS_MAX_OPEN_FILES);

    for (int fd = POSIX_STDIO_FDS; fd < POSIX_STDIO_FDS + PDI_POSIX_MAX_FDS; fd++)
    {
        pdi_close(fd);
    }
    for (int i = 0; i <= VFS_MAX_OPEN_FILES; i++)
    {
        snprintf(path, sizeof(path), "/px_cap%d.txt", i);
        gone(path);
    }
}

TEST(posix_file, a_duplicate_shares_one_position_and_the_file_closes_with_the_last_of_them)
{
    mountedVfs();
    SessionScope scope;
    gone("/px_dup.txt");
    uint16_t before = __i_rootfs.openCount();

    int fd = pdi_open("/px_dup.txt", O_CREAT | O_RDWR);
    ASSERT_EQ(pdi_write(fd, "abc", 3), 3);
    int d = pdi_dup(fd);
    ASSERT_TRUE(d >= 0 && d != fd);
    ASSERT_EQ(pdi_write(d, "def", 3), 3);
    ASSERT_EQ(pdi_lseek(fd, 0, SEEK_CUR), (pdi_off_t)6);

    ASSERT_EQ(pdi_dup2(fd, 9), 9);
    ASSERT_EQ(pdi_dup2(fd, 9), 9);
    ASSERT_EQ(pdi_dup2(fd, fd), fd);
    ASSERT_EQ(pdi_dup2(fd, 1), -1);
    ASSERT_EQ(pdi_errno, ENOTSUP);
    ASSERT_EQ(pdi_dup2(fd, POSIX_STDIO_FDS + PDI_POSIX_MAX_FDS), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    ASSERT_EQ(pdi_close(fd), 0);
    ASSERT_EQ(pdi_close(9), 0);
    ASSERT_EQ(__i_rootfs.openCount(), (uint16_t)(before + 1));
    ASSERT_EQ(pdi_lseek(d, 0, SEEK_SET), (pdi_off_t)0);
    char buf[8];
    ASSERT_EQ(pdi_read(d, buf, sizeof(buf)), 6);
    ASSERT_EQ(0, memcmp(buf, "abcdef", 6));
    ASSERT_EQ(pdi_close(d), 0);
    ASSERT_EQ(__i_rootfs.openCount(), before);
    gone("/px_dup.txt");
}

TEST(posix_file, a_file_or_directory_made_takes_its_mode_less_the_umask_and_its_owner_may_change_it)
{
    mountedVfs();
    SessionScope scope;
    gone("/px_mode.txt");
    gone("/px_mode_dir");
    uint16_t mask = SessionManager::getCurrentUmask();
    struct pdi_stat st;

    int fd = pdi_open("/px_mode.txt", O_CREAT | O_WRONLY, 0666);
    pdi_close(fd);
    ASSERT_EQ(pdi_stat("/px_mode.txt", &st), 0);
    ASSERT_EQ(st.st_mode & 0777, (uint32_t)(0666 & ~mask));

    ASSERT_EQ(pdi_mkdir("/px_mode_dir", 0750), 0);
    ASSERT_EQ(pdi_stat("/px_mode_dir", &st), 0);
    ASSERT_TRUE(PDI_S_ISDIR(st.st_mode));
    ASSERT_EQ(st.st_mode & 0777, (uint32_t)(0750 & ~mask));

    ASSERT_EQ(pdi_chmod("/px_mode.txt", 0600), 0);
    ASSERT_EQ(pdi_stat("/px_mode.txt", &st), 0);
    ASSERT_EQ(st.st_mode & 0777, (uint32_t)0600);
    ASSERT_EQ(pdi_access("/px_mode.txt", R_OK | W_OK), 0);

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_uid = 7;
    s->m_gid = 7;
    s->m_loginAt = 777;
    SessionManager::setCurrent(s);
    ASSERT_EQ(pdi_access("/px_mode.txt", R_OK), -1);
    ASSERT_EQ(pdi_errno, EACCES);
    ASSERT_EQ(pdi_chmod("/px_mode.txt", 0666), -1);
    ASSERT_EQ(pdi_errno, EACCES);
    SessionManager::setCurrent(nullptr);

    ASSERT_EQ(pdi_unlink("/px_mode.txt"), 0);
    ASSERT_EQ(pdi_rmdir("/px_mode_dir"), 0);
}

TEST(posix_file, the_standard_streams_are_the_session_terminal_and_reading_never_waits)
{
    mountedVfs();
    SessionScope scope;
    char buf[8];

    ASSERT_EQ(pdi_write(1, "x", 1), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    SessionManager::setCurrent(s);

    ASSERT_EQ(pdi_write(1, "hi", 2), 2);
    ASSERT_EQ(pdi_write(2, "!", 1), 1);
    ASSERT_TRUE(term.captured().find("hi!") != std::string::npos);

    ASSERT_EQ(pdi_read(0, buf, sizeof(buf)), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    term.feed("abc");
    ASSERT_EQ(pdi_read(0, buf, sizeof(buf)), 3);
    ASSERT_EQ(0, memcmp(buf, "abc", 3));

    struct pdi_stat st;
    ASSERT_EQ(pdi_fstat(1, &st), 0);
    ASSERT_TRUE(PDI_S_ISCHR(st.st_mode));

    int d = pdi_dup(1);
    ASSERT_TRUE(d >= POSIX_STDIO_FDS);
    ASSERT_EQ(pdi_write(d, "via", 3), 3);
    ASSERT_TRUE(term.captured().find("via") != std::string::npos);
    ASSERT_EQ(pdi_lseek(d, 0, SEEK_SET), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, ESPIPE);
    ASSERT_EQ(pdi_close(d), 0);

    ASSERT_EQ(pdi_close(1), 0);
    ASSERT_EQ(pdi_write(1, "still", 5), 5);
    ASSERT_EQ(pdi_fsync(1), 0);
}

TEST(posix_file, a_session_that_ends_has_its_files_closed)
{
    mountedVfs();
    SessionScope scope;
    gone("/px_sweep.txt");
    uint16_t before = __i_rootfs.openCount();

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 4242;
    SessionManager::setCurrent(s);
    ASSERT_TRUE(pdi_open("/px_sweep.txt", O_CREAT | O_RDWR) >= 0);
    ASSERT_EQ(__i_rootfs.openCount(), (uint16_t)(before + 1));

    SessionManager::detach(&term);
    SessionManager::setCurrent(nullptr);
    pdi_errno = 0;
    pditest::StringTerminal other;
    session_t *o = SessionManager::attach(&other);
    o->m_loginAt = 4343;
    SessionManager::setCurrent(o);
    ASSERT_EQ(pdi_errno, 0);

    ASSERT_EQ(__i_rootfs.openCount(), before);
    SessionManager::setCurrent(nullptr);
    gone("/px_sweep.txt");
}

TEST(posix_file, an_open_the_heap_cannot_hold_is_refused_and_leaves_nothing_open)
{
    mountedVfs();
    SessionScope scope;
    gone("/px_squeeze.txt");
    pdi_errno = 0;
    uint16_t before = __i_rootfs.openCount();

    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(8);
    int fd = pdi_open("/px_squeeze.txt", O_CREAT | O_RDWR);
    int err = pdi_errno;
    __i_dvc_ctrl.capMaxFreeBlock(0);

    ASSERT_EQ(fd, -1);
    ASSERT_EQ(err, ENOMEM);
    ASSERT_EQ(__i_rootfs.openCount(), before);
    gone("/px_squeeze.txt");
}

namespace
{
    /**
     * @brief The whole content of a file as the file system hands it out by path.
     */
    std::string byPath(const char *path)
    {
        std::string out;
        __i_fs.readFile(path, 64, [&](char *data, uint32_t size) -> bool {
            out.append(data, size);
            return true;
        });
        return out;
    }

    /**
     * @brief The whole content of a file read through a descriptor, step bytes at a time.
     */
    std::string inSteps(const char *path, size_t step)
    {
        std::string out;
        char buf[256];
        int fd = pdi_open(path, O_RDONLY);
        if (fd < 0)
        {
            return out;
        }
        pdi_ssize_t got = 0;
        while ((got = pdi_read(fd, buf, step)) > 0)
        {
            out.append(buf, (size_t)got);
        }
        pdi_close(fd);
        return out;
    }
}

TEST(posix_file, a_proc_sys_or_dev_file_reads_through_a_descriptor_the_same_bytes_as_by_path)
{
    mountedVfs();
    SessionScope scope;
    const char *paths[] = { "/proc/version", "/proc/mounts", "/proc/meminfo" };
    for (uint32_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++)
    {
        std::string want = byPath(paths[i]);
        ASSERT_TRUE(want.size() > 0);
        if (0 == strcmp(paths[i], "/proc/meminfo"))
        {
            ASSERT_TRUE(inSteps(paths[i], 256).size() > 0);
            continue;
        }
        size_t steps[] = { 1, 3, 7, 64, 255, 256 };
        for (uint32_t s = 0; s < sizeof(steps) / sizeof(steps[0]); s++)
        {
            ASSERT_TRUE(inSteps(paths[i], steps[s]) == want);
        }
    }

    std::string gpio = byPath("/sys/class/gpio/2/value");
    if (gpio.size() > 0)
    {
        ASSERT_TRUE(inSteps("/sys/class/gpio/2/value", 1) == gpio);
    }

    ASSERT_EQ(inSteps("/dev/null", 16).size(), (size_t)0);
    std::string zero = inSteps("/dev/zero", 5);
    ASSERT_EQ(zero.size(), (size_t)DEVFS_STREAM_READ_MAX);
    ASSERT_TRUE(zero == std::string(DEVFS_STREAM_READ_MAX, '\0'));
    ASSERT_EQ(inSteps("/dev/random", 7).size(), (size_t)DEVFS_STREAM_READ_MAX);
}

TEST(posix_file, a_proc_file_moves_its_position_from_the_start_or_where_it_is_and_never_from_the_end)
{
    mountedVfs();
    SessionScope scope;
    std::string want = byPath("/proc/version");
    ASSERT_TRUE(want.size() > 8);
    char buf[64];

    int fd = pdi_open("/proc/version", O_RDONLY);
    ASSERT_TRUE(fd >= POSIX_STDIO_FDS);
    ASSERT_EQ(pdi_read(fd, buf, 4), 4);
    ASSERT_EQ(0, memcmp(buf, want.data(), 4));
    ASSERT_EQ(pdi_lseek(fd, 0, SEEK_CUR), (pdi_off_t)4);
    ASSERT_EQ(pdi_lseek(fd, 2, SEEK_CUR), (pdi_off_t)6);
    ASSERT_EQ(pdi_read(fd, buf, 2), 2);
    ASSERT_EQ(0, memcmp(buf, want.data() + 6, 2));
    ASSERT_EQ(pdi_lseek(fd, -8, SEEK_CUR), (pdi_off_t)0);
    ASSERT_EQ(pdi_read(fd, buf, 4), 4);
    ASSERT_EQ(0, memcmp(buf, want.data(), 4));

    ASSERT_EQ(pdi_lseek(fd, 0, SEEK_END), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_lseek(fd, -1, SEEK_SET), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_lseek(fd, -100, SEEK_CUR), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_lseek(fd, INT64_MAX, SEEK_SET), (pdi_off_t)INT64_MAX);
    ASSERT_EQ(pdi_lseek(fd, 1, SEEK_CUR), (pdi_off_t)-1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_lseek(fd, 0, SEEK_CUR), (pdi_off_t)INT64_MAX);
    ASSERT_EQ(pdi_read(fd, buf, sizeof(buf)), 0);

    ASSERT_EQ(pdi_lseek(fd, (pdi_off_t)want.size(), SEEK_SET), (pdi_off_t)want.size());
    ASSERT_EQ(pdi_read(fd, buf, sizeof(buf)), 0);
    ASSERT_EQ(pdi_read(fd, buf, 0), 0);
    ASSERT_EQ(pdi_close(fd), 0);
}

TEST(posix_file, a_proc_sys_or_dev_file_opens_for_reading_only_and_refuses_the_rest)
{
    mountedVfs();
    SessionScope scope;
    uint16_t before = __i_rootfs.openCount();
    char buf[8];

    ASSERT_EQ(pdi_open("/proc/version", O_WRONLY), -1);
    ASSERT_EQ(pdi_errno, ENOTSUP);
    ASSERT_EQ(pdi_open("/proc/version", O_RDWR), -1);
    ASSERT_EQ(pdi_errno, ENOTSUP);
    ASSERT_EQ(pdi_open("/proc/no_such_entry", O_RDONLY), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_open("/proc/no_such_entry", O_CREAT | O_RDONLY), -1);
    ASSERT_EQ(pdi_open("/proc", O_RDONLY), -1);
    ASSERT_EQ(pdi_errno, EISDIR);

    int fd = pdi_open("/proc/version", O_RDONLY);
    ASSERT_TRUE(fd >= POSIX_STDIO_FDS);
    ASSERT_EQ(pdi_write(fd, "x", 1), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_ftruncate(fd, 0), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_fsync(fd), -1);
    ASSERT_EQ(pdi_errno, EINVAL);

    struct pdi_stat byfd, bypath;
    ASSERT_EQ(pdi_fstat(fd, &byfd), 0);
    ASSERT_EQ(pdi_stat("/proc/version", &bypath), 0);
    ASSERT_EQ(byfd.st_mode, bypath.st_mode);
    ASSERT_EQ(byfd.st_size, bypath.st_size);

    int dup = pdi_dup(fd);
    ASSERT_TRUE(dup > fd);
    ASSERT_EQ(pdi_read(fd, buf, 3), 3);
    ASSERT_EQ(pdi_lseek(dup, 0, SEEK_CUR), (pdi_off_t)3);
    ASSERT_EQ(pdi_close(fd), 0);
    ASSERT_EQ(pdi_read(dup, buf, 1), 1);
    ASSERT_EQ(pdi_close(dup), 0);

    struct pdi_pollfd p = { -1, PDI_POLLIN, 0 };
    p.fd = pdi_open("/proc/version", O_RDONLY);
    ASSERT_EQ(pdi_poll(&p, 1, 0), 1);
    ASSERT_TRUE(0 != (p.revents & PDI_POLLIN));
    ASSERT_EQ(pdi_close(p.fd), 0);

    ASSERT_EQ(__i_rootfs.openCount(), before);
}

TEST(posix_file, a_stream_on_a_proc_file_reads_its_lines_and_moves_back_to_the_start)
{
    mountedVfs();
    SessionScope scope;
    std::string want = byPath("/proc/mounts");
    size_t nl = want.find('\n');
    ASSERT_TRUE(nl != std::string::npos);

    PDI_FILE *f = pdi_fopen("/proc/mounts", "r");
    ASSERT_TRUE(nullptr != f);
    char line[256];
    ASSERT_TRUE(nullptr != pdi_fgets(line, sizeof(line), f));
    ASSERT_TRUE(std::string(line) == want.substr(0, nl + 1));
    ASSERT_EQ(pdi_ftell(f), (long)(nl + 1));
    ASSERT_EQ(pdi_fseek(f, 0, SEEK_SET), 0);
    std::string all;
    int c = 0;
    while (EOF != (c = pdi_fgetc(f)))
    {
        all.push_back((char)c);
    }
    ASSERT_TRUE(all == want);
    ASSERT_EQ(pdi_fclose(f), 0);

    ASSERT_TRUE(nullptr == pdi_fopen("/proc/mounts", "w"));
    ASSERT_EQ(pdi_errno, ENOTSUP);
    ASSERT_TRUE(nullptr == pdi_fopen("/proc/mounts", "r+"));
    ASSERT_EQ(pdi_errno, ENOTSUP);
}

TEST(posix_file, a_proc_file_read_by_a_user_without_permission_is_refused)
{
    mountedVfs();
    SessionScope scope;
    struct pdi_stat st;
    ASSERT_EQ(pdi_stat("/proc/version", &st), 0);

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_uid = 1000;
    s->m_gid = 1000;
    s->m_loginAt = 5151;
    SessionManager::setCurrent(s);
    int fd = pdi_open("/proc/version", O_RDONLY);
    if (0 != (st.st_mode & 0004))
    {
        ASSERT_TRUE(fd >= POSIX_STDIO_FDS);
        ASSERT_TRUE(inSteps("/proc/version", 16) == byPath("/proc/version"));
        ASSERT_EQ(pdi_close(fd), 0);
    }
    else
    {
        ASSERT_EQ(fd, -1);
        ASSERT_EQ(pdi_errno, EACCES);
    }
    SessionManager::setCurrent(nullptr);
    SessionManager::detach(&term);
}

TEST(posix_file, a_proc_file_open_when_its_caller_is_gone_is_released)
{
    mountedVfs();
    SessionScope scope;
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 6161;
    SessionManager::setCurrent(s);
    int fd = pdi_open("/proc/version", O_RDONLY);
    ASSERT_TRUE(fd >= POSIX_STDIO_FDS);
    char buf[4];
    ASSERT_EQ(pdi_read(fd, buf, 4), 4);
    SessionManager::detach(&term);
    SessionManager::setCurrent(nullptr);

    pditest::StringTerminal other;
    session_t *o = SessionManager::attach(&other);
    o->m_loginAt = 6262;
    SessionManager::setCurrent(o);
    ASSERT_EQ(pdi_read(fd, buf, 4), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    SessionManager::setCurrent(nullptr);
    SessionManager::detach(&other);
}

#endif
