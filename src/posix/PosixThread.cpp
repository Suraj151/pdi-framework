/******************************** POSIX threads *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Threads in cooperative contexts. A thread runs only when the loop gives it its
turn. While it runs it acts as the session that made it, and gives that up each
time it hands the loop its turn; it ends once that session is gone. Where the
port has no contexts, a thread cannot be made.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include "pdi_pthread.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"

#ifdef ENABLE_CONTEXTUAL_EXECUTION

#include <interface/pdi.h>
#include <service_provider/session/SessionManager.h>
#include <utility/TaskScheduler.h>

static posix_thread_t *s_threads = nullptr;

/**
 * @brief The record of a thread the layer made, by its task id.
 * @param task The task id.
 * @return The record, or nullptr.
 */
static posix_thread_t *posixThreadOf(pdiutil::task_id_t task)
{
    PDI_LOCK_GUARD(posixLock());
    for (posix_thread_t *t = s_threads; nullptr != t && task >= 0; t = t->m_next)
    {
        if (t->m_task == task)
        {
            return t;
        }
    }
    return nullptr;
}

/**
 * @brief The record of the calling thread.
 * @return The record, or nullptr outside a thread the layer made.
 */
static posix_thread_t *posixThreadSelf()
{
    return posixThreadOf(__i_cooperative_scheduler.current_task());
}

/**
 * @brief Whether a record is a thread the layer still holds.
 * @param thread The record.
 * @return true when it is.
 */
static bool posixThreadKnown(posix_thread_t *thread)
{
    PDI_LOCK_GUARD(posixLock());
    for (posix_thread_t *t = s_threads; nullptr != t; t = t->m_next)
    {
        if (t == thread)
        {
            return true;
        }
    }
    return false;
}

/**
 * @brief Takes a record out of the layer's list and frees it.
 * @param thread The record.
 */
static void posixThreadFree(posix_thread_t *thread)
{
    PDI_LOCK_GUARD(posixLock());
    for (posix_thread_t **link = &s_threads; nullptr != *link; link = &(*link)->m_next)
    {
        if (*link == thread)
        {
            *link = thread->m_next;
            break;
        }
    }
    pdiutil::safe_delete(thread);
}

/**
 * @brief Ends the thread when it was made in a session that has since ended.
 * @param thread The record.
 */
static void posixSessionHeld(posix_thread_t *thread)
{
    if (thread->m_hassession && nullptr == SessionManager::current())
    {
        longjmp(thread->m_jump, 2);
    }
}

/**
 * @brief What a thread's task runs: the start routine, in its session, then the
 *        destructors of the keys it holds values under.
 * @param thread The record.
 */
static void posixThreadMain(posix_thread_t *thread)
{
    if (0 == setjmp(thread->m_jump))
    {
        posixSessionHeld(thread);
        thread->m_ret = thread->m_fn(thread->m_arg);
    }
    posixKeysRun(posixContext());
}

/**
 * @brief Marks a thread's task reaped, freeing a detached thread.
 * @param thread The record.
 */
static void posixThreadReaped(posix_thread_t *thread)
{
    thread->m_reaped = true;
    if (thread->m_detached)
    {
        posixThreadFree(thread);
    }
}

/**
 * @brief Whether the caller runs in a thread made by the layer.
 * @return true inside such a thread.
 */
bool posixInThread()
{
    return nullptr != posixThreadSelf();
}

/**
 * @brief Gives the loop its turn from a thread, for ms or for one pass when 0,
 *        ending the thread once back if its session has ended. Outside a thread
 *        it does nothing.
 * @param ms How long, 0 for one pass.
 */
void posixThreadWait(uint32_t ms)
{
    posix_thread_t *self = posixThreadSelf();
    if (nullptr == self)
    {
        return;
    }
    if (0 == ms)
    {
        __i_cooperative_scheduler.yield();
    }
    else
    {
        __i_cooperative_scheduler.sleep(ms);
    }
    posixSessionHeld(self);
}

/**
 * @brief Makes a thread that runs start with arg in a cooperative context.
 * @param thread Set to the thread.
 * @param attr Its stack size and detach state, or nullptr for the defaults.
 * @param start What the thread runs; what it returns is the thread's result.
 * @param arg Handed to start.
 * @return 0, or EAGAIN when the heap or the scheduler cannot hold the thread,
 *         EINVAL for bad attributes, ENOSYS where the port has no contexts.
 */
