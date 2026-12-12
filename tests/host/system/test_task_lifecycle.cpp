/***************************** Task lifecycle tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the end of a task that runs on a context of its own: removed or killed
while it runs, it keeps its callable, the values its callable holds and its id
until its context has really stopped, and only then does the loop release its
entry, so nothing it still reads is freed under it, its id never names another
task, and a full table does not hand its entry to a new task early. A preemptive
task removed or killed in a stretch where it does not yield, a cooperative task
that removes itself and one removed while it waits for a turn all end this way.

Author          : Suraj I.
created Date    : 10th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <PdiStack.h>
#include <pditest.h>
#include <utility/TaskScheduler.h>

#include <mutex>
#include <thread>
#include <chrono>
#include <string>
#include <vector>

#ifdef ENABLE_CONTEXTUAL_EXECUTION

namespace
{
    std::mutex s_lock;
    int s_reached = 0;
    int s_go = 0;
    int s_ended = 0;
    int s_after = 0;
    int s_self_index = -2;
    size_t s_sum = 0;

    /**
     * @brief Counts a task's end once its frame is left, by return or by unwinding.
     */
    struct Ended
    {
        ~Ended()
        {
            std::lock_guard<std::mutex> held(s_lock);
            s_ended++;
        }
    };

    void reset()
    {
        __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
        PdiStack.initLocks();
        std::lock_guard<std::mutex> held(s_lock);
        s_reached = 0;
        s_go = 0;
        s_ended = 0;
        s_after = 0;
        s_self_index = -2;
        s_sum = 0;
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
     * @brief How many task frames have been left.
     */
    int ended()
    {
        std::lock_guard<std::mutex> held(s_lock);
        return s_ended;
    }

    /**
     * @brief How many times a task ran on past a yield.
     */
    int after()
    {
        std::lock_guard<std::mutex> held(s_lock);
        return s_after;
    }

    /**
     * @brief Where the task found its own id in the table, -1 when it named no entry of its own.
     */
    int selfIndex()
    {
        std::lock_guard<std::mutex> held(s_lock);
        return s_self_index;
    }

    /**
     * @brief Tells the test the task has reached the given step.
     */
    void reach(int step)
    {
        std::lock_guard<std::mutex> held(s_lock);
        s_reached = step;
    }

    /**
     * @brief Waits for the task to reach the given step.
     */
    bool reached(int step)
    {
        for (int i = 0; i < 5000; i++)
        {
            {
                std::lock_guard<std::mutex> held(s_lock);
                if (s_reached >= step) return true;
            }
            pause(1);
        }
        return false;
    }

    /**
     * @brief Lets the task go past the given step.
     */
    void go(int step)
    {
        std::lock_guard<std::mutex> held(s_lock);
        s_go = step;
    }

    /**
     * @brief Whether the test has let the task past the given step.
     */
    bool told(int step)
    {
        std::lock_guard<std::mutex> held(s_lock);
        return s_go >= step;
    }

    /**
     * @brief Reads every byte of a value the task's callable holds.
     */
    void readAll(const std::string &value)
    {
        size_t sum = 0;
        for (size_t i = 0; i < value.size(); i++)
        {
            sum += (unsigned char)value[i];
        }
        std::lock_guard<std::mutex> held(s_lock);
        s_sum += sum;
    }

    /**
     * @brief Records whether the calling task's id still names its own entry.
     */
    void noteSelf(pdiutil::task_id_t self)
    {
        int16_t index = __task_scheduler.is_registered_task(self);
        task_t *t = __task_scheduler.get_task(self);
        bool own = (nullptr != t && t->m_task_id == self);
        std::lock_guard<std::mutex> held(s_lock);
        s_self_index = own ? (int)index : -1;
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

    /**
     * @brief Whether the task still has an entry that is not yet released.
     */
    bool held(pdiutil::task_id_t pid)
    {
        task_state_t state = TASK_STATE_SLEEPING;
        return __task_scheduler.getTaskState(pid, state) && TASK_STATE_ZOMBIE != state;
    }

    /**
     * @brief Passes the loop until the task's entry is released, which must not
     *        happen before the task's frame was left; false on either failure.
     */
    bool releasedAfterEnd(pdiutil::task_id_t pid, int ms)
    {
        for (int i = 0; i < ms; i++)
        {
            pass();
            if (!held(pid))
            {
                return 1 == ended();
            }
            pause(1);
        }
        return false;
    }

    /**
     * @brief Passes the loop until no entry answers to the id.
     */
    bool goneWithin(pdiutil::task_id_t pid, int ms)
    {
        for (int i = 0; i < ms; i++)
        {
            pass();
            if (__task_scheduler.is_registered_task(pid) < 0)
            {
                return true;
            }
            pause(1);
        }
        return false;
    }

    /**
     * @brief How many preemptive task records the port holds.
     */
    size_t preemptiveRecords()
    {
        CRITICAL_SECTION_ENTER
        size_t count = __i_preemptive_scheduler.m_tasks.size();
        CRITICAL_SECTION_EXIT
        return count;
    }

    /**
     * @brief A preemptive task that reads what its callable holds without yielding
     *        until the test lets it on, then reads it once more and yields forever.
     */
    CallBackVoidArgFn stretchTask(const std::string &payload)
    {
        return [payload]() {
            Ended frame;
            reach(1);
            while (!told(2))
            {
                readAll(payload);
            }
            for (int i = 0; i < 50; i++)
            {
                readAll(payload);
            }
            noteSelf(__i_preemptive_scheduler.current_task());
            reach(3);
            for (;;)
            {
                __i_preemptive_scheduler.yield();
                {
                    std::lock_guard<std::mutex> held(s_lock);
                    s_after++;
                }
                readAll(payload);
            }
        };
    }
}

TEST(tasklife, a_preemptive_task_removed_while_it_runs_keeps_its_callable_and_id_until_its_thread_ends)
{
    reset();
    size_t records = preemptiveRecords();
    std::string payload(512, 'p');
    pdiutil::task_id_t pid = start(stretchTask(payload), &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(reached(1));

    ASSERT_TRUE(__task_scheduler.remove_task(pid));
    for (int i = 0; i < 20; i++)
    {
        pass();
    }
    ASSERT_TRUE(held(pid));
    ASSERT_TRUE(__task_scheduler.is_registered_task(pid) >= 0);
    ASSERT_EQ(ended(), 0);

    go(2);
    ASSERT_TRUE(reached(3));
    ASSERT_TRUE(selfIndex() >= 0);
    ASSERT_TRUE(releasedAfterEnd(pid, 2000));
    ASSERT_TRUE(goneWithin(pid, 100));
    ASSERT_EQ(after(), 0);
    ASSERT_EQ(preemptiveRecords(), records);
}

TEST(tasklife, a_preemptive_task_killed_where_it_does_not_yield_is_released_only_after_its_thread_ends)
{
    reset();
    size_t records = preemptiveRecords();
    std::string payload(512, 'k');
    pdiutil::task_id_t pid = start(stretchTask(payload), &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(reached(1));

    ASSERT_TRUE(__task_scheduler.sendSignal(pid, SIG_KILL));
    for (int i = 0; i < 20; i++)
    {
        pass();
    }
    ASSERT_TRUE(held(pid));
    ASSERT_TRUE(__task_scheduler.is_registered_task(pid) >= 0);
    ASSERT_EQ(ended(), 0);

    go(2);
    ASSERT_TRUE(reached(3));
    ASSERT_TRUE(selfIndex() >= 0);
    ASSERT_TRUE(releasedAfterEnd(pid, 2000));
    ASSERT_TRUE(goneWithin(pid, 100));
    ASSERT_EQ(after(), 0);
    ASSERT_EQ(preemptiveRecords(), records);
}

TEST(tasklife, a_preemptive_task_removed_after_it_returned_is_released_once)
{
    reset();
    size_t records = preemptiveRecords();
    std::string payload(64, 'r');
    pdiutil::task_id_t pid = start([payload]() {
        Ended frame;
        readAll(payload);
        reach(1);
    }, &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(reached(1));
    for (int i = 0; i < 2000 && 0 == ended(); i++)
    {
        pause(1);
    }
    ASSERT_EQ(ended(), 1);
    __task_scheduler.remove_task(pid);
    __task_scheduler.remove_task(pid);
    ASSERT_TRUE(goneWithin(pid, 2000));
    ASSERT_EQ(preemptiveRecords(), records);
}

TEST(tasklife, a_cooperative_task_that_removes_itself_keeps_its_callable_until_it_has_left)
{
    reset();
    std::string payload(512, 'c');
    pdiutil::task_id_t pid = start([payload]() {
        Ended frame;
        pdiutil::task_id_t self = __i_cooperative_scheduler.current_task();
        __task_scheduler.remove_task(self);
        for (int i = 0; i < 50; i++)
        {
            readAll(payload);
        }
        noteSelf(self);
        reach(1);
        for (;;)
        {
            __i_cooperative_scheduler.yield();
            {
                std::lock_guard<std::mutex> held(s_lock);
                s_after++;
            }
            readAll(payload);
        }
    }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);

    __i_cooperative_scheduler.run();
    ASSERT_TRUE(reached(1));
    ASSERT_TRUE(selfIndex() >= 0);
    ASSERT_TRUE(held(pid));
    ASSERT_TRUE(releasedAfterEnd(pid, 2000));
    ASSERT_TRUE(goneWithin(pid, 100));
    ASSERT_EQ(after(), 0);
}

TEST(tasklife, a_cooperative_task_removed_while_it_waits_for_a_turn_leaves_without_running_again)
{
    reset();
    std::string payload(512, 'w');
    pdiutil::task_id_t pid = start([payload]() {
        Ended frame;
        for (;;)
        {
            readAll(payload);
            {
                std::lock_guard<std::mutex> held(s_lock);
                s_after++;
            }
            __i_cooperative_scheduler.yield();
        }
    }, &__i_cooperative_scheduler, TASK_MODE_COOPERATIVE);
    ASSERT_TRUE(pid >= 0);
    for (int i = 0; i < 3; i++)
    {
        __i_cooperative_scheduler.run();
    }
    ASSERT_EQ(after(), 3);

    ASSERT_TRUE(__task_scheduler.remove_task(pid));
    ASSERT_TRUE(held(pid));
    ASSERT_TRUE(releasedAfterEnd(pid, 2000));
    ASSERT_TRUE(goneWithin(pid, 100));
    ASSERT_EQ(after(), 3);
}

TEST(tasklife, a_full_table_does_not_hand_out_the_entry_of_a_task_still_ending)
{
    reset();
    std::string payload(512, 'f');
    pdiutil::task_id_t pid = start(stretchTask(payload), &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(reached(1));

    std::vector<pdiutil::task_id_t> fill;
    for (;;)
    {
        pdiutil::task_id_t id = __task_scheduler.register_task([]() {}, 1000000);
        if (id < 0) break;
        fill.push_back(id);
    }
    ASSERT_TRUE(!fill.empty());

    ASSERT_TRUE(__task_scheduler.remove_task(pid));
    ASSERT_EQ(__task_scheduler.register_task([]() {}, 1000000), (pdiutil::task_id_t)-1);
    for (int i = 0; i < 20; i++)
    {
        pass();
    }
    ASSERT_EQ(__task_scheduler.register_task([]() {}, 1000000), (pdiutil::task_id_t)-1);
    ASSERT_TRUE(held(pid));

    go(2);
    ASSERT_TRUE(reached(3));
    ASSERT_TRUE(selfIndex() >= 0);
    ASSERT_TRUE(releasedAfterEnd(pid, 2000));
    pdiutil::task_id_t extra = __task_scheduler.register_task([]() {}, 1000000);
    ASSERT_TRUE(extra >= 0);
    ASSERT_TRUE(extra != pid);

    fill.push_back(extra);
    for (size_t i = 0; i < fill.size(); i++)
    {
        __task_scheduler.remove_task(fill[i]);
    }
    pass();
}

#endif

TEST(tasklife, the_callable_of_a_task_on_its_own_context_is_never_replaced_while_its_thread_runs)
{
    reset();
    std::string payload(512, 'u');
    pdiutil::task_id_t pid = start(stretchTask(payload), &__i_preemptive_scheduler, TASK_MODE_PREEMPTIVE);
    ASSERT_TRUE(pid >= 0);
    ASSERT_TRUE(reached(1));

    std::string other(512, 'o');
    pdiutil::task_id_t replaced = __task_scheduler.updateInterval(pid, [other]() { readAll(other); }, 10);
    ASSERT_EQ(replaced, (pdiutil::task_id_t)-1);
    ASSERT_TRUE(held(pid));

    go(2);
    ASSERT_TRUE(reached(3));
    ASSERT_TRUE(__task_scheduler.remove_task(pid));
    ASSERT_TRUE(releasedAfterEnd(pid, 2000));
    ASSERT_TRUE(goneWithin(pid, 100));
}
