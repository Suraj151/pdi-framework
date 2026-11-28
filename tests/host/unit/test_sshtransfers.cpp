/**************************** SSH Transfer Limit Tests ************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

A device runs at most SSH_MAX_TRANSFERS sftp sessions at once. These count the
sessions that hold one: only a live session with the sftp subsystem open counts,
and never the session that is asking for one.

Author          : Suraj I.
created Date    : 24th Nov 2026
******************************************************************************/

#include <pditest.h>
#include <config/Config.h>

#ifdef ENABLE_SSH_SERVICE

#include <service_provider/shell/ssh/SSHServiceUtil.h>
#include <utility/SafeAlloc.h>

using namespace LWSSH;

namespace
{
    LWSSHSession *sessionRunning(const char *subsystem)
    {
        LWSSHSession *session = pdiutil::safe_new<LWSSHSession>(static_cast<iClientInterface *>(nullptr));
        session->m_state = LWSSHSession::SESSION_STATE_SESSION_ESTABLISHED;
        session->current_channel.subsystem_req.subsystem = subsystem;
        return session;
    }
}

TEST(sshtransfers, no_session_running_sftp_counts_none)
{
    LWSSHSession *shell = sessionRunning("");
    LWSSHSession *pool[3] = {shell, nullptr, nullptr};

    ASSERT_EQ(count_sftp_sessions(pool, 3, nullptr), (uint8_t)0);

    pdiutil::safe_delete(shell);
}

TEST(sshtransfers, a_live_sftp_session_counts_and_the_asking_session_does_not)
{
    LWSSHSession *first = sessionRunning("sftp");
    LWSSHSession *asking = sessionRunning("sftp");
    LWSSHSession *pool[2] = {first, asking};

    ASSERT_EQ(count_sftp_sessions(pool, 2, asking), (uint8_t)1);
    ASSERT_EQ(count_sftp_sessions(pool, 2, nullptr), (uint8_t)2);

    pdiutil::safe_delete(first);
    pdiutil::safe_delete(asking);
}

TEST(sshtransfers, a_closing_sftp_session_no_longer_counts)
{
    LWSSHSession *ending = sessionRunning("sftp");
    ending->m_state = LWSSHSession::SESSION_STATE_SESSION_CLOSE;
    LWSSHSession *pool[1] = {ending};

    ASSERT_EQ(count_sftp_sessions(pool, 1, nullptr), (uint8_t)0);

    pdiutil::safe_delete(ending);
}

TEST(sshtransfers, shells_and_other_subsystems_do_not_count)
{
    LWSSHSession *shell = sessionRunning("");
    LWSSHSession *other = sessionRunning("netconf");
    LWSSHSession *sftp = sessionRunning("sftp");
    LWSSHSession *pool[4] = {shell, nullptr, other, sftp};

    ASSERT_EQ(count_sftp_sessions(pool, 4, nullptr), (uint8_t)1);

    pdiutil::safe_delete(shell);
    pdiutil::safe_delete(other);
    pdiutil::safe_delete(sftp);
}

TEST(sshtransfers, the_default_limit_lets_every_session_run_a_transfer)
{
    ASSERT_LE((uint32_t)SSH_MAX_TRANSFERS, (uint32_t)SSH_MAX_SESSIONS);
    ASSERT_GE((uint32_t)SSH_MAX_TRANSFERS, (uint32_t)1);
}

#endif
