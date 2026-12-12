/************************** Service start race tests ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers one service started, stopped and restarted from several contexts at
once: tasks beside the loop and the loop itself starting it run its init once
and leave it active, stopping it run its teardown once and leave it inactive,
and restarting it never runs two inits or two teardowns over each other. A
service whose own init stops it again on the same context does not wait on
itself. A service's own teardown runs once per stop of a running service,
before the common cleanup, and never over an init.

Author          : Suraj I.
created Date    : 10th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <pditest.h>
#include <service_provider/ServiceProvider.h>
#include <utility/TaskScheduler.h>

#include <atomic>
#include <thread>
#include <chrono>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

namespace
{
    std::atomic<int> s_inits(0);
    std::atomic<int> s_resets(0);
    std::atomic<int> s_inside(0);
    std::atomic<int> s_overlap(0);
    std::atomic<int> s_ready(0);
    std::atomic<int> s_finished(0);
    std::atomic<bool> s_go(false);
    std::atomic<int> s_teardowns(0);
    std::atomic<int> s_down_teardowns(0);
    std::atomic<int> s_role(0);

    /**
     * @brief Marks a context entering init or teardown, and counts any found already inside.
     */
    void enter()
    {
        if (s_inside.fetch_add(1) > 0)
        {
            s_overlap++;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        s_inside--;
    }

    /**
     * @brief A service counting its inits and teardowns, each lingering so contexts overlap.
     */
    struct StartRaceService : public ServiceProvider
    {
        StartRaceService() : ServiceProvider(SERVICE_DATABASE, "StartRace"), m_stop_in_init(false) {}

        pdi_err_t initService(void *arg = nullptr) override
        {
            s_inits++;
            enter();
            if (m_stop_in_init)
            {
                m_stop_in_init = false;
                serviceSetTimeout([]() {}, 100000, __i_dvc_ctrl.millis_now());
                stopService();
            }
            return PDI_OK;
        }

        void resetServiceState() override
        {
            s_resets++;
            enter();
        }

        bool m_stop_in_init;
    };

    StartRaceService *s_svc = nullptr;

    /**
     * @brief A service releasing what its init took in a teardown of its own, the way the networked services do.
     */
    struct TeardownRaceService : public ServiceProvider
    {
        TeardownRaceService() : ServiceProvider(SERVICE_DATABASE, "TeardownRace"), m_tasks_at_teardown(-1), m_state_at_teardown(SERVICE_STATE_BOOT) {}

        pdi_err_t initService(void *arg = nullptr) override
        {
            s_inits++;
            enter();
            return PDI_OK;
        }

        pdi_err_t deinitService() override
        {
            teardown();
            return PDI_OK;
        }

        void teardown()
        {
            service_state_t state = getServiceState();
            if (SERVICE_STATE_BOOT == state || SERVICE_STATE_INACTIVE == state)
            {
                s_down_teardowns++;
            }
            m_tasks_at_teardown = getServiceTaskCount();
            m_state_at_teardown = state;
            s_teardowns++;
            enter();
        }

        int m_tasks_at_teardown;
        service_state_t m_state_at_teardown;
    };

    TeardownRaceService *s_teardown_svc = nullptr;

    /**
     * @brief Lends the probe the slot and a quiet terminal, giving both back after.
     */
    struct Borrowed
    {
        Borrowed() : m_saved(ServiceProvider::getService(SERVICE_DATABASE)), m_terminal(ServiceProvider::getTerminal())
        {
            ServiceProvider::setTerminal(nullptr);
        }
        ~Borrowed()
        {
            ServiceProvider::m_services[SERVICE_DATABASE] = m_saved;
            ServiceProvider::setTerminal(m_terminal);
            __task_scheduler.remove_expired_tasks();
        }
        ServiceProvider *m_saved;
        iTerminalInterface *m_terminal;
    };

    void reset()
    {
        __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
        s_inits = 0;
        s_resets = 0;
        s_inside = 0;
        s_overlap = 0;
        s_ready = 0;
        s_finished = 0;
        s_go = false;
        s_teardowns = 0;
        s_down_teardowns = 0;
        s_role = 0;
    }

    /**
     * @brief Passes the loop until the task is gone or the time is up.
     */
    bool reapedWithin(pdiutil::task_id_t pid, int ms)
    {
        for (int i = 0; i < ms; i++)
        {
            __task_scheduler.run();
            task_t *t = __task_scheduler.get_task(pid);
            if (nullptr == t || TASK_STATE_ZOMBIE == t->m_state || nullptr == t->m_task_exec)
            {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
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
     * @brief Runs the action on several tasks and the loop released together, and waits for all of them.
     */
    bool together(CallBackVoidArgFn fn, void (*loop_action)())
    {
        const int tasks = 4;
        pdiutil::task_id_t pids[tasks];
        s_ready = 0;
        s_finished = 0;
        s_go = false;
        for (int i = 0; i < tasks; i++)
        {
            pids[i] = start(fn);
            if (pids[i] < 0)
            {
                return false;
            }
        }
        uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
        while (s_ready.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
        {
            __task_scheduler.run();
            std::this_thread::yield();
        }
        s_go = true;
        loop_action();
        while (s_finished.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
        {
            __task_scheduler.run();
            std::this_thread::yield();
        }
        bool all = (s_finished.load() == tasks);
        for (int i = 0; i < tasks; i++)
        {
            all = reapedWithin(pids[i], 1000) && all;
        }
        return all;
    }

    void waitForGo()
    {
        s_ready++;
        while (!s_go.load())
        {
            std::this_thread::yield();
        }
    }

    void loopStart() { s_svc->startService(); }
    void loopStop() { s_svc->stopService(); }
    void loopRestart() { s_svc->restartService(); }
    void loopTeardownStop() { s_teardown_svc->stopService(); }
    void loopTeardownRestart() { s_teardown_svc->restartService(); }
}

TEST(servicerace, several_contexts_starting_one_service_at_once_run_its_init_once_and_leave_it_active)
{
    reset();
    Borrowed borrowed;
    StartRaceService svc;
    s_svc = &svc;
    ServiceProvider::initServiceLocks();
    for (int round = 0; round < 20; round++)
    {
        svc.stopService();
        s_inits = 0;
        ASSERT_TRUE(together([]() {
            waitForGo();
            s_svc->startService();
            s_finished++;
        }, loopStart));
        ASSERT_EQ(s_inits.load(), 1);
        ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_ACTIVE);
    }
    ASSERT_EQ(s_overlap.load(), 0);
    svc.stopService();
    s_svc = nullptr;
}

TEST(servicerace, several_contexts_stopping_one_service_at_once_run_its_teardown_once_and_leave_it_inactive)
{
    reset();
    Borrowed borrowed;
    StartRaceService svc;
    s_svc = &svc;
    for (int round = 0; round < 20; round++)
    {
        ASSERT_TRUE(svc.startService());
        s_resets = 0;
        ASSERT_TRUE(together([]() {
            waitForGo();
            s_svc->stopService();
            s_finished++;
        }, loopStop));
        ASSERT_EQ(s_resets.load(), 1);
        ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_INACTIVE);
    }
    ASSERT_EQ(s_overlap.load(), 0);
    s_svc = nullptr;
}

TEST(servicerace, several_contexts_restarting_one_service_at_once_never_overlap_an_init_or_a_teardown)
{
    reset();
    Borrowed borrowed;
    StartRaceService svc;
    s_svc = &svc;
    ASSERT_TRUE(svc.startService());
    for (int round = 0; round < 20; round++)
    {
        ASSERT_TRUE(together([]() {
            waitForGo();
            s_svc->restartService();
            s_finished++;
        }, loopRestart));
        ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_ACTIVE);
    }
    ASSERT_EQ(s_overlap.load(), 0);
    ASSERT_EQ(s_inits.load(), 1 + 20 * 5);
    svc.stopService();
    s_svc = nullptr;
}

TEST(servicerace, a_service_whose_init_stops_it_on_the_same_context_does_not_wait_on_itself)
{
    reset();
    Borrowed borrowed;
    StartRaceService svc;
    svc.m_stop_in_init = true;
    ASSERT_TRUE(svc.startService());
    ASSERT_EQ(s_inits.load(), 1);
    ASSERT_EQ(s_resets.load(), 1);
    ASSERT_EQ((int)svc.getServiceTaskCount(), 0);
    ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_ACTIVE);
    svc.stopService();
    ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_INACTIVE);
}

