/***************************** POSIX thread tests *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Covers the POSIX layer's threads, mutexes, condition variables, one time calls,
keys, semaphores and message queues: every primitive keeps its rules between two
callers, refuses to wait from the loop and holds nothing once its caller is
gone; and with contexts, threads made by the layer run their routine, keep
their own errno, wait while the loop keeps serving, hand values to the loop
through a condition, a semaphore and a queue, leave from any depth, share the
creator's descriptors, and a detached one cannot be joined.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#include <interface/pdi.h>
#include <MountedStack.h>
#include <StringTerminal.h>
#include <pditest.h>

#include <posix/pdi_posix.h>
#include <posix/PosixContext.h>
#include <service_provider/session/SessionManager.h>

#include <string.h>

#ifdef ENABLE_POSIX_API

using pditest::mountedVfs;

namespace
{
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
        }
    };

    /**
     * @brief A session made current with its own login time.
     */
    session_t *enter(pditest::StringTerminal &term, uint32_t login)
    {
        session_t *s = SessionManager::attach(&term);
        s->m_loginAt = login;
        SessionManager::setCurrent(s);
        return s;
    }

    void *nothing(void *arg)
    {
        return arg;
    }

    int s_once_calls = 0;

    void onceRoutine()
    {
        s_once_calls++;
    }

    int s_dtor_calls = 0;

    void keyDtor(void *value)
    {
        s_dtor_calls += (int)(intptr_t)value;
    }
}

#ifndef ENABLE_CONTEXTUAL_EXECUTION
TEST(posix_thread, a_port_without_contexts_makes_no_thread_and_says_so)
{
    Scope scope;
    pdi_pthread_t t = nullptr;
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, nothing, nullptr), ENOSYS);
    ASSERT_EQ(pdi_pthread_create(nullptr, nullptr, nothing, nullptr), EINVAL);
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, nullptr, nullptr), EINVAL);
    ASSERT_EQ(pdi_pthread_join(t, nullptr), ESRCH);
    ASSERT_EQ(pdi_pthread_detach(t), ESRCH);
    ASSERT_TRUE(nullptr == pdi_pthread_self());
    ASSERT_EQ(pdi_pthread_equal(pdi_pthread_self(), nullptr), 1);
    pdi_pthread_exit(nullptr);
    ASSERT_EQ(pdi_sched_yield(), 0);
}
#endif

TEST(posix_thread, thread_attributes_keep_what_is_set_and_refuse_what_is_not_one)
{
    pdi_pthread_attr_t attr;
    ASSERT_EQ(pdi_pthread_attr_init(&attr), 0);
    uint32_t stack = 0;
    int state = -1;
    ASSERT_EQ(pdi_pthread_attr_getstacksize(&attr, &stack), 0);
    ASSERT_EQ(stack, (uint32_t)PDI_POSIX_THREAD_STACK);
    ASSERT_EQ(pdi_pthread_attr_getdetachstate(&attr, &state), 0);
    ASSERT_EQ(state, PDI_PTHREAD_CREATE_JOINABLE);
    ASSERT_EQ(pdi_pthread_attr_setstacksize(&attr, PDI_POSIX_THREAD_STACK_MIN - 1), EINVAL);
    ASSERT_EQ(pdi_pthread_attr_setstacksize(&attr, 6000), 0);
    ASSERT_EQ(pdi_pthread_attr_getstacksize(&attr, &stack), 0);
    ASSERT_EQ(stack, 6000u);
    ASSERT_EQ(pdi_pthread_attr_setdetachstate(&attr, 7), EINVAL);
    ASSERT_EQ(pdi_pthread_attr_setdetachstate(&attr, PDI_PTHREAD_CREATE_DETACHED), 0);
    ASSERT_EQ(pdi_pthread_attr_getdetachstate(&attr, &state), 0);
    ASSERT_EQ(state, PDI_PTHREAD_CREATE_DETACHED);
    ASSERT_EQ(pdi_pthread_attr_destroy(&attr), 0);
    ASSERT_EQ(pdi_pthread_attr_init(nullptr), EINVAL);
    ASSERT_EQ(pdi_pthread_attr_getstacksize(nullptr, &stack), EINVAL);
}

