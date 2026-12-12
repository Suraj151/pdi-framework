/******************************** POSIX threads *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Threads, mutexes, condition variables, one time calls and thread specific data.
A thread runs in a cooperative context: it runs only when the loop gives it its
turn, so the loop and a thread never run at once. A thread has its own error
number, shares the descriptors of the caller that made it, and acts as that
caller's session; a wait inside a thread gives the loop its turn until it ends.
The loop itself never waits, so a call from it that would wait answers EAGAIN.
Where the port has no contexts, a thread cannot be made: ENOSYS.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#ifndef _PDI_PTHREAD_H_
#define _PDI_PTHREAD_H_

#include "pdi_time.h"

#ifdef ENABLE_POSIX_API

#define PDI_PTHREAD_CREATE_JOINABLE 0       /* a thread another thread or the loop joins */
#define PDI_PTHREAD_CREATE_DETACHED 1       /* a thread freed when it ends, never joined */
#define PDI_PTHREAD_MUTEX_NORMAL 0          /* a mutex its holder must not take again */
#define PDI_PTHREAD_MUTEX_RECURSIVE 1       /* a mutex its holder may take again, released as often */
#define PDI_PTHREAD_MUTEX_ERRORCHECK 2      /* a normal mutex that answers EDEADLK when taken again */
#define PDI_PTHREAD_MUTEX_DEFAULT PDI_PTHREAD_MUTEX_NORMAL  /* the type a mutex has without attributes */

#define PDI_PTHREAD_MUTEX_INITIALIZER { nullptr, 0, PDI_PTHREAD_MUTEX_NORMAL }  /* a mutex ready without init */
#define PDI_PTHREAD_COND_INITIALIZER { 0, 0 }                                   /* a condition ready without init */
#define PDI_PTHREAD_ONCE_INIT { 0 }                                             /* a one time call not yet made */

typedef struct posix_thread_t *pdi_pthread_t;
typedef uint8_t pdi_pthread_key_t;

typedef struct {
    uint32_t stacksize;
    int detachstate;
} pdi_pthread_attr_t;

typedef struct {
    int type;
} pdi_pthread_mutexattr_t;

typedef struct {
    void *owner;
    uint16_t count;
    int type;
} pdi_pthread_mutex_t;

typedef struct {
    int unused;
} pdi_pthread_condattr_t;

typedef struct {
    uint32_t waiters;
    uint32_t wakeups;
} pdi_pthread_cond_t;

typedef struct {
    int done;
} pdi_pthread_once_t;

/**
 * @brief Makes a thread that runs start with arg in a cooperative context.
 * @param thread Set to the thread.
 * @param attr Its stack size and detach state, or nullptr for the defaults.
 * @param start What the thread runs; what it returns is the thread's result.
 * @param arg Handed to start.
 * @return 0, or EAGAIN when the heap or the scheduler cannot hold the thread,
 *         EINVAL for bad attributes, ENOSYS where the port has no contexts.
 */
int pdi_pthread_create(pdi_pthread_t *thread, const pdi_pthread_attr_t *attr, void *(*start)(void *), void *arg);

/**
 * @brief Waits for a thread to end and takes its result, freeing it.
 * @param thread The thread.
 * @param retval Set to its result when not null.
 * @return 0, ESRCH for no such thread, EINVAL for a detached one, EDEADLK for
 *         the caller itself, EAGAIN from the loop while the thread runs.
 */
int pdi_pthread_join(pdi_pthread_t thread, void **retval);

/**
 * @brief Lets a thread be freed when it ends, never joined.
 * @param thread The thread.
 * @return 0, ESRCH for no such thread, EINVAL for one already detached.
 */
int pdi_pthread_detach(pdi_pthread_t thread);

/**
 * @brief Ends the calling thread with a result. The objects on its stack are not
 *        destroyed. From the loop it does nothing.
 * @param retval The result.
 */
void pdi_pthread_exit(void *retval);

/**
 * @brief The calling thread.
 * @return The thread, or nullptr for the loop.
 */
pdi_pthread_t pdi_pthread_self();

/**
 * @brief Whether two threads are the same.
 * @param t1 A thread.
 * @param t2 A thread.
 * @return Not 0 when they are.
 */
int pdi_pthread_equal(pdi_pthread_t t1, pdi_pthread_t t2);

/**
 * @brief Gives the loop its turn from a thread; from the loop it does nothing.
 * @return 0.
 */
int pdi_sched_yield();

/**
 * @brief Sets thread attributes to the defaults.
 * @param attr The attributes.
 * @return 0, or EINVAL for nullptr.
 */
int pdi_pthread_attr_init(pdi_pthread_attr_t *attr);

/**
 * @brief Lets go of thread attributes.
 * @param attr The attributes.
 * @return 0, or EINVAL for nullptr.
 */
int pdi_pthread_attr_destroy(pdi_pthread_attr_t *attr);

/**
 * @brief Sets the stack a thread made with these attributes gets.
 * @param attr The attributes.
 * @param stacksize Bytes, at least PDI_POSIX_THREAD_STACK_MIN.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_setstacksize(pdi_pthread_attr_t *attr, uint32_t stacksize);

/**
 * @brief The stack a thread made with these attributes gets.
 * @param attr The attributes.
 * @param stacksize Set to the bytes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_getstacksize(const pdi_pthread_attr_t *attr, uint32_t *stacksize);

/**
 * @brief Sets whether a thread made with these attributes starts detached.
 * @param attr The attributes.
 * @param state PDI_PTHREAD_CREATE_JOINABLE or PDI_PTHREAD_CREATE_DETACHED.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_setdetachstate(pdi_pthread_attr_t *attr, int state);

/**
 * @brief Whether a thread made with these attributes starts detached.
 * @param attr The attributes.
 * @param state Set to the state.
 * @return 0, or EINVAL.
 */
