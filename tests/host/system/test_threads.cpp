/******************************** Thread tests **********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers tasks that run on a context of their own: a cooperative task runs only
when the loop hands it a turn and is freed when it ends, sleeps for at least
what it asked, and a task ended while it waits is unwound and freed; a
preemptive task runs beside the loop, stops and continues on a signal, and one
ended or finished is reaped. Several tasks beside the loop use the file system
at once with every file reading back whole, a handle refused at the open-file
limit taken once one is given back. Tasks registering, renaming, signalling and
removing tasks while the loop schedules leave the task table whole, and tasks
tracking a service's work while the loop stops and counts it keep the service's
list whole; tasks writing records while the loop reads the database never see a
torn record; tasks mounting and unmounting while the loop resolves paths keep the
mount table whole; tasks adding and removing listeners while the loop fires
events leave the registry whole; tasks and the loop logging at once never break
into each other's lines. A task runs as whoever made it: its user
whatever session the loop serves, never root once its session ends or its slot
is taken by another login, with a working directory of its own; and asking it
while the loop logs sessions in and out never shows another user.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <PdiStack.h>
#include <MountedStack.h>
#include <pditest.h>
#include <StringTerminal.h>
#include <service_provider/session/SessionManager.h>
#include <service_provider/session/Environment.h>
#include <service_provider/ServiceProvider.h>
#include <database/core/DbLayout.h>
#include <interface/pdi/impl/modules/storage/TmpFsFileSystemInterfaceImpl.h>
#include <utility/EventUtil.h>
#include <interface/pdi/impl/log/LoggerInterfaceImpl.h>
#include <utility/TaskScheduler.h>
#include <interface/pdi/threading/iCondvar.h>
#include <utility/TaskRecord.h>
#include <interface/pdi/impl/modules/netif/NetifRegistry.h>

#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <string>
#include <algorithm>
#include <stdio.h>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

namespace
{
    std::atomic<int> s_count(0);
    std::atomic<bool> s_done(false);
    std::atomic<bool> s_stop(false);
    std::atomic<int> s_unwound(0);

    /**
     * @brief Counts the frames a task's end unwound.
     */
    struct Unwound
    {
        ~Unwound() { s_unwound++; }
    };

    void reset()
    {
        __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
        PdiStack.initLocks();
        s_count = 0;
        s_done = false;
        s_stop = false;
        s_unwound = 0;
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

    /**
     * @brief Waits until the counter stops moving, so a stopped task has reached its stop point.
     */
    int settled(std::atomic<int> &counter)
    {
        int last = counter.load();
        int still = 0;
        for (int i = 0; i < 400 && still < 8; i++)
        {
            pause(25);
            int now = counter.load();
            still = (now == last) ? still + 1 : 0;
            last = now;
        }
        return last;
    }

    pdiutil::task_id_t start(CallBackVoidArgFn fn, iExecutionScheduler *sched, task_mode_t mode)
    {
        pdiutil::task_id_t pid = __task_scheduler.register_task(fn);
        if (pid < 0 || 0 != __task_scheduler.scheduleUnderExecSched(sched, pid, mode, 4096))
        {
            return -1;
        }
        return pid;
    }
}

TEST(threads, a_cooperative_task_runs_only_on_the_loops_turn_and_is_freed_when_it_ends)
{
    reset();
    pdiutil::task_id_t pid = start([]() {
        for (int i = 0; i < 5; i++)
        {
            s_count++;
            __i_cooperative_scheduler.yield();
        }
        s_done = true;
    }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);

    pause(30);
    ASSERT_EQ(s_count.load(), 0);
    for (int turn = 1; turn <= 5; turn++)
    {
        __i_cooperative_scheduler.run();
        ASSERT_EQ(s_count.load(), turn);
    }
    ASSERT_FALSE(s_done.load());
    __i_cooperative_scheduler.run();
    ASSERT_TRUE(s_done.load());
    ASSERT_TRUE(reapedWithin(pid, 500));
}

TEST(threads, a_cooperative_task_sleeps_at_least_what_it_asked_while_the_loop_keeps_turning)
{
    reset();
    static std::atomic<uint32_t> slept(0);
    slept = 0;
    pdiutil::task_id_t pid = start([]() {
        uint32_t a = (uint32_t)__i_dvc_ctrl.millis_now();
        __i_cooperative_scheduler.sleep(60);
        slept = (uint32_t)__i_dvc_ctrl.millis_now() - a;
        s_done = true;
    }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);

    int passes = 0;
    for (int i = 0; i < 2000 && !s_done.load(); i++)
    {
        pass();
        passes++;
        pause(1);
    }
    ASSERT_TRUE(s_done.load());
    ASSERT_TRUE(slept.load() >= 60);
    ASSERT_TRUE(passes > 5);
    ASSERT_TRUE(reapedWithin(pid, 500));
}

TEST(threads, a_cooperative_task_ended_while_it_waits_is_unwound_and_freed)
{
    reset();
    pdiutil::task_id_t pid = start([]() {
        Unwound frame;
        for (;;)
        {
            s_count++;
            __i_cooperative_scheduler.yield();
        }
    }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);
    for (int i = 0; i < 3; i++)
    {
        __i_cooperative_scheduler.run();
    }
    ASSERT_EQ(s_count.load(), 3);

    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_KILL));
    ASSERT_TRUE(reapedWithin(pid, 500));
    for (int i = 0; i < 500 && 0 == s_unwound.load(); i++)
    {
        pause(1);
    }
    ASSERT_EQ(s_unwound.load(), 1);
    ASSERT_EQ(s_count.load(), 3);
}