TEST(posix_thread, a_mutex_belongs_to_one_caller_at_a_time_by_its_type)
{
    mountedVfs();
    Scope scope;
    pditest::StringTerminal one;
    pditest::StringTerminal two;
    session_t *a = enter(one, 501);
    session_t *b = enter(two, 502);

    pdi_pthread_mutex_t m = PDI_PTHREAD_MUTEX_INITIALIZER;
    SessionManager::setCurrent(a);
    ASSERT_EQ(pdi_pthread_mutex_lock(&m), 0);
    ASSERT_EQ(pdi_pthread_mutex_lock(&m), EDEADLK);
    ASSERT_EQ(pdi_pthread_mutex_trylock(&m), EBUSY);
    SessionManager::setCurrent(b);
    ASSERT_EQ(pdi_pthread_mutex_trylock(&m), EBUSY);
    ASSERT_EQ(pdi_pthread_mutex_lock(&m), EAGAIN);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&m), EPERM);
    ASSERT_EQ(pdi_pthread_mutex_destroy(&m), EBUSY);
    SessionManager::setCurrent(a);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&m), 0);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&m), EPERM);
    SessionManager::setCurrent(b);
    ASSERT_EQ(pdi_pthread_mutex_trylock(&m), 0);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&m), 0);
    ASSERT_EQ(pdi_pthread_mutex_destroy(&m), 0);

    pdi_pthread_mutexattr_t attr;
    ASSERT_EQ(pdi_pthread_mutexattr_init(&attr), 0);
    ASSERT_EQ(pdi_pthread_mutexattr_settype(&attr, 9), EINVAL);
    ASSERT_EQ(pdi_pthread_mutexattr_settype(&attr, PDI_PTHREAD_MUTEX_RECURSIVE), 0);
    int type = -1;
    ASSERT_EQ(pdi_pthread_mutexattr_gettype(&attr, &type), 0);
    ASSERT_EQ(type, PDI_PTHREAD_MUTEX_RECURSIVE);
    pdi_pthread_mutex_t r;
    ASSERT_EQ(pdi_pthread_mutex_init(&r, &attr), 0);
    ASSERT_EQ(pdi_pthread_mutex_lock(&r), 0);
    ASSERT_EQ(pdi_pthread_mutex_lock(&r), 0);
    ASSERT_EQ(pdi_pthread_mutex_trylock(&r), 0);
    ASSERT_EQ(r.count, 3);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&r), 0);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&r), 0);
    SessionManager::setCurrent(a);
    ASSERT_EQ(pdi_pthread_mutex_trylock(&r), EBUSY);
    SessionManager::setCurrent(b);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&r), 0);
    ASSERT_TRUE(nullptr == r.owner);
    ASSERT_EQ(pdi_pthread_mutexattr_destroy(&attr), 0);

    ASSERT_EQ(pdi_pthread_mutexattr_settype(&attr, PDI_PTHREAD_MUTEX_ERRORCHECK), 0);
    pdi_pthread_mutex_t e;
    ASSERT_EQ(pdi_pthread_mutex_init(&e, &attr), 0);
    ASSERT_EQ(pdi_pthread_mutex_lock(&e), 0);
    ASSERT_EQ(pdi_pthread_mutex_lock(&e), EDEADLK);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&e), 0);
    ASSERT_EQ(pdi_pthread_mutex_lock(nullptr), EINVAL);
    attr.type = 5;
    ASSERT_EQ(pdi_pthread_mutex_init(&e, &attr), EINVAL);
}

