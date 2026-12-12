/**************************** Task Scheduler Tests ****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 16th Aug 2026
******************************************************************************/

#include <FakeClock.h>
#include <pditest.h>
#include <config/Common.h>
#include <utility/TaskScheduler.h>

static int s_counter_a = 0;
static int s_counter_b = 0;
static int s_order[8];
static int s_order_len = 0;

static void resetCounters()
{
    s_counter_a = 0;
    s_counter_b = 0;
    s_order_len = 0;
    memset(s_order, 0, sizeof(s_order));
}

static void bumpA()
{
    s_counter_a++;
    if (s_order_len < 8)
    {
        s_order[s_order_len++] = 1;
    }
}

static void bumpB()
{
    s_counter_b++;
    if (s_order_len < 8)
    {
        s_order[s_order_len++] = 2;
    }
}

/**
 * Drive the scheduler forward in whole millisecond steps so every due task gets
 * a tick, the way a real serve loop would.
 */
static void runFor(TaskScheduler &scheduler, pditest::FakeClock &clock, uint32_t milliseconds)
{
    for (uint32_t i = 0; i < milliseconds; i++)
    {
        clock.advance(1);
        scheduler.handle_tasks();
    }
}

TEST(scheduler, registers_and_reports_a_task)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t id = scheduler.setInterval(bumpA, 10, clock.millis_now());
    ASSERT_GT(id, 0);
    ASSERT_EQ(scheduler.getTaskCount(), (uint16_t)1);
    ASSERT_GE(scheduler.is_registered_task(id), 0);
}

static TaskScheduler *s_running_sched = nullptr;
static pdiutil::task_id_t s_seen_running = -2;

static void recordRunning()
{
    s_seen_running = s_running_sched->runningTaskId();
}

TEST(scheduler, the_running_task_id_names_the_task_being_run_and_none_outside_a_run)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    s_running_sched = &scheduler;
    s_seen_running = -2;

    scheduler.setInterval(bumpA, 10, clock.millis_now());
    pdiutil::task_id_t id = scheduler.setInterval(recordRunning, 10, clock.millis_now());
    ASSERT_EQ(scheduler.runningTaskId(), (pdiutil::task_id_t)-1);
    runFor(scheduler, clock, 30);

    ASSERT_EQ(s_seen_running, id);
    ASSERT_EQ(scheduler.runningTaskId(), (pdiutil::task_id_t)-1);
    s_running_sched = nullptr;
}

TEST(scheduler, interval_task_repeats)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    scheduler.setInterval(bumpA, 10, clock.millis_now());
    runFor(scheduler, clock, 100);

    ASSERT_GE(s_counter_a, 9);
    ASSERT_LE(s_counter_a, 11);
}

TEST(scheduler, interval_task_does_not_run_before_it_is_due)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    scheduler.setInterval(bumpA, 50, clock.millis_now());
    runFor(scheduler, clock, 40);

    ASSERT_EQ(s_counter_a, 0);
}

TEST(scheduler, timeout_task_runs_once)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    scheduler.setTimeout(bumpA, 20, clock.millis_now());
    runFor(scheduler, clock, 200);

    ASSERT_EQ(s_counter_a, 1);
}

TEST(scheduler, timeout_task_is_reaped_after_firing)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t id = scheduler.setTimeout(bumpA, 20, clock.millis_now());
    runFor(scheduler, clock, 200);
    scheduler.remove_expired_tasks();

    ASSERT_EQ(scheduler.is_registered_task(id), (int16_t)-1);
}

TEST(scheduler, clear_interval_stops_a_task)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t id = scheduler.setInterval(bumpA, 10, clock.millis_now());
    runFor(scheduler, clock, 50);
    int before = s_counter_a;

    ASSERT_TRUE(scheduler.clearInterval(id));
    scheduler.remove_expired_tasks();
    runFor(scheduler, clock, 50);

    ASSERT_EQ(s_counter_a, before);
}

