/****************************** POSIX dirent tests ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's directory reads over the mounted file system: every
entry handed back once with its type and the end not taken for an error, every
mount read the way it lists, a directory larger than the heap read whole one
entry at a time, a rewind reading it again, the refusals a POSIX caller expects,
and a caller whose owner is gone having its open directory closed.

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

#include <map>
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
     * @brief Every entry of an open directory by name with its type, counting
     *        names read more than once in repeats.
     */
    std::map<std::string, uint8_t> readAll(PDI_DIR *dir, uint32_t &repeats)
    {
        std::map<std::string, uint8_t> seen;
        repeats = 0;
        struct pdi_dirent *e = nullptr;
        while (nullptr != (e = pdi_readdir(dir)))
        {
            repeats += seen.count(e->d_name);
            seen[e->d_name] = e->d_type;
        }
        return seen;
    }

    /**
     * @brief Makes dir holding n empty files f0..f<n-1>, or removes them and dir
     *        when n is 0.
     */
    void manyFiles(const char *dir, uint32_t n, uint32_t made)
    {
        char path[64];
        if (0 == n)
        {
            for (uint32_t i = 0; i < made; i++)
            {
                snprintf(path, sizeof(path), "%s/f%u", dir, (unsigned)i);
                __i_fs.deleteFile(path);
            }
            __i_fs.deleteDirectory(dir);
            return;
        }
        __i_fs.createDirectory(dir);
        for (uint32_t i = 0; i < n; i++)
        {
            snprintf(path, sizeof(path), "%s/f%u", dir, (unsigned)i);
            __i_fs.createFile(path, "");
        }
    }
}

TEST(posix_dir, every_entry_is_read_once_with_its_type_and_the_end_is_not_an_error)
{
    mountedVfs();
    SessionScope scope;
    manyFiles("/px_dir", 0, 2);
    __i_fs.deleteDirectory("/px_dir/sub");
    manyFiles("/px_dir", 2, 0);
    ASSERT_EQ(pdi_mkdir("/px_dir/sub", 0755), 0);

    PDI_DIR *dir = pdi_opendir("/px_dir");
    ASSERT_TRUE(nullptr != dir);
    pdi_errno = 0;
    uint32_t repeats = 0;
    std::map<std::string, uint8_t> seen = readAll(dir, repeats);
    ASSERT_EQ(pdi_errno, 0);
    ASSERT_TRUE(nullptr == pdi_readdir(dir));
    ASSERT_EQ(pdi_errno, 0);
    ASSERT_EQ(pdi_closedir(dir), 0);

    ASSERT_EQ(repeats, (uint32_t)0);
    ASSERT_EQ(seen["f0"], (uint8_t)PDI_DT_REG);
    ASSERT_EQ(seen["f1"], (uint8_t)PDI_DT_REG);
    ASSERT_EQ(seen["sub"], (uint8_t)PDI_DT_DIR);

    ASSERT_EQ(pdi_rmdir("/px_dir/sub"), 0);
    manyFiles("/px_dir", 0, 2);
}

