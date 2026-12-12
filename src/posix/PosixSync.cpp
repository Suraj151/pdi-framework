/************************ POSIX mutexes and semaphores ************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Mutexes, condition variables, one time calls, thread specific data and counting
semaphores. Their state lives in the caller's own structure, so none needs the
heap but the keys. A wait inside a thread gives the loop its turn until it
ends; a wait from the loop answers EAGAIN, as the loop never waits.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include "pdi_pthread.h"
#include "pdi_semaphore.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"

static posix_keys_t *s_keys = nullptr;

/**
 * @brief Whether a wall clock time has come.
 * @param abstime The time.
 * @param came Set to whether it has.
 * @return false when the time is not one or the clock is not set.
 */
static bool posixTimeCame(const struct pdi_timespec *abstime, bool &came)
{
    if (nullptr == abstime || abstime->tv_nsec < 0 || abstime->tv_nsec >= 1000000000)
    {
        return false;
    }
    struct pdi_timespec now;
    if (0 != pdi_clock_gettime(PDI_CLOCK_REALTIME, &now))
    {
        return false;
    }
    came = (now.tv_sec > abstime->tv_sec) || (now.tv_sec == abstime->tv_sec && now.tv_nsec >= abstime->tv_nsec);
    return true;
}

/**
 * @brief Readies a mutex.
 * @param mutex The mutex.
 * @param attr Its type, or nullptr for a normal mutex.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutex_init(pdi_pthread_mutex_t *mutex, const pdi_pthread_mutexattr_t *attr)
{
    int type = (nullptr != attr) ? attr->type : PDI_PTHREAD_MUTEX_DEFAULT;
    if (nullptr == mutex || type < PDI_PTHREAD_MUTEX_NORMAL || type > PDI_PTHREAD_MUTEX_ERRORCHECK)
    {
        return EINVAL;
    }
    mutex->owner = nullptr;
    mutex->count = 0;
    mutex->type = type;
    return 0;
}

/**
 * @brief Lets go of a mutex.
 * @param mutex The mutex.
 * @return 0, EBUSY while it is held, or EINVAL.
 */
int pdi_pthread_mutex_destroy(pdi_pthread_mutex_t *mutex)
{
    if (nullptr == mutex)
    {
        return EINVAL;
    }
    return (nullptr != mutex->owner) ? EBUSY : 0;
}

/**
 * @brief Takes a mutex once for the caller when it is free or the caller holds a
 *        recursive one.
 * @param mutex The mutex.
 * @param me The caller's record.
 * @return 0, EBUSY while another holds it, EDEADLK for a mutex of another type
 *         the caller holds, or EAGAIN when a recursive one is held too often.
 */
static int posixMutexTake(pdi_pthread_mutex_t *mutex, void *me)
{
    if (nullptr == mutex->owner)
    {
        mutex->owner = me;
        mutex->count = 1;
        return 0;
    }
    if (mutex->owner != me)
    {
        return EBUSY;
    }
    if (PDI_PTHREAD_MUTEX_RECURSIVE != mutex->type)
    {
        return EDEADLK;
    }
    if (UINT16_MAX == mutex->count)
    {
        return EAGAIN;
    }
    mutex->count++;
    return 0;
}

/**
 * @brief Takes a mutex, waiting in a thread while another holds it.
 * @param mutex The mutex.
 * @return 0, EDEADLK for a normal or error checking mutex the caller holds,
 *         EAGAIN from the loop while another holds it, or EINVAL.
 */
int pdi_pthread_mutex_lock(pdi_pthread_mutex_t *mutex)
{
    if (nullptr == mutex)
    {
        return EINVAL;
    }
    void *me = posixContext();
    if (nullptr == me)
    {
        return EAGAIN;
    }
    for (;;)
    {
        int rc = posixMutexTake(mutex, me);
        if (EBUSY != rc)
        {
            return rc;
        }
        if (!posixInThread())
        {
            return EAGAIN;
        }
        posixThreadWait(0);
    }
}

/**
 * @brief Takes a mutex when it is free.
 * @param mutex The mutex.
 * @return 0, EBUSY while another holds it or a normal mutex the caller holds, or EINVAL.
 */
int pdi_pthread_mutex_trylock(pdi_pthread_mutex_t *mutex)
{
    if (nullptr == mutex)
    {
        return EINVAL;
    }
    void *me = posixContext();
    if (nullptr == me)
    {
        return EAGAIN;
    }
    int rc = posixMutexTake(mutex, me);
    return (EDEADLK == rc) ? EBUSY : rc;
}

/**
 * @brief Releases a mutex the caller holds.
 * @param mutex The mutex.
 * @return 0, EPERM when the caller does not hold it, or EINVAL.
 */
