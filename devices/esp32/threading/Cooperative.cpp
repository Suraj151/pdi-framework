/********************************* Cooperative ********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st Jan 2026
******************************************************************************/

#include "Cooperative.h"
#include "Preemptive.h"
#include "PreemptiveMutex.h"
#include "../DeviceControlInterface.h"

static void coop_trampoline(void *arg) {

    Cooperative* f = static_cast<Cooperative*>(arg);
    if (!f) { vTaskDelete(NULL); return; }

    xSemaphoreTake(f->resume_sem, portMAX_DELAY);

    if (f->state == CooperativeState::Running) {
        task_t* t = __task_scheduler.get_task(f->task_id);
        if (t && t->m_task) t->m_task();
    }

    f->leaving();
    f->state = CooperativeState::Finished;
    xSemaphoreGive(__i_cooperative_scheduler.get_sched_sem());

    for (;;) vTaskSuspend(NULL);
}

Cooperative::~Cooperative(){
    if (resume_sem) {
        vSemaphoreDelete(resume_sem);
        resume_sem = nullptr;
    }
    handle = nullptr;
}

CooperativeScheduler::CooperativeScheduler(){
    sched_sem = xSemaphoreCreateBinary();
    m_ready.reserve(TASK_QUEUE_MAX);
    m_sleepers.reserve(TASK_QUEUE_MAX);
}

CooperativeScheduler::~CooperativeScheduler(){

    for (auto p : m_sleepers) { destroy_cooperative(static_cast<Cooperative*>(p.m_task)); }
    for (auto p : m_ready) { destroy_cooperative(static_cast<Cooperative*>(p)); }
    m_sleepers.clear();
    m_ready.clear();
    if (sched_sem) {
        vSemaphoreDelete(sched_sem);
        sched_sem = nullptr;
    }
}

int CooperativeScheduler::schedule_task(task_t* task, uint32_t stacksize){

    if (task->m_task_mode != TASK_MODE_COOPERATIVE) return TASK_ERROR_INVALID_MODE;
    Cooperative* f = pdiutil::safe_new<Cooperative>();
    if (!f) return PDI_ERR_NO_MEM;
    task->m_task_exec = f;

    f->resume_sem = xSemaphoreCreateBinary();
    if (!f->resume_sem) {
        pdiutil::safe_delete(f);
        task->m_task_exec = nullptr;
        return TASK_ERROR_CREATION_FAILED;
    }

    f->stack      = nullptr;
    f->stack_size = stacksize;
    f->state      = CooperativeState::Ready;
    f->task_id    = task->m_task_id;
    f->arg        = static_cast<void*>(f);
    f->entry      = [](void* arg){
        Cooperative* f = static_cast<Cooperative*>(arg);
        if (f) {
            task_t* t = __task_scheduler.get_task(f->task_id);
            if (t && t->m_task) t->m_task();
        }
    };

    BaseType_t ok = xTaskCreatePinnedToCore(
        coop_trampoline,
        "pdi_coop",
        stacksize / sizeof(StackType_t),
        f,
        tskIDLE_PRIORITY + 1,
        &f->handle,
        tskNO_AFFINITY
    );

    if (ok != pdPASS) {
        vSemaphoreDelete(f->resume_sem);
        pdiutil::safe_delete(f);
        task->m_task_exec = nullptr;
        return TASK_ERROR_CREATION_FAILED;
    }

    CRITICAL_SECTION_ENTER
    add_to_ready(f);
    CRITICAL_SECTION_EXIT
    return 0;
}

void CooperativeScheduler::mute(){

    Cooperative* f = current;
    if (!f) return;
    if (xTaskGetCurrentTaskHandle() != f->handle) return;

    if (f->state == CooperativeState::Running) {
        f->state = CooperativeState::Mute;
    }
    xSemaphoreGive(sched_sem);
    xSemaphoreTake(f->resume_sem, portMAX_DELAY);
}

void CooperativeScheduler::yield(){

    Cooperative* f = current;
    if (!f) return;
    if (xTaskGetCurrentTaskHandle() != f->handle) return;

    if (f->state == CooperativeState::Running) {
        CRITICAL_SECTION_ENTER
        add_to_ready(f);
        CRITICAL_SECTION_EXIT
    }
    xSemaphoreGive(sched_sem);
    xSemaphoreTake(f->resume_sem, portMAX_DELAY);
}