TEST(scheduler, clear_interval_rejects_an_unknown_id)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    ASSERT_FALSE(scheduler.clearInterval(9999));
}

TEST(scheduler, update_interval_changes_the_period)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t id = scheduler.setInterval(bumpA, 100, clock.millis_now());
    runFor(scheduler, clock, 50);
    ASSERT_EQ(s_counter_a, 0);

    scheduler.updateInterval(id, bumpA, 10, DEFAULT_TASK_PRIORITY, clock.millis_now());
    runFor(scheduler, clock, 100);

    ASSERT_GT(s_counter_a, 5);
}

TEST(scheduler, update_interval_registers_an_unknown_id_as_a_new_task)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t id = scheduler.updateInterval(4242, bumpA, 10, DEFAULT_TASK_PRIORITY,
                                                     clock.millis_now());
    ASSERT_NE(id, (pdiutil::task_id_t)4242);
    ASSERT_EQ(scheduler.getTaskCount(), (uint16_t)1);
}

TEST(scheduler, two_tasks_both_run)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    scheduler.setInterval(bumpA, 10, clock.millis_now());
    scheduler.setInterval(bumpB, 10, clock.millis_now());
    runFor(scheduler, clock, 50);

    ASSERT_GT(s_counter_a, 0);
    ASSERT_GT(s_counter_b, 0);
}

TEST(scheduler, remove_task_drops_it_from_the_table)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t id = scheduler.setInterval(bumpA, 10, clock.millis_now());
    ASSERT_TRUE(scheduler.remove_task(id));
    scheduler.remove_expired_tasks();

    ASSERT_EQ(scheduler.is_registered_task(id), (int16_t)-1);
}

/**
 * Registers tasks until the table refuses one, returning how many it took.
 */
static uint16_t fillTable(TaskScheduler &scheduler, pditest::FakeClock &clock, pdiutil::task_id_t *ids, uint16_t room)
{
    uint16_t made = 0;
    while (made < room)
    {
        pdiutil::task_id_t id = scheduler.setInterval(bumpA, 10, clock.millis_now());
        if (id < 0) break;
        ids[made++] = id;
    }
    return made;
}

static int s_finalized = 0;

TEST(scheduler, a_full_table_reuses_a_removed_task_entry_before_the_loop_clears_it)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t ids[MAX_SCHEDULABLE_TASKS + 1];
    uint16_t made = fillTable(scheduler, clock, ids, MAX_SCHEDULABLE_TASKS + 1);
    ASSERT_EQ(made, (uint16_t)MAX_SCHEDULABLE_TASKS);
    ASSERT_TRUE(scheduler.remove_task(ids[3]));

    pdiutil::task_id_t again = scheduler.setInterval(bumpB, 10, clock.millis_now());
    ASSERT_GT(again, 0);
    ASSERT_EQ(scheduler.is_registered_task(ids[3]), (int16_t)-1);
    ASSERT_EQ(scheduler.getTaskCount(), (uint16_t)MAX_SCHEDULABLE_TASKS);

    runFor(scheduler, clock, 500);
    ASSERT_GT(s_counter_b, 0);
}

TEST(scheduler, a_removed_task_still_owing_its_finalizer_is_not_reused_and_the_finalizer_runs_once)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();
    s_finalized = 0;

    pdiutil::task_id_t ids[MAX_SCHEDULABLE_TASKS + 1];
    uint16_t made = fillTable(scheduler, clock, ids, MAX_SCHEDULABLE_TASKS + 1);
    ASSERT_EQ(made, (uint16_t)MAX_SCHEDULABLE_TASKS);
    ASSERT_TRUE(scheduler.setTaskFinalizer(ids[5], [](void *) { s_finalized++; }));
    ASSERT_TRUE(scheduler.remove_task(ids[5]));

    ASSERT_LT(scheduler.setInterval(bumpB, 10, clock.millis_now()), 0);
    ASSERT_EQ(s_finalized, 0);

    scheduler.remove_expired_tasks();
    ASSERT_EQ(s_finalized, 1);
    ASSERT_GT(scheduler.setInterval(bumpB, 10, clock.millis_now()), 0);
    scheduler.remove_expired_tasks();
    ASSERT_EQ(s_finalized, 1);
}

