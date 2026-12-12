/**************************** File System Tests *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Runs the real LittleFS over the emulated flash the mock device provides, so the
storage stack under test is the one that ships.

Author          : Suraj I.
created Date    : 16th Aug 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <pditest.h>
#include <vector>
#include <pthread.h>

static FileSystemInterface *mountedFs()
{
    return pditest::rootFs();
}

static void removeIfPresent(FileSystemInterface *fs, const char *path)
{
    if (fs->isFileExist(path))
    {
        fs->deleteFile(path);
    }
}

/**
 * Collect a whole file into a string through the read callback.
 */
static pdiutil::string slurp(FileSystemInterface *fs, const char *path)
{
    pdiutil::string out;
    int64_t size = fs->getFileSize(path);
    if (size <= 0)
    {
        return out;
    }

    fs->readFile(path, (uint64_t)size, [&out](char *chunk, uint32_t len) {
        for (uint32_t i = 0; i < len; i++)
        {
            out += chunk[i];
        }
        return true;
    });

    return out;
}

TEST(storage, reports_its_size)
{
    ASSERT_EQ(__i_storage.size(), (uint64_t)PDI_HOST_STORAGE_SIZE);
}

TEST(storage, an_erased_block_reads_as_all_ones)
{
    __i_storage.erase(0, PDI_HOST_STORAGE_BLOCK_SIZE);

    uint8_t buf[16];
    ASSERT_EQ(__i_storage.read(0, buf, sizeof(buf)), (int64_t)sizeof(buf));
    for (size_t i = 0; i < sizeof(buf); i++)
    {
        ASSERT_EQ(buf[i], (uint8_t)0xFF);
    }
}

TEST(storage, a_program_after_erase_stores_the_bytes)
{
    const uint8_t payload[4] = {0x01, 0x02, 0x03, 0x04};
    uint8_t readback[4] = {0};

    __i_storage.erase(0, PDI_HOST_STORAGE_BLOCK_SIZE);
    ASSERT_EQ(__i_storage.write(0, payload, sizeof(payload)), (int64_t)sizeof(payload));
    ASSERT_EQ(__i_storage.read(0, readback, sizeof(readback)), (int64_t)sizeof(readback));
    ASSERT_MEMEQ(readback, payload, sizeof(payload));
}

/**
 * Flash only clears bits, so rewriting without an erase yields the and of the
 * two values. Anything layered on top has to erase first.
 */
TEST(storage, a_program_without_erase_only_clears_bits)
{
    const uint8_t first[1] = {0xF0};
    const uint8_t second[1] = {0x0F};
    uint8_t readback[1] = {0};

    __i_storage.erase(0, PDI_HOST_STORAGE_BLOCK_SIZE);
    __i_storage.write(0, first, 1);
    __i_storage.write(0, second, 1);
    __i_storage.read(0, readback, 1);

    ASSERT_EQ(readback[0], (uint8_t)0x00);
}

TEST(storage, erase_rejects_an_unaligned_range)
{
    ASSERT_FALSE(__i_storage.erase(1, PDI_HOST_STORAGE_BLOCK_SIZE));
    ASSERT_FALSE(__i_storage.erase(0, 100));
}

TEST(storage, access_past_the_end_is_refused)
{
    uint8_t buf[8];
    ASSERT_EQ(__i_storage.read(PDI_HOST_STORAGE_SIZE, buf, sizeof(buf)), (int64_t)-1);
    ASSERT_EQ(__i_storage.write(PDI_HOST_STORAGE_SIZE, buf, sizeof(buf)), (int64_t)-1);
    ASSERT_FALSE(__i_storage.erase(PDI_HOST_STORAGE_SIZE, PDI_HOST_STORAGE_BLOCK_SIZE));
}

TEST(filesystem, mounts)
{
    ASSERT_NOT_NULL(mountedFs());
}

TEST(filesystem, reports_a_total_size)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);
    ASSERT_GT(fs->getTotalSize(), (uint64_t)0);
}

TEST(filesystem, free_size_never_exceeds_total)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);
    ASSERT_LE(fs->getFreeSize(), fs->getTotalSize());
}