int pdi_pthread_create(pdi_pthread_t *thread, const pdi_pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    if (nullptr == thread || nullptr == start)
    {
        return EINVAL;
    }
    uint32_t stack = (nullptr != attr) ? attr->stacksize : PDI_POSIX_THREAD_STACK;
    bool detached = (nullptr != attr) && (PDI_PTHREAD_CREATE_DETACHED == attr->detachstate);
    if (stack < PDI_POSIX_THREAD_STACK_MIN)
    {
        return EINVAL;
    }
    posix_ctx_t *process = posixProcessContext();
    posix_thread_t *made = (nullptr != process) ? pdiutil::safe_new<posix_thread_t>() : nullptr;
    if (nullptr == made)
    {
        return EAGAIN;
    }
    made->m_fn = start;
    made->m_arg = arg;
    made->m_detached = detached;
    session_t *s = SessionManager::current();
    made->m_hassession = (nullptr != s);
    uint8_t sid = made->m_hassession ? s->m_sid : 0;

    pdiutil::task_id_t task = __task_scheduler.register_task([made]() { posixThreadMain(made); }, 1, DEFAULT_TASK_PRIORITY,
                                                             0, -1, nullptr, sid);
    if (task < 0)
    {
        pdiutil::safe_delete(made);
        return EAGAIN;
    }
    made->m_task = task;
    __task_scheduler.setTaskName(task, RODT_ATTR("pthread"));
    __task_scheduler.setTaskFinalizer(task, [made](void *) { posixThreadReaped(made); });
    {
        PDI_LOCK_GUARD(posixLock());
        made->m_next = s_threads;
        s_threads = made;
    }
    if (nullptr == posixThreadContextMake(task, process) ||
        0 != __task_scheduler.scheduleUnderExecSched(&__i_cooperative_scheduler, task, TASK_MODE_COOPERATIVE, stack))
    {
        __task_scheduler.setTaskFinalizer(task, nullptr);
        __task_scheduler.remove_task(task);
        posixThreadFree(made);
        return EAGAIN;
    }
    *thread = made;
    return 0;
}

/**
 * @brief Waits for a thread to end and takes its result, freeing it.
 * @param thread The thread.
 * @param retval Set to its result when not null.
 * @return 0, ESRCH for no such thread, EINVAL for a detached one, EDEADLK for
 *         the caller itself, EAGAIN from the loop while the thread runs.
 */
int pdi_pthread_join(pdi_pthread_t thread, void **retval)
{
    if (!posixThreadKnown(thread))
    {
        return ESRCH;
    }
    if (thread->m_detached)
    {
        return EINVAL;
    }
    if (posixThreadSelf() == thread)
    {
        return EDEADLK;
    }
    while (!thread->m_reaped)
    {
        if (!posixInThread())
        {
            return EAGAIN;
        }
        posixThreadWait(0);
        if (!posixThreadKnown(thread))
        {
            return ESRCH;
        }
    }
    if (nullptr != retval)
    {
        *retval = thread->m_ret;
    }
    posixThreadFree(thread);
    return 0;
}

/**
 * @brief Lets a thread be freed when it ends, never joined.
 * @param thread The thread.
 * @return 0, ESRCH for no such thread, EINVAL for one already detached.
 */
int pdi_pthread_detach(pdi_pthread_t thread)
{
    if (!posixThreadKnown(thread))
    {
        return ESRCH;
    }
    if (thread->m_detached)
    {
        return EINVAL;
    }
    thread->m_detached = true;
    if (thread->m_reaped)
    {
        posixThreadFree(thread);
    }
    return 0;
}

/**
 * @brief Ends the calling thread with a result. The objects on its stack are not
 *        destroyed. From the loop it does nothing.
 * @param retval The result.
 */
void pdi_pthread_exit(void *retval)
{
    posix_thread_t *self = posixThreadSelf();
    if (nullptr != self)
    {
        self->m_ret = retval;
        longjmp(self->m_jump, 1);
    }
}

/**
 * @brief The calling thread.
 * @return The thread, or nullptr for the loop.
 */
pdi_pthread_t pdi_pthread_self()
{
    return posixThreadSelf();
}

#else

/**
 * @brief Whether the caller runs in a thread made by the layer.
 * @return true inside such a thread.
 */
bool posixInThread()
{
    return false;
}

/**
 * @brief Gives the loop its turn from a thread, for ms or for one pass when 0,
 *        ending the thread once back if its session has ended. Outside a thread
 *        it does nothing.
 * @param ms How long, 0 for one pass.
 */
void posixThreadWait(uint32_t ms)
{
}