static TaskScheduler *s_fin_sched = nullptr;
static pdiutil::task_id_t s_fin_own = -1;
static pdiutil::task_id_t s_fin_seen = -1;
static pdiutil::task_id_t s_fin_made = 0;

TEST(scheduler, an_entry_whose_finalizer_is_running_is_never_handed_to_a_new_task)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t ids[MAX_SCHEDULABLE_TASKS + 1];
    ASSERT_EQ(fillTable(scheduler, clock, ids, MAX_SCHEDULABLE_TASKS + 1), (uint16_t)MAX_SCHEDULABLE_TASKS);
    s_fin_sched = &scheduler;
    s_fin_own = ids[7];
    s_fin_seen = -1;
    s_fin_made = 0;
    ASSERT_TRUE(scheduler.setTaskFinalizer(ids[7], [](void *entry) {
        s_fin_made = s_fin_sched->setInterval(bumpB, 10, 0);
        s_fin_seen = static_cast<task_t *>(entry)->m_task_id;
    }));
    ASSERT_TRUE(scheduler.remove_task(ids[7]));
    scheduler.remove_expired_tasks();

    ASSERT_LT(s_fin_made, 0);
    ASSERT_EQ(s_fin_seen, s_fin_own);
    ASSERT_GT(scheduler.setInterval(bumpB, 10, clock.millis_now()), 0);
}

TEST(scheduler, a_table_full_of_live_tasks_still_refuses_a_new_one)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t ids[MAX_SCHEDULABLE_TASKS + 1];
    ASSERT_EQ(fillTable(scheduler, clock, ids, MAX_SCHEDULABLE_TASKS + 1), (uint16_t)MAX_SCHEDULABLE_TASKS);
    ASSERT_LT(scheduler.setInterval(bumpB, 10, clock.millis_now()), 0);
    for (uint16_t i = 0; i < MAX_SCHEDULABLE_TASKS; i++)
    {
        ASSERT_GE(scheduler.is_registered_task(ids[i]), 0);
    }
}

TEST(scheduler, task_name_and_owner_round_trip)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    pdiutil::task_id_t id = scheduler.setInterval(bumpA, 10, clock.millis_now(),
                                                  DEFAULT_TASK_PRIORITY, "worker", 3);
    ASSERT_EQ(scheduler.getTaskOwner(id), (uint8_t)3);

    ASSERT_TRUE(scheduler.setTaskOwner(id, 7));
    ASSERT_EQ(scheduler.getTaskOwner(id), (uint8_t)7);

    ASSERT_TRUE(scheduler.setTaskName(id, "renamed"));
    task_t *task = scheduler.get_task(id);
    ASSERT_NOT_NULL(task);
}

TEST(scheduler, unique_ids_do_not_collide_while_tasks_are_live)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    pdiutil::task_id_t first = scheduler.setInterval(bumpA, 10, clock.millis_now());
    pdiutil::task_id_t second = scheduler.setInterval(bumpB, 10, clock.millis_now());
    pdiutil::task_id_t third = scheduler.setInterval(bumpA, 10, clock.millis_now());

    ASSERT_NE(first, second);
    ASSERT_NE(second, third);
    ASSERT_NE(first, third);
}

/**
 * The id of a reaped task is not handed to the next task registered, so a
 * caller still holding it cannot reach whatever came after it.
 */
TEST(scheduler, id_of_a_reaped_task_is_not_handed_out_again)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t oneshot = scheduler.setTimeout(bumpA, 10, clock.millis_now());
    runFor(scheduler, clock, 50);
    scheduler.remove_expired_tasks();
    ASSERT_EQ(scheduler.is_registered_task(oneshot), (int16_t)-1);

    pdiutil::task_id_t replacement = scheduler.setInterval(bumpB, 10, clock.millis_now());
    ASSERT_NE(replacement, oneshot);
}