TEST(filesystem, creates_and_reads_back_a_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/hello.txt");
    ASSERT_GT(fs->createFile("/hello.txt", "hello world"), 0);
    ASSERT_TRUE(fs->isFileExist("/hello.txt"));
    ASSERT_STREQ(slurp(fs, "/hello.txt").c_str(), "hello world");
}

TEST(filesystem, reports_the_file_size)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/sized.txt");
    fs->createFile("/sized.txt", "0123456789");
    ASSERT_EQ(fs->getFileSize("/sized.txt"), (int64_t)10);
}

TEST(filesystem, refuses_to_create_a_file_that_exists)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/once.txt");
    ASSERT_GT(fs->createFile("/once.txt", "first"), 0);
    ASSERT_LT(fs->createFile("/once.txt", "second"), 0);
}

TEST(filesystem, writes_over_an_existing_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/over.txt");
    fs->createFile("/over.txt", "original");
    fs->writeFile("/over.txt", "replaced", 8, false);

    ASSERT_STREQ(slurp(fs, "/over.txt").c_str(), "replaced");
}

TEST(filesystem, appends_to_an_existing_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/append.txt");
    fs->createFile("/append.txt", "head");
    fs->writeFile("/append.txt", "-tail", 5, true);

    ASSERT_STREQ(slurp(fs, "/append.txt").c_str(), "head-tail");
}

TEST(filesystem, stores_binary_content_including_nul)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    const char payload[] = {'a', '\0', 'b', (char)0xFF, 'c'};
    removeIfPresent(fs, "/binary.bin");
    ASSERT_GT(fs->createFile("/binary.bin", payload, sizeof(payload)), 0);
    ASSERT_EQ(fs->getFileSize("/binary.bin"), (int64_t)sizeof(payload));

    pdiutil::string back = slurp(fs, "/binary.bin");
    ASSERT_EQ(back.size(), sizeof(payload));
    ASSERT_EQ(back[1], '\0');
    ASSERT_EQ((uint8_t)back[3], (uint8_t)0xFF);
}

/**
 * A block of an uploaded file can begin with a nul as readily as with any
 * other byte, so the size given to the write is the only thing that says how
 * much to store.
 */
TEST(filesystem, appends_a_block_that_begins_with_nul)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    const char head[] = {'h', 'i'};
    const char tail[] = {'\0', '\1', 'z'};

    removeIfPresent(fs, "/nulhead.bin");
    ASSERT_GT(fs->writeFile("/nulhead.bin", head, sizeof(head), true), 0);
    ASSERT_GT(fs->writeFile("/nulhead.bin", tail, sizeof(tail), true), 0);

    ASSERT_EQ(fs->getFileSize("/nulhead.bin"), (int64_t)(sizeof(head) + sizeof(tail)));

    pdiutil::string back = slurp(fs, "/nulhead.bin");
    ASSERT_EQ(back.size(), sizeof(head) + sizeof(tail));
    ASSERT_EQ(back[2], '\0');
    ASSERT_EQ(back[4], 'z');
}

TEST(filesystem, deletes_a_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/gone.txt");
    fs->createFile("/gone.txt", "temporary");
    ASSERT_TRUE(fs->isFileExist("/gone.txt"));

    ASSERT_EQ(fs->deleteFile("/gone.txt"), PDI_OK);
    ASSERT_FALSE(fs->isFileExist("/gone.txt"));
}

TEST(filesystem, reports_a_missing_file_as_absent)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);
    ASSERT_FALSE(fs->isFileExist("/definitely-not-here.txt"));
}

TEST(filesystem, renames_a_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/before.txt");
    removeIfPresent(fs, "/after.txt");
    fs->createFile("/before.txt", "content");

    ASSERT_EQ(fs->rename("/before.txt", "/after.txt"), PDI_OK);
    ASSERT_FALSE(fs->isFileExist("/before.txt"));
    ASSERT_STREQ(slurp(fs, "/after.txt").c_str(), "content");
}

TEST(filesystem, copies_a_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/source.txt");
    removeIfPresent(fs, "/copy.txt");
    fs->createFile("/source.txt", "duplicate me");

    ASSERT_EQ(fs->copyFile("/source.txt", "/copy.txt"), PDI_OK);
    ASSERT_STREQ(slurp(fs, "/source.txt").c_str(), "duplicate me");
    ASSERT_STREQ(slurp(fs, "/copy.txt").c_str(), "duplicate me");
}

