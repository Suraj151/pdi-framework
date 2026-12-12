/**************************** Config File Tests *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the /etc config surface: reading one option out of a file, persisting one
option without disturbing the rest of it, and keeping the file's permissions and
ownership across the rewrite.

Author          : Suraj I.
created Date    : 30th Aug 2026
******************************************************************************/

#include <MountedStack.h>
#include <pditest.h>

#include <helpers/ConfigHelper.h>
#include <vector>

#ifdef ENABLE_STORAGE_SERVICE

namespace
{

const char *CONF_PATH = "/tmp/feature.conf";

void writeConf(VfsFileSystemInterfaceImpl *fs, const char *content)
{
    if (fs->isFileExist(CONF_PATH))
    {
        fs->deleteFile(CONF_PATH);
    }
    fs->createFile(CONF_PATH, content);
}

pdiutil::string slurpConf(VfsFileSystemInterfaceImpl *fs)
{
    pdiutil::string out;
    fs->readFile(CONF_PATH, 64, [&](char *data, uint32_t size) -> bool {
        out += pdiutil::string(data, size);
        return true;
    });
    return out;
}

} // namespace

namespace
{

const char *LONG_CONF_PATH = "/feature_long.conf";

/**
 * A config file whose middle line is longer than the heap will hold whole while
 * capped to a 2 KB block, between two ordinary options.
 */
pdiutil::string writeLongConf(VfsFileSystemInterfaceImpl *fs)
{
    pdiutil::string content = "port 2222\r\nnote ";
    content.append(6000, 'x');
    content += "\r\nname in memory\r\n";
    if (fs->isFileExist(LONG_CONF_PATH))
    {
        fs->deleteFile(LONG_CONF_PATH);
    }
    fs->createFile(LONG_CONF_PATH, content.c_str());
    return content;
}

pdiutil::string slurpLongConf(VfsFileSystemInterfaceImpl *fs)
{
    pdiutil::string out;
    fs->readFile(LONG_CONF_PATH, 256, [&](char *data, uint32_t size) -> bool {
        out.append(data, size);
        return true;
    });
    return out;
}

} // namespace

TEST(config, a_rewrite_that_cannot_hold_a_line_whole_leaves_the_file_as_it_was)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    pdiutil::string before = writeLongConf(fs);

    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(2048);
    bool set = setConfigValue(LONG_CONF_PATH, "port", "8022");
    __i_dvc_ctrl.capMaxFreeBlock(0);

    ASSERT_FALSE(set);
    ASSERT_TRUE(slurpLongConf(fs) == before);

    fs->deleteFile(LONG_CONF_PATH);
}

TEST(config, a_line_the_heap_cannot_hold_whole_is_not_read_as_an_option)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeLongConf(fs);

    pdiutil::vector<config_kv_t> kvs;
    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(2048);
    bool loaded = loadConfigFile(LONG_CONF_PATH, kvs);
    __i_dvc_ctrl.capMaxFreeBlock(0);

    ASSERT_TRUE(loaded);
    bool sawnote = false, sawname = false;
    for (size_t i = 0; i < kvs.size(); i++)
    {
        sawnote = sawnote || kvs[i].m_key == "note";
        sawname = sawname || kvs[i].m_key == "name";
    }
    ASSERT_FALSE(sawnote);
    ASSERT_TRUE(sawname);

    fs->deleteFile(LONG_CONF_PATH);
}

TEST(config, a_saved_file_is_written_whole_or_left_as_it_was)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 2222\r\n");

    pdiutil::vector<config_kv_t> kvs;
    config_kv_t kv;
    kv.m_key = "port";
    kv.m_value = "8022";
    kvs.push_back(kv);
    ASSERT_TRUE(saveConfigFile(CONF_PATH, kvs, nullptr, 0));
    ASSERT_STREQ(slurpConf(fs).c_str(), "port 8022\r\n");
    ASSERT_FALSE(fs->isFileExist((pdiutil::string(CONF_PATH) + CONFIG_TEMP_SUFFIX).c_str()));

    fs->deleteFile(CONF_PATH);
}