/**
 * A caller holding the id of a task that has gone gets a task of its own, and
 * the task registered after it keeps the callback it was given.
 */
TEST(scheduler, a_stale_id_does_not_retarget_the_task_that_followed_it)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    pdiutil::task_id_t staleid = scheduler.setTimeout(bumpA, 10, clock.millis_now());
    runFor(scheduler, clock, 50);
    scheduler.remove_expired_tasks();

    scheduler.setInterval(bumpB, 10, clock.millis_now());
    resetCounters();
    runFor(scheduler, clock, 50);
    ASSERT_GT(s_counter_b, 0);

    scheduler.updateInterval(staleid, bumpA, 10, DEFAULT_TASK_PRIORITY, clock.millis_now());
    resetCounters();
    runFor(scheduler, clock, 50);

    ASSERT_GT(s_counter_a, 0);
    ASSERT_GT(s_counter_b, 0);
}

/**
 * Ids run out eventually and start again from one. A task still holding a low
 * id must be stepped over rather than duplicated.
 */
TEST(scheduler, an_id_still_in_use_is_skipped_when_ids_start_again)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    pdiutil::task_id_t keeper = scheduler.setInterval(bumpA, 1000, clock.millis_now());
    ASSERT_EQ(keeper, (pdiutil::task_id_t)1);

    bool wrapped = false;
    pdiutil::task_id_t previous = keeper;

    for (int32_t i = 0; i < MAX_TASK_ID + 4; i++)
    {
        pdiutil::task_id_t id = scheduler.setInterval(bumpB, 1000, clock.millis_now());
        ASSERT_TRUE(id > 0);
        ASSERT_NE(id, keeper);

        if (id < previous) wrapped = true;
        previous = id;

        scheduler.remove_task(id);
        scheduler.remove_expired_tasks();
    }

    ASSERT_TRUE(wrapped);
    ASSERT_EQ(scheduler.is_registered_task(keeper) >= 0, true);
}

TEST(scheduler, a_finalizer_runs_with_the_task_when_it_is_reaped)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    static pdiutil::task_id_t reaped_id;
    static int reaped_count;
    reaped_id = -1;
    reaped_count = 0;

    pdiutil::task_id_t id = scheduler.setTimeout(bumpA, 10, clock.millis_now());
    ASSERT_GT(id, 0);

    ASSERT_FALSE(scheduler.hasTaskFinalizer(id));
    ASSERT_TRUE(scheduler.setTaskFinalizer(id, [](void *arg) {
        task_t *task = reinterpret_cast<task_t *>(arg);
        if (nullptr != task) reaped_id = task->m_task_id;
        reaped_count++;
    }));
    ASSERT_TRUE(scheduler.hasTaskFinalizer(id));

    // the timeout fires, then the slot is released on a later pass
    runFor(scheduler, clock, 60);

    ASSERT_EQ(reaped_count, 1);
    ASSERT_EQ((int)reaped_id, (int)id);
    ASSERT_LT(scheduler.is_registered_task(id), 0);
}

TEST(scheduler, a_task_made_unstoppable_before_it_runs_reads_back_unstoppable)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    pdiutil::task_id_t id = scheduler.register_task([]() {});
    ASSERT_GT(id, 0);

    task_t record;
    ASSERT_TRUE(scheduler.copyTask(id, record));
    ASSERT_TRUE(record.m_stoppable);

    ASSERT_TRUE(scheduler.setTaskStoppable(id, false));
    ASSERT_TRUE(scheduler.copyTask(id, record));
    ASSERT_FALSE(record.m_stoppable);

    ASSERT_FALSE(scheduler.setTaskStoppable((pdiutil::task_id_t)(id + 100), false));
    scheduler.remove_task(id);
}

