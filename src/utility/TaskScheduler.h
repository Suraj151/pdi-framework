/**************************** TaskScheduler ***********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

The TaskScheduler class provides functionality for scheduling and managing 
tasks with specified intervals or timeouts. It supports task registration, 
execution, and removal, making it useful for managing periodic or delayed 
operations in embedded systems.

Author          : Suraj I.
Created Date    : 1st June 2019
******************************************************************************/

#ifndef __TASK_SCHEDULER_H__
#define __TASK_SCHEDULER_H__

#include "iUtilityInterface.h"
#include <interface/pdi/threading/iExecution.h>

class iMutex;

/**
 * @class TaskScheduler
 * @brief Provides functionality for scheduling and managing tasks.
 *
 * The TaskScheduler class allows for registering tasks with specific intervals
 * or timeouts, executing them, and removing them when necessary. It supports
 * task prioritization and handles expired tasks automatically.
 */
class TaskScheduler : public iExecutionScheduler
{
public:
    /**
     * @brief Default constructor for the TaskScheduler class.
     */
    TaskScheduler();

    /**
     * @brief Destructor for the TaskScheduler class.
     */
    ~TaskScheduler();

    /**
     * @brief Parameterized constructor for the TaskScheduler class.
     *
     * Registers a task with the specified parameters.
     *
     * @param _task_fn The callback function to execute for the task.
     * @param _duration The interval or timeout duration for the task in milliseconds.
     * @param _task_priority The priority of the task (default is DEFAULT_TASK_PRIORITY).
     * @param _last_millis The last execution time of the task (default is 0).
     */
    TaskScheduler(CallBackVoidArgFn _task_fn, pdiutil::millis_t _duration, pdiutil::task_priority_t _task_priority = DEFAULT_TASK_PRIORITY, pdiutil::millis_t _last_millis = 0);

    /**
     * @brief Sets a one-time timeout for a task.
     *
     * @param _task_fn The callback function to execute after the timeout.
     * @param _duration The timeout duration in milliseconds.
     * @param _now_millis The current time in milliseconds.
     * @param _task_priority The priority of the task (default is DEFAULT_TASK_PRIORITY).
     * @return The unique ID of the registered task.
     */
    pdiutil::task_id_t setTimeout(CallBackVoidArgFn _task_fn, pdiutil::millis_t _duration, pdiutil::millis_t _now_millis, pdiutil::task_priority_t _task_priority = DEFAULT_TASK_PRIORITY, const char* _name = nullptr, uint8_t _owner = 0);

    /**
     * @brief Update a one-time timeout for a task.
     *
     * @param _task_id The unique ID of the task to update.
     * @param _task_fn The callback function to execute after the timeout.
     * @param _duration The timeout duration in milliseconds.
     * @param _now_millis The current time in milliseconds.
     * @param _task_priority The priority of the task (default is DEFAULT_TASK_PRIORITY).
     * @return The unique ID of the registered task.
     */
    pdiutil::task_id_t updateTimeout(pdiutil::task_id_t _task_id, CallBackVoidArgFn _task_fn, pdiutil::millis_t _duration, pdiutil::millis_t _now_millis, pdiutil::task_priority_t _task_priority = DEFAULT_TASK_PRIORITY);

    /**
     * @brief Sets a recurring interval for a task.
     *
     * @param _task_fn The callback function to execute at each interval.
     * @param _duration The interval duration in milliseconds.
     * @param _now_millis The current time in milliseconds.
     * @param _task_priority The priority of the task (default is DEFAULT_TASK_PRIORITY).
     * @return The unique ID of the registered task.
     */
    pdiutil::task_id_t setInterval(CallBackVoidArgFn _task_fn, pdiutil::millis_t _duration, pdiutil::millis_t _now_millis, pdiutil::task_priority_t _task_priority = DEFAULT_TASK_PRIORITY, const char* _name = nullptr, uint8_t _owner = 0);

