/****************************** Host Semaphore *********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

A binary semaphore, so a task of the host port can be handed the processor and
wait for it back.

Author          : Suraj I.
created Date    : 9th Dec 2026
******************************************************************************/

#ifndef _HOST_SEMAPHORE_H_
#define _HOST_SEMAPHORE_H_

#include <mutex>
#include <condition_variable>

class HostSemaphore {
    std::mutex m_lock;
    std::condition_variable m_cv;
    bool m_available = false;
public:
    /**
     * Makes a semaphore that is not yet available.
     */
    HostSemaphore() {}
    HostSemaphore(const HostSemaphore &) = delete;
    HostSemaphore &operator=(const HostSemaphore &) = delete;

    /**
     * Makes the semaphore available; a second give before a take is kept as one.
     */
    void give()
    {
        std::lock_guard<std::mutex> hold(m_lock);
        m_available = true;
        m_cv.notify_one();
    }

    /**
     * Waits until the semaphore is available and takes it.
     */
    void take()
    {
        std::unique_lock<std::mutex> hold(m_lock);
        m_cv.wait(hold, [this] { return m_available; });
        m_available = false;
    }
};

#endif
