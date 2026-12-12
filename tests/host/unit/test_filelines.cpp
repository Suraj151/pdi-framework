/****************************** File Lines Tests ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

What a search through a file finds, where, and what it costs: the shell's
history, the line lookups and every command that reads a file by line rest on
it.

Author          : Suraj I.
created Date    : 5th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <interface/pdi/impl/modules/storage/TmpFsFileSystemInterfaceImpl.h>
#include <interface/pdi/impl/modules/storage/FileLines.h>
#include <pditest.h>

namespace
{

/**
 * A tmpfs that counts the reads made through it.
 */
class CountingTmpFs : public TmpFsFileSystemInterfaceImpl
{
public:
    int m_reads = 0;
    int readFile(const char *path, uint64_t size, pdiutil::function<bool(char *, uint32_t)> readbackfn,
                 uint64_t offset = 0, const char *readUntilMatchStr = nullptr, bool *didmatchfound = nullptr) override
    {
        m_reads++;
        return TmpFsFileSystemInterfaceImpl::readFile(path, size, readbackfn, offset, readUntilMatchStr, didmatchfound);
    }
};

int find(TmpFsFileSystemInterfaceImpl &fs, const char *text, const char *what, pdiutil::vector<uint32_t> &at, int most = -1, int every = 1,
         int64_t from = 0)
{
    fs.deleteFile("/f");
    fs.createFile("/f", text);
    return FileLines::findInFile(fs, "/f", what, &at, most, every, from, nullptr);
}

bool same(const pdiutil::vector<uint32_t> &got, std::initializer_list<uint32_t> want)
{
    if (got.size() != want.size())
    {
        return false;
    }
    size_t i = 0;
    for (uint32_t w : want)
    {
        if (got[i++] != w)
        {
            return false;
        }
    }
    return true;
}

} // namespace

TEST(filelines, every_match_is_found_at_its_offset)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "a\r\nbb\r\nccc\r\n", "\r\n", at), 3);
    ASSERT_TRUE(same(at, {1, 5, 10}));
}

TEST(filelines, a_search_from_an_offset_finds_only_what_follows_it)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "a\r\nbb\r\nccc\r\n", "\r\n", at, -1, 1, 2), 2);
    ASSERT_TRUE(same(at, {5, 10}));
}

TEST(filelines, a_cap_stops_the_search_at_that_many)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "a\r\nbb\r\nccc\r\n", "\r\n", at, 2), 2);
    ASSERT_TRUE(same(at, {1, 5}));
}

TEST(filelines, every_nth_match_is_kept_and_all_are_counted)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "x,x,x,x,x,", ",", at, -1, 2), 5);
    ASSERT_TRUE(same(at, {3, 7}));
}

TEST(filelines, a_search_from_the_end_keeps_the_last_ones)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "x,x,x,x,x,", ",", at, 2, 1, -10), 5);
    ASSERT_TRUE(same(at, {7, 9}));
}

TEST(filelines, a_search_from_the_end_counts_every_nth_from_the_last)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "x,x,x,x,x,", ",", at, 2, 2, -10), 5);
    ASSERT_TRUE(same(at, {7}));
}

TEST(filelines, matches_do_not_overlap)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "aaaaa", "aa", at), 2);
    ASSERT_TRUE(same(at, {0, 2}));
}

TEST(filelines, a_match_across_a_read_boundary_is_found)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::string text(249, 'q');
    text += "\r\n";
    text += pdiutil::string(300, 'z');
    text += "\r\n";
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, text.c_str(), "\r\n", at), 2);
    ASSERT_TRUE(same(at, {249, 551}));
}

TEST(filelines, nothing_to_find_finds_nothing)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_EQ(find(fs, "no line ends here", "\n", at), 0);
    ASSERT_EQ(at.size(), (size_t)0);
    ASSERT_EQ(find(fs, "", "\n", at), 0);
    ASSERT_EQ(at.size(), (size_t)0);
}

TEST(filelines, a_missing_file_is_an_error)
{
    TmpFsFileSystemInterfaceImpl fs;
    pdiutil::vector<uint32_t> at;
    ASSERT_LT(FileLines::findInFile(fs, "/none", "\n", &at, -1, 1, 0, nullptr), 0);
}

TEST(filelines, a_whole_file_is_searched_in_one_read)
{
    CountingTmpFs fs;
    pdiutil::string text;
    for (int i = 0; i < 30; i++)
    {
        text += "line\r\n";
    }
    fs.createFile("/f", text.c_str());
    pdiutil::vector<uint32_t> at;
    fs.m_reads = 0;
    ASSERT_EQ(FileLines::findInFile(fs, "/f", "\r\n", &at, -1, 1, 0, nullptr), 30);
    ASSERT_EQ(at.size(), (size_t)30);
    ASSERT_LE(fs.m_reads, 1);
}