    /**
     * @brief Updates the interval of an existing task.
     *
     * @param _task_id The unique ID of the task to update.
     * @param _task_fn The callback function for the task.
     * @param _duration The new interval duration in milliseconds.
     * @param _task_priority The priority of the task (default is DEFAULT_TASK_PRIORITY).
     * @param _last_millis The last execution time of the task (default is 0).
     * @param _max_attempts The maximum number of attempts for the task (default is -1 for unlimited).
     * @return The unique ID of the updated task, or -1 for a task on its own context, whose callable is never replaced.
     */
    pdiutil::task_id_t updateInterval(pdiutil::task_id_t _task_id, CallBackVoidArgFn _task_fn, pdiutil::millis_t _duration, pdiutil::task_priority_t _task_priority = DEFAULT_TASK_PRIORITY, pdiutil::millis_t _last_millis = 0, pdiutil::attempts_t _max_attempts = -1, const char* _name = nullptr, uint8_t _owner = 0);

    /**
     * @brief Changes only how often a registered task runs, leaving its callable untouched,
     *        so a task may change its own pace while it runs.
     * @param _task_id The task to change.
     * @param _duration The new interval in milliseconds.
     * @return False when no such task is registered.
     */
    bool setTaskInterval(pdiutil::task_id_t _task_id, pdiutil::millis_t _duration);

    /**
     * @brief Clears a one-time timeout task.
     *
     * @param _id The unique ID of the task to clear.
     * @return True if the task was successfully cleared, false otherwise.
     */
    bool clearTimeout(pdiutil::task_id_t _id);

    /**
     * @brief Clears a recurring interval task.
     *
     * @param _id The unique ID of the task to clear.
     * @return True if the task was successfully cleared, false otherwise.
     */
    bool clearInterval(pdiutil::task_id_t _id);

    /**
     * @brief Registers a new task.
     *
     * @param _task_fn The callback function for the task.
     * @param _duration The interval or timeout duration for the task in milliseconds (default is 1).
     * @param _task_priority The priority of the task (default is DEFAULT_TASK_PRIORITY).
     * @param _last_millis The last execution time of the task (default is 0).
     * @param _max_attempts The maximum number of attempts for the task (default is -1 for unlimited).
     * @return The unique ID of the registered task.
     */
    pdiutil::task_id_t register_task(CallBackVoidArgFn _task_fn, pdiutil::millis_t _duration = 1, pdiutil::task_priority_t _task_priority = DEFAULT_TASK_PRIORITY, pdiutil::millis_t _last_millis = 0, pdiutil::attempts_t _max_attempts = -1, const char* _name = nullptr, uint8_t _owner = 0);

    /**
     * @brief Attach a human-readable name to an already-registered task.
     * @return true if the task was found and updated.
     */
    bool setTaskName(pdiutil::task_id_t _id, const char* _name);

    /**
     * @brief Attach an owning session id to an already-registered task.
     * @return true if the task was found and updated.
     */
    bool setTaskOwner(pdiutil::task_id_t _id, uint8_t _owner);

    /**
     * @brief Mark an already-registered task as a service's own work, so the
     *        system hooks run around it.
     * @return true if the task was found and updated.
     */
    bool setTaskSystem(pdiutil::task_id_t _id);

    /**
     * @brief Hooks run before and after every task marked as a service's own work;
     * either missing runs neither.
     */
    void setSystemHooks(system_enter_fn_t _enter, system_leave_fn_t _leave);

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    /**
     * @brief The hook that fills who a task on its own context runs as, when the
     * task is scheduled; without it such a task runs as the system.
     */
    void setIdentityHook(identity_fill_fn_t _fill);

    /**
     * @brief Makes this resource's lock now, before any task can race to make it.
     */
    void initLock();

    /**
     * @brief The task the calling context runs, when it is a cooperative or
     * preemptive task.
     * @return the task's ID, or -1 on the loop.
     */
    pdiutil::task_id_t runningContextTaskId();
    #endif

