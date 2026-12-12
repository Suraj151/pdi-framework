/****************************** Error Text Tests ******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 5th Nov 2026
******************************************************************************/

#include <pditest.h>
#include <utility/ErrorText.h>

TEST(errortext, names_the_codes_a_file_command_meets)
{
    ASSERT_STREQ(ErrorToText(PDI_ERR_EXISTS), "File exists");
    ASSERT_STREQ(ErrorToText(PDI_ERR_PERM), "Permission denied");
    ASSERT_STREQ(ErrorToText(PDI_ERR_NOT_FOUND), "Not found");
    ASSERT_STREQ(ErrorToText(PDI_ERR_NO_SPACE), "No space left on device");
    ASSERT_STREQ(ErrorToText(STORAGE_ERROR_NOT_A_FILE), "Is a directory");
    ASSERT_STREQ(ErrorToText(STORAGE_ERROR_NOT_A_DIRECTORY), "Not a directory");
    ASSERT_STREQ(ErrorToText(STORAGE_ERROR_NOT_EMPTY), "Directory not empty");
    ASSERT_STREQ(ErrorToText(STORAGE_ERROR_NO_ENTRY), "No such file or directory");
    ASSERT_STREQ(ErrorToText(STORAGE_ERROR_NAME_TOO_LONG), "File name too long");
    ASSERT_STREQ(ErrorToText(STORAGE_ERROR_READ_ONLY), "Read-only file system");
}

TEST(errortext, names_the_littlefs_and_fat_codes_the_same_way)
{
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LFS(-2)), "No such file or directory");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LFS(-21)), "Is a directory");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LFS(-39)), "Directory not empty");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LFS(-28)), "No space left on device");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_FAT(4)), "No such file or directory");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_FAT(8)), "File exists");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_FAT(10)), "Write protected");
}

TEST(errortext, a_code_without_words_gives_none)
{
    ASSERT_TRUE(nullptr == ErrorToText(PDI_OK));
    ASSERT_TRUE(nullptr == ErrorToText(1));
    ASSERT_TRUE(nullptr == ErrorToText(-32768));
    ASSERT_TRUE(nullptr == ErrorToText(INT32_MIN));
}

TEST(errortext, every_lwip_code_keeps_its_own_value_and_has_a_framework_equivalent)
{
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-1)), (int)PDI_ERR_NO_MEM);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-2)), (int)PDI_ERR_NO_MEM);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-3)), (int)PDI_ERR_TIMEOUT);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-4)), (int)NET_ERROR_UNREACHABLE);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-5)), (int)NET_ERROR_IN_PROGRESS);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-6)), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-7)), (int)PDI_ERR_AGAIN);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-8)), (int)NET_ERROR_ADDR_IN_USE);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-9)), (int)NET_ERROR_ALREADY);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-10)), (int)NET_ERROR_ALREADY_CONNECTED);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-11)), (int)NET_ERROR_NOT_CONNECTED);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-12)), (int)PDI_ERR_IO);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-13)), (int)NET_ERROR_ABORTED);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-14)), (int)NET_ERROR_RESET);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-15)), (int)PDI_ERR_CLOSED);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-16)), (int)PDI_ERR_INVALID_ARG);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_FROM_LWIP(-200)), (int)PDI_ERR_FAILURE);
    ASSERT_EQ((int)PDI_ERR_FROM_LWIP(-14) - (int)PDI_ERRBASE_NET_LWIP, -14);
}

TEST(errortext, a_framework_code_is_its_own_equivalent_and_success_is_ok)
{
    ASSERT_EQ((int)ErrorEquivalent(PDI_OK), (int)PDI_OK);
    ASSERT_EQ((int)ErrorEquivalent(5), (int)PDI_OK);
    ASSERT_EQ((int)ErrorEquivalent(PDI_ERR_AGAIN), (int)PDI_ERR_AGAIN);
    ASSERT_EQ((int)ErrorEquivalent(NET_ERROR_RESET), (int)NET_ERROR_RESET);
    ASSERT_EQ((int)ErrorEquivalent(STORAGE_ERROR_NOT_EMPTY), (int)STORAGE_ERROR_NOT_EMPTY);
}

TEST(errortext, names_the_lwip_codes_carried_through)
{
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LWIP(-14)), "Connection reset");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LWIP(-13)), "Connection aborted");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LWIP(-15)), "Connection closed");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LWIP(-4)), "No route to host");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LWIP(-8)), "Address in use");
    ASSERT_STREQ(ErrorToText(PDI_ERR_FROM_LWIP(-3)), "Timed out");
}