int pdi_pthread_attr_getdetachstate(const pdi_pthread_attr_t *attr, int *state);

/**
 * @brief Readies a mutex.
 * @param mutex The mutex.
 * @param attr Its type, or nullptr for a normal mutex.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutex_init(pdi_pthread_mutex_t *mutex, const pdi_pthread_mutexattr_t *attr);

/**
 * @brief Lets go of a mutex.
 * @param mutex The mutex.
 * @return 0, EBUSY while it is held, or EINVAL.
 */
int pdi_pthread_mutex_destroy(pdi_pthread_mutex_t *mutex);

/**
 * @brief Takes a mutex, waiting in a thread while another holds it.
 * @param mutex The mutex.
 * @return 0, EDEADLK for a normal or error checking mutex the caller holds,
 *         EAGAIN from the loop while another holds it, or EINVAL.
 */
int pdi_pthread_mutex_lock(pdi_pthread_mutex_t *mutex);

/**
 * @brief Takes a mutex when it is free.
 * @param mutex The mutex.
 * @return 0, EBUSY while another holds it or a normal mutex the caller holds, or EINVAL.
 */
int pdi_pthread_mutex_trylock(pdi_pthread_mutex_t *mutex);

/**
 * @brief Releases a mutex the caller holds.
 * @param mutex The mutex.
 * @return 0, EPERM when the caller does not hold it, or EINVAL.
 */
int pdi_pthread_mutex_unlock(pdi_pthread_mutex_t *mutex);

/**
 * @brief Sets mutex attributes to the defaults.
 * @param attr The attributes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_init(pdi_pthread_mutexattr_t *attr);

/**
 * @brief Lets go of mutex attributes.
 * @param attr The attributes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_destroy(pdi_pthread_mutexattr_t *attr);

/**
 * @brief Sets the type of mutex made with these attributes.
 * @param attr The attributes.
 * @param type PDI_PTHREAD_MUTEX_NORMAL, _RECURSIVE or _ERRORCHECK.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_settype(pdi_pthread_mutexattr_t *attr, int type);

/**
 * @brief The type of mutex made with these attributes.
 * @param attr The attributes.
 * @param type Set to the type.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_gettype(const pdi_pthread_mutexattr_t *attr, int *type);

/**
 * @brief Readies a condition variable.
 * @param cond The condition.
 * @param attr Accepted and not used.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_init(pdi_pthread_cond_t *cond, const pdi_pthread_condattr_t *attr);

/**
 * @brief Lets go of a condition variable.
 * @param cond The condition.
 * @return 0, EBUSY while a thread waits on it, or EINVAL.
 */
int pdi_pthread_cond_destroy(pdi_pthread_cond_t *cond);

/**
 * @brief Releases a mutex and waits in a thread to be signalled, then takes the
 *        mutex again.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @return 0, EPERM when the caller does not hold the mutex, EAGAIN from the loop,
 *         or EINVAL.
 */
int pdi_pthread_cond_wait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex);

/**
 * @brief As pdi_pthread_cond_wait, until a wall clock time.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @param abstime The wall clock time to stop waiting at.
 * @return 0, ETIMEDOUT when the time came first, or as pdi_pthread_cond_wait.
 */
int pdi_pthread_cond_timedwait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex, const struct pdi_timespec *abstime);

/**
 * @brief Wakes one thread waiting on a condition.
 * @param cond The condition.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_signal(pdi_pthread_cond_t *cond);

/**
 * @brief Wakes every thread waiting on a condition.
 * @param cond The condition.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_broadcast(pdi_pthread_cond_t *cond);

/**
 * @brief Calls a routine the first time and never again for the same control.
 * @param once The control.
 * @param routine The routine.
 * @return 0, or EINVAL.
 */
int pdi_pthread_once(pdi_pthread_once_t *once, void (*routine)());

/**
 * @brief Makes a key each thread keeps its own value under.
 * @param key Set to the key.
 * @param destructor Called with a thread's value when it ends with one, or nullptr.
 * @return 0, EAGAIN when PDI_POSIX_KEYS_MAX keys are made, or ENOMEM.
 */
int pdi_pthread_key_create(pdi_pthread_key_t *key, void (*destructor)(void *));

/**
 * @brief Lets go of a key; values under it are left to their owners.
 * @param key The key.
 * @return 0, or EINVAL for a key not made.
 */
int pdi_pthread_key_delete(pdi_pthread_key_t key);

/**
 * @brief The caller's value under a key.
 * @param key The key.
 * @return The value, nullptr when none is set.
 */
void *pdi_pthread_getspecific(pdi_pthread_key_t key);

/**
 * @brief Sets the caller's value under a key.
 * @param key The key.
 * @param value The value.
 * @return 0, EINVAL for a key not made, or ENOMEM.
 */
int pdi_pthread_setspecific(pdi_pthread_key_t key, const void *value);

#endif

#endif
