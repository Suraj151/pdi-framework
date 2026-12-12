/****************************** POSIX errno tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's error number: every framework code standing for the
error number a POSIX caller expects, the text naming the failure the framework
reported, each caller keeping its own number, and a caller whose owner is gone
having its record freed.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include <StringTerminal.h>
#include <pditest.h>

#include <posix/pdi_posix.h>
#include <posix/PosixContext.h>
#include <service_provider/session/SessionManager.h>

#include <string.h>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_CMD_SERVICE)

namespace
{
    /**
     * @brief Detach every terminal a test attached, so no session outlives it.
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
}

TEST(posix_errno, every_framework_code_stands_for_the_error_number_a_posix_caller_expects)
{
    ASSERT_EQ(pdi_err_to_errno(PDI_OK), 0);
    ASSERT_EQ(pdi_err_to_errno(5), 0);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_NO_MEM), ENOMEM);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_INVALID_ARG), EINVAL);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_PERM), EACCES);
    ASSERT_EQ(pdi_err_to_errno(CMD_ERROR_PERM), EPERM);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_AGAIN), EAGAIN);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_EXISTS), EEXIST);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_NOT_SUPPORTED), ENOTSUP);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NO_ENTRY), ENOENT);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NO_PARENT), ENOENT);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NOT_EMPTY), ENOTEMPTY);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NAME_TOO_LONG), ENAMETOOLONG);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NODE_LIMIT), EMFILE);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_READ_ONLY), EROFS);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NOT_A_FILE), EISDIR);
    ASSERT_EQ(pdi_err_to_errno(STORAGE_ERROR_NOT_A_DIRECTORY), ENOTDIR);

    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LFS(-2)), ENOENT);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LFS(-39)), ENOTEMPTY);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LFS(-36)), ENAMETOOLONG);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LFS(-84)), EIO);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_FAT(4)), ENOENT);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_FAT(10)), EROFS);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_FAT(18)), EMFILE);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-1)), ENOMEM);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-14)), ECONNRESET);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-13)), ECONNABORTED);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-9)), EALREADY);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-15)), ECONNRESET);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-12)), EIO);
    ASSERT_EQ(pdi_err_to_errno(PDI_ERR_FROM_LWIP(-3)), ETIMEDOUT);

    ASSERT_EQ(pdi_err_to_errno(HTTP_ERROR_BODY_INCOMPLETE), EIO);
    ASSERT_EQ(pdi_err_to_errno(-32000), EIO);
}

TEST(posix_errno, a_failed_call_answers_minus_one_and_its_text_names_the_failure_in_full)
{
    SessionScope scope;

    ASSERT_EQ(pdi_set_error(STORAGE_ERROR_NO_PARENT), -1);
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_STREQ(pdi_strerror(ENOENT), "No such directory");

    ASSERT_EQ(pdi_set_error(STORAGE_ERROR_NO_ENTRY), -1);
    ASSERT_STREQ(pdi_strerror(ENOENT), "No such file or directory");
    ASSERT_STREQ(pdi_strerror(EEXIST), "File exists");

    ASSERT_STREQ(pdi_strerror(EAGAIN), POSIX_TEXT_EAGAIN);
    ASSERT_STREQ(pdi_strerror(EBADF), POSIX_TEXT_EBADF);
    ASSERT_STREQ(pdi_strerror(32000), POSIX_UNKNOWN_ERROR_TEXT);

    pdi_errno = 0;
    ASSERT_EQ(pdi_errno, 0);
}

TEST(posix_errno, an_error_text_is_copied_whole_or_refused_as_too_long_and_always_ended)
{
    SessionScope scope;
    const char *text = "File exists";
    char exact[12];
    char short_by_one[11];

    memset(exact, 'x', sizeof(exact));
    ASSERT_EQ(pdi_strerror_r(EEXIST, exact, sizeof(exact)), 0);
    ASSERT_STREQ(exact, text);

    memset(short_by_one, 'x', sizeof(short_by_one));
    ASSERT_EQ(pdi_strerror_r(EEXIST, short_by_one, sizeof(short_by_one)), ERANGE);
    ASSERT_EQ(short_by_one[sizeof(short_by_one) - 1], '\0');
    ASSERT_EQ(0, strncmp(short_by_one, text, sizeof(short_by_one) - 1));

    ASSERT_EQ(pdi_strerror_r(EEXIST, nullptr, 10), ERANGE);
    ASSERT_EQ(pdi_strerror_r(EEXIST, exact, 0), ERANGE);
}

TEST(posix_errno, each_session_keeps_its_own_error_number)
{
    SessionScope scope;
    pditest::StringTerminal one;
    pditest::StringTerminal two;
    session_t *a = SessionManager::attach(&one);
    session_t *b = SessionManager::attach(&two);
    ASSERT_TRUE(nullptr != a && nullptr != b);

    SessionManager::setCurrent(a);
    pdi_set_error(PDI_ERR_EXISTS);
    SessionManager::setCurrent(b);
    pdi_set_error(STORAGE_ERROR_NO_ENTRY);

    SessionManager::setCurrent(a);
    ASSERT_EQ(pdi_errno, EEXIST);
    SessionManager::setCurrent(b);
    ASSERT_EQ(pdi_errno, ENOENT);
    SessionManager::setCurrent(nullptr);
    pdi_set_error(PDI_ERR_NO_MEM);
    ASSERT_EQ(pdi_errno, ENOMEM);
    SessionManager::setCurrent(a);
    ASSERT_EQ(pdi_errno, EEXIST);
}

TEST(posix_errno, a_record_is_freed_once_its_session_ends_or_logs_in_again)
{
    SessionScope scope;
    pditest::StringTerminal one;
    pditest::StringTerminal two;
    session_t *a = SessionManager::attach(&one);
    session_t *b = SessionManager::attach(&two);

    SessionManager::setCurrent(a);
    pdi_set_error(PDI_ERR_EXISTS);
    SessionManager::setCurrent(b);
    pdi_set_error(PDI_ERR_EXISTS);
    uint16_t both = posixContextCount();

    SessionManager::detach(&one);
    b->m_loginAt += 1000;
    SessionManager::setCurrent(b);
    ASSERT_EQ(pdi_errno, 0);
    uint16_t after = posixContextCount();

    ASSERT_EQ(after, (uint16_t)(both - 1));
}

TEST(posix_errno, a_caller_the_heap_cannot_give_a_record_still_reads_and_sets_an_error_number)
{
    SessionScope scope;
    pditest::StringTerminal fresh;
    session_t *s = SessionManager::attach(&fresh);
    SessionManager::setCurrent(s);
    s->m_loginAt = 424242;

    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(8);
    int failed = pdi_set_error(PDI_ERR_EXISTS);
    int seen = pdi_errno;
    const char *text = pdi_strerror(EEXIST);
    __i_dvc_ctrl.capMaxFreeBlock(0);

    ASSERT_EQ(failed, -1);
    ASSERT_EQ(seen, EEXIST);
    ASSERT_TRUE(nullptr != text);
}

#endif
