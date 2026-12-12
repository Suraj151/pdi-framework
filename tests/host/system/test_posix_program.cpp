/************************** POSIX program task tests **************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer called from a task on its own preemptive context, the way
a loaded program calls it, beside the loop: the task keeps its own errno and its
own descriptors, its pid is its own task while others run at once, and many such
tasks making and dropping their records together leave the layer whole.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <StringTerminal.h>
#include <pditest.h>

#include <posix/pdi_posix.h>
#include <posix/PosixContext.h>
#include <service_provider/session/SessionManager.h>

#include <mutex>
#include <vector>

#if defined(ENABLE_POSIX_API) && defined(ENABLE_CONTEXTUAL_EXECUTION)

using pditest::mountedVfs;

namespace
{
    std::mutex s_lock;
    std::vector<pdiutil::task_id_t> s_started;
    int s_done = 0;
    int s_seen[8];

    /**
     * @brief Detaches every terminal a test attached and leaves no caller current.
     */
    struct Scope
    {
        Scope() { reset(); }
        ~Scope() { reset(); }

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
            std::lock_guard<std::mutex> held(s_lock);
            s_done = 0;
            for (int i = 0; i < 8; i++) s_seen[i] = 0;
        }
    };

    /**
     * @brief Records one task's result and counts it done.
     */
    void finish(int slot, int value)
    {
        std::lock_guard<std::mutex> held(s_lock);
        s_seen[slot] = value;
        s_done++;
    }

    int done()
    {
        std::lock_guard<std::mutex> held(s_lock);
        return s_done;
    }

    int seen(int slot)
    {
        std::lock_guard<std::mutex> held(s_lock);
        return s_seen[slot];
    }

    /**
     * @brief Whether every task the test started is gone from the scheduler.
     */
    bool allReaped()
    {
        std::lock_guard<std::mutex> held(s_lock);
        for (pdiutil::task_id_t pid : s_started)
        {
            if (nullptr != __task_scheduler.get_task(pid))
            {
                return false;
            }
        }
        s_started.clear();
        return true;
    }

    /**
     * @brief Starts a task on its own preemptive context.
     */
    pdiutil::task_id_t startPreemptive(CallBackVoidArgFn fn)
    {
        pdiutil::task_id_t pid = __task_scheduler.register_task(fn);
        if (pid < 0 || 0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, pid, TASK_MODE_PREEMPTIVE, 8192))
        {
            return -1;
        }
        std::lock_guard<std::mutex> held(s_lock);
        s_started.push_back(pid);
        return pid;
    }

    /**
     * @brief Passes the loop until count tasks have finished; false at the timeout.
     */
    bool serveUntil(int count)
    {
        uint32_t start = (uint32_t)__i_dvc_ctrl.millis_now();
        while ((uint32_t)__i_dvc_ctrl.millis_now() - start < 10000)
        {
            if (done() >= count && allReaped())
            {
                return true;
            }
            __task_scheduler.run();
            __i_cooperative_scheduler.run();
            __i_dvc_ctrl.wait(1);
        }
        return false;
    }
}

TEST(posix_program, a_task_on_its_own_context_keeps_its_own_errno_and_descriptors)
{
    Scope scope;
    mountedVfs();
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    pditest::StringTerminal term;
    session_t *s = SessionManager::attach(&term);
    s->m_loginAt = 4101;
    SessionManager::setCurrent(s);

    pdi_errno = 0;
    int mine = pdi_open("/pxp-loop.txt", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    ASSERT_TRUE(mine >= 3);

    ASSERT_TRUE(startPreemptive([]() {
        pdi_open("/no/such/pxp", O_RDONLY);
        int err = pdi_errno;
        int fd = pdi_open("/pxp-task.txt", O_CREAT | O_WRONLY | O_TRUNC, 0644);
        finish(0, err);
        finish(1, fd);
    }) >= 0);
    ASSERT_TRUE(serveUntil(2));

    ASSERT_EQ(seen(0), ENOENT);
    ASSERT_EQ(pdi_errno, 0);
    ASSERT_TRUE(seen(1) >= 3);
    ASSERT_EQ(seen(1), mine);
    ASSERT_EQ(pdi_close(mine), 0);
    ASSERT_EQ(pdi_close(mine), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    pdi_unlink("/pxp-loop.txt");
    pdi_unlink("/pxp-task.txt");
}

TEST(posix_program, each_task_on_its_own_context_is_its_own_pid_while_others_run_at_once)
{
    Scope scope;
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    pdiutil::task_id_t ids[4];
    for (int i = 0; i < 4; i++)
    {
        ids[i] = startPreemptive([i]() {
            pdiutil::task_id_t self = __task_scheduler.runningContextTaskId();
            int wrong = 0;
            for (int n = 0; n < 2000; n++)
            {
                if (pdi_getpid() != (pdi_pid_t)self) wrong++;
            }
            finish(i, wrong);
        });
        ASSERT_TRUE(ids[i] >= 0);
    }
    ASSERT_TRUE(serveUntil(4));
    for (int i = 0; i < 4; i++)
    {
        ASSERT_EQ(seen(i), 0);
    }
}

TEST(posix_program, many_tasks_making_and_dropping_their_records_at_once_leave_the_layer_whole)
{
    Scope scope;
    mountedVfs();
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    uint16_t before = posixContextCount();
    for (int i = 0; i < 6; i++)
    {
        ASSERT_TRUE(startPreemptive([i]() {
            int bad = 0;
            for (int n = 0; n < 40; n++)
            {
                int fd = pdi_open("/pxp-many.txt", O_CREAT | O_WRONLY, 0644);
                if (fd < 0 && (EMFILE == pdi_errno || ENFILE == pdi_errno))
                {
                    __i_dvc_ctrl.wait(1);
                    n--;
                    continue;
                }
                if (fd < 3 || 0 != pdi_close(fd)) bad++;
            }
            finish(i, bad);
        }) >= 0);
    }
    ASSERT_TRUE(serveUntil(6));
    for (int i = 0; i < 6; i++)
    {
        ASSERT_EQ(seen(i), 0);
    }
    uint32_t start = (uint32_t)__i_dvc_ctrl.millis_now();
    while ((uint32_t)__i_dvc_ctrl.millis_now() - start < 3000 && posixContextCount() > before + 1)
    {
        __task_scheduler.run();
        __i_dvc_ctrl.wait(1);
        pdi_errno = 0;
    }
    ASSERT_TRUE(posixContextCount() <= before + 1);
    pdi_unlink("/pxp-many.txt");
}

#endif