int pdi_pthread_mutex_unlock(pdi_pthread_mutex_t *mutex)
{
    if (nullptr == mutex)
    {
        return EINVAL;
    }
    if (nullptr == mutex->owner || mutex->owner != (void *)posixContext())
    {
        return EPERM;
    }
    if (0 == --mutex->count)
    {
        mutex->owner = nullptr;
    }
    return 0;
}

/**
 * @brief Sets mutex attributes to the defaults.
 * @param attr The attributes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_init(pdi_pthread_mutexattr_t *attr)
{
    if (nullptr == attr)
    {
        return EINVAL;
    }
    attr->type = PDI_PTHREAD_MUTEX_DEFAULT;
    return 0;
}

/**
 * @brief Lets go of mutex attributes.
 * @param attr The attributes.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_destroy(pdi_pthread_mutexattr_t *attr)
{
    return (nullptr == attr) ? EINVAL : 0;
}

/**
 * @brief Sets the type of mutex made with these attributes.
 * @param attr The attributes.
 * @param type PDI_PTHREAD_MUTEX_NORMAL, _RECURSIVE or _ERRORCHECK.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_settype(pdi_pthread_mutexattr_t *attr, int type)
{
    if (nullptr == attr || type < PDI_PTHREAD_MUTEX_NORMAL || type > PDI_PTHREAD_MUTEX_ERRORCHECK)
    {
        return EINVAL;
    }
    attr->type = type;
    return 0;
}

/**
 * @brief The type of mutex made with these attributes.
 * @param attr The attributes.
 * @param type Set to the type.
 * @return 0, or EINVAL.
 */
int pdi_pthread_mutexattr_gettype(const pdi_pthread_mutexattr_t *attr, int *type)
{
    if (nullptr == attr || nullptr == type)
    {
        return EINVAL;
    }
    *type = attr->type;
    return 0;
}

/**
 * @brief Readies a condition variable.
 * @param cond The condition.
 * @param attr Accepted and not used.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_init(pdi_pthread_cond_t *cond, const pdi_pthread_condattr_t *attr)
{
    if (nullptr == cond)
    {
        return EINVAL;
    }
    cond->waiters = 0;
    cond->wakeups = 0;
    return 0;
}

/**
 * @brief Lets go of a condition variable.
 * @param cond The condition.
 * @return 0, EBUSY while a thread waits on it, or EINVAL.
 */
int pdi_pthread_cond_destroy(pdi_pthread_cond_t *cond)
{
    if (nullptr == cond)
    {
        return EINVAL;
    }
    return (0 != cond->waiters) ? EBUSY : 0;
}

/**
 * @brief Releases a mutex and waits in a thread to be signalled or for a time,
 *        then takes the mutex again.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @param abstime The wall clock time to stop waiting at, or nullptr.
 * @return 0, ETIMEDOUT, EPERM, EAGAIN from the loop, or EINVAL.
 */
static int posixCondWait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex, const struct pdi_timespec *abstime)
{
    if (nullptr == cond || nullptr == mutex)
    {
        return EINVAL;
    }
    void *me = posixContext();
    if (nullptr == me || mutex->owner != me)
    {
        return EPERM;
    }
    bool came = false;
    if (nullptr != abstime && !posixTimeCame(abstime, came))
    {
        return EINVAL;
    }
    if (!posixInThread())
    {
        return EAGAIN;
    }
    uint16_t held = mutex->count;
    mutex->owner = nullptr;
    mutex->count = 0;
    cond->waiters++;
    bool timedout = false;
    for (;;)
    {
        if (0 != cond->wakeups)
        {
            cond->wakeups--;
            break;
        }
        if (nullptr != abstime && posixTimeCame(abstime, came) && came)
        {
            timedout = true;
            break;
        }
        posixThreadWait(0);
    }
    cond->waiters--;
    while (nullptr != mutex->owner)
    {
        posixThreadWait(0);
    }
    mutex->owner = me;
    mutex->count = held;
    return timedout ? ETIMEDOUT : 0;
}

/**
 * @brief Releases a mutex and waits in a thread to be signalled, then takes the
 *        mutex again.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @return 0, EPERM when the caller does not hold the mutex, EAGAIN from the loop,
 *         or EINVAL.
 */
int pdi_pthread_cond_wait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex)
{
    return posixCondWait(cond, mutex, nullptr);
}

/**
 * @brief As pdi_pthread_cond_wait, until a wall clock time.
 * @param cond The condition.
 * @param mutex A mutex the caller holds.
 * @param abstime The wall clock time to stop waiting at.
 * @return 0, ETIMEDOUT when the time came first, or as pdi_pthread_cond_wait.
 */
int pdi_pthread_cond_timedwait(pdi_pthread_cond_t *cond, pdi_pthread_mutex_t *mutex, const struct pdi_timespec *abstime)
{
    return (nullptr == abstime) ? EINVAL : posixCondWait(cond, mutex, abstime);
}