TEST(threads, a_cooperative_task_never_given_a_turn_is_freed_when_ended)
{
    reset();
    pdiutil::task_id_t pid = start([]() { s_count++; }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_KILL));
    for (int i = 0; i < 50; i++)
    {
        __task_scheduler.run();
        pause(1);
    }
    task_t *t = __task_scheduler.get_task(pid);
    ASSERT_TRUE(nullptr == t || nullptr == t->m_task_exec);
    __i_cooperative_scheduler.run();
    ASSERT_EQ(s_count.load(), 0);
}

TEST(threads, a_preemptive_task_runs_beside_the_loop_and_is_reaped_when_it_ends)
{
    reset();
    pdiutil::task_id_t pid = start([]() {
        while (!s_stop.load())
        {
            s_count++;
            __i_preemptive_scheduler.sleep(1);
        }
        s_done = true;
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);

    for (int i = 0; i < 1000 && s_count.load() < 5; i++)
    {
        pause(1);
    }
    ASSERT_TRUE(s_count.load() >= 5);
    ASSERT_EQ(__i_preemptive_scheduler.current_task(), (pdiutil::task_id_t)-1);
    s_stop = true;
    for (int i = 0; i < 1000 && !s_done.load(); i++)
    {
        pause(1);
    }
    ASSERT_TRUE(s_done.load());
    ASSERT_TRUE(reapedWithin(pid, 1000));
}

TEST(threads, a_preemptive_task_knows_its_own_id)
{
    reset();
    static std::atomic<int> seen(-2);
    seen = -2;
    pdiutil::task_id_t pid = start([]() {
        seen = (int)__i_preemptive_scheduler.current_task();
        s_done = true;
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    for (int i = 0; i < 1000 && !s_done.load(); i++)
    {
        pause(1);
    }
    ASSERT_EQ(seen.load(), (int)pid);
    ASSERT_TRUE(reapedWithin(pid, 1000));
}

TEST(threads, a_preemptive_task_stops_and_continues_on_a_signal_and_an_end_unwinds_it)
{
    reset();
    pdiutil::task_id_t pid = start([]() {
        Unwound frame;
        for (;;)
        {
            s_count++;
            __i_preemptive_scheduler.yield();
        }
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    task_t *t = __task_scheduler.get_task(pid);
    ASSERT_TRUE(nullptr != t);
    t->m_stoppable = true;

    for (int i = 0; i < 10000 && s_count.load() < 100; i++)
    {
        pause(1);
    }
    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_STOP));
    __task_scheduler.run();
    int frozen = settled(s_count);
    pause(50);
    ASSERT_EQ(s_count.load(), frozen);

    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_CONT));
    __task_scheduler.run();
    for (int i = 0; i < 10000 && s_count.load() <= frozen + 100; i++)
    {
        pause(1);
    }
    ASSERT_TRUE(s_count.load() > frozen + 100);

    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_KILL));
    ASSERT_TRUE(reapedWithin(pid, 5000));
    for (int i = 0; i < 1000 && 0 == s_unwound.load(); i++)
    {
        pause(1);
    }
    ASSERT_EQ(s_unwound.load(), 1);
    int after = s_count.load();
    pause(30);
    ASSERT_EQ(s_count.load(), after);
}

TEST(threads, a_stopped_preemptive_task_that_is_ended_leaves_without_running_again)
{
    reset();
    pdiutil::task_id_t pid = start([]() {
        Unwound frame;
        for (;;)
        {
            s_count++;
            __i_preemptive_scheduler.yield();
        }
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    __task_scheduler.get_task(pid)->m_stoppable = true;
    for (int i = 0; i < 1000 && s_count.load() < 10; i++)
    {
        pause(1);
    }
    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_STOP));
    __task_scheduler.run();
    int frozen = settled(s_count);
    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_KILL));
    ASSERT_TRUE(reapedWithin(pid, 5000));
    for (int i = 0; i < 1000 && 0 == s_unwound.load(); i++)
    {
        pause(1);
    }
    ASSERT_EQ(s_unwound.load(), 1);
    ASSERT_EQ(s_count.load(), frozen);
}