void CooperativeScheduler::sleep(uint32_t ms){

    Cooperative* f = current;
    if (!f) return;
    if (xTaskGetCurrentTaskHandle() != f->handle) return;

    f->state = CooperativeState::Sleeping;
    CRITICAL_SECTION_ENTER
    add_sleeper(f, (uint32_t)__i_dvc_ctrl.millis_now() + ms);
    CRITICAL_SECTION_EXIT

    xSemaphoreGive(sched_sem);
    xSemaphoreTake(f->resume_sem, portMAX_DELAY);
}

void CooperativeScheduler::run(){

    wake_due_sleepers((uint32_t)__i_dvc_ctrl.millis_now());

    if (current) return;
    if (m_ready.empty()) return;

    Cooperative* next = static_cast<Cooperative*>(pick_next_ready());
    if (!next) return;

    current = next;
    next->state = CooperativeState::Running;

    xSemaphoreGive(next->resume_sem);
    xSemaphoreTake(sched_sem, portMAX_DELAY);

    Cooperative* finished = (current && current->state == CooperativeState::Finished) ? current : nullptr;
    current = nullptr;
    if (finished) destroy_cooperative(finished);
}

void CooperativeScheduler::destroy_cooperative(Cooperative* f) {

    if (!f) return;

    CRITICAL_SECTION_ENTER
    remove_from_sleepers(f);
    remove_from_ready(f);
    if (current == f) current = nullptr;
    CRITICAL_SECTION_EXIT

    if (f->handle) {
        TaskHandle_t h = f->handle;
        f->handle = nullptr;
        vTaskDelete(h);
    }
    __task_scheduler.releaseTask(f->task_id);
    pdiutil::safe_delete(f);
}

void Cooperative::suspend(){
    if (state == CooperativeState::Mute) return;
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.remove_from_ready(this);
    __i_cooperative_scheduler.remove_from_sleepers(this);
    CRITICAL_SECTION_EXIT
    state = CooperativeState::Mute;
}

void Cooperative::resume(){
    if (state != CooperativeState::Mute) return;
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.add_to_ready(this);
    CRITICAL_SECTION_EXIT
}

/**
 * Whether the task holds a framework mutex, asked of the holder each
 * mutex records.
 */
bool Cooperative::holds_locks(){
    return PreemptiveMutex::heldBy(handle);
}

/**
 * Puts a stopped or sleeping task on the ready list, so it reaches the
 * release of what it holds.
 */
void Cooperative::wake(){
    CRITICAL_SECTION_ENTER
    if (__i_cooperative_scheduler.current != this && CooperativeState::Finished != state) {
        if (CooperativeState::Mute == state) state = CooperativeState::Ready;
        __i_cooperative_scheduler.remove_from_sleepers(this);
        __i_cooperative_scheduler.add_to_ready(this);
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Marks a task waiting for its turn finished; the reap deletes it.
 */
void Cooperative::end_now(){
    state = CooperativeState::Finished;
}

/**
 * Ends the calling task: hands its turn back to the loop and waits there
 * for the reap to delete it.
 */
void Cooperative::end_self(){
    if (__i_cooperative_scheduler.current != this || xTaskGetCurrentTaskHandle() != handle) return;
    state = CooperativeState::Finished;
    xSemaphoreGive(__i_cooperative_scheduler.get_sched_sem());
    for (;;) vTaskSuspend(NULL);
}

/**
 * The record of the task the caller runs, preemptive or cooperative, nullptr on
 * the loop; every port supplies it, safe to ask before its schedulers are built.
 */
iExecutive* pdi_running_executive(){
    TaskHandle_t me = xTaskGetCurrentTaskHandle();
    Cooperative* c = __i_cooperative_scheduler.current;
    if (nullptr != c && me == c->handle) return c;
    return __i_preemptive_scheduler.current_from_handle(me);
}

bool Cooperative::is_finished(){
    return state == CooperativeState::Finished;
}

void Cooperative::reap(){
    __i_cooperative_scheduler.destroy_cooperative(this);
}




void CooperativeScheduler::yield_from_othersched() {

    if (!can_yield_from_othersched()) return;
    othersched_active = true;
    run();
    othersched_active = false;
}

void CooperativeScheduler::sleep_from_othersched(uint32_t ms) {

    if (!can_sleep_from_othersched()) return;
    othersched_active = true;

    uint32_t exitms = (uint32_t)__i_dvc_ctrl.millis_now() + ms;
    while ((int32_t)((uint32_t)__i_dvc_ctrl.millis_now() - exitms) < 0) {
        run();
        vTaskDelay(1);
    }

    othersched_active = false;
}


CooperativeScheduler __i_cooperative_scheduler;