    /**
     * @brief Update the nice value of a task (POSIX-style, -20..19).
     *        Does not immediately re-sort; caller may follow with rebaseAndRestartPrioTasks().
     * @return true if the task was found and updated.
     */
    bool setTaskNice(pdiutil::task_id_t _id, int8_t _nice);

    /**
     * @brief Choose how a task is scored against the others, for one that is
     *        wanted on time rather than merely eventually.
     * @return true if the task was found and updated.
     */
    bool setTaskPolicy(pdiutil::task_id_t _id, task_policy_t _policy);

    /**
     * @brief Change a registered task's priority.
     * @return true if the task was found and updated.
     */
    bool setTaskPriority(pdiutil::task_id_t _id, pdiutil::task_priority_t _priority);

    /**
     * @brief Set the priority on a task record, keeping its weight in step.
     */
    static void setTaskPriority(task_t& _t, pdiutil::task_priority_t _priority);

    /**
     * @brief Set the policy on a task record, keeping its weight in step.
     */
    static void setTaskPolicy(task_t& _t, task_policy_t _policy);

    /**
     * @brief Set the nice value on a task record, keeping its weight in step.
     */
    static void setTaskNice(task_t& _t, int8_t _nice);

    /**
     * @brief The weight a task's service is divided by, so a heavier one is
     *        charged less for the same run and comes up again sooner.
     * @return the weight, never zero.
     */
    static uint32_t taskWeight(const task_t& _t);

    /**
     * @brief Look up a task by its ID and find its owning session.
     * @return owner session id, or 0 if not found (kernel).
     */
    uint8_t getTaskOwner(pdiutil::task_id_t _id);

    /**
     * @brief The ID of the task the loop is running now.
     * @return the running task's ID, or -1 when no task is running.
     */
    pdiutil::task_id_t runningTaskId();

    /**
     * @brief Deliver a POSIX-style signal to a task. Consumed on the next tick.
     *        SIG_KILL, SIG_TERM and SIG_HUP reap the task; SIG_STOP/CONT suspend
     *        and resume it.
     * @return true if the task was found and the signal queued.
     */
    bool sendSignal(pdiutil::task_id_t _id, signal_t _sig);

    /**
     * @brief Deliver a signal to every task whose m_name matches _name (exact
     *        string equality). Skips tasks the caller isn't authorized to signal.
     * @param _name           Task name to match (nullptr / empty → no match).
     * @param _sig            Signal number to queue.
     * @param _requester_sid  Session id of the caller (for owner check).
     * @param _is_root        Bypass owner check when true.
     * @return Number of tasks the signal was delivered to.
     */
    uint16_t sendSignalByName(const char* _name, signal_t _sig, uint8_t _requester_sid, bool _is_root);

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    /**
     * @brief Silences the given terminal for every task that prints to it and sends
     *        each one that is not system work SIG_HUP, once its session has ended;
     *        answers how many were signalled.
     */
    uint16_t hangUpTerminal(iTerminalInterface *_terminal);
    #endif

    /**
     * @brief Executes all registered tasks that are due.
     */
    void handle_tasks();

    /**
     * @brief Removes all expired tasks from the scheduler.
     */
    void remove_expired_tasks(void);

    /**
     * @brief Sets the teardown hook run once when a task is reaped.
     *
     * @param _id The unique ID of the task.
     * @param _fn The callback to run when the task is released.
     * @return True if the task was found and the hook set.
     */
    bool setTaskFinalizer(pdiutil::task_id_t _id, CallBackVoidPointerArgFn _fn);

    /**
     * @brief Sets whether a task obeys stop and continue signals.
     *
     * @param _id The unique ID of the task.
     * @param _stoppable False to have stop and continue ignored.
     * @return True if the task was found.
     */
    bool setTaskStoppable(pdiutil::task_id_t _id, bool _stoppable);