TEST(posix_dir, every_mount_is_read_as_it_lists)
{
    mountedVfs();
    SessionScope scope;
    const char *dirs[] = { "/", "/tmp", "/proc", "/sys", "/dev" };

    for (uint32_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
    {
        pdiutil::vector<file_info_t> items;
        __i_fs.getDirFileList(dirs[i], items);
        std::map<std::string, uint8_t> listed;
        for (uint32_t j = 0; j < items.size(); j++)
        {
            listed[items[j].m_name] = 1;
            pdiutil::safe_delete_array(items[j].m_name);
        }

        PDI_DIR *dir = pdi_opendir(dirs[i]);
        ASSERT_TRUE(nullptr != dir);
        uint32_t repeats = 0;
        std::map<std::string, uint8_t> seen = readAll(dir, repeats);
        ASSERT_EQ(pdi_closedir(dir), 0);
        ASSERT_EQ(seen.size(), listed.size());
        for (std::map<std::string, uint8_t>::iterator it = listed.begin(); it != listed.end(); ++it)
        {
            ASSERT_EQ(seen.count(it->first), (size_t)1);
        }
    }

    PDI_DIR *root = pdi_opendir("/");
    uint32_t repeats = 0;
    std::map<std::string, uint8_t> top = readAll(root, repeats);
    pdi_closedir(root);
    ASSERT_EQ(top["tmp"], (uint8_t)PDI_DT_DIR);
    ASSERT_EQ(top["proc"], (uint8_t)PDI_DT_DIR);
}

TEST(posix_dir, a_directory_the_heap_cannot_list_whole_is_read_whole_and_read_again_after_a_rewind)
{
    mountedVfs();
    SessionScope scope;
    manyFiles("/px_dir_many", 200, 0);

    pdiutil::vector<file_info_t> items;
    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(2048);
    int listed = __i_fs.getDirFileList("/px_dir_many", items);
    PDI_DIR *dir = pdi_opendir("/px_dir_many");
    uint32_t repeats = 0;
    std::map<std::string, uint8_t> first = (nullptr != dir) ? readAll(dir, repeats) : std::map<std::string, uint8_t>();
    int err = pdi_errno;
    pdi_rewinddir(dir);
    uint32_t again = 0;
    std::map<std::string, uint8_t> second = (nullptr != dir) ? readAll(dir, again) : std::map<std::string, uint8_t>();
    __i_dvc_ctrl.capMaxFreeBlock(0);
    pdi_closedir(dir);
    for (uint32_t i = 0; i < items.size(); i++)
    {
        pdiutil::safe_delete_array(items[i].m_name);
    }
    manyFiles("/px_dir_many", 0, 200);

    ASSERT_EQ(listed, (int)PDI_ERR_NO_MEM);
    ASSERT_TRUE(nullptr != dir);
    ASSERT_EQ(repeats, (uint32_t)0);
    ASSERT_TRUE(first.count("f0") == 1 && first.count("f199") == 1);
    ASSERT_TRUE(first.size() >= 200);
    ASSERT_TRUE(second == first);
    ASSERT_TRUE(EOVERFLOW != err);
}

TEST(posix_dir, a_directory_is_opened_only_where_one_is_and_a_handle_the_caller_does_not_hold_is_refused)
{
    mountedVfs();
    SessionScope scope;
    __i_fs.createFile("/px_dir_file.txt", "f");

    ASSERT_TRUE(nullptr == pdi_opendir("/px_dir_missing"));
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_TRUE(nullptr == pdi_opendir("/px_dir_file.txt"));
    ASSERT_EQ(pdi_errno, ENOTDIR);
    ASSERT_TRUE(nullptr == pdi_opendir(nullptr));
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_TRUE(nullptr == pdi_opendir(""));
    ASSERT_EQ(pdi_errno, ENOENT);

    ASSERT_TRUE(nullptr == pdi_readdir(nullptr));
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_closedir(nullptr), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    PDI_DIR *dir = pdi_opendir("/");
    ASSERT_EQ(pdi_closedir(dir), 0);
    ASSERT_EQ(pdi_closedir(dir), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    PDI_DIR *mine = pdi_opendir("/");
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 5150;
    SessionManager::setCurrent(s);
    ASSERT_TRUE(nullptr == pdi_readdir(mine));
    ASSERT_EQ(pdi_errno, EBADF);
    SessionManager::setCurrent(nullptr);
    ASSERT_EQ(pdi_closedir(mine), 0);

    __i_fs.deleteFile("/px_dir_file.txt");
}

TEST(posix_dir, a_session_that_ends_has_its_open_directory_closed)
{
    mountedVfs();
    SessionScope scope;
    uint16_t before = __i_rootfs.openCount();

    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 6161;
    SessionManager::setCurrent(s);
    ASSERT_TRUE(nullptr != pdi_opendir("/"));
    ASSERT_EQ(__i_rootfs.openCount(), (uint16_t)(before + 1));

    SessionManager::detach(&term);
    pditest::StringTerminal other;
    session_t *o = SessionManager::attach(&other);
    o->m_loginAt = 6262;
    SessionManager::setCurrent(o);
    pdi_errno = 0;

    ASSERT_EQ(__i_rootfs.openCount(), before);
    SessionManager::setCurrent(nullptr);
}

#endif