TEST(posix_thread, a_condition_refuses_a_wait_the_loop_cannot_make_and_counts_wakeups_only_for_waiters)
{
    mountedVfs();
    Scope scope;
    pdi_pthread_cond_t c = PDI_PTHREAD_COND_INITIALIZER;
    pdi_pthread_mutex_t m = PDI_PTHREAD_MUTEX_INITIALIZER;
    ASSERT_EQ(pdi_pthread_cond_wait(&c, &m), EPERM);
    ASSERT_EQ(pdi_pthread_mutex_lock(&m), 0);
    ASSERT_EQ(pdi_pthread_cond_wait(&c, &m), EAGAIN);
    ASSERT_TRUE(nullptr != m.owner);
    struct pdi_timespec bad;
    bad.tv_sec = 1;
    bad.tv_nsec = 1000000000;
    ASSERT_EQ(pdi_pthread_cond_timedwait(&c, &m, &bad), EINVAL);
    ASSERT_EQ(pdi_pthread_cond_timedwait(&c, &m, nullptr), EINVAL);
    ASSERT_EQ(pdi_pthread_mutex_unlock(&m), 0);

    ASSERT_EQ(pdi_pthread_cond_signal(&c), 0);
    ASSERT_EQ(pdi_pthread_cond_broadcast(&c), 0);
    ASSERT_EQ(c.wakeups, 0u);
    c.waiters = 2;
    ASSERT_EQ(pdi_pthread_cond_signal(&c), 0);
    ASSERT_EQ(c.wakeups, 1u);
    ASSERT_EQ(pdi_pthread_cond_broadcast(&c), 0);
    ASSERT_EQ(c.wakeups, 2u);
    ASSERT_EQ(pdi_pthread_cond_signal(&c), 0);
    ASSERT_EQ(c.wakeups, 2u);
    ASSERT_EQ(pdi_pthread_cond_destroy(&c), EBUSY);
    ASSERT_EQ(pdi_pthread_cond_init(&c, nullptr), 0);
    ASSERT_EQ(pdi_pthread_cond_destroy(&c), 0);
    ASSERT_EQ(pdi_pthread_cond_signal(nullptr), EINVAL);
}

TEST(posix_thread, a_one_time_call_runs_once_and_each_caller_keeps_its_own_value_under_a_key)
{
    mountedVfs();
    Scope scope;
    pdi_pthread_once_t once = PDI_PTHREAD_ONCE_INIT;
    s_once_calls = 0;
    ASSERT_EQ(pdi_pthread_once(&once, onceRoutine), 0);
    ASSERT_EQ(pdi_pthread_once(&once, onceRoutine), 0);
    ASSERT_EQ(s_once_calls, 1);
    ASSERT_EQ(pdi_pthread_once(&once, nullptr), EINVAL);

    pdi_pthread_key_t key;
    ASSERT_EQ(pdi_pthread_key_create(&key, keyDtor), 0);
    pditest::StringTerminal one;
    pditest::StringTerminal two;
    session_t *a = enter(one, 601);
    session_t *b = enter(two, 602);
    SessionManager::setCurrent(a);
    ASSERT_TRUE(nullptr == pdi_pthread_getspecific(key));
    ASSERT_EQ(pdi_pthread_setspecific(key, (void *)3), 0);
    SessionManager::setCurrent(b);
    ASSERT_TRUE(nullptr == pdi_pthread_getspecific(key));
    ASSERT_EQ(pdi_pthread_setspecific(key, (void *)4), 0);
    SessionManager::setCurrent(a);
    ASSERT_EQ(pdi_pthread_getspecific(key), (void *)3);

    s_dtor_calls = 0;
    posixKeysRun(posixContext());
    ASSERT_EQ(s_dtor_calls, 3);
    ASSERT_TRUE(nullptr == pdi_pthread_getspecific(key));

    pdi_pthread_key_t more[PDI_POSIX_KEYS_MAX];
    int made = 0;
    while (made < PDI_POSIX_KEYS_MAX && 0 == pdi_pthread_key_create(&more[made], nullptr))
    {
        made++;
    }
    ASSERT_EQ(made, PDI_POSIX_KEYS_MAX - 1);
    pdi_pthread_key_t spare;
    ASSERT_EQ(pdi_pthread_key_create(&spare, nullptr), EAGAIN);
    for (int i = 0; i < made; i++)
    {
        ASSERT_EQ(pdi_pthread_key_delete(more[i]), 0);
    }
    ASSERT_EQ(pdi_pthread_key_delete(key), 0);
    ASSERT_EQ(pdi_pthread_key_delete(key), EINVAL);
    ASSERT_EQ(pdi_pthread_setspecific(key, (void *)1), EINVAL);
    ASSERT_TRUE(nullptr == pdi_pthread_getspecific(key));
}