TEST(servicerace, several_contexts_stopping_a_service_with_its_own_teardown_run_that_teardown_once)
{
    reset();
    Borrowed borrowed;
    TeardownRaceService svc;
    s_teardown_svc = &svc;
    for (int round = 0; round < 20; round++)
    {
        ASSERT_TRUE(svc.startService());
        s_teardowns = 0;
        ASSERT_TRUE(together([]() {
            waitForGo();
            s_teardown_svc->stopService();
            s_finished++;
        }, loopTeardownStop));
        ASSERT_EQ(s_teardowns.load(), 1);
        ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_INACTIVE);
    }
    ASSERT_EQ(s_overlap.load(), 0);
    ASSERT_EQ(s_down_teardowns.load(), 0);
    s_teardown_svc = nullptr;
}

TEST(servicerace, a_teardown_of_its_own_never_overlaps_an_init_while_other_contexts_start_the_service)
{
    reset();
    Borrowed borrowed;
    TeardownRaceService svc;
    s_teardown_svc = &svc;
    ASSERT_TRUE(svc.startService());
    for (int round = 0; round < 20; round++)
    {
        s_role = 0;
        ASSERT_TRUE(together([]() {
            int role = s_role++;
            waitForGo();
            if (0 == role % 2)
            {
                s_teardown_svc->startService();
            }
            else
            {
                s_teardown_svc->stopService();
            }
            s_finished++;
        }, loopTeardownRestart));
        if (SERVICE_STATE_ACTIVE != svc.getServiceState())
        {
            ASSERT_TRUE(svc.startService());
        }
    }
    ASSERT_EQ(s_overlap.load(), 0);
    ASSERT_EQ(s_down_teardowns.load(), 0);
    ASSERT_EQ(s_inits.load() - s_teardowns.load(), 1);
    svc.stopService();
    ASSERT_EQ(s_inits.load(), s_teardowns.load());
    s_teardown_svc = nullptr;
}

TEST(servicerace, a_direct_stop_runs_its_own_teardown_once_before_the_common_cleanup)
{
    reset();
    Borrowed borrowed;
    TeardownRaceService svc;
    ASSERT_TRUE(svc.startService());
    ASSERT_TRUE(svc.serviceSetInterval([]() {}, 100000, __i_dvc_ctrl.millis_now()) > 0);
    ASSERT_EQ((int)svc.getServiceTaskCount(), 1);

    ASSERT_TRUE(svc.stopService());

    ASSERT_EQ(s_teardowns.load(), 1);
    ASSERT_EQ(svc.m_tasks_at_teardown, 1);
    ASSERT_EQ((int)svc.m_state_at_teardown, (int)SERVICE_STATE_ACTIVE);
    ASSERT_EQ((int)svc.getServiceTaskCount(), 0);
    ASSERT_EQ((int)svc.getServiceState(), (int)SERVICE_STATE_INACTIVE);
    ASSERT_EQ(s_down_teardowns.load(), 0);
}

#endif