/**
 * @brief Makes a thread that runs start with arg in a cooperative context.
 * @param thread Set to the thread.
 * @param attr Its stack size and detach state, or nullptr for the defaults.
 * @param start What the thread runs; what it returns is the thread's result.
 * @param arg Handed to start.
 * @return 0, or EAGAIN when the heap or the scheduler cannot hold the thread,
 *         EINVAL for bad attributes, ENOSYS where the port has no contexts.
 */
int pdi_pthread_create(pdi_pthread_t *thread, const pdi_pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    return (nullptr == thread || nullptr == start) ? EINVAL : ENOSYS;
}

/**
 * @brief Waits for a thread to end and takes its result, freeing it.
 * @param thread The thread.
 * @param retval Set to its result when not null.
 * @return 0, ESRCH for no such thread, EINVAL for a detached one, EDEADLK for
 *         the caller itself, EAGAIN from the loop while the thread runs.
 */
int pdi_pthread_join(pdi_pthread_t thread, void **retval)
{
    return ESRCH;
}

/**
 * @brief Lets a thread be freed when it ends, never joined.
 * @param thread The thread.
 * @return 0, ESRCH for no such thread, EINVAL for one already detached.
 */
int pdi_pthread_detach(pdi_pthread_t thread)
{
    return ESRCH;
}

/**
 * @brief Ends the calling thread with a result. The objects on its stack are not
 *        destroyed. From the loop it does nothing.
 * @param retval The result.
 */
void pdi_pthread_exit(void *retval)
{
}

/**
 * @brief The calling thread.
 * @return The thread, or nullptr for the loop.
 */
pdi_pthread_t pdi_pthread_self()
{
    return nullptr;
}

#endif

/**
 * @brief Whether two threads are the same.
 * @param t1 A thread.
 * @param t2 A thread.
 * @return Not 0 when they are.
 */
int pdi_pthread_equal(pdi_pthread_t t1, pdi_pthread_t t2)
{
    return (t1 == t2) ? 1 : 0;
}

/**
 * @brief Gives the loop its turn from a thread; from the loop it does nothing.
 * @return 0.
 */
int pdi_sched_yield()
{
    posixThreadWait(0);
    return 0;
}

/**
 * @brief Sets thread attributes to the defaults.
 * @param attr The attributes.
 * @return 0, or EINVAL for nullptr.
 */
int pdi_pthread_attr_init(pdi_pthread_attr_t *attr)
{
    if (nullptr == attr)
    {
        return EINVAL;
    }
    attr->stacksize = PDI_POSIX_THREAD_STACK;
    attr->detachstate = PDI_PTHREAD_CREATE_JOINABLE;
    return 0;
}

/**
 * @brief Lets go of thread attributes.
 * @param attr The attributes.
 * @return 0, or EINVAL for nullptr.
 */
int pdi_pthread_attr_destroy(pdi_pthread_attr_t *attr)
{
    return (nullptr == attr) ? EINVAL : 0;
}

/**
 * @brief Sets the stack a thread made with these attributes gets.
 * @param attr The attributes.
 * @param stacksize Bytes, at least PDI_POSIX_THREAD_STACK_MIN.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_setstacksize(pdi_pthread_attr_t *attr, uint32_t stacksize)
{
    if (nullptr == attr || stacksize < PDI_POSIX_THREAD_STACK_MIN)
    {
        return EINVAL;
    }
    attr->stacksize = stacksize;
    return 0;
}

/**
 * @brief The stack a thread made with these attributes gets.
 * @param attr The attributes.
 * @param stacksize Set to the bytes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_getstacksize(const pdi_pthread_attr_t *attr, uint32_t *stacksize)
{
    if (nullptr == attr || nullptr == stacksize)
    {
        return EINVAL;
    }
    *stacksize = attr->stacksize;
    return 0;
}

/**
 * @brief Sets whether a thread made with these attributes starts detached.
 * @param attr The attributes.
 * @param state PDI_PTHREAD_CREATE_JOINABLE or PDI_PTHREAD_CREATE_DETACHED.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_setdetachstate(pdi_pthread_attr_t *attr, int state)
{
    if (nullptr == attr || (PDI_PTHREAD_CREATE_JOINABLE != state && PDI_PTHREAD_CREATE_DETACHED != state))
    {
        return EINVAL;
    }
    attr->detachstate = state;
    return 0;
}

/**
 * @brief Whether a thread made with these attributes starts detached.
 * @param attr The attributes.
 * @param state Set to the state.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_getdetachstate(const pdi_pthread_attr_t *attr, int *state)
{
    if (nullptr == attr || nullptr == state)
    {
        return EINVAL;
    }
    *state = attr->detachstate;
    return 0;
}

#endif