TEST(posix_thread, a_semaphore_counts_and_refuses_a_wait_the_loop_cannot_make)
{
    mountedVfs();
    Scope scope;
    pdi_sem_t s;
    memset(&s, 0, sizeof(s));
    ASSERT_EQ(pdi_sem_post(&s), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_sem_init(&s, 0, PDI_SEM_VALUE_MAX + 1), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_sem_init(&s, 0, 2), 0);
    ASSERT_EQ(pdi_sem_wait(&s), 0);
    ASSERT_EQ(pdi_sem_trywait(&s), 0);
    ASSERT_EQ(pdi_sem_trywait(&s), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_EQ(pdi_sem_wait(&s), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_EQ(pdi_sem_post(&s), 0);
    int value = -1;
    ASSERT_EQ(pdi_sem_getvalue(&s, &value), 0);
    ASSERT_EQ(value, 1);
    struct pdi_timespec bad;
    bad.tv_sec = 0;
    bad.tv_nsec = -1;
    ASSERT_EQ(pdi_sem_timedwait(&s, &bad), -1);
    ASSERT_EQ(pdi_errno, EINVAL);

    ASSERT_EQ(pdi_sem_init(&s, 0, PDI_SEM_VALUE_MAX), 0);
    ASSERT_EQ(pdi_sem_post(&s), -1);
    ASSERT_EQ(pdi_errno, EOVERFLOW);
    ASSERT_EQ(pdi_sem_destroy(&s), 0);
    ASSERT_EQ(pdi_sem_wait(&s), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_sem_getvalue(&s, nullptr), -1);
}

TEST(posix_thread, a_message_queue_hands_out_by_priority_then_order_and_refuses_when_full)
{
    mountedVfs();
    Scope scope;
    pdi_mq_unlink("/pxq");
    struct pdi_mq_attr attr;
    memset(&attr, 0, sizeof(attr));
    attr.mq_maxmsg = 4;
    attr.mq_msgsize = 8;
    pdi_mqd_t q = pdi_mq_open("/pxq", O_RDWR | O_CREAT, 0600, &attr);
    ASSERT_TRUE(PDI_MQD_FAILED != q);

    ASSERT_EQ(pdi_mq_send(q, "a", 1, 1), 0);
    ASSERT_EQ(pdi_mq_send(q, "b", 1, 5), 0);
    ASSERT_EQ(pdi_mq_send(q, "c", 1, 5), 0);
    ASSERT_EQ(pdi_mq_send(q, "d", 1, 0), 0);
    ASSERT_EQ(pdi_mq_send(q, "e", 1, 2), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    struct pdi_mq_attr now;
    ASSERT_EQ(pdi_mq_getattr(q, &now), 0);
    ASSERT_EQ(now.mq_curmsgs, 4);
    ASSERT_EQ(now.mq_maxmsg, 4);
    ASSERT_EQ(now.mq_msgsize, 8);

    char buf[8];
    unsigned prio = 99;
    const char *order = "bcad";
    unsigned prios[] = { 5, 5, 1, 0 };
    for (int i = 0; i < 4; i++)
    {
        ASSERT_EQ(pdi_mq_receive(q, buf, sizeof(buf), &prio), 1);
        ASSERT_EQ(buf[0], order[i]);
        ASSERT_EQ(prio, prios[i]);
    }
    ASSERT_EQ(pdi_mq_receive(q, buf, sizeof(buf), &prio), -1);
    ASSERT_EQ(pdi_errno, EAGAIN);
    ASSERT_EQ(pdi_mq_send(q, "123456789", 9, 0), -1);
    ASSERT_EQ(pdi_errno, EMSGSIZE);
    ASSERT_EQ(pdi_mq_receive(q, buf, 4, nullptr), -1);
    ASSERT_EQ(pdi_errno, EMSGSIZE);
    ASSERT_EQ(pdi_mq_send(q, "x", 1, PDI_MQ_PRIO_MAX), -1);
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_EQ(pdi_mq_send(q, "", 0, 0), 0);
    ASSERT_EQ(pdi_mq_receive(q, buf, sizeof(buf), nullptr), 0);

    ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open("/pxq", O_RDWR | O_CREAT | O_EXCL));
    ASSERT_EQ(pdi_errno, EEXIST);
    pdi_mqd_t ro = pdi_mq_open("/pxq", O_RDONLY | O_NONBLOCK);
    ASSERT_TRUE(PDI_MQD_FAILED != ro);
    ASSERT_EQ(pdi_mq_send(ro, "x", 1, 0), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_mq_getattr(ro, &now), 0);
    ASSERT_EQ(now.mq_flags, (long)O_NONBLOCK);
    pdi_mqd_t wo = pdi_mq_open("/pxq", O_WRONLY);
    ASSERT_EQ(pdi_mq_receive(wo, buf, sizeof(buf), nullptr), -1);
    ASSERT_EQ(pdi_errno, EBADF);

    ASSERT_EQ(pdi_mq_unlink("/pxq"), 0);
    ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open("/pxq", O_RDWR));
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_mq_send(wo, "z", 1, 3), 0);
    ASSERT_EQ(pdi_mq_receive(ro, buf, sizeof(buf), &prio), 1);
    ASSERT_EQ(buf[0], 'z');
    ASSERT_EQ(pdi_mq_close(q), 0);
    ASSERT_EQ(pdi_mq_close(ro), 0);
    ASSERT_EQ(pdi_mq_close(wo), 0);
    ASSERT_EQ(pdi_mq_close(wo), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    ASSERT_EQ(pdi_mq_unlink("/pxq"), -1);
    ASSERT_EQ(pdi_errno, ENOENT);

    const char *bad[] = { "pxq", "/", "/a/b", nullptr };
    for (int i = 0; i < 4; i++)
    {
        ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open(bad[i], O_RDWR | O_CREAT));
        ASSERT_EQ(pdi_errno, EINVAL);
    }
    ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open("/a_name_much_too_long_for_a_queue", O_RDWR | O_CREAT));
    ASSERT_EQ(pdi_errno, ENAMETOOLONG);
    attr.mq_maxmsg = 0;
    ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open("/pxq2", O_RDWR | O_CREAT, 0600, &attr));
    ASSERT_EQ(pdi_errno, EINVAL);
    ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open("/pxq_none", O_RDWR));
    ASSERT_EQ(pdi_errno, ENOENT);
    ASSERT_EQ(pdi_mq_close(PDI_MQD_FAILED), -1);
    ASSERT_EQ(pdi_errno, EBADF);
}