TEST(scheduler, a_task_removed_before_it_was_ever_scheduled_runs_its_finalizer_once)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    static int calls;
    calls = 0;
    pdiutil::task_id_t id = scheduler.register_task([]() {});
    ASSERT_GT(id, 0);
    ASSERT_TRUE(scheduler.setTaskFinalizer(id, [](void *) { calls++; }));

    ASSERT_TRUE(scheduler.remove_task(id));
    runFor(scheduler, clock, 60);

    ASSERT_EQ(calls, 1);
    ASSERT_LT(scheduler.is_registered_task(id), 0);
}

TEST(scheduler, a_finalizer_is_not_run_twice)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    static int calls;
    calls = 0;

    pdiutil::task_id_t id = scheduler.setTimeout(bumpA, 10, clock.millis_now());
    scheduler.setTaskFinalizer(id, [](void *) { calls++; });

    runFor(scheduler, clock, 200);

    ASSERT_EQ(calls, 1);
}

TEST(scheduler, a_cleared_task_still_runs_its_finalizer)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    static int calls;
    calls = 0;

    pdiutil::task_id_t id = scheduler.setInterval(bumpA, 10, clock.millis_now());
    scheduler.setTaskFinalizer(id, [](void *) { calls++; });

    scheduler.clearInterval(id);
    runFor(scheduler, clock, 30);

    ASSERT_EQ(calls, 1);
    ASSERT_LT(scheduler.is_registered_task(id), 0);
}

/**
 * A task record carrying nothing but the weight the ladder gives that
 * priority, nice and policy, so a rung can be read without a scheduler.
 */
static task_t weighed(pdiutil::task_priority_t priority, int8_t nice = 0,
                      task_policy_t policy = TASK_POLICY_FIFO)
{
    task_t task;
    TaskScheduler::setTaskPolicy(task, policy);
    TaskScheduler::setTaskNice(task, nice);
    TaskScheduler::setTaskPriority(task, priority);
    return task;
}

TEST(scheduler, the_ladder_rises_with_priority)
{
    ASSERT_LT(weighed(LOW_TASK_PRIORITY).m_weight, weighed(MEDIUM_TASK_PRIORITY).m_weight);
    ASSERT_LT(weighed(MEDIUM_TASK_PRIORITY).m_weight, weighed(HIGH_TASK_PRIORITY).m_weight);
    ASSERT_LT(weighed(HIGH_TASK_PRIORITY).m_weight, weighed(MAX_TASK_PRIORITY).m_weight);
}

TEST(scheduler, the_ladder_rungs_hold_the_values_the_design_names)
{
    ASSERT_EQ(weighed(LOW_TASK_PRIORITY).m_weight, (uint32_t)27);
    ASSERT_EQ(weighed(MEDIUM_TASK_PRIORITY).m_weight, (uint32_t)939);
    ASSERT_EQ(weighed(HIGH_TASK_PRIORITY).m_weight, (uint32_t)8068);
    ASSERT_EQ(weighed(MAX_TASK_PRIORITY).m_weight, (uint32_t)69531);
}

TEST(scheduler, a_nicer_task_weighs_less_and_a_meaner_one_more)
{
    ASSERT_LT(weighed(MEDIUM_TASK_PRIORITY, 10).m_weight, weighed(MEDIUM_TASK_PRIORITY).m_weight);
    ASSERT_GT(weighed(MEDIUM_TASK_PRIORITY, -10).m_weight, weighed(MEDIUM_TASK_PRIORITY).m_weight);
}

TEST(scheduler, a_round_robin_task_weighs_the_nominal_whatever_its_priority)
{
    ASSERT_EQ(weighed(LOW_TASK_PRIORITY, 0, TASK_POLICY_ROUNDROBIN).m_weight,
              (uint32_t)TASK_WEIGHT_NOMINAL);
    ASSERT_EQ(weighed(MAX_TASK_PRIORITY, 0, TASK_POLICY_ROUNDROBIN).m_weight,
              (uint32_t)TASK_WEIGHT_NOMINAL);
}