TEST(threads, tasks_adding_and_removing_listeners_while_the_loop_fires_events_leave_the_registry_whole)
{
    reset();
    static std::atomic<int> done(0), heard(0), added(0);
    done = 0;
    heard = 0;
    added = 0;
    const int tasks = 4;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            for (int r = 0; r < 300; r++)
            {
                int16_t id = __utl_event.add_event_listener(EVENT_WIFI_STA_GOT_IP, [](void *) { heard++; });
                if (EVENT_LISTENER_ID_INVALID != id)
                {
                    added++;
                    __utl_event.remove_event_listener(id);
                }
                if (0 == r % 16) __i_preemptive_scheduler.yield();
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        __utl_event.execute_event(EVENT_WIFI_STA_GOT_IP, nullptr);
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    ASSERT_TRUE(added.load() > 0);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
}

TEST(threads, tasks_and_the_loop_logging_at_once_never_break_into_each_others_lines)
{
    reset();
    static pditest::StringTerminal console;
    console.forget();
    __log_manager.init(&console);
    static std::atomic<int> done(0), next(0);
    done = 0;
    next = 0;
    const int tasks = 4;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            int who = next++;
            for (int r = 0; r < 200; r++)
            {
                __log_manager.log(INFO_LOG, "<task %d line %d>\n", who, r);
                if (0 == r % 16) __i_preemptive_scheduler.yield();
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    for (int r = 0; done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000; r++)
    {
        __log_manager.log(INFO_LOG, "<loop line %d>\n", r);
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
    __log_manager.init(nullptr);

    std::string all = console.captured();
    int lines = 0, broken = 0;
    size_t at = 0;
    while (at < all.size())
    {
        size_t end = all.find('\n', at);
        if (std::string::npos == end) end = all.size();
        std::string line = all.substr(at, end - at);
        at = end + 1;
        if (line.empty()) continue;
        lines++;
        if ('<' != line[0] || '>' != line[line.size() - 1] || 1 != std::count(line.begin(), line.end(), '<')) broken++;
    }
    ASSERT_TRUE(lines >= tasks * 200);
    ASSERT_EQ(broken, 0);
}

TEST(threads, tasks_registering_and_removing_tasks_while_the_loop_schedules_leave_the_table_whole)
{
    reset();
    static std::atomic<int> made(0), lost(0), done(0);
    made = 0;
    lost = 0;
    done = 0;
    const int tasks = 4;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            for (int r = 0; r < 300 && !s_stop.load(); r++)
            {
                pdiutil::task_id_t id = __task_scheduler.register_task([]() {}, 50);
                if (id < 0)
                {
                    __i_preemptive_scheduler.yield();
                    continue;
                }
                made++;
                __task_scheduler.setTaskName(id, "churn");
                __task_scheduler.setTaskPriority(id, (pdiutil::task_priority_t)(r % 50));
                __task_scheduler.sendSignal(id, SIG_STOP);
                if (nullptr == __task_scheduler.get_task(id)) lost++;
                __task_scheduler.remove_task(id);
                if (0 == r % 16) __i_preemptive_scheduler.yield();
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        __task_scheduler.run();
        __task_scheduler.remove_expired_tasks();
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    ASSERT_TRUE(made.load() > 0);
    ASSERT_EQ(lost.load(), 0);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
}

namespace
{
    struct RaceProbeService : public ServiceProvider
    {
        RaceProbeService() : ServiceProvider(SERVICE_DATABASE, "RaceProbe") {}
    };

    RaceProbeService *s_probe = nullptr;
}

TEST(threads, tasks_tracking_service_work_while_the_loop_stops_and_counts_the_service_keep_its_list_whole)
{
    reset();
    struct SlotGuard
    {
        ServiceProvider *m_saved = ServiceProvider::getService(SERVICE_DATABASE);
        ~SlotGuard() { ServiceProvider::m_services[SERVICE_DATABASE] = m_saved; }
    } slot;
    static std::atomic<int> scheduled(0), done(0);
    scheduled = 0;
    done = 0;
    {
        RaceProbeService probe;
        s_probe = &probe;
        const int tasks = 4;
        pdiutil::task_id_t pids[tasks];
        for (int i = 0; i < tasks; i++)
        {
            pids[i] = start([]() {
                for (int r = 0; r < 300; r++)
                {
                    pdiutil::task_id_t id = s_probe->serviceSetTimeout([]() {}, 100000, __i_dvc_ctrl.millis_now());
                    if (id > 0)
                    {
                        scheduled++;
                        s_probe->isServiceTaskTracked(id);
                        s_probe->getServiceTaskCount();
                        s_probe->untrackServiceTask(id);
                        __task_scheduler.clearTimeout(id);
                    }
                    if (0 == r % 16) __i_preemptive_scheduler.yield();
                }
                done++;
            }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
            ASSERT_TRUE(pids[i] >= 0);
        }
        uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
        while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
        {
            uint16_t running = 0, stopped = 0, zombie = 0;
            probe.countServiceTasks(running, stopped, zombie);
            probe.signalAllServiceTasks(SIG_CONT);
            ASSERT_TRUE(probe.getServiceTaskCount() <= MAX_SERVICE_TASKS);
            probe.stopService();
            probe.getServiceState();
            __task_scheduler.run();
            __task_scheduler.remove_expired_tasks();
            std::this_thread::yield();
        }
        ASSERT_EQ(done.load(), tasks);
        ASSERT_TRUE(scheduled.load() > 0);
        for (int i = 0; i < tasks; i++)
        {
            ASSERT_TRUE(reapedWithin(pids[i], 5000));
        }
        probe.stopService();
        s_probe = nullptr;
    }
    __task_scheduler.remove_expired_tasks();
}

namespace
{
    struct RaceDbStore : public iDbStoreInterface
    {
        static const uint32_t SIZE = 4096;
        uint8_t m_bytes[SIZE];

        RaceDbStore() { memset(m_bytes, 0xFF, SIZE); }

        bool read(uint32_t offset, uint8_t *buf, uint32_t len) override
        {
            if (offset + len > SIZE) return false;
            memcpy(buf, &m_bytes[offset], len);
            return true;
        }

        bool write(uint32_t offset, const uint8_t *buf, uint32_t len) override
        {
            if (offset + len > SIZE) return false;
            memcpy(&m_bytes[offset], buf, len);
            return true;
        }

        bool flush() override { return true; }

        uint32_t capacity() override { return SIZE; }
    };

    DbLayout *s_layout = nullptr;
    std::atomic<int> s_torn(0);
    std::atomic<int> s_dbnext(0);

    /**
     * @brief True when a record read back holds one byte value throughout.
     */
    bool whole(const uint8_t *buf, uint16_t len)
    {
        for (uint16_t i = 1; i < len; i++)
        {
            if (buf[i] != buf[0]) return false;
        }
        return true;
    }
}

TEST(threads, tasks_writing_records_while_the_loop_reads_the_database_never_see_a_torn_record)
{
    reset();
    RaceDbStore store;
    DbLayout layout;
    pdiutil::vector<struct_tables> tables;
    for (uint16_t id = 1; id <= 4; id++)
    {
        struct_tables table;
        memset(&table, 0, sizeof(table));
        table.m_table_id = id;
        table.m_table_size = 64;
        table.m_table_version = 1;
        tables.push_back(table);
    }
    ASSERT_EQ(layout.mount(&store, tables), PDI_OK);
    s_layout = &layout;
    s_torn = 0;
    s_dbnext = 0;
    static std::atomic<int> done(0);
    done = 0;
    const int tasks = 4;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            uint16_t id = (uint16_t)(1 + s_dbnext++);
            uint8_t buf[64];
            for (int r = 0; r < 300; r++)
            {
                memset(buf, (uint8_t)(r + id), sizeof(buf));
                if (PDI_OK != s_layout->write_record(id, buf, sizeof(buf), 1)) s_torn++;
                uint16_t len = 0, version = 0;
                uint8_t back[64];
                if (PDI_OK != s_layout->read_record(id, back, sizeof(back), len, version) || len != sizeof(back) || !whole(back, len)) s_torn++;
                if (0 == r % 16) __i_preemptive_scheduler.yield();
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        for (uint16_t id = 1; id <= 4; id++)
        {
            uint8_t back[64];
            uint16_t len = 0, version = 0;
            if (PDI_OK == layout.read_record(id, back, sizeof(back), len, version) && len > 0 && !whole(back, len)) s_torn++;
            layout.verify_record(id);
        }
        db_dir_entry_t entry;
        for (uint8_t i = 0; i < layout.entry_count(); i++)
        {
            layout.entry_at(i, entry);
        }
        layout.used_bytes();
        layout.free_bytes();
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    ASSERT_EQ(s_torn.load(), 0);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
    s_layout = nullptr;
}

#ifdef ENABLE_STORAGE_SERVICE
TEST(threads, tasks_mounting_and_unmounting_while_the_loop_resolves_paths_keep_the_mount_table_whole)
{
    pditest::mountedVfs();
    reset();
    static std::atomic<int> done(0), mounted(0), next(0);
    done = 0;
    mounted = 0;
    next = 0;
    const int tasks = 2;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            int who = next++;
            TmpFsFileSystemInterfaceImpl backend;
            backend.init();
            char prefix[24];
            snprintf(prefix, sizeof(prefix), "/mnt/race%d", who);
            for (int r = 0; r < 200; r++)
            {
                if (__i_fs.mount(prefix, &backend, "race", VFS_TYPE_TMPFS, true) >= 0)
                {
                    mounted++;
                    __i_fs.isDirExist(prefix);
                    __i_fs.umount(prefix);
                }
                if (0 == r % 8) __i_preemptive_scheduler.yield();
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        __i_fs.isDirExist("/mnt/race0");
        __i_fs.isFileExist("/tmp/none.txt");
        __i_fs.findMountForPath("/mnt/race1");
        __i_fs.getPWD();
        __i_fs.getHomeDirectory();
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    ASSERT_TRUE(mounted.load() > 0);
    ASSERT_TRUE(nullptr == __i_fs.findMountForPath("/mnt/race0") || 0 != strncmp(__i_fs.findMountForPath("/mnt/race0")->m_prefix, "/mnt/race", 9));
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
}

namespace
{
    std::atomic<int> s_bad(0);
    std::atomic<int> s_refused(0);
    std::atomic<int> s_rounds(0);
    std::atomic<int> s_finished(0);

    /**
     * @brief Writes a file whose bytes name its writer and round, reads it back
     *        whole through a handle and by path, and removes it.
     */
    void fileRound(int who, int round)
    {
        char path[40];
        snprintf(path, sizeof(path), "/tmp/stress_%d_%d.txt", who, round % 4);
        char want[200];
        int len = snprintf(want, sizeof(want), "writer %d round %d ", who, round);
        while (len < 180) want[len++] = (char)('a' + (who + len) % 26);
        want[len] = '\0';

        if (len != __i_fs.writeFile(path, want, (uint32_t)len)) { s_bad++; return; }
        std::string byPath;
        __i_fs.readFile(path, 32, [&](char *d, uint32_t n) -> bool { byPath.append(d, n); return true; });
        if (byPath != std::string(want, len)) s_bad++;

        pdi_fhandle_t h = __i_fs.openFile(path, FILE_OPEN_READ);
        while ((pdi_fhandle_t)STORAGE_ERROR_NODE_LIMIT == h)
        {
            s_refused++;
            std::this_thread::yield();
            h = __i_fs.openFile(path, FILE_OPEN_READ);
        }
        if (h < 0) { s_bad++; return; }
        char got[200];
        int n = __i_fs.readFileHandle(h, got, sizeof(got));
        __i_fs.closeFile(h);
        if (n != len || 0 != memcmp(got, want, len)) s_bad++;
        if (PDI_OK != __i_fs.deleteFile(path)) s_bad++;
        s_rounds++;
    }
}

TEST(threads, several_tasks_beside_the_loop_use_the_file_system_at_once_and_every_file_reads_back_whole)
{
    pditest::mountedVfs();
    reset();
    s_bad = 0;
    s_rounds = 0;
    s_finished = 0;
    const int tasks = 4, rounds = 150;
    static std::atomic<int> next(0);
    next = 0;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            int who = next++;
            for (int r = 0; r < rounds; r++)
            {
                fileRound(who, r);
                if (0 == r % 8) __i_preemptive_scheduler.yield();
            }
            s_finished++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    for (int r = 0; s_finished.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000; r++)
    {
        fileRound(100, r);
    }
    ASSERT_EQ(s_finished.load(), tasks);
    ASSERT_EQ(s_bad.load(), 0);
    ASSERT_TRUE(s_rounds.load() >= tasks * rounds);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
}
#endif

#if defined(ENABLE_STORAGE_SERVICE) && defined(ENABLE_AUTH_SERVICE)
namespace
{
    std::atomic<int> s_ask(0);
    std::atomic<int> s_answered(0);
    std::atomic<int> s_uid(-1);
    std::atomic<bool> s_root(false);
    std::atomic<bool> s_hasSession(false);
    std::atomic<int> s_wrote(0);
    std::mutex s_pwdLock;
    std::string s_pwd;

    std::string pwdSeen()
    {
        std::lock_guard<std::mutex> hold(s_pwdLock);
        return s_pwd;
    }

    /**
     * @brief A task that, each time the loop asks, notes who it runs as.
     */
    void identityProbe()
    {
        int seen = 0;
        while (!s_stop.load())
        {
            int ask = s_ask.load();
            if (ask != seen)
            {
                seen = ask;
                s_uid = (int)SessionManager::getCurrentUid();
                s_root = SessionManager::isRoot();
                s_hasSession = (nullptr != SessionManager::current());
                {
                    std::lock_guard<std::mutex> hold(s_pwdLock);
                    s_pwd = SessionManager::getPWD().c_str();
                }
                int fd = __i_fs.writeFile("/px_root_only.txt", "x", 1);
                s_wrote = fd;
                s_answered = ask;
            }
            __i_preemptive_scheduler.sleep(1);
        }
        s_done = true;
    }

    /**
     * @brief Asks the probe once more and waits for its answer.
     */
    bool ask()
    {
        int n = ++s_ask;
        for (int i = 0; i < 2000 && s_answered.load() != n; i++)
        {
            pause(1);
        }
        return s_answered.load() == n;
    }

    session_t *login(pditest::StringTerminal &term, uint16_t uid, uint32_t at, const char *cwd)
    {
        session_t *s = SessionManager::attach(&term);
        PDI_LOCK_GUARD(SessionManager::tableLock());
        s->m_uid = uid;
        s->m_gid = uid;
        s->m_loginAt = at;
        s->m_cwd = cwd;
        return s;
    }
}

TEST(threads, a_task_runs_as_whoever_made_it_whatever_the_loop_serves_and_never_as_root_once_its_session_ends)
{
    pditest::mountedVfs();
    reset();
    __task_scheduler.setIdentityHook(SessionManager::fillIdentity);
    s_ask = 0;
    s_answered = 0;
    __i_fs.deleteFile("/px_root_only.txt");
    ASSERT_TRUE(1 == __i_fs.writeFile("/px_root_only.txt", "r", 1));
    ASSERT_EQ(__i_fs.setFilePermissions("/px_root_only.txt", 0600), 0);

    pditest::StringTerminal alice, bob;
    session_t *a = login(alice, 1000, 7001, "/tmp/");
    SessionManager::setCurrent(a);
    pdiutil::task_id_t pid = start([]() { identityProbe(); }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);

    ASSERT_TRUE(ask());
    ASSERT_EQ(s_uid.load(), 1000);
    ASSERT_FALSE(s_root.load());
    ASSERT_TRUE(s_hasSession.load());
    ASSERT_TRUE(pwdSeen() == "/tmp/");
    ASSERT_TRUE(s_wrote.load() < 0);

    session_t *b = login(bob, 1001, 7002, "/");
    SessionManager::setCurrent(b);
    ASSERT_TRUE(ask());
    ASSERT_EQ(s_uid.load(), 1000);

    SessionManager::setCurrent(nullptr);
    ASSERT_EQ(SessionManager::getCurrentUid(), (uint16_t)0);
    ASSERT_TRUE(ask());
    ASSERT_EQ(s_uid.load(), 1000);
    ASSERT_FALSE(s_root.load());
    ASSERT_TRUE(s_wrote.load() < 0);

    SessionManager::setCurrent(a);
    ASSERT_TRUE(SessionManager::setPWD("/"));
    SessionManager::setCurrent(nullptr);
    ASSERT_TRUE(ask());
    ASSERT_TRUE(pwdSeen() == "/tmp/");

    uint8_t slot = a->m_sid;
    SessionManager::detach(&alice);
    ASSERT_TRUE(ask());
    ASSERT_EQ(s_uid.load(), 1000);
    ASSERT_FALSE(s_root.load());
    ASSERT_FALSE(s_hasSession.load());
    ASSERT_TRUE(s_wrote.load() < 0);

    pditest::StringTerminal carol;
    session_t *c = login(carol, 0, 7003, "/");
    SessionManager::setCurrent(nullptr);
    ASSERT_TRUE(ask());
    ASSERT_EQ(s_uid.load(), 1000);
    ASSERT_FALSE(s_root.load());
    ASSERT_FALSE(s_hasSession.load());
    (void)slot;
    (void)c;

    s_stop = true;
    for (int i = 0; i < 2000 && !s_done.load(); i++)
    {
        pause(1);
    }
    ASSERT_TRUE(reapedWithin(pid, 1000));
    SessionManager::detach(&bob);
    SessionManager::detach(&carol);
    SessionManager::setCurrent(nullptr);
    __i_fs.deleteFile("/px_root_only.txt");
}

TEST(threads, a_task_made_with_no_session_runs_as_the_system_and_a_task_it_makes_runs_as_it)
{
    pditest::mountedVfs();
    reset();
    __task_scheduler.setIdentityHook(SessionManager::fillIdentity);
    SessionManager::setCurrent(nullptr);
    static std::atomic<int> parentUid(-1), childUid(-1);
    parentUid = -1;
    childUid = -1;
    pditest::StringTerminal alice;
    session_t *a = login(alice, 1000, 8001, "/tmp/");
    SessionManager::setCurrent(nullptr);

    pdiutil::task_id_t pid = start([]() {
        parentUid = (int)SessionManager::getCurrentUid();
        s_done = true;
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    for (int i = 0; i < 2000 && !s_done.load(); i++) pause(1);
    ASSERT_EQ(parentUid.load(), 0);
    ASSERT_TRUE(reapedWithin(pid, 1000));

    s_done = false;
    SessionManager::setCurrent(a);
    pid = start([]() {
        pdiutil::task_id_t inner = __task_scheduler.register_task([]() {
            childUid = (int)SessionManager::getCurrentUid();
        });
        __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, inner, TASK_MODE_PREEMPTIVE, 4096);
        s_done = true;
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    SessionManager::setCurrent(nullptr);
    ASSERT_TRUE(pid >= 0);
    for (int i = 0; i < 2000 && childUid.load() < 0; i++) pause(1);
    ASSERT_EQ(childUid.load(), 1000);
    ASSERT_TRUE(reapedWithin(pid, 1000));
    for (int i = 0; i < 200; i++) { pass(); pause(1); }
    SessionManager::detach(&alice);
}

TEST(threads, tasks_asking_who_they_are_while_the_loop_logs_sessions_in_and_out_never_see_another_user)
{
    reset();
    __task_scheduler.setIdentityHook(SessionManager::fillIdentity);
    static std::atomic<int> wrong(0), asked(0), done(0);
    wrong = 0;
    asked = 0;
    done = 0;
    pditest::StringTerminal owner;
    session_t *o = login(owner, 1000, 9101, "/tmp/");
    SessionManager::setCurrent(o);
    const int tasks = 4;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            while (!s_stop.load())
            {
                if (1000 != SessionManager::getCurrentUid()) wrong++;
                if (SessionManager::isRoot()) wrong++;
                SessionManager::current();
                asked++;
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    SessionManager::setCurrent(nullptr);
    SessionManager::detach(&owner);
    for (int i = 0; i < 30000 && asked.load() < tasks; i++) pause(1);
    ASSERT_TRUE(asked.load() >= tasks);

    pditest::StringTerminal other[3];
    for (int round = 0; round < 400; round++)
    {
        for (int k = 0; k < 3; k++)
        {
            session_t *s = login(other[k], (uint16_t)(2000 + k), (uint32_t)(20000 + round * 3 + k), "/");
            SessionManager::setPWD("/tmp");
            (void)s;
        }
        for (int k = 0; k < 3; k++)
        {
            SessionManager::detach(&other[k]);
        }
    }
    SessionManager::setCurrent(nullptr);
    s_stop = true;
    for (int i = 0; i < 5000 && done.load() < tasks; i++) pause(1);
    ASSERT_EQ(done.load(), tasks);
    ASSERT_TRUE(asked.load() > 0);
    ASSERT_EQ(wrong.load(), 0);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 1000));
    }
}

TEST(threads, a_task_on_the_loop_keeps_the_loops_session_and_gets_no_record)
{
    reset();
    __task_scheduler.setIdentityHook(SessionManager::fillIdentity);
    pditest::StringTerminal alice;
    session_t *a = login(alice, 1000, 9001, "/tmp/");
    SessionManager::setCurrent(a);
    pdiutil::task_id_t pid = __task_scheduler.register_task([]() {});
    ASSERT_TRUE(pid >= 0);
    task_t *t = __task_scheduler.get_task(pid);
    ASSERT_TRUE(nullptr != t);
    ASSERT_TRUE(nullptr == t->m_identity);
    ASSERT_EQ(SessionManager::getCurrentUid(), (uint16_t)1000);
    ASSERT_TRUE(SessionManager::current() == a);
    __task_scheduler.remove_task(pid);
    SessionManager::detach(&alice);
    SessionManager::setCurrent(nullptr);
}

TEST(threads, a_task_changing_its_sessions_environment_never_tears_what_the_loop_reads)
{
    pditest::mountedVfs();
    reset();
    __task_scheduler.setIdentityHook(SessionManager::fillIdentity);
    static std::atomic<bool> finished(false);
    finished = false;
    pditest::StringTerminal alice;
    session_t *a = login(alice, 1000, 9201, "/tmp/");
    SessionManager::setCurrent(a);
    pdiutil::task_id_t pid = start([]() {
        for (int i = 0; i < 2000; i++)
        {
            Environment::set("PX_ENV_A", (i & 1) ? "odd-value-long-enough-to-allocate" : "even");
            Environment::set("PX_ENV_B", "b");
            Environment::unset("PX_ENV_B");
        }
        finished = true;
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    bool sane = true;
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (!finished.load() && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        pdiutil::string value;
        if (Environment::get("PX_ENV_A", value))
        {
            sane = sane && (value == "even" || value == "odd-value-long-enough-to-allocate");
        }
        pdiutil::vector<config_kv_t> all;
        Environment::list(all);
    }
    ASSERT_TRUE(finished.load());
    ASSERT_TRUE(sane);
    ASSERT_TRUE(reapedWithin(pid, 5000));
    Environment::unset("PX_ENV_A");
    SessionManager::detach(&alice);
    SessionManager::setCurrent(nullptr);
}
#endif

#endif

#ifdef ENABLE_CONTEXTUAL_EXECUTION
TEST(threads, tasks_counting_refusals_and_drawing_random_numbers_at_once_lose_no_count)
{
    reset();
    static std::atomic<int> ready(0), done(0);
    static std::atomic<bool> go(false);
    ready = 0;
    done = 0;
    go = false;
    const int tasks = 4;
    const int rounds = 2000;
    uint32_t before = pdiutil::safe_alloc_refusals();
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        pids[i] = start([]() {
            ready++;
            while (!go.load())
            {
                __i_preemptive_scheduler.yield();
            }
            for (int r = 0; r < 2000; r++)
            {
                pdiutil::note_refusal();
                (void)__i_dvc_ctrl.random_now();
            }
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (ready.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        std::this_thread::yield();
    }
    go = true;
    while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    ASSERT_EQ(pdiutil::safe_alloc_refusals() - before, (uint32_t)(tasks * rounds));
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(reapedWithin(pids[i], 5000));
    }
}
#endif

#ifdef ENABLE_CONTEXTUAL_EXECUTION
TEST(threads, the_loop_listing_tasks_while_a_task_registers_and_removes_others_reads_whole_records)
{
    reset();
    static std::atomic<bool> finished(false);
    finished = false;
    pdiutil::task_id_t pid = start([]() {
        for (int i = 0; i < 300; i++)
        {
            pdiutil::task_id_t made = __task_scheduler.setInterval([]() {}, 1000, __i_dvc_ctrl.millis_now());
            __task_scheduler.setTaskName(made, "churn");
            __task_scheduler.remove_task(made);
        }
        finished = true;
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    uint32_t listed = 0;
    while (!finished.load() && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        for (uint16_t i = 0; i < __task_scheduler.getTaskSlots(); i++)
        {
            task_t record;
            if (!__task_scheduler.copyTaskByIndex(i, record)) continue;
            pdiutil::string line;
            taskStatLine(&record, line);
            listed += line.empty() ? 0 : 1;
        }
    }
    ASSERT_TRUE(finished.load());
    ASSERT_TRUE(listed > 0);
    ASSERT_TRUE(reapedWithin(pid, 5000));
}
#endif

#ifdef ENABLE_CONTEXTUAL_EXECUTION
TEST(threads, a_task_ended_inside_a_lock_finishes_that_work_and_lets_the_lock_go_before_it_ends)
{
    reset();
    static iMutex *lock = nullptr;
    static std::atomic<int> inside(0), rounds(0);
    lock = __i_instance.getNewPreemptiveMutexInstance();
    ASSERT_TRUE(nullptr != lock);
    inside = 0;
    rounds = 0;
    pdiutil::task_id_t pid = start([]() {
        for (;;)
        {
            lock->lock();
            inside = 1;
            for (int k = 0; k < 5; k++)
            {
                __i_preemptive_scheduler.yield();
            }
            inside = 0;
            rounds++;
            lock->unlock();
            __i_preemptive_scheduler.yield();
        }
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while ((rounds.load() < 3 || 1 != inside.load()) && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        std::this_thread::yield();
    }
    ASSERT_EQ(inside.load(), 1);
    ASSERT_TRUE(__task_scheduler.remove_task(pid));
    ASSERT_TRUE(reapedWithin(pid, 5000));
    ASSERT_EQ(inside.load(), 0);
    ASSERT_TRUE(lock->try_lock());
    lock->unlock();
    pdiutil::safe_delete(lock);
}
#endif

#ifdef ENABLE_CONTEXTUAL_EXECUTION
TEST(threads, cooperative_tasks_waiting_on_a_condition_wake_one_at_a_time_in_order_then_all)
{
    reset();
    static iMutex *lock = nullptr;
    static iConditionVar *cond = nullptr;
    static std::atomic<int> waiting(0), woken(0), order[2];
    static int items = 0;
    lock = __i_instance.getNewPreemptiveMutexInstance();
    cond = __i_instance.getNewCooperativeConditionVarInstance();
    ASSERT_TRUE(nullptr != lock);
    ASSERT_TRUE(nullptr != cond);
    waiting = 0;
    woken = 0;
    items = 0;
    order[0] = -1;
    order[1] = -1;
    auto consumer = [](int me) {
        lock->lock();
        waiting++;
        while (0 == items)
        {
            cond->wait(*lock);
        }
        items--;
        order[woken.load()] = me;
        woken++;
        lock->unlock();
    };
    pdiutil::task_id_t first = start([consumer]() { consumer(0); }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(first >= 0);
    for (int i = 0; i < 200 && waiting.load() < 1; i++) { pass(); pause(1); }
    pdiutil::task_id_t second = start([consumer]() { consumer(1); }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(second >= 0);
    for (int i = 0; i < 200 && waiting.load() < 2; i++) { pass(); pause(1); }
    ASSERT_EQ(waiting.load(), 2);
    for (int i = 0; i < 50; i++) { pass(); pause(1); }
    ASSERT_EQ(woken.load(), 0);

    lock->lock();
    items = 1;
    cond->notify_one();
    lock->unlock();
    for (int i = 0; i < 200 && woken.load() < 1; i++) { pass(); pause(1); }
    for (int i = 0; i < 50; i++) { pass(); pause(1); }
    ASSERT_EQ(woken.load(), 1);
    ASSERT_EQ(order[0].load(), 0);

    lock->lock();
    items = 1;
    cond->notify_all();
    lock->unlock();
    for (int i = 0; i < 200 && woken.load() < 2; i++) { pass(); pause(1); }
    ASSERT_EQ(woken.load(), 2);
    ASSERT_EQ(order[1].load(), 1);
    ASSERT_TRUE(reapedWithin(first, 5000));
    ASSERT_TRUE(reapedWithin(second, 5000));
    pdiutil::safe_delete(cond);
    pdiutil::safe_delete(lock);
}
#endif

#ifdef ENABLE_CONTEXTUAL_EXECUTION
TEST(threads, a_cooperative_task_ended_inside_a_lock_finishes_that_work_and_lets_the_lock_go_before_it_ends)
{
    reset();
    static iMutex *lock = nullptr;
    static std::atomic<int> inside(0), rounds(0);
    lock = __i_instance.getNewPreemptiveMutexInstance();
    ASSERT_TRUE(nullptr != lock);
    inside = 0;
    rounds = 0;
    pdiutil::task_id_t pid = start([]() {
        for (;;)
        {
            lock->lock();
            inside = 1;
            for (int k = 0; k < 3; k++)
            {
                __i_cooperative_scheduler.yield();
            }
            inside = 0;
            rounds++;
            lock->unlock();
            __i_cooperative_scheduler.yield();
        }
    }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);
    for (int i = 0; i < 5000 && (rounds.load() < 2 || 1 != inside.load()); i++)
    {
        pass();
    }
    ASSERT_EQ(inside.load(), 1);
    ASSERT_TRUE(__task_scheduler.remove_task(pid));
    ASSERT_TRUE(reapedWithin(pid, 5000));
    ASSERT_EQ(inside.load(), 0);
    ASSERT_TRUE(lock->try_lock());
    lock->unlock();
    pdiutil::safe_delete(lock);
}
#endif

#if defined(ENABLE_CONTEXTUAL_EXECUTION) && defined(ENABLE_NETWORK_SERVICE)
TEST(threads, tasks_fetching_the_shared_client_at_once_all_get_one_and_the_same)
{
    reset();
    __i_instance.releaseSharedTcpClientInstance();
    static std::atomic<int> ready(0), done(0);
    static std::atomic<bool> go(false);
    static iTcpClientInterface *got[4];
    ready = 0;
    done = 0;
    go = false;
    const int tasks = 4;
    pdiutil::task_id_t pids[tasks];
    for (int i = 0; i < tasks; i++)
    {
        got[i] = nullptr;
        pids[i] = start([]() {
            int me = ready++;
            while (!go.load())
            {
                __i_preemptive_scheduler.yield();
            }
            got[me] = __i_instance.getSharedTcpClientInstance();
            done++;
        }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
        ASSERT_TRUE(pids[i] >= 0);
    }
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    while (ready.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        std::this_thread::yield();
    }
    go = true;
    while (done.load() < tasks && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        std::this_thread::yield();
    }
    ASSERT_EQ(done.load(), tasks);
    for (int i = 0; i < tasks; i++)
    {
        ASSERT_TRUE(nullptr != got[i]);
        ASSERT_TRUE(got[i] == got[0]);
        ASSERT_TRUE(reapedWithin(pids[i], 5000));
    }
    ASSERT_TRUE(__i_instance.getSharedTcpClientInstance() == got[0]);
}

class NamedNetif : public iNetifInterface
{
public:
    explicit NamedNetif(const char *name) : m_name(name) {}
    const char *name() const override { return m_name; }
    bool getInfo(netif_info_t &out) override { return false; }

private:
    const char *m_name;
};

TEST(threads, a_reader_never_sees_an_interface_half_registered_by_another_task)
{
    reset();
    static NetifRegistry registry;
    static NamedNetif links[NETIF_MAX_REGISTERED] = {NamedNetif("l0"), NamedNetif("l1"), NamedNetif("l2"), NamedNetif("l3")};
    static std::atomic<bool> go(false);
    go = false;
    pdiutil::task_id_t pid = start([]() {
        while (!go.load())
        {
            __i_preemptive_scheduler.yield();
        }
        for (uint8_t i = 0; i < NETIF_MAX_REGISTERED; i++)
        {
            registry.registerNetif(&links[i]);
            __i_preemptive_scheduler.yield();
        }
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    go = true;
    uint32_t began = (uint32_t)__i_dvc_ctrl.millis_now();
    bool whole = true;
    while (registry.count() < NETIF_MAX_REGISTERED && (uint32_t)__i_dvc_ctrl.millis_now() - began < 300000)
    {
        for (uint8_t i = 0; i < registry.count(); i++)
        {
            iNetifInterface *netif = registry.at(i);
            whole = whole && nullptr != netif && nullptr != netif->name();
        }
    }
    ASSERT_TRUE(whole);
    ASSERT_EQ((int)registry.count(), NETIF_MAX_REGISTERED);
    ASSERT_TRUE(reapedWithin(pid, 5000));
}
#endif