TEST(posix_thread, a_session_that_ends_has_its_queue_descriptors_closed_and_an_unlinked_queue_freed)
{
    mountedVfs();
    Scope scope;
    pditest::StringTerminal term;
    enter(term, 701);
    pdi_mqd_t q = pdi_mq_open("/pxq_sess", O_RDWR | O_CREAT);
    ASSERT_TRUE(PDI_MQD_FAILED != q);
    ASSERT_EQ(pdi_mq_send(q, "kept", 4, 0), 0);
    ASSERT_EQ(pdi_mq_unlink("/pxq_sess"), 0);

    SessionManager::detach(&term);
    pditest::StringTerminal other;
    enter(other, 702);
    pdi_errno = 0;
    ASSERT_EQ(pdi_mq_close(q), -1);
    ASSERT_EQ(pdi_errno, EBADF);
    SessionManager::setCurrent(nullptr);
}

TEST(posix_thread, a_queue_the_heap_cannot_hold_is_refused_and_holds_nothing)
{
    mountedVfs();
    Scope scope;
    struct pdi_mq_attr attr;
    memset(&attr, 0, sizeof(attr));
    attr.mq_maxmsg = 64;
    attr.mq_msgsize = 64;
    pdiutil::enable_heap_check();
    __i_dvc_ctrl.capMaxFreeBlock(256);
    pdi_mqd_t q = pdi_mq_open("/pxq_big", O_RDWR | O_CREAT, 0600, &attr);
    int err = pdi_errno;
    __i_dvc_ctrl.capMaxFreeBlock(0);
    ASSERT_TRUE(PDI_MQD_FAILED == q);
    ASSERT_EQ(err, ENOMEM);
    ASSERT_TRUE(PDI_MQD_FAILED == pdi_mq_open("/pxq_big", O_RDWR));
    ASSERT_EQ(pdi_errno, ENOENT);
}

#ifdef ENABLE_CONTEXTUAL_EXECUTION
namespace
{
    pdi_pthread_mutex_t s_m = PDI_PTHREAD_MUTEX_INITIALIZER;
    pdi_pthread_cond_t s_c = PDI_PTHREAD_COND_INITIALIZER;
    volatile int s_shared = 0;
    pdi_sem_t s_sem;
    pdi_mqd_t s_q = PDI_MQD_FAILED;
    pdi_mqd_t s_r = PDI_MQD_FAILED;
    int s_fd = -1;
    uint32_t s_passes = 0;