    /**
     * @brief Reports whether a task already carries a teardown hook.
     *
     * @param _id The unique ID of the task.
     * @return True when the task exists and has a finalizer set.
     */
    bool hasTaskFinalizer(pdiutil::task_id_t _id);

    /**
     * @brief Checks if a task is registered.
     *
     * @param _id The unique ID of the task to check.
     * @return The index of the task if registered, or -1 if not found.
     */
    int16_t is_registered_task(pdiutil::task_id_t _id);

    /**
     * @brief Removes a task from the scheduler. A task on a context of its own is
     *        asked to end as a kill does, and keeps its entry until the loop reaps it.
     *
     * @param _id The unique ID of the task to remove.
     * @return True if the task was successfully removed, false otherwise.
     */
    bool remove_task(pdiutil::task_id_t _id);

    /**
     * @brief Frees a task's entry at once with its callable, context and identity;
     *        the port calls it once the task's own context has stopped for good.
     *
     * @param _id The unique ID of the task to release.
     * @return True if the task was found and released.
     */
    bool releaseTask(pdiutil::task_id_t _id);

    /**
     * @brief Generates a unique ID for a new task.
     *
     * @return A unique task ID.
     */
    pdiutil::task_id_t get_unique_task_id(void);

    /**
     * @brief Get task by its id
     *
     * @return task pointer pointing to task
     */
    task_t* get_task(pdiutil::task_id_t _id);

    /**
     * @brief The state of a task, read under the scheduler's lock.
     *
     * @param _id The unique ID of the task.
     * @param _state Set to the task's state when it is found.
     * @return True if the task was found.
     */
    bool getTaskState(pdiutil::task_id_t _id, task_state_t &_state);

    /**
     * @brief The priority of a task, read under the scheduler's lock.
     *
     * @param _id The unique ID of the task.
     * @param _priority Set to the task's priority when it is found.
     * @return True if the task was found.
     */
    bool getTaskPriority(pdiutil::task_id_t _id, pdiutil::task_priority_t &_priority);

    /**
     * @brief Number of registered tasks (live or zombie).
     */
    uint16_t getTaskCount() const;

    /**
     * @brief Number of slots the table holds, live or free.
     *
     * Upper bound for a getTaskByIndex() enumeration.
     */
    uint16_t getTaskSlots() const {
      return m_tasks.size();
    }

    /**
     * @brief Get task by index in the registration order. Read-only enumeration
     *        for observability tools (procfs, ps). Returns nullptr if out of range.
     */
    task_t* getTaskByIndex(uint16_t idx);

    /**
     * @brief Copies a task's record under the scheduler's lock, without its
     *        callables or the objects it owns, for a reader in any context.
     *
     * @param _id The unique ID of the task.
     * @param _out Set to the copy when the task is found.
     * @return True if the task was found.
     */
    bool copyTask(pdiutil::task_id_t _id, task_t &_out);

    /**
     * @brief Copies the record at an index in registration order, as copyTask().
     *
     * @param idx The slot index, below getTaskSlots().
     * @param _out Set to the copy when the slot holds a task.
     * @return True if the slot holds a task.
     */
    bool copyTaskByIndex(uint16_t idx, task_t &_out);

    /**
     * @brief Sets the maximum number of tasks allowed in the scheduler.
     *
     * @param maxtasks The maximum number of tasks.
     */
    void setMaxTasksLimit(uint8_t maxtasks);

    /**
     * @brief Sets the utility interface for the scheduler.
     *
     * This must be set before starting the scheduler.
     *
     * @param util Pointer to the utility interface.
     */
    void setUtilityInterface(iUtilityInterface *util);

    /**
     * @brief Break the task execution, sort with priorities and restart the task queue.
     *
     */
    void rebaseAndRestartPrioTasks();