TEST(filesystem, creates_and_removes_a_directory)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    if (fs->isDirExist("/adir"))
    {
        fs->deleteDirectory("/adir");
    }

    ASSERT_EQ(fs->createDirectory("/adir"), PDI_OK);
    ASSERT_TRUE(fs->isDirExist("/adir"));
    ASSERT_TRUE(fs->isDirectory("/adir"));

    ASSERT_EQ(fs->deleteDirectory("/adir"), PDI_OK);
    ASSERT_FALSE(fs->isDirExist("/adir"));
}

TEST(filesystem, a_tree_whose_deepest_path_is_longer_than_256_characters_is_removed_whole)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    pdiutil::string path = "/longtree";
    if (fs->isDirExist(path.c_str()))
    {
        fs->deleteDirectory(path.c_str());
    }
    for (int level = 0; level < 15; level++)
    {
        path += "/abcdefghijklmnopqrst";
    }
    ASSERT_TRUE(path.size() > 300);
    ASSERT_EQ(fs->createDirectory(path.c_str()), PDI_OK);
    pdiutil::string leaf = path + "/leaf.txt";
    ASSERT_TRUE(fs->writeFile(leaf.c_str(), "x", 1) > 0);
    ASSERT_TRUE(fs->writeFile("/longtree/top.txt", "y", 1) > 0);

    ASSERT_EQ(fs->deleteDirectory("/longtree"), PDI_OK);
    ASSERT_FALSE(fs->isDirExist("/longtree"));
}

/**
 * Removes the directory from inside a thread whose stack is far smaller than a
 * level per frame would need.
 */
static void *removeInSmallStack(void *arg)
{
    pdi_err_t *result = static_cast<pdi_err_t *>(arg);
    *result = mountedFs()->deleteDirectory("/stacktree");
    return nullptr;
}

TEST(filesystem, a_tree_far_deeper_than_a_small_stack_is_removed_without_recursing)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    if (fs->isDirExist("/stacktree"))
    {
        fs->deleteDirectory("/stacktree");
    }
    pdiutil::string path = "/stacktree";
    for (int level = 0; level < 48; level++)
    {
        path += "/d";
    }
    ASSERT_EQ(fs->createDirectory(path.c_str()), PDI_OK);

    pdi_err_t result = PDI_ERR_STATE;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 16384);
    pthread_t remover;
    ASSERT_EQ(pthread_create(&remover, &attr, &removeInSmallStack, &result), 0);
    pthread_join(remover, nullptr);
    pthread_attr_destroy(&attr);

    ASSERT_EQ((int)result, (int)PDI_OK);
    ASSERT_FALSE(fs->isDirExist("/stacktree"));
}

TEST(filesystem, a_file_is_not_a_directory)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/plain.txt");
    fs->createFile("/plain.txt", "x");
    ASSERT_FALSE(fs->isDirectory("/plain.txt"));
}

TEST(filesystem, lists_directory_contents)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    if (!fs->isDirExist("/listing"))
    {
        fs->createDirectory("/listing");
    }
    removeIfPresent(fs, "/listing/one.txt");
    removeIfPresent(fs, "/listing/two.txt");
    fs->createFile("/listing/one.txt", "1");
    fs->createFile("/listing/two.txt", "2");

    pdiutil::vector<file_info_t> items;
    int result = fs->getDirFileList("/listing", items);

    // a listing carries "." and ".." alongside the real entries
    size_t count = items.size();
    bool sawone = false;
    bool sawtwo = false;
    for (size_t i = 0; i < items.size(); i++)
    {
        if (0 == strcmp(items[i].m_name, "one.txt"))
        {
            sawone = true;
        }
        if (0 == strcmp(items[i].m_name, "two.txt"))
        {
            sawtwo = true;
        }
        // the listing hands each name over to the caller, the way the ls
        // command takes ownership of it
        pdiutil::safe_delete_array(items[i].m_name);
    }

    ASSERT_GE(result, 0);
    ASSERT_EQ(count, (size_t)4);
    ASSERT_TRUE(sawone);
    ASSERT_TRUE(sawtwo);
}