TEST(scheduler, a_deadline_task_outweighs_the_same_priority_on_fifo)
{
    ASSERT_EQ(weighed(MEDIUM_TASK_PRIORITY, 0, TASK_POLICY_DEADLINE).m_weight,
              weighed(MEDIUM_TASK_PRIORITY).m_weight * (uint32_t)TASK_WEIGHT_DEADLINE_BOOST);
}

TEST(scheduler, a_weight_is_never_zero_at_the_floor_of_the_ladder)
{
    ASSERT_GE(weighed(0, 19).m_weight, (uint32_t)1);
    ASSERT_GE(weighed(0, 19, TASK_POLICY_DEADLINE).m_weight, (uint32_t)1);
}

TEST(scheduler, every_setter_leaves_the_cached_weight_in_step)
{
    task_t task;

    TaskScheduler::setTaskPriority(task, MAX_TASK_PRIORITY);
    ASSERT_EQ(task.m_weight, TaskScheduler::taskWeight(task));

    TaskScheduler::setTaskNice(task, 7);
    ASSERT_EQ(task.m_weight, TaskScheduler::taskWeight(task));

    TaskScheduler::setTaskPolicy(task, TASK_POLICY_DEADLINE);
    ASSERT_EQ(task.m_weight, TaskScheduler::taskWeight(task));
}

static pditest::FakeClock *s_burn_clock = nullptr;

static void burnA()
{
    s_counter_a++;
    if (nullptr != s_burn_clock) s_burn_clock->advanceMicros(1000);
}

static void burnB()
{
    s_counter_b++;
    if (nullptr != s_burn_clock) s_burn_clock->advanceMicros(1000);
}

TEST(scheduler, a_run_is_charged_against_the_task_weight)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();
    s_burn_clock = &clock;

    pdiutil::task_id_t id = scheduler.setInterval(burnA, 10, clock.millis_now());
    scheduler.setTaskPriority(id, MEDIUM_TASK_PRIORITY);

    task_t *task = scheduler.get_task(id);
    ASSERT_NE(task, (task_t *)nullptr);
    uint32_t weight = task->m_weight;

    runFor(scheduler, clock, 12);
    s_burn_clock = nullptr;

    ASSERT_EQ(s_counter_a, 1);
    ASSERT_EQ(task->m_task_exec_us, (uint32_t)1000);
    ASSERT_EQ(task->m_vruntime, ((uint64_t)1000 * (uint64_t)TASK_WEIGHT_NOMINAL) / (uint64_t)weight);
}

TEST(scheduler, a_heavier_task_comes_up_more_often_than_a_light_one)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();
    s_burn_clock = &clock;

    pdiutil::task_id_t heavy = scheduler.setInterval(burnA, 1, clock.millis_now());
    pdiutil::task_id_t light = scheduler.setInterval(burnB, 1, clock.millis_now());
    scheduler.setTaskPriority(heavy, MAX_TASK_PRIORITY);
    scheduler.setTaskPriority(light, LOW_TASK_PRIORITY);

    runFor(scheduler, clock, 200);
    s_burn_clock = nullptr;

    ASSERT_GT(s_counter_a, s_counter_b);
}

TEST(scheduler, a_due_task_is_taken_before_one_that_owes_less_but_is_not_due)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();
    s_burn_clock = &clock;

    pdiutil::task_id_t often = scheduler.setInterval(burnA, 1, clock.millis_now());
    scheduler.setTaskPriority(often, LOW_TASK_PRIORITY);
    runFor(scheduler, clock, 50);

    pdiutil::task_id_t seldom = scheduler.setInterval(burnB, 1000, clock.millis_now());
    scheduler.setTaskPriority(seldom, MAX_TASK_PRIORITY);

    int before = s_counter_a;
    runFor(scheduler, clock, 50);
    s_burn_clock = nullptr;

    ASSERT_EQ(s_counter_b, 0);
    ASSERT_GT(s_counter_a, before);
}