    /**
     * @brief Base class api to yield the running task.
     * Currently handling device specific yield not switching context as this is under cooperative schedule context.
     */
    void yield() override;

    /**
     * @brief Sleep the current task .
     * Currently not handling here as this is under cooperative schedule context.
     * @param ms sleep time in milliseconds.
     */
    void sleep(uint32_t ms) override;

    /**
     * @brief Mute the current task .
     * Currently not handling here as this is under cooperative schedule context.
     */
    void mute() override;

    /**
     * @brief Run the scheduled tasks.
     * This needs to be called from main entry loop to run the cooperative tasks.
     */
    void run() override;

    #ifdef ENABLE_CONTEXTUAL_EXECUTION

    /**
     * @brief Schedule task under context based execution scheduler, printing to
     *        the given terminal, or to its maker's when none is given.
     */
    int scheduleUnderExecSched(iExecutionScheduler* _exec_sched, pdiutil::task_id_t _task_id, task_mode_t _task_mode, uint32_t _stackdepth, iTerminalInterface* _terminal = nullptr);

    /**
     * @brief Frees a task's identity, giving up its hold on the terminal it
     *        prints to; called with the scheduler's lock let go.
     */
    static void dropIdentity(task_identity_t *&_identity);

    #endif

protected:
    /**
     * @var pdiutil::vector<task_t> m_tasks
     * @brief Vector of registered tasks.
     */
    pdiutil::vector<task_t> m_tasks;

    /**
     * @var iUtilityInterface* m_util
     * @brief Pointer to the utility interface.
     */
    iUtilityInterface *m_util;

    /**
     * @brief Sort the task indices according to their priority and score.
     *
     */
    uint16_t getSortedTaskList(uint16_t* _priority_indices, uint16_t _task_count);

    /**
     * @brief Return the computed score for task.
     *
     */
    int computeScore(const task_t& _t, uint64_t _now);

    /**
     * @brief Where a new task starts in the service ledger: level with the least
     *        served task that is due now, so it competes with what is waiting to
     *        run, and never above the floor. The floor rises with each task that
     *        runs, also while it is the only one due, so placing a task at the floor
     *        alone could put it behind every busy task for as long as they take to
     *        catch up.
     *
     * @return The vruntime a new task starts with.
     */
    uint64_t startingVruntime();

    /**
     * @brief Clears and hands back an entry already removed and owing nothing (no finalizer,
     *        no running caller, no context), or the table size when none is left.
     */
    uint16_t reclaimRemovedSlot();

private:
    /**
     * @var uint8_t m_max_tasks
     * @brief Maximum number of tasks allowed in the scheduler.
     */
    uint8_t m_max_tasks;

    /**
     * @var bool m_rebase_start_priotask
     * @brief Break the task execution, sort with priorities and restart the task queue.
     */
    bool m_rebase_start_priotask;

    /**
     * @var uint64_t m_min_vruntime
     * @brief Floor a newly registered task starts at, so it cannot arrive owing nothing and monopolise.
     */
    uint64_t m_min_vruntime;

    /**
     * @var pdiutil::task_id_t m_next_task_id
     * @brief Id to hand to the next task registered, advancing rather than refilling gaps.
     */
    pdiutil::task_id_t m_next_task_id;

    /**
     * @var system_enter_fn_t m_system_enter
     * @brief Run before a task marked as a service's own work.
     */
    system_enter_fn_t m_system_enter;

    /**
     * @var system_leave_fn_t m_system_leave
     * @brief Run after it, with what m_system_enter answered.
     */
    system_leave_fn_t m_system_leave;

    #ifdef ENABLE_CONTEXTUAL_EXECUTION
    mutable iMutex *m_lock;
    identity_fill_fn_t m_identity_fill;
    #endif
};

/**
 * @brief Global instance of the TaskScheduler class.
 *
 * This instance is used to manage tasks throughout the PDI stack.
 */
extern TaskScheduler __task_scheduler;

#endif