/**
 * @brief Wakes one thread waiting on a condition.
 * @param cond The condition.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_signal(pdi_pthread_cond_t *cond)
{
    if (nullptr == cond)
    {
        return EINVAL;
    }
    if (cond->waiters > cond->wakeups)
    {
        cond->wakeups++;
    }
    return 0;
}

/**
 * @brief Wakes every thread waiting on a condition.
 * @param cond The condition.
 * @return 0, or EINVAL.
 */
int pdi_pthread_cond_broadcast(pdi_pthread_cond_t *cond)
{
    if (nullptr == cond)
    {
        return EINVAL;
    }
    cond->wakeups = cond->waiters;
    return 0;
}

/**
 * @brief Calls a routine the first time and never again for the same control.
 * @param once The control.
 * @param routine The routine.
 * @return 0, or EINVAL.
 */
int pdi_pthread_once(pdi_pthread_once_t *once, void (*routine)())
{
    if (nullptr == once || nullptr == routine)
    {
        return EINVAL;
    }
    if (0 == once->done)
    {
        once->done = 1;
        routine();
    }
    return 0;
}

/**
 * @brief Makes a key each thread keeps its own value under.
 * @param key Set to the key.
 * @param destructor Called with a thread's value when it ends with one, or nullptr.
 * @return 0, EAGAIN when PDI_POSIX_KEYS_MAX keys are made, or ENOMEM.
 */
int pdi_pthread_key_create(pdi_pthread_key_t *key, void (*destructor)(void *))
{
    if (nullptr == key)
    {
        return EINVAL;
    }
    PDI_LOCK_GUARD(posixLock());
    if (nullptr == s_keys)
    {
        s_keys = pdiutil::safe_new<posix_keys_t>();
        if (nullptr == s_keys)
        {
            return ENOMEM;
        }
        memset(s_keys, 0, sizeof(*s_keys));
    }
    for (uint8_t i = 0; i < PDI_POSIX_KEYS_MAX; i++)
    {
        if (!s_keys->m_used[i])
        {
            s_keys->m_used[i] = true;
            s_keys->m_dtor[i] = destructor;
            *key = i;
            return 0;
        }
    }
    return EAGAIN;
}

/**
 * @brief Lets go of a key; values under it are left to their owners.
 * @param key The key.
 * @return 0, or EINVAL for a key not made.
 */
int pdi_pthread_key_delete(pdi_pthread_key_t key)
{
    PDI_LOCK_GUARD(posixLock());
    if (nullptr == s_keys || key >= PDI_POSIX_KEYS_MAX || !s_keys->m_used[key])
    {
        return EINVAL;
    }
    s_keys->m_used[key] = false;
    s_keys->m_dtor[key] = nullptr;
    return 0;
}

/**
 * @brief The caller's value under a key.
 * @param key The key.
 * @return The value, nullptr when none is set.
 */
void *pdi_pthread_getspecific(pdi_pthread_key_t key)
{
    if (nullptr == s_keys || key >= PDI_POSIX_KEYS_MAX || !s_keys->m_used[key])
    {
        return nullptr;
    }
    posix_ctx_t *ctx = posixContext();
    return (nullptr != ctx && nullptr != ctx->m_keys) ? ctx->m_keys[key] : nullptr;
}

/**
 * @brief Sets the caller's value under a key.
 * @param key The key.
 * @param value The value.
 * @return 0, EINVAL for a key not made, or ENOMEM.
 */
int pdi_pthread_setspecific(pdi_pthread_key_t key, const void *value)
{
    if (nullptr == s_keys || key >= PDI_POSIX_KEYS_MAX || !s_keys->m_used[key])
    {
        return EINVAL;
    }
    posix_ctx_t *ctx = posixContext();
    if (nullptr == ctx)
    {
        return ENOMEM;
    }
    if (nullptr == ctx->m_keys)
    {
        ctx->m_keys = pdiutil::safe_new_array<void *>(PDI_POSIX_KEYS_MAX);
        if (nullptr == ctx->m_keys)
        {
            return ENOMEM;
        }
        for (uint8_t i = 0; i < PDI_POSIX_KEYS_MAX; i++)
        {
            ctx->m_keys[i] = nullptr;
        }
    }
    ctx->m_keys[key] = (void *)value;
    return 0;
}

/**
 * @brief Calls the destructor of every key a record holds a value under, as its
 *        thread ends.
 * @param ctx The record.
 */