/* ------------------------------------------------------------------ read */

TEST(config, one_option_reads_without_the_rest_of_the_file)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "# a comment\r\nport 2222\r\nname in memory\r\n");

    pdiutil::string value;
    ASSERT_TRUE(getConfigValue(CONF_PATH, "name", value));
    ASSERT_STREQ(value.c_str(), "in memory");

    fs->deleteFile(CONF_PATH);
}

TEST(config, an_option_that_is_absent_is_reported_absent)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 2222\r\n");

    pdiutil::string value;
    ASSERT_FALSE(getConfigValue(CONF_PATH, "name", value));

    fs->deleteFile(CONF_PATH);
}

TEST(config, an_option_named_in_a_comment_is_not_the_option)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "# port 9999\r\nport 2222\r\n");

    pdiutil::string value;
    ASSERT_TRUE(getConfigValue(CONF_PATH, "port", value));
    ASSERT_STREQ(value.c_str(), "2222");

    fs->deleteFile(CONF_PATH);
}

TEST(config, an_option_given_with_no_value_is_still_present)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port\r\n");

    pdiutil::string value;
    ASSERT_TRUE(getConfigValue(CONF_PATH, "port", value));
    ASSERT_TRUE(value.empty());

    fs->deleteFile(CONF_PATH);
}

/* ----------------------------------------------------------------- write */

TEST(config, setting_an_option_replaces_only_that_line)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "# a comment\r\nport 2222\r\nname in memory\r\n");

    ASSERT_TRUE(setConfigValue(CONF_PATH, "port", "8022"));
    ASSERT_STREQ(slurpConf(fs).c_str(), "# a comment\r\nport 8022\r\nname in memory\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, setting_an_option_that_is_absent_appends_it)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 2222\r\n");

    ASSERT_TRUE(setConfigValue(CONF_PATH, "enabled", "no"));
    ASSERT_STREQ(slurpConf(fs).c_str(), "port 2222\r\nenabled no\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, setting_an_option_on_a_missing_file_creates_it)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    if (fs->isFileExist(CONF_PATH))
    {
        fs->deleteFile(CONF_PATH);
    }

    ASSERT_TRUE(setConfigValue(CONF_PATH, "enabled", "yes"));
    ASSERT_TRUE(fs->isFileExist(CONF_PATH));
    ASSERT_STREQ(slurpConf(fs).c_str(), "enabled yes\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, a_repeated_option_is_left_with_one_line)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 1111\r\nname keep\r\nport 2222\r\n");

    ASSERT_TRUE(setConfigValue(CONF_PATH, "port", "8022"));
    ASSERT_STREQ(slurpConf(fs).c_str(), "port 8022\r\nname keep\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, a_file_written_with_bare_newlines_is_rewritten_for_a_terminal)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "# a comment\nport 2222\n");

    ASSERT_TRUE(setConfigValue(CONF_PATH, "port", "8022"));
    ASSERT_STREQ(slurpConf(fs).c_str(), "# a comment\r\nport 8022\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, a_rewritten_file_keeps_its_permissions_and_owner)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 2222\r\n");

    fs->beginPrivileged();
    fs->setFilePermissions(CONF_PATH, 0600);
    fs->setFileOwner(CONF_PATH, 41, 42);
    fs->endPrivileged();

    ASSERT_TRUE(setConfigValue(CONF_PATH, "port", "8022"));

    file_info_t meta;
    fs->beginPrivileged();
    ASSERT_EQ(fs->getFileMeta(CONF_PATH, meta), (pdi_err_t)PDI_OK);
    fs->endPrivileged();

    ASSERT_EQ((uint32_t)meta.m_perms, 0600u);
    ASSERT_EQ((uint32_t)meta.m_uid, 41u);
    ASSERT_EQ((uint32_t)meta.m_gid, 42u);

    fs->beginPrivileged();
    fs->deleteFile(CONF_PATH);
    fs->endPrivileged();
}

TEST(config, a_rewrite_leaves_no_working_copy_behind)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 2222\r\n");

    pdiutil::string temppath = pdiutil::string(CONF_PATH) + CONFIG_TEMP_SUFFIX;
    ASSERT_TRUE(setConfigValue(CONF_PATH, "port", "8022"));
    ASSERT_FALSE(fs->isFileExist(temppath.c_str()));

    fs->deleteFile(CONF_PATH);
}

