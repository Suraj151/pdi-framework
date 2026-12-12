/************************* Task terminal tests **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the terminal a task prints to: a task keeps printing to the terminal it
was started from while the loop serves another; when that session ends the task
is sent the hang-up signal and reaped, and nothing it writes reaches the
terminal any more; a terminal its transport has let go of stays alive, silent,
for as long as a task still holds it and is freed when the last one ends; and
the loop itself still prints to whichever terminal it was given.

Author          : Suraj I.
created Date    : 10th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <PdiStack.h>
#include <pditest.h>
#include <StringTerminal.h>
#include <service_provider/session/SessionManager.h>
#include <service_provider/ServiceProvider.h>
#include <utility/TaskScheduler.h>

#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <string>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

namespace
{
    std::atomic<int> s_go(0);
    std::atomic<int> s_ack(0);
    std::mutex s_ack_lock;
    std::atomic<bool> s_stop(false);
    std::atomic<bool> s_freed(false);
    std::atomic<int> s_written(0);

    /**
     * @brief A terminal a transport owns, telling the test when it is freed.
     */
    class OwnedTerminal : public pditest::StringTerminal
    {
    public:
        ~OwnedTerminal() { s_freed = true; }
    };

    void reset()
    {
        __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
        PdiStack.initLocks();
        __task_scheduler.setIdentityHook(SessionManager::fillIdentity);
        SessionManager::setCurrent(nullptr);
        s_go = 0;
        s_ack = 0;
        s_stop = false;
        s_freed = false;
        s_written = 0;
    }

    void pause(int ms)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    }

    /**
     * @brief One pass of the loop's scheduling.
     */
    void pass()
    {
        __task_scheduler.run();
        __i_cooperative_scheduler.run();
    }

    /**
     * @brief Passes the loop until the task is gone or the time is up.
     */
    bool reapedWithin(pdiutil::task_id_t pid, int ms)
    {
        for (int i = 0; i < ms; i++)
        {
            pass();
            task_t *t = __task_scheduler.get_task(pid);
            if (nullptr == t || TASK_STATE_ZOMBIE == t->m_state || nullptr == t->m_task_exec)
            {
                return true;
            }
            pause(1);
        }
        return false;
    }

    pdiutil::task_id_t start(CallBackVoidArgFn fn)
    {
        pdiutil::task_id_t pid = __task_scheduler.register_task(fn);
        if (pid < 0 || 0 != __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, pid, TASK_MODE_PREEMPTIVE, 4096))
        {
            return -1;
        }
        return pid;
    }

    /**
     * @brief Waits for the task to answer the given step.
     */
    bool acked(int step)
    {
        for (int i = 0; i < 2000; i++)
        {
            {
                std::lock_guard<std::mutex> held(s_ack_lock);
                if (s_ack.load() >= step) return true;
            }
            pause(1);
        }
        std::lock_guard<std::mutex> held(s_ack_lock);
        return s_ack.load() >= step;
    }

    /**
     * @brief Asks the task for the given step, under the lock the task
     *        reads it with.
     */
    void go(int step)
    {
        std::lock_guard<std::mutex> held(s_ack_lock);
        s_go = step;
    }

    /**
     * @brief Waits, without yielding to the scheduler, until the test asks
     *        for the given step.
     */
    void waitGo(int step)
    {
        for (;;)
        {
            {
                std::lock_guard<std::mutex> held(s_ack_lock);
                if (s_go.load() >= step) return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    /**
     * @brief A task that prints one numbered line through the framework's terminal
     *        each time the test asks, yielding while it waits.
     */
    void printer()
    {
        int done = 0;
        while (!s_stop.load())
        {
            int step = s_go.load();
            if (step > done)
            {
                done = step;
                iTerminalInterface *out = ServiceProvider::getTerminal();
                if (nullptr != out)
                {
                    std::string line = "task line " + std::to_string(step);
                    s_written += out->write((const uint8_t *)line.c_str(), (uint32_t)line.size());
                }
                {
                    std::lock_guard<std::mutex> held(s_ack_lock);
                    s_ack = step;
                }
            }
            __i_preemptive_scheduler.yield();
        }
    }

    bool saw(const pditest::StringTerminal &t, const char *text)
    {
        return t.captured().find(text) != std::string::npos;
    }
}

TEST(taskterminal, a_task_keeps_printing_to_the_terminal_it_was_started_from_while_the_loop_serves_another)
{
    reset();
    iTerminalInterface *shell = ServiceProvider::getTerminal();
    pditest::StringTerminal a, b;

    ASSERT_TRUE(nullptr != SessionManager::attach(&a));
    ServiceProvider::setTerminal(&a);
    pdiutil::task_id_t pid = start([]() { printer(); });
    ASSERT_TRUE(pid >= 0);

    ASSERT_TRUE(nullptr != SessionManager::attach(&b));
    ServiceProvider::setTerminal(&b);
    ASSERT_TRUE(ServiceProvider::getTerminal() == &b);

    s_go = 1;
    ASSERT_TRUE(acked(1));
    s_go = 2;
    ASSERT_TRUE(acked(2));

    ASSERT_TRUE(saw(a, "task line 1"));
    ASSERT_TRUE(saw(a, "task line 2"));
    ASSERT_FALSE(saw(b, "task line"));
    ASSERT_TRUE(b.captured().empty());

    s_stop = true;
    ASSERT_TRUE(reapedWithin(pid, 1000));
    SessionManager::detach(&a);
    SessionManager::detach(&b);
    SessionManager::setCurrent(nullptr);
    ServiceProvider::setTerminal(shell);
}

TEST(taskterminal, the_end_of_its_session_hangs_the_task_up_and_nothing_more_reaches_the_terminal)
{
    reset();
    iTerminalInterface *shell = ServiceProvider::getTerminal();
    pditest::StringTerminal a;

    ASSERT_TRUE(nullptr != SessionManager::attach(&a));
    ServiceProvider::setTerminal(&a);
    pdiutil::task_id_t pid = start([]() { printer(); });
    ASSERT_TRUE(pid >= 0);
    SessionManager::setCurrent(nullptr);

    s_go = 1;
    ASSERT_TRUE(acked(1));
    ASSERT_TRUE(saw(a, "task line 1"));
    size_t before = a.captured().size();

    SessionManager::detach(&a);
    task_t *t = __task_scheduler.get_task(pid);
    ASSERT_TRUE(nullptr != t);
    ASSERT_EQ((int)t->m_pending_sig, (int)SIG_HUP);
    ASSERT_TRUE(ServiceProvider::getTerminal() != &a);

    s_go = 2;
    ASSERT_TRUE(acked(2));
    ASSERT_EQ(a.captured().size(), before);
    ASSERT_FALSE(saw(a, "task line 2"));

    ASSERT_TRUE(reapedWithin(pid, 1000));
    for (int i = 0; i < 50; i++)
    {
        pass();
        pause(1);
    }
    ASSERT_EQ(a.captured().size(), before);
    s_stop = true;
    ServiceProvider::setTerminal(shell);
}

TEST(taskterminal, the_end_of_a_session_silences_but_does_not_hang_up_system_work_started_from_it)
{
    reset();
    iTerminalInterface *shell = ServiceProvider::getTerminal();
    pditest::StringTerminal a;

    ASSERT_TRUE(nullptr != SessionManager::attach(&a));
    ServiceProvider::setTerminal(&a);
    pdiutil::task_id_t pid = start([]() { printer(); });
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(__task_scheduler.setTaskSystem(pid));
    SessionManager::setCurrent(nullptr);

    s_go = 1;
    ASSERT_TRUE(acked(1));
    ASSERT_TRUE(saw(a, "task line 1"));
    size_t before = a.captured().size();

    SessionManager::detach(&a);
    task_t record;
    ASSERT_TRUE(__task_scheduler.copyTask(pid, record));
    ASSERT_EQ((int)record.m_pending_sig, (int)SIG_NONE);

    s_go = 2;
    ASSERT_TRUE(acked(2));
    ASSERT_EQ(a.captured().size(), before);
    for (int i = 0; i < 50; i++)
    {
        pass();
        pause(1);
    }
    ASSERT_TRUE(__task_scheduler.copyTask(pid, record));
    ASSERT_TRUE(TASK_STATE_ZOMBIE != record.m_state);

    s_stop = true;
    ASSERT_TRUE(reapedWithin(pid, 1000));
    ServiceProvider::setTerminal(shell);
}

TEST(taskterminal, a_terminal_its_transport_let_go_of_stays_alive_and_silent_until_the_last_task_holding_it_ends)
{
    reset();
    iTerminalInterface *shell = ServiceProvider::getTerminal();
    OwnedTerminal *owned = pdiutil::safe_new<OwnedTerminal>();
    ASSERT_TRUE(nullptr != owned);
    pditest::StringTerminal *view = owned;
    static std::atomic<iTerminalInterface *> s_kept(nullptr);
    s_kept = nullptr;

    ASSERT_TRUE(nullptr != SessionManager::attach(owned));
    ServiceProvider::setTerminal(owned);
    pdiutil::task_id_t pid = start([]() {
        iTerminalInterface *kept = ServiceProvider::getTerminal();
        s_kept = kept;
        kept->write((const uint8_t *)"before", 6);
        {
            std::lock_guard<std::mutex> held(s_ack_lock);
            s_ack = 1;
        }
        while (s_go.load() < 1)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        iTerminalInterface *now = ServiceProvider::getTerminal();
        s_written = now->write((const uint8_t *)"through the framework", 21);
        kept->write((const uint8_t *)"through a kept pointer", 22);
        {
            std::lock_guard<std::mutex> held(s_ack_lock);
            s_ack = 2;
        }
        for (;;)
        {
            __i_preemptive_scheduler.yield();
        }
    });
    ASSERT_TRUE(pid >= 0);
    SessionManager::setCurrent(nullptr);
    ASSERT_TRUE(acked(1));
    ASSERT_TRUE(s_kept.load() == owned);
    ASSERT_TRUE(saw(*view, "before"));

    SessionManager::detach(owned);
    owned->disconnect();
    iTerminalInterface::releaseTerminal(owned);
    ASSERT_TRUE(nullptr == owned);
    ASSERT_FALSE(s_freed.load());

    s_go = 1;
    ASSERT_TRUE(acked(2));
    ASSERT_FALSE(s_freed.load());
    ASSERT_FALSE(saw(*view, "through the framework"));
    ASSERT_TRUE(saw(*view, "through a kept pointer"));
    ASSERT_EQ(s_written.load(), 21);

    ASSERT_TRUE(reapedWithin(pid, 1000));
    for (int i = 0; i < 1000 && !s_freed.load(); i++)
    {
        pass();
        pause(1);
    }
    ASSERT_TRUE(s_freed.load());
    ServiceProvider::setTerminal(shell);
}

TEST(taskterminal, a_task_hung_up_between_two_yields_keeps_its_entry_and_terminal_until_its_thread_has_ended)
{
    reset();
    iTerminalInterface *shell = ServiceProvider::getTerminal();
    OwnedTerminal *owned = pdiutil::safe_new<OwnedTerminal>();
    ASSERT_TRUE(nullptr != owned);
    pditest::StringTerminal *view = owned;
    static std::atomic<iTerminalInterface *> s_kept(nullptr);
    s_kept = nullptr;

    ASSERT_TRUE(nullptr != SessionManager::attach(owned));
    ServiceProvider::setTerminal(owned);
    pdiutil::task_id_t pid = start([]() {
        iTerminalInterface *kept = ServiceProvider::getTerminal();
        s_kept = kept;
        kept->write((const uint8_t *)"before", 6);
        {
            std::lock_guard<std::mutex> held(s_ack_lock);
            s_ack = 1;
        }
        waitGo(1);
        s_written = (int)kept->write((const uint8_t *)"after its end", 13);
        {
            std::lock_guard<std::mutex> held(s_ack_lock);
            s_ack = 2;
        }
        waitGo(2);
        for (;;)
        {
            __i_preemptive_scheduler.yield();
        }
    });
    ASSERT_TRUE(pid >= 0);
    SessionManager::setCurrent(nullptr);
    ASSERT_TRUE(acked(1));
    ASSERT_TRUE(s_kept.load() == owned);
    ASSERT_TRUE(saw(*view, "before"));

    SessionManager::detach(owned);
    owned->disconnect();
    iTerminalInterface::releaseTerminal(owned);
    ASSERT_TRUE(nullptr == owned);
    ASSERT_FALSE(s_freed.load());

    ASSERT_FALSE(reapedWithin(pid, 50));
    bool freed_while_running = s_freed.load();

    go(1);
    ASSERT_TRUE(acked(2));
    ASSERT_FALSE(freed_while_running);
    ASSERT_FALSE(s_freed.load());
    ASSERT_TRUE(saw(*view, "after its end"));
    ASSERT_EQ(s_written.load(), 13);
    go(2);

    ASSERT_TRUE(reapedWithin(pid, 1000));
    for (int i = 0; i < 1000 && !s_freed.load(); i++)
    {
        pass();
        pause(1);
    }
    ASSERT_TRUE(s_freed.load());
    ServiceProvider::setTerminal(shell);
}

TEST(taskterminal, the_loop_prints_to_the_terminal_it_was_given_and_a_terminal_no_task_holds_is_freed_by_its_owner)
{
    reset();
    iTerminalInterface *shell = ServiceProvider::getTerminal();
    pditest::StringTerminal a, b;

    ServiceProvider::setTerminal(&a);
    ASSERT_TRUE(ServiceProvider::getTerminal() == &a);
    static std::atomic<iTerminalInterface *> s_seen(nullptr);
    s_seen = nullptr;
    pdiutil::task_id_t inl = __task_scheduler.setTimeout([]() { s_seen = ServiceProvider::getTerminal(); }, 0, __i_dvc_ctrl.millis_now());
    ASSERT_TRUE(inl >= 0);
    ServiceProvider::setTerminal(&b);
    for (int i = 0; i < 200 && nullptr == s_seen.load(); i++)
    {
        pass();
        pause(1);
    }
    ASSERT_TRUE(s_seen.load() == &b);
    ASSERT_FALSE(b.isHungUp());

    OwnedTerminal *owned = pdiutil::safe_new<OwnedTerminal>();
    ASSERT_TRUE(nullptr != owned);
    iTerminalInterface::releaseTerminal(owned);
    ASSERT_TRUE(nullptr == owned);
    ASSERT_TRUE(s_freed.load());
    ServiceProvider::setTerminal(shell);
}

#endif