TEST(filesystem, a_listing_pattern_narrows_the_results)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    if (!fs->isDirExist("/filtered"))
    {
        fs->createDirectory("/filtered");
    }
    removeIfPresent(fs, "/filtered/keep.txt");
    removeIfPresent(fs, "/filtered/drop.txt");
    fs->createFile("/filtered/keep.txt", "1");
    fs->createFile("/filtered/drop.txt", "2");

    pdiutil::vector<file_info_t> items;
    fs->getDirFileList("/filtered", items, "keep");
    size_t count = items.size();

    for (size_t i = 0; i < items.size(); i++)
    {
        pdiutil::safe_delete_array(items[i].m_name);
    }

    ASSERT_EQ(count, (size_t)1);
}

TEST(filesystem, a_file_written_in_a_directory_reads_back)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    if (!fs->isDirExist("/nested"))
    {
        fs->createDirectory("/nested");
    }
    removeIfPresent(fs, "/nested/deep.txt");
    fs->createFile("/nested/deep.txt", "down here");

    ASSERT_STREQ(slurp(fs, "/nested/deep.txt").c_str(), "down here");
}

TEST(filesystem, survives_many_rewrites_of_the_same_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/churn.txt");
    fs->createFile("/churn.txt", "0");

    for (int i = 1; i <= 50; i++)
    {
        char content[16];
        __snprintf(content, sizeof(content), "value-%d", i);
        fs->writeFile("/churn.txt", content, (uint32_t)strlen(content), false);
    }

    ASSERT_STREQ(slurp(fs, "/churn.txt").c_str(), "value-50");
}

TEST(filesystem, permissions_round_trip)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/perm.txt");
    fs->createFile("/perm.txt", "x");
    ASSERT_GE(fs->setFilePermissions("/perm.txt", 0640), 0);

    file_info_t meta;
    ASSERT_EQ(fs->getFileMeta("/perm.txt", meta), PDI_OK);
    ASSERT_EQ(meta.m_perms, (uint16_t)0640);
}

TEST(filesystem, ownership_round_trips)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/owned.txt");
    fs->createFile("/owned.txt", "x");
    ASSERT_GE(fs->setFileOwner("/owned.txt", 1000, 1001), 0);

    file_info_t meta;
    ASSERT_EQ(fs->getFileMeta("/owned.txt", meta), PDI_OK);
    ASSERT_EQ(meta.m_uid, (uint16_t)1000);
    ASSERT_EQ(meta.m_gid, (uint16_t)1001);
}

TEST(filesystem, touch_creates_a_missing_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/touched.txt");
    ASSERT_EQ(fs->touch("/touched.txt"), PDI_OK);
    ASSERT_TRUE(fs->isFileExist("/touched.txt"));
}

TEST(filesystem, finds_a_string_in_a_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/search.txt");
    fs->createFile("/search.txt", "alpha beta gamma beta");

    pdiutil::vector<uint32_t> hits;
    ASSERT_GE(fs->findInFile("/search.txt", "beta", &hits), 0);
    ASSERT_EQ(hits.size(), (size_t)2);
}

/**
 * Line numbers start at zero.
 */
TEST(filesystem, reads_a_numbered_line)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/lines.txt");
    fs->createFile("/lines.txt", "first\nsecond\nthird\n");

    pdiutil::string line;
    ASSERT_GE(fs->readLineInFile("/lines.txt", 0, line), 0);
    ASSERT_STREQ(line.c_str(), "first");

    ASSERT_GE(fs->readLineInFile("/lines.txt", 1, line), 0);
    ASSERT_STREQ(line.c_str(), "second");

    ASSERT_GE(fs->readLineInFile("/lines.txt", 2, line), 0);
    ASSERT_STREQ(line.c_str(), "third");
}

TEST(filesystem, counts_the_lines_in_a_file)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/counted.txt");
    fs->createFile("/counted.txt", "a\nb\nc\n");

    pdiutil::vector<uint32_t> indices;
    ASSERT_GE(fs->getLineNumbersInFile("/counted.txt", indices), 0);
    ASSERT_GT(indices.size(), (size_t)0);
}