/* ---------------------------------------------------------------- create */

TEST(config, a_whole_file_writes_from_pairs)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    if (fs->isFileExist(CONF_PATH))
    {
        fs->deleteFile(CONF_PATH);
    }

    pdiutil::vector<config_kv_t> kvs;
    config_kv_t kv;
    kv.m_key = "port";
    kv.m_value = "2222";
    kvs.push_back(kv);
    kv.m_key = "enabled";
    kv.m_value = "yes";
    kvs.push_back(kv);

    ASSERT_TRUE(saveConfigFile(CONF_PATH, kvs, "# header\r\n"));
    ASSERT_STREQ(slurpConf(fs).c_str(), "# header\r\nport 2222\r\nenabled yes\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, defaults_are_written_only_when_the_file_is_missing)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    writeConf(fs, "port 8022\r\n");

    pdiutil::vector<config_kv_t> kvs;
    config_kv_t kv;
    kv.m_key = "port";
    kv.m_value = "2222";
    kvs.push_back(kv);

    ASSERT_TRUE(ensureConfigFile(CONF_PATH, kvs));
    ASSERT_STREQ(slurpConf(fs).c_str(), "port 8022\r\n");

    fs->deleteFile(CONF_PATH);
}

TEST(config, defaults_create_the_directory_they_need)
{
    VfsFileSystemInterfaceImpl *fs = pditest::mountedVfs();
    const char *path = "/tmp/feature/feature.conf";
    if (fs->isFileExist(path))
    {
        fs->deleteFile(path);
    }

    pdiutil::vector<config_kv_t> kvs;
    config_kv_t kv;
    kv.m_key = "enabled";
    kv.m_value = "yes";
    kvs.push_back(kv);

    ASSERT_TRUE(ensureConfigFile(path, kvs));
    ASSERT_TRUE(fs->isDirExist("/tmp/feature"));
    ASSERT_TRUE(fs->isFileExist(path));

    fs->deleteFile(path);
    fs->deleteDirectory("/tmp/feature");
}

/* ------------------------------------------------------------------ bool */

TEST(config, the_words_for_yes_all_read_true)
{
    ASSERT_TRUE(configValueAsBool("yes", false));
    ASSERT_TRUE(configValueAsBool("YES", false));
    ASSERT_TRUE(configValueAsBool("true", false));
    ASSERT_TRUE(configValueAsBool("On", false));
    ASSERT_TRUE(configValueAsBool("1", false));
}

TEST(config, the_words_for_no_all_read_false)
{
    ASSERT_FALSE(configValueAsBool("no", true));
    ASSERT_FALSE(configValueAsBool("NO", true));
    ASSERT_FALSE(configValueAsBool("false", true));
    ASSERT_FALSE(configValueAsBool("Off", true));
    ASSERT_FALSE(configValueAsBool("0", true));
}

TEST(config, a_word_that_means_nothing_keeps_the_default)
{
    ASSERT_TRUE(configValueAsBool("maybe", true));
    ASSERT_FALSE(configValueAsBool("maybe", false));
    ASSERT_TRUE(configValueAsBool("", true));
    ASSERT_FALSE(configValueAsBool("", false));
}

TEST(config, a_word_that_merely_starts_with_yes_is_not_a_yes)
{
    ASSERT_FALSE(configValueAsBool("yess", false));
    ASSERT_TRUE(configValueAsBool("noo", true));
}