void posixKeysRun(posix_ctx_t *ctx)
{
    if (nullptr == ctx || nullptr == ctx->m_keys || nullptr == s_keys)
    {
        return;
    }
    for (uint8_t i = 0; i < PDI_POSIX_KEYS_MAX; i++)
    {
        void *value = ctx->m_keys[i];
        ctx->m_keys[i] = nullptr;
        void (*dtor)(void *) = nullptr;
        {
            PDI_LOCK_GUARD(posixLock());
            dtor = s_keys->m_used[i] ? s_keys->m_dtor[i] : nullptr;
        }
        if (nullptr != value && nullptr != dtor)
        {
            dtor(value);
        }
    }
}

/**
 * @brief Whether a semaphore was readied.
 * @param sem The semaphore.
 * @return true when it was, else false with EINVAL set.
 */
static bool posixSemReady(pdi_sem_t *sem)
{
    if (nullptr == sem || POSIX_SEM_MAGIC != sem->magic)
    {
        posixFail(EINVAL);
        return false;
    }
    return true;
}

/**
 * @brief Readies a semaphore with a count.
 * @param sem The semaphore.
 * @param pshared Accepted; every caller of the layer shares memory.
 * @param value The count, at most PDI_SEM_VALUE_MAX.
 * @return 0, or -1 with pdi_errno set; EINVAL for a count too high.
 */
int pdi_sem_init(pdi_sem_t *sem, int pshared, uint32_t value)
{
    if (nullptr == sem || value > PDI_SEM_VALUE_MAX)
    {
        return posixFail(EINVAL);
    }
    sem->value = (int32_t)value;
    sem->magic = POSIX_SEM_MAGIC;
    return 0;
}

/**
 * @brief Lets go of a semaphore.
 * @param sem The semaphore.
 * @return 0, or -1 with EINVAL for one not readied.
 */
int pdi_sem_destroy(pdi_sem_t *sem)
{
    if (!posixSemReady(sem))
    {
        return -1;
    }
    sem->magic = 0;
    return 0;
}

/**
 * @brief Takes one from the count, waiting in a thread while it is 0, until a
 *        wall clock time when one is given.
 * @param sem The semaphore.
 * @param abstime The time, or nullptr.
 * @return 0, or -1 with pdi_errno set.
 */
static int posixSemWait(pdi_sem_t *sem, const struct pdi_timespec *abstime)
{
    if (!posixSemReady(sem))
    {
        return -1;
    }
    bool came = false;
    if (nullptr != abstime && !posixTimeCame(abstime, came))
    {
        return posixFail(EINVAL);
    }
    for (;;)
    {
        if (sem->value > 0)
        {
            sem->value--;
            return 0;
        }
        if (!posixInThread())
        {
            return posixFail(EAGAIN);
        }
        if (nullptr != abstime && posixTimeCame(abstime, came) && came)
        {
            return posixFail(ETIMEDOUT);
        }
        posixThreadWait(0);
    }
}

/**
 * @brief Takes one from the count, waiting in a thread while it is 0.
 * @param sem The semaphore.
 * @return 0, or -1 with pdi_errno set; EAGAIN from the loop while it is 0.
 */
int pdi_sem_wait(pdi_sem_t *sem)
{
    return posixSemWait(sem, nullptr);
}

/**
 * @brief Takes one from the count when it is above 0.
 * @param sem The semaphore.
 * @return 0, or -1 with EAGAIN while it is 0.
 */
int pdi_sem_trywait(pdi_sem_t *sem)
{
    if (!posixSemReady(sem))
    {
        return -1;
    }
    if (sem->value <= 0)
    {
        return posixFail(EAGAIN);
    }
    sem->value--;
    return 0;
}

/**
 * @brief As pdi_sem_wait, until a wall clock time.
 * @param sem The semaphore.
 * @param abstime The wall clock time to stop waiting at.
 * @return 0, or -1 with pdi_errno set; ETIMEDOUT when the time came first.
 */
int pdi_sem_timedwait(pdi_sem_t *sem, const struct pdi_timespec *abstime)
{
    return (nullptr == abstime) ? posixFail(EINVAL) : posixSemWait(sem, abstime);
}

/**
 * @brief Adds one to the count, letting a waiting thread go on.
 * @param sem The semaphore.
 * @return 0, or -1 with pdi_errno set; EOVERFLOW at PDI_SEM_VALUE_MAX.
 */
int pdi_sem_post(pdi_sem_t *sem)
{
    if (!posixSemReady(sem))
    {
        return -1;
    }
    if (sem->value >= PDI_SEM_VALUE_MAX)
    {
        return posixFail(EOVERFLOW);
    }
    sem->value++;
    return 0;
}

/**
 * @brief The count.
 * @param sem The semaphore.
 * @param value Set to the count.
 * @return 0, or -1 with EINVAL.
 */
int pdi_sem_getvalue(pdi_sem_t *sem, int *value)
{
    if (!posixSemReady(sem) || nullptr == value)
    {
        return (nullptr == value) ? posixFail(EINVAL) : -1;
    }
    *value = sem->value;
    return 0;
}

#endif