/**
 * LFS_NAME_MAX sizes struct lfs_info, and lfs_dir_read memsets that struct by
 * whatever size its own translation unit sees. LittleFSWrapper.c sets the value
 * before including lfs.c, and LittleFSWrapper.h sets it for everyone else, so
 * the two have to agree. littlefs refuses a name longer than its limit, which
 * makes the value it actually compiled with observable from out here.
 */
TEST(filesystem, honours_the_configured_name_limit)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    char atlimit[FILE_NAME_MAX_SIZE + 2];
    atlimit[0] = '/';
    memset(atlimit + 1, 'a', FILE_NAME_MAX_SIZE);
    atlimit[FILE_NAME_MAX_SIZE + 1] = '\0';

    removeIfPresent(fs, atlimit);
    ASSERT_GT(fs->createFile(atlimit, "fits"), 0);
    ASSERT_TRUE(fs->isFileExist(atlimit));
    fs->deleteFile(atlimit);
}

TEST(filesystem, refuses_a_name_past_the_configured_limit)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    char toolong[FILE_NAME_MAX_SIZE + 10];
    toolong[0] = '/';
    memset(toolong + 1, 'b', FILE_NAME_MAX_SIZE + 8);
    toolong[FILE_NAME_MAX_SIZE + 9] = '\0';

    removeIfPresent(fs, toolong);
    ASSERT_LT(fs->createFile(toolong, "too long"), 0);
}

TEST(filesystem, basename_strips_the_directory)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);
    ASSERT_STREQ(fs->basename("/a/b/c.txt").c_str(), "c.txt");
}

TEST(filesystem, a_separator_is_appended_to_a_path_that_lacks_one)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    pdiutil::string path = "/a/b";
    fs->appendFileSeparator(path);
    ASSERT_STREQ(path.c_str(), "/a/b/");
}

TEST(filesystem, a_path_that_already_ends_in_a_separator_is_left_alone)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    pdiutil::string path = "/a/b/";
    fs->appendFileSeparator(path);
    ASSERT_STREQ(path.c_str(), "/a/b/");
}

/**
 * An empty path is the root of the storage browser: the portal strips its own
 * route off the location it was posted, and at the top of the tree nothing is
 * left. Reading the last character of it reads one byte before the buffer.
 */
TEST(filesystem, an_empty_path_becomes_the_root)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    pdiutil::string path;
    fs->appendFileSeparator(path);
    ASSERT_STREQ(path.c_str(), "/");
}

TEST(filesystem, an_empty_buffer_becomes_the_root)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    char path[8] = {0};
    fs->appendFileSeparator(path);
    ASSERT_STREQ(path, "/");
}

/**
 * The mime type is read from the extension of a file that exists. A path that
 * is not on the filesystem reports no type at all.
 */
TEST(filesystem, mime_type_follows_the_extension)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/page.html");
    removeIfPresent(fs, "/style.css");
    removeIfPresent(fs, "/data.json");
    fs->createFile("/page.html", "<html>");
    fs->createFile("/style.css", "body{}");
    fs->createFile("/data.json", "{}");

    ASSERT_EQ(fs->getFileMimeType(pdiutil::string("/page.html")), MIME_TYPE_TEXT_HTML);
    ASSERT_EQ(fs->getFileMimeType(pdiutil::string("/style.css")), MIME_TYPE_TEXT_CSS);
    ASSERT_EQ(fs->getFileMimeType(pdiutil::string("/data.json")), MIME_TYPE_APPLICATION_JSON);
}

TEST(filesystem, mime_type_of_a_missing_file_is_unknown)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/absent.html");
    ASSERT_EQ(fs->getFileMimeType(pdiutil::string("/absent.html")), MIME_TYPE_MAX);
}

TEST(filesystem, mime_type_of_a_file_without_an_extension_is_unknown)
{
    FileSystemInterface *fs = mountedFs();
    ASSERT_NOT_NULL(fs);

    removeIfPresent(fs, "/noext");
    fs->createFile("/noext", "x");
    ASSERT_EQ(fs->getFileMimeType(pdiutil::string("/noext")), MIME_TYPE_MAX);
}

