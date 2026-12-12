/********************************* Cooperative ********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2025
******************************************************************************/

#ifndef __ESP866_COOPERATIVE_H__
#define __ESP866_COOPERATIVE_H__

#include "../esp8266.h"
#include <interface/pdi/threading/cooperative/iCooperative.h>
#include "XtensaContext.h"

// Cooperative
class Cooperative : public iCooperative {
public:
    virtual ~Cooperative();

    XtensaContext ctx;

    void suspend() override;
    void resume() override;
    bool is_finished() override;

    /**
     * Puts a stopped or sleeping task on the ready list, so it reaches the
     * release of what it holds.
     */
    void wake() override;

    /**
     * Ends a task waiting for its turn: off the ready and sleeping lists.
     */
    void end_now() override;

    /**
     * Ends the calling task: marked finished and switched back to the loop.
     */
    void end_self() override;
    void reap() override;
};

// Cooperative(fiber) scheduler
class CooperativeScheduler : public iCooperativeScheduler {
    bool othersched_active = false; // true if another scheduler has yielded/slept in
public:
    CooperativeScheduler();
    virtual ~CooperativeScheduler();

    int schedule_task(task_t* task, uint32_t stacksize) override;
    void mute() override;
    void yield() override;
    void sleep(uint32_t ms) override;
    void run() override;
    void tick_from_loop() override { run(); }

    pdiutil::task_id_t current_task() override {
        Cooperative* f = current;
        return (nullptr != f) ? f->task_id : -1;
    }

    static IRAM_ATTR void exit();

    Cooperative* current = nullptr;

    void destroy_cooperative(Cooperative* f) override;

    void yield_from_othersched() override;
    void sleep_from_othersched(uint32_t ms) override;
    // both drive run(), which captures the caller as this scheduler's base
    // context. only the loop may do that, a task would be resumed as the loop
    bool can_yield_from_othersched();
    bool can_sleep_from_othersched();
};

#endif