TEST(scheduler, a_task_changes_its_own_pace_and_keeps_running)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();

    static TaskScheduler *s_scheduler = nullptr;
    static pdiutil::task_id_t s_id = 0;
    s_scheduler = &scheduler;
    s_id = scheduler.setInterval([]() {
        s_counter_a++;
        if (1 == s_counter_a)
        {
            s_scheduler->setTaskInterval(s_id, 10);
        }
    }, 100, clock.millis_now());

    runFor(scheduler, clock, 100);
    ASSERT_EQ(s_counter_a, 1);

    runFor(scheduler, clock, 100);
    ASSERT_GE(s_counter_a, 9);
    ASSERT_LE(s_counter_a, 12);
    ASSERT_GE(scheduler.is_registered_task(s_id), 0);
}

TEST(scheduler, set_task_interval_rejects_an_unknown_id)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);

    ASSERT_FALSE(scheduler.setTaskInterval(4242, 10));
}

static uint32_t s_service_burn_us = 0;
static bool s_heavy_ran = false;
static int s_timer_fired = 0;

static void serviceTick()
{
    if (nullptr != s_burn_clock) s_burn_clock->advanceMicros(s_service_burn_us);
}

static void heavyOnce()
{
    if (nullptr == s_burn_clock) return;
    s_burn_clock->advanceMicros(s_heavy_ran ? 50 : 300000);
    s_heavy_ran = true;
}

static void timerFired()
{
    s_timer_fired++;
}

/**
 * One pass of the loop, the clock moving on a little when the pass ran nothing,
 * so a test can drive the scheduler the way the serve loop does: many passes a
 * millisecond, each running at most one task.
 */
static void pass(TaskScheduler &scheduler, pditest::FakeClock &clock)
{
    uint64_t before = clock.micros_now();
    scheduler.handle_tasks();
    if (clock.micros_now() == before)
    {
        clock.advanceMicros(20);
    }
}

/**
 * A task that once ran long owes far more than the services that run every
 * millisecond, and while it was the only one due the scheduler's floor rose to
 * what it owes. A timer set after that must still start level with the tasks
 * waiting to run, not at that floor: placed there, it lost every pass to the
 * busy services and fired seconds late, which ended a background download
 * whose first wake it was.
 */
TEST(scheduler, a_timer_set_while_services_are_busy_fires_on_time_after_a_long_run_raised_the_floor)
{
    TaskScheduler scheduler;
    pditest::FakeClock clock;
    scheduler.setUtilityInterface(&clock);
    resetCounters();
    s_burn_clock = &clock;
    s_heavy_ran = false;
    s_timer_fired = 0;

    for (int i = 0; i < 3; i++)
    {
        pdiutil::task_id_t service = scheduler.setInterval(serviceTick, 1, clock.millis_now());
        scheduler.setTaskPriority(service, MAX_TASK_PRIORITY);
    }
    pdiutil::task_id_t heavy = scheduler.setInterval(heavyOnce, 50, clock.millis_now());
    scheduler.setTaskPriority(heavy, LOW_TASK_PRIORITY);

    s_service_burn_us = 100;
    while (clock.millis_now() < 600)
    {
        pass(scheduler, clock);
    }

    s_service_burn_us = 400;
    uint32_t set_at = clock.millis_now();
    scheduler.setTimeout(timerFired, 10, set_at);
    while (0 == s_timer_fired && clock.millis_now() < set_at + 2000)
    {
        pass(scheduler, clock);
    }
    uint32_t took = clock.millis_now() - set_at;
    s_burn_clock = nullptr;

    ASSERT_TRUE(s_heavy_ran);
    ASSERT_EQ(s_timer_fired, 1);
    ASSERT_LE(took, (uint32_t)50);
}