/* ------------------------------------------- long flash work and the system */

namespace
{

/**
 * A flash that costs a set number of milliseconds on the virtual clock for
 * every access, so littlefs work on it runs as long as on a slow chip.
 */
struct SlowFlash : public iStorageInterface
{
    explicit SlowFlash(uint32_t ms) : m_ms(ms), m_data(64 * 4096, (char)0xFF) {}

    int64_t read(uint64_t address, void *buffer, uint64_t size) override
    {
        __i_dvc_ctrl.advanceVirtualClock((uint64_t)m_ms * 1000);
        memcpy(buffer, &m_data[(size_t)address], (size_t)size);
        return (int64_t)size;
    }

    int64_t write(uint64_t address, const void *buffer, uint64_t size) override
    {
        __i_dvc_ctrl.advanceVirtualClock((uint64_t)m_ms * 1000);
        const char *in = (const char *)buffer;
        for (uint64_t i = 0; i < size; i++)
        {
            m_data[(size_t)(address + i)] &= in[i];
        }
        return (int64_t)size;
    }

    bool erase(uint64_t address, uint64_t size) override
    {
        __i_dvc_ctrl.advanceVirtualClock((uint64_t)m_ms * 1000);
        memset(&m_data[(size_t)address], 0xFF, (size_t)size);
        return true;
    }

    uint64_t size() const override { return m_data.size(); }

    uint32_t m_ms;
    std::string m_data;
};

/**
 * The root filesystem over a flash of the test's choosing, counting each time
 * it gives the system its turn.
 */
struct CountingFs : public FileSystemInterfaceImpl
{
    explicit CountingFs(iStorageInterface &flash) : FileSystemInterfaceImpl(flash, false), m_yields(0) {}

    void busyYield() override
    {
        m_yields++;
        FileSystemInterfaceImpl::busyYield();
    }

    uint32_t m_yields;
};

} // namespace

/**
 * Moving a block for wear levelling can run the flash for seconds inside one
 * call, and a board whose system gets no turn for that long is reset by its
 * watchdog.
 */
TEST(storage, long_flash_work_gives_the_system_its_turn)
{
    __i_dvc_ctrl.useVirtualClock(true);
    SlowFlash flash(5);
    CountingFs fs(flash);

    int initialised = (int)fs.init();
    uint32_t mounting = fs.m_yields;
    std::string body(20000, 'x');
    fs.m_yields = 0;
    int written = fs.writeFile("/slow.bin", body.data(), (uint32_t)body.size(), false);
    uint32_t writing = fs.m_yields;
    __i_dvc_ctrl.useVirtualClock(false);

    ASSERT_EQ(initialised, 0);
    ASSERT_EQ(written, (int)body.size());
    ASSERT_TRUE(mounting > 0);
    ASSERT_TRUE(writing > 0);
}

TEST(storage, quick_flash_work_is_never_paused)
{
    __i_dvc_ctrl.useVirtualClock(true);
    SlowFlash flash(0);
    CountingFs fs(flash);

    int initialised = (int)fs.init();
    std::string body(20000, 'x');
    int written = fs.writeFile("/quick.bin", body.data(), (uint32_t)body.size(), false);
    for (int i = 0; i < 20; i++)
    {
        fs.writeFile("/quick.bin", "y", 1, true);
        __i_dvc_ctrl.advanceVirtualClock((uint64_t)(LFS_BUSY_YIELD_MS + 10) * 1000);
    }
    __i_dvc_ctrl.useVirtualClock(false);

    ASSERT_EQ(initialised, 0);
    ASSERT_EQ(written, (int)body.size());
    ASSERT_EQ(fs.m_yields, 0u);
}

namespace
{
    class FlakyFlash : public iStorageInterface
    {
    public:
        explicit FlakyFlash(uint32_t bytes) : m_bytes(bytes, 0xFF), m_fail_reads(0) {}

        int64_t read(uint64_t address, void *buffer, uint64_t size) override
        {
            if (m_fail_reads > 0) {
                m_fail_reads--;
                return -1;
            }
            if (address + size > m_bytes.size()) return -1;
            memcpy(buffer, &m_bytes[address], size);
            return (int64_t)size;
        }