    /**
     * @brief One pass of the loop: the scheduler, then the threads' turn.
     */
    void pass()
    {
        __task_scheduler.run();
        __i_cooperative_scheduler.run();
        s_passes++;
    }

    /**
     * @brief Joins a thread from the loop, passing it until the thread ends.
     */
    int joinFromLoop(pdi_pthread_t t, void **ret)
    {
        uint32_t start = (uint32_t)__i_dvc_ctrl.millis_now();
        while ((uint32_t)__i_dvc_ctrl.millis_now() - start < 5000)
        {
            int rc = pdi_pthread_join(t, ret);
            if (EAGAIN != rc)
            {
                return rc;
            }
            pass();
        }
        return ETIMEDOUT;
    }

    void *sum(void *arg)
    {
        intptr_t n = (intptr_t)arg, total = 0;
        for (intptr_t i = 1; i <= n; i++)
        {
            total += i;
            if (0 == i % 10) pdi_sched_yield();
        }
        return (void *)total;
    }

    void *ownErrno(void *)
    {
        pdi_open("/no/such/pxh", O_RDONLY);
        pdi_sched_yield();
        return (void *)(intptr_t)pdi_errno;
    }

    void *sleeper(void *)
    {
        struct pdi_timespec a, b, req = { 0, 200000000 };
        pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &a);
        int rc = pdi_nanosleep(&req, nullptr);
        pdi_clock_gettime(PDI_CLOCK_MONOTONIC, &b);
        int64_t us = (b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000;
        return (void *)(intptr_t)((0 == rc && us >= 200000) ? us / 1000 : -1);
    }

    void *waiter(void *)
    {
        pdi_pthread_mutex_lock(&s_m);
        while (0 == s_shared) pdi_pthread_cond_wait(&s_c, &s_m);
        int seen = s_shared;
        pdi_pthread_mutex_unlock(&s_m);
        return (void *)(intptr_t)seen;
    }

    void *semWaiter(void *)
    {
        return (void *)(intptr_t)pdi_sem_wait(&s_sem);
    }

    void *mqEcho(void *)
    {
        char buf[PDI_POSIX_MQ_MSGSIZE];
        unsigned prio = 0;
        int32_t got = pdi_mq_receive(s_q, buf, sizeof(buf), &prio);
        if (got > 0) pdi_mq_send(s_r, buf, got, prio);
        return (void *)(intptr_t)got;
    }

    void deep(int level)
    {
        if (0 == level) pdi_pthread_exit((void *)77);
        deep(level - 1);
    }

    void *exiter(void *)
    {
        deep(5);
        return (void *)1;
    }

    void *writer(void *)
    {
        return (void *)(intptr_t)pdi_write(s_fd, "thread wrote", 12);
    }

    void *poller(void *)
    {
        int u = pdi_socket(PDI_AF_INET, PDI_SOCK_DGRAM, 0);
        struct pdi_pollfd w = { u, PDI_POLLIN, 0 };
        uint32_t start = (uint32_t)__i_dvc_ctrl.millis_now();
        int rc = pdi_poll(&w, 1, 300);
        uint32_t took = (uint32_t)__i_dvc_ctrl.millis_now() - start;
        pdi_close(u);
        return (void *)(intptr_t)((0 == rc && took >= 300) ? (int)took : -1);
    }

    void *detachedOne(void *)
    {
        pdi_sched_yield();
        return nullptr;
    }
}

TEST(posix_thread, a_thread_runs_its_routine_keeps_its_own_errno_and_hands_back_its_value)
{
    Scope scope;
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    pdi_pthread_t t = nullptr;
    void *ret = nullptr;

    ASSERT_EQ(pdi_pthread_create(&t, nullptr, sum, (void *)100), 0);
    ASSERT_EQ(pdi_pthread_join(t, &ret), EAGAIN);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)5050);

    pdi_errno = 0;
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, ownErrno, nullptr), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)ENOENT);
    ASSERT_EQ(pdi_errno, 0);

    ASSERT_EQ(pdi_pthread_create(&t, nullptr, exiter, nullptr), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)77);
}

TEST(posix_thread, a_thread_sleeps_and_polls_while_the_loop_keeps_serving)
{
    Scope scope;
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    pdi_pthread_t t = nullptr;
    void *ret = nullptr;

    s_passes = 0;
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, sleeper, nullptr), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_TRUE((intptr_t)ret >= 200);
    ASSERT_TRUE(s_passes > 5);

