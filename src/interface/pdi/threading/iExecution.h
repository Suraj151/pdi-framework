/**************************** Execution Interface *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
created Date    : 1st Jan 2024
******************************************************************************/

#ifndef _I_THREADING_EXECUTION_INTERFACE_H_
#define _I_THREADING_EXECUTION_INTERFACE_H_

#include <interface/interface_includes.h>

// Executive state
enum class ExecState : uint8_t { Ready, Running, Sleeping, Mute, Finished };

// Generic execution context interface
class iExecutionContext {
public:
    virtual ~iExecutionContext() {}
    virtual void start() = 0;
    virtual void suspend() = 0;
    virtual void resume() = 0;
};

class iMutex;

// Generic executive interface
class iExecutive {
public:
    virtual ~iExecutive() {}

    uint8_t* stack = nullptr;       // allocated stack memory
    uint32_t stack_size;
    pdiutil::task_id_t task_id = -1; // link back to corresponding task_t
    void (*entry)(void*) = nullptr; // entry function
    void* arg = nullptr; // argument

    uint16_t m_locks_held = 0;
    volatile bool m_cancel = false;
    iMutex* m_waiting_on = nullptr;

    // signal / lifecycle control (device executives override)
    virtual void suspend() {}
    virtual void resume() {}
    virtual bool is_finished() { return false; }
    virtual void reap() {}

    /**
     * Ends the task, never while it holds a framework lock: holding none it ends
     * at once, else it is flagged and woken, and ends itself once it holds none.
     */
    virtual void terminate();

    /**
     * Whether the task holds any framework lock now; ports that ask their
     * kernel for lock holders answer from it instead of the count.
     */
    virtual bool holds_locks() { return __atomic_load_n(&m_locks_held, __ATOMIC_ACQUIRE) > 0; }

    /**
     * Stops the task where it is so what it holds cannot change while it is
     * looked at; nothing where it cannot be running at this moment.
     */
    virtual void freeze() {}

    /**
     * Lets a frozen, stopped or sleeping task run on, so it reaches the
     * release of what it holds.
     */
    virtual void wake() {}

    /**
     * Ends another task where it stands; called only once it holds no lock.
     */
    virtual void end_now() {}

    /**
     * Ends the calling task itself; called only once it holds no lock.
     */
    virtual void end_self() {}

    /**
     * Counts a framework lock the task took, called by a mutex at the point
     * the lock became the task's.
     */
    void lock_taken();

    /**
     * Counts a framework lock the task let go, and ends the task there when an
     * end was asked of it and it now holds none.
     */
    void lock_released();

    /**
     * Ends the calling task when an end was asked of it and it holds no lock;
     * for ports whose mutex does not count holds.
     */
    void end_if_asked();

    /**
     * Notes the task left on its own, for one whose end was still pending.
     */
    void leaving();
};

extern volatile int __pdi_pending_ends;

/**
 * The record of the task the caller runs, preemptive or cooperative, nullptr on
 * the loop; every port supplies it, safe to ask before its schedulers are built.
 */
iExecutive* pdi_running_executive();

/**
 * Soft IRQ's works on the behalf of Hardware IRQ's. It helps to keep minimal impl routine in ISR.
 * They get scheduled within ISR and executed within main context as soon as return from ISR.
 */

// SoftIRQ bitmask definitions
enum SoftIrq : uint32_t {
    SIRQ_NONE = 0,
    SIRQ_SCHED = 1u << 0,   // schedule
    SIRQ_WAKE  = 1u << 1,   // optional: process wake events
};

// Global softirq state (volatile because ISR writes it)
extern volatile uint32_t __softirq_bits;

inline void raise_softirq(SoftIrq bit) {
    __softirq_bits |= bit;  // atomic at word level on Xtensa for single writer (ISR)
}
// must wrap within interrupt calls
inline uint32_t fetch_softirq_bits() {
    // Atomically grab and clear
    uint32_t bits = __softirq_bits;
    __softirq_bits = 0;
    return bits;
}

// Generic execution scheduler interface
class iExecutionScheduler {
public:
    virtual ~iExecutionScheduler() {}

    virtual int schedule_task(task_t* task, uint32_t stacksize) { return PDI_ERR_NOT_IMPLEMENTED; }
    virtual void mute() = 0;
    virtual void yield() = 0;
    virtual void sleep(uint32_t ms) = 0;
    virtual void run() = 0;
    virtual void tick_from_loop() {}

    // API to pause and run scheduler at runtime if supported
    virtual void enable_sched() {}
    virtual void disable_sched() {}

    // useful api for passing control within across schedulers
    virtual void yield_from_othersched() {}
    virtual void sleep_from_othersched(uint32_t ms) {}
    virtual bool can_yield_from_othersched() { return false; }
    virtual bool can_sleep_from_othersched() { return false; }    

    /**
     * The task the caller runs on this scheduler, -1 from the loop or where the
     * port cannot tell.
     */
    virtual pdiutil::task_id_t current_task() { iExecutive *e = current_executive(); return (nullptr != e) ? e->task_id : -1; }

    /**
     * The record of the task the caller runs on this scheduler, nullptr from the
     * loop or where the port cannot tell; a mutex counts holds on it.
     */
    virtual iExecutive* current_executive() { return nullptr; }
};

// forward declaration of derived schedulers from iExecutionScheduler
class CooperativeScheduler;
class PreemptiveScheduler;


// globals (for simplicity)
extern CooperativeScheduler __i_cooperative_scheduler;
extern PreemptiveScheduler __i_preemptive_scheduler;
#endif