        int64_t write(uint64_t address, const void *buffer, uint64_t size) override
        {
            if (address + size > m_bytes.size()) return -1;
            const uint8_t *in = (const uint8_t *)buffer;
            for (uint64_t i = 0; i < size; i++) m_bytes[address + i] &= in[i];
            return (int64_t)size;
        }

        bool erase(uint64_t address, uint64_t size) override
        {
            if (address + size > m_bytes.size()) return false;
            memset(&m_bytes[address], 0xFF, size);
            return true;
        }

        uint64_t size() const override { return m_bytes.size(); }

        std::vector<uint8_t> m_bytes;
        uint32_t m_fail_reads;
    };


    lfs_config smallFlashConfig()
    {
        lfs_config cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.read_size = 16;
        cfg.prog_size = 16;
        cfg.block_size = 4096;
        cfg.cache_size = 64;
        cfg.lookahead_size = 16;
        cfg.block_cycles = 500;
        return cfg;
    }
}

TEST(filesystem, a_blank_flash_is_formatted_at_its_first_mount)
{
    FlakyFlash flash(16 * 4096);
    lfs_config cfg = smallFlashConfig();
    FileSystemInterfaceImpl fs(flash, false);

    ASSERT_EQ(fs.initLFSConfig(&cfg, true), 0);
    ASSERT_TRUE(fs.createFile("/first.txt", "made") > 0);
    ASSERT_TRUE(fs.isFileExist("/first.txt"));
}

TEST(filesystem, a_mount_that_meets_a_read_error_keeps_every_file)
{
    FlakyFlash flash(16 * 4096);
    lfs_config cfg = smallFlashConfig();

    {
        FileSystemInterfaceImpl fs(flash, false);
        ASSERT_EQ(fs.initLFSConfig(&cfg, true), 0);
        ASSERT_TRUE(fs.createFile("/keep.txt", "precious") > 0);
    }

    flash.m_fail_reads = 1;
    {
        FileSystemInterfaceImpl fs(flash, false);
        ASSERT_TRUE(0 != fs.initLFSConfig(&cfg, true));
    }

    {
        FileSystemInterfaceImpl fs(flash, false);
        ASSERT_EQ(fs.initLFSConfig(&cfg, true), 0);
        ASSERT_TRUE(fs.isFileExist("/keep.txt"));
    }
}

/* ------------------------------------------ what a write costs the flash */

namespace
{

/**
 * A flash that counts the programs littlefs makes of it.
 */
struct ProgramCountingFlash : public SlowFlash
{
    ProgramCountingFlash() : SlowFlash(0), m_programs(0) {}

    int64_t write(uint64_t address, const void *buffer, uint64_t size) override
    {
        m_programs++;
        return SlowFlash::write(address, buffer, size);
    }

    uint32_t m_programs;
};

} // namespace

/**
 * A file and its mode, owner and times reach the flash together: one commit
 * for the data and its attributes, not one for the data and another for each
 * attribute after it. Each commit costs a program of the directory, and in a
 * directory holding many entries each costs more.
 */
TEST(filesystem, a_written_file_reaches_the_flash_with_its_attributes_in_one_commit)
{
    ProgramCountingFlash flash;
    FileSystemInterfaceImpl fs(flash, false);
    ASSERT_EQ((int)fs.init(), 0);
    __i_ntp.set_ntp_time(1755300000);

    std::string body(64, 'b');
    ASSERT_EQ(fs.writeFile("/warm.txt", body.c_str(), (uint32_t)body.size()), (int)body.size());

    flash.m_programs = 0;
    ASSERT_EQ(fs.writeFile("/one.txt", body.c_str(), (uint32_t)body.size()), (int)body.size());
    uint32_t created = flash.m_programs;

    flash.m_programs = 0;
    ASSERT_EQ(fs.writeFile("/one.txt", body.c_str(), (uint32_t)body.size(), true), (int)body.size());
    uint32_t appended = flash.m_programs;

    uint16_t perms = 0;
    ASSERT_EQ(fs.getFileAttr("/one.txt", FILE_ATTR_PERMS, &perms, sizeof(perms)), (int)sizeof(perms));
    ASSERT_NE((int)perms, 0);
    uint16_t uid = 0xFFFF;
    ASSERT_EQ(fs.getFileAttr("/one.txt", FILE_ATTR_UID, &uid, sizeof(uid)), (int)sizeof(uid));
    uint32_t mtime = 0;
    ASSERT_EQ(fs.getFileAttr("/one.txt", FILE_ATTR_MTIME, &mtime, sizeof(mtime)), (int)sizeof(mtime));
    __i_ntp.clearTime();

    ASSERT_EQ(mtime, (uint32_t)1755300000);
    ASSERT_LE(created, 2u);
    ASSERT_LE(appended, 1u);
}