#ifdef ENABLE_NETWORK_SERVICE
    s_passes = 0;
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, poller, nullptr), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_TRUE((intptr_t)ret >= 300);
    ASSERT_TRUE(s_passes > 5);
#endif
}

TEST(posix_thread, a_thread_hands_values_to_the_loop_through_a_condition_a_semaphore_and_a_queue)
{
    Scope scope;
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    pdi_pthread_t t = nullptr;
    void *ret = nullptr;

    s_shared = 0;
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, waiter, nullptr), 0);
    for (int i = 0; i < 20; i++) pass();
    ASSERT_EQ(pdi_pthread_join(t, &ret), EAGAIN);
    pdi_pthread_mutex_lock(&s_m);
    s_shared = 42;
    pdi_pthread_cond_signal(&s_c);
    pdi_pthread_mutex_unlock(&s_m);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)42);

    ASSERT_EQ(pdi_sem_init(&s_sem, 0, 0), 0);
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, semWaiter, nullptr), 0);
    for (int i = 0; i < 20; i++) pass();
    ASSERT_EQ(pdi_pthread_join(t, &ret), EAGAIN);
    ASSERT_EQ(pdi_sem_post(&s_sem), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)0);
    ASSERT_EQ(pdi_sem_destroy(&s_sem), 0);

    s_q = pdi_mq_open("/pxhq", O_RDWR | O_CREAT);
    s_r = pdi_mq_open("/pxhr", O_RDWR | O_CREAT | O_NONBLOCK);
    ASSERT_TRUE(PDI_MQD_FAILED != s_q && PDI_MQD_FAILED != s_r);
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, mqEcho, nullptr), 0);
    for (int i = 0; i < 20; i++) pass();
    ASSERT_EQ(pdi_mq_send(s_q, "ping", 4, 3), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)4);
    char buf[PDI_POSIX_MQ_MSGSIZE];
    unsigned prio = 0;
    ASSERT_EQ(pdi_mq_receive(s_r, buf, sizeof(buf), &prio), 4);
    ASSERT_EQ(0, memcmp(buf, "ping", 4));
    ASSERT_EQ(prio, 3u);
    pdi_mq_close(s_q);
    pdi_mq_close(s_r);
    pdi_mq_unlink("/pxhq");
    pdi_mq_unlink("/pxhr");
}

TEST(posix_thread, a_thread_shares_its_creators_descriptors_and_a_detached_one_cannot_be_joined)
{
    mountedVfs();
    Scope scope;
    __task_scheduler.setUtilityInterface(&__i_dvc_ctrl);
    pdi_pthread_t t = nullptr;
    void *ret = nullptr;

    s_fd = pdi_open("/pxh_shared.txt", O_CREAT | O_RDWR | O_TRUNC);
    ASSERT_TRUE(s_fd >= 3);
    ASSERT_EQ(pdi_pthread_create(&t, nullptr, writer, nullptr), 0);
    ASSERT_EQ(joinFromLoop(t, &ret), 0);
    ASSERT_EQ((intptr_t)ret, (intptr_t)12);
    char buf[16] = {0};
    ASSERT_EQ(pdi_lseek(s_fd, 0, SEEK_SET), (pdi_off_t)0);
    ASSERT_EQ(pdi_read(s_fd, buf, sizeof(buf)), 12);
    ASSERT_EQ(0, memcmp(buf, "thread wrote", 12));
    ASSERT_EQ(pdi_close(s_fd), 0);
    ASSERT_EQ(pdi_unlink("/pxh_shared.txt"), 0);

    pdi_pthread_attr_t attr;
    ASSERT_EQ(pdi_pthread_attr_init(&attr), 0);
    ASSERT_EQ(pdi_pthread_attr_setdetachstate(&attr, PDI_PTHREAD_CREATE_DETACHED), 0);
    pdi_pthread_t d = nullptr;
    ASSERT_EQ(pdi_pthread_create(&d, &attr, detachedOne, nullptr), 0);
    ASSERT_EQ(pdi_pthread_join(d, nullptr), EINVAL);
    for (int i = 0; i < 50; i++) pass();
}
#endif

#endif