namespace
{

class RamFlash : public iStorageInterface
{
public:
    explicit RamFlash(uint32_t bytes) : m_bytes(bytes, 0xFF) {}

    int64_t read(uint64_t address, void *buffer, uint64_t size) override
    {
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
};

class CountingDisk : public FileSystemInterfaceImpl
{
public:
    explicit CountingDisk(iStorageInterface &storage) : FileSystemInterfaceImpl(storage, false), m_target_deletes(0) {}

    pdi_err_t deleteFile(const char *path) override
    {
        if (0 == strcmp(path, "/a.conf")) m_target_deletes++;
        return FileSystemInterfaceImpl::deleteFile(path);
    }

    int m_target_deletes;
};

struct CountingMount
{
    RamFlash m_flash;
    CountingDisk m_disk;

    CountingMount() : m_flash(16 * 4096), m_disk(m_flash)
    {
        lfs_config cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.read_size = 16;
        cfg.prog_size = 16;
        cfg.block_size = 4096;
        cfg.cache_size = 64;
        cfg.lookahead_size = 16;
        cfg.block_cycles = 500;
        m_disk.initLFSConfig(&cfg, true);
        pditest::mountedVfs();
        __i_fs.mount("/mnt/cfgtest", &m_disk, "cfgtest", VFS_TYPE_LITTLEFS, true);
        __i_fs.beginPrivileged();
    }

    ~CountingMount()
    {
        __i_fs.endPrivileged();
        __i_fs.umount("/mnt/cfgtest");
    }
};

}

TEST(config, a_changed_option_takes_the_place_of_the_old_file_without_removing_it_first)
{
    CountingMount m;

    ASSERT_TRUE(setConfigValue("/mnt/cfgtest/a.conf", "speed", "1"));
    m.m_disk.m_target_deletes = 0;

    ASSERT_TRUE(setConfigValue("/mnt/cfgtest/a.conf", "speed", "2"));

    ASSERT_EQ(m.m_disk.m_target_deletes, 0);
    pdiutil::string value;
    ASSERT_TRUE(getConfigValue("/mnt/cfgtest/a.conf", "speed", value));
    ASSERT_STREQ(value.c_str(), "2");
}

TEST(config, a_saved_file_takes_the_place_of_the_old_one_without_removing_it_first)
{
    CountingMount m;

    pdiutil::vector<config_kv_t> kvs;
    config_kv_t kv;
    kv.m_key = "mode";
    kv.m_value = "first";
    kvs.push_back(kv);
    ASSERT_TRUE(saveConfigFile("/mnt/cfgtest/a.conf", kvs));
    m.m_disk.m_target_deletes = 0;

    kvs[0].m_value = "second";
    ASSERT_TRUE(saveConfigFile("/mnt/cfgtest/a.conf", kvs));

    ASSERT_EQ(m.m_disk.m_target_deletes, 0);
    pdiutil::string value;
    ASSERT_TRUE(getConfigValue("/mnt/cfgtest/a.conf", "mode", value));
    ASSERT_STREQ(value.c_str(), "second");
}

TEST(config, a_file_on_a_filesystem_that_will_not_rename_over_another_is_still_replaced)
{
    VfsFileSystemInterfaceImpl table;
    TmpFsFileSystemInterfaceImpl root;
    table.mount("/", &root, "rootfs", VFS_TYPE_TMPFS);
    table.beginPrivileged();
    ASSERT_TRUE(table.createFile("/target.txt", "old") >= 0);
    ASSERT_TRUE(table.createFile("/temp.txt", "new") >= 0);

    ASSERT_EQ((int)table.replaceFile("/temp.txt", "/target.txt"), (int)PDI_OK);

    ASSERT_FALSE(table.isFileExist("/temp.txt"));
    pdiutil::string out;
    table.readFile("/target.txt", 16, [&](char *data, uint32_t size) -> bool {
        out += pdiutil::string(data, size);
        return true;
    });
    ASSERT_STREQ(out.c_str(), "new");
    table.endPrivileged();
}

#endif