namespace
{

/**
 * A flash that counts the reads littlefs makes of it.
 */
struct ReadCountingFlash : public SlowFlash
{
    ReadCountingFlash() : SlowFlash(0), m_reads(0) {}

    int64_t read(uint64_t address, void *buffer, uint64_t size) override
    {
        m_reads++;
        return SlowFlash::read(address, buffer, size);
    }

    uint32_t m_reads;
};

uint32_t listingReads(uint32_t files)
{
    ReadCountingFlash flash;
    FileSystemInterfaceImpl fs(flash, false);
    if (0 != (int)fs.init())
    {
        return 0;
    }
    fs.createDirectory("/many");
    for (uint32_t i = 0; i < files; i++)
    {
        char name[24];
        snprintf(name, sizeof(name), "/many/f%03u", (unsigned)i);
        fs.writeFile(name, "x", 1);
    }
    pdiutil::vector<file_info_t> items;
    flash.m_reads = 0;
    fs.getDirFileList("/many", items);
    uint32_t reads = flash.m_reads;
    for (size_t i = 0; i < items.size(); i++)
    {
        pdiutil::safe_delete_array(items[i].m_name);
    }
    return reads;
}

} // namespace

/**
 * Every entry of a listing carries its own mode, owner and times, read from
 * the entry the walk is on, so each entry's are its own.
 */
TEST(filesystem, a_listing_carries_each_entrys_own_mode_owner_and_times)
{
    ProgramCountingFlash flash;
    FileSystemInterfaceImpl fs(flash, false);
    ASSERT_EQ((int)fs.init(), 0);
    __i_ntp.set_ntp_time(1755300000);
    fs.createDirectory("/owned");
    const uint16_t modes[4] = {0600, 0644, 0640, 0755};
    for (uint16_t i = 0; i < 4; i++)
    {
        char name[24];
        snprintf(name, sizeof(name), "/owned/f%u", (unsigned)i);
        fs.writeFile(name, "x", 1);
        fs.setFilePermissions(name, modes[i]);
        fs.setFileOwner(name, (uint16_t)(1000 + i), (uint16_t)(2000 + i));
    }
    __i_ntp.clearTime();

    pdiutil::vector<file_info_t> items;
    ASSERT_EQ(fs.getDirFileList("/owned", items), (int)PDI_OK);
    int seen = 0;
    for (size_t i = 0; i < items.size(); i++)
    {
        const char *name = items[i].m_name;
        if ('f' == name[0])
        {
            uint16_t n = (uint16_t)(name[1] - '0');
            ASSERT_EQ((int)items[i].m_perms, (int)modes[n]);
            ASSERT_EQ((int)items[i].m_uid, 1000 + n);
            ASSERT_EQ((int)items[i].m_gid, 2000 + n);
            ASSERT_EQ(items[i].m_mtime, (uint32_t)1755300000);
            seen++;
        }
        pdiutil::safe_delete_array(items[i].m_name);
    }
    ASSERT_EQ(seen, 4);
}

/**
 * A listing reads each entry's attributes where the walk already is, rather
 * than finding each entry again by its path five times over: that made a
 * directory of a thousand files take minutes to list on a board.
 */
TEST(filesystem, a_listing_of_many_entries_reads_each_entrys_attributes_where_the_walk_is)
{
    uint32_t reads = listingReads(400);
    ASSERT_GT(reads, 0u);
    ASSERT_LE(reads / 400, 150u);
}
