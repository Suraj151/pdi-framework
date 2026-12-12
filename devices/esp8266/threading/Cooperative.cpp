/********************************* Cooperative ********************************
This file is part of the PDI stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

Author          : Suraj I.
Created Date    : 1st June 2025
******************************************************************************/

#include "Cooperative.h"
#include "Preemptive.h"
#include "../DeviceControlInterface.h"

static XtensaContext __base_ctx; 
static bool __base_ctx_saved = false;
static Cooperative* __finished = nullptr;

/**
 * Start entry function here
 */
void cooperative_trampoline(void *arg) {

    Cooperative* f = static_cast<Cooperative*>(arg);

    if (f){

        f->entry(f->arg);
        f->leaving();
        // Only mark finished if entry actually returns 
        if (f->state == CooperativeState::Running) { 
            f->state = CooperativeState::Finished; 
        }        
    }

    CooperativeScheduler::exit(); // never returns
}

/**
 * Cooperative destructor.
 */
Cooperative::~Cooperative(){
    pdiutil::safe_delete_array(stack_raw);
    stack = nullptr;
}

/**
 * CooperativeScheduler constructor.
 */
CooperativeScheduler::CooperativeScheduler(){
}

/**
 * CooperativeScheduler destructor.
 */
CooperativeScheduler::~CooperativeScheduler(){

    for (auto p : m_sleepers) { pdiutil::safe_delete(p.m_task); }
    for (auto p : m_ready) { pdiutil::safe_delete(p); }
    m_sleepers.clear();
    m_ready.clear();
}

/**
 * Schedule the task.
 */
int CooperativeScheduler::schedule_task(task_t* task, uint32_t stacksize){

    // Init new Cooperative
    // if(task->m_task_exec) { delete task->m_task_exec; }
    if(task->m_task_mode != TASK_MODE_COOPERATIVE) return TASK_ERROR_INVALID_MODE;
    Cooperative* f = pdiutil::safe_new<Cooperative>();
    if (!f) return PDI_ERR_NO_MEM;
    task->m_task_exec = f;

    // Allocate with padding to guarantee a 16-byte aligned top-of-stack
    const uint32_t raw_bytes = stacksize + 64;
    pdiutil::safe_delete_array(f->stack_raw);
    f->stack_raw = pdiutil::safe_new_array<uint8_t>(raw_bytes);
    if (!f->stack_raw) {
        pdiutil::safe_delete(f);
        task->m_task_exec = nullptr;
        return TASK_ERROR_CREATION_FAILED;
    }
    memset(f->stack_raw, 0, raw_bytes);

    // 16-byte aligned top
    uintptr_t top = reinterpret_cast<uintptr_t>(f->stack_raw + raw_bytes);
    top &= ~static_cast<uintptr_t>(0xF);

    // Record stack and SP
    f->stack      = reinterpret_cast<uint8_t*>(top);
    f->stack_size = stacksize;
    f->state      = CooperativeState::Ready;

    // Entry wrapper
    f->entry = [](void* arg){ 
        Cooperative* f = static_cast<Cooperative*>(arg); 
        if(f){
            // Serial.printf("[cooperative_entry_task] cooperative=%p\n", f);
            task_t* t = __task_scheduler.get_task(f->task_id);
            if(t && t->m_task) t->m_task();
        }
    };
    f->arg = static_cast<void*>(f);
    f->task_id = task->m_task_id;

    // Initialize context for first restore
    // a1 (SP), sp mirror
    f->ctx.a[1] = static_cast<uint32_t>(top - 16);
    f->ctx.sp   = static_cast<uint32_t>(top - 16);

    // a2 = argument (Cooperative*)
    f->ctx.a[2] = reinterpret_cast<uint32_t>(f);

    // a0 = return address → exit (if trampoline ever returns)
    f->ctx.a[0] = reinterpret_cast<uint32_t>(&CooperativeScheduler::exit);

    // PS (start simple; UM|EXCM is typical — if it traps, try PS_EXCM only)
    uint32_t ps_now; asm volatile("rsr.ps %0" : "=a"(ps_now));
    f->ctx.ps = ps_now;
    // f->ctx.ps   = PS_UM | PS_EXCM;

    // PC = trampoline
    f->ctx.pc   = reinterpret_cast<uint32_t>(&cooperative_trampoline);

    // Clear the rest for hygiene (optional)
    for (int i = 3; i <= 15; ++i) f->ctx.a[i] = 0;

    // Add to ready list    
    CRITICAL_SECTION_ENTER
    add_to_ready(f);
    CRITICAL_SECTION_EXIT

    return 0;
}

/**
 * mute the current task.
 */
void CooperativeScheduler::mute(){

    CRITICAL_SECTION_ENTER 

    Cooperative* f = current;
    if (!f) {
        CRITICAL_SECTION_EXIT
        return;
    }

    if (f->state == CooperativeState::Running) {
        f->state = CooperativeState::Mute;
    }

    xtensa_save_context(&f->ctx);
    if(f->state == CooperativeState::Mute)
        CooperativeScheduler::exit();

    CRITICAL_SECTION_EXIT
}

/**
 * yield the current task.
 */
void CooperativeScheduler::yield(){

    CRITICAL_SECTION_ENTER 

    Cooperative* f = current;
    if (!f) {
        CRITICAL_SECTION_EXIT
        return;
    }

    if (f->state == CooperativeState::Running) {
        add_to_ready(f);
    }

    xtensa_save_context(&f->ctx);
    if(f->state == CooperativeState::Ready)
        CooperativeScheduler::exit();

    CRITICAL_SECTION_EXIT
}

/**
 * sleep current task.
 */
void CooperativeScheduler::sleep(uint32_t ms){

    CRITICAL_SECTION_ENTER 

    Cooperative* f = current;
    if (!f) {
        CRITICAL_SECTION_EXIT
        return;
    }

    f->state = CooperativeState::Sleeping;
    add_sleeper(current, __i_dvc_ctrl.millis_now() + ms);

    xtensa_save_context(&f->ctx);
    if(f->state == CooperativeState::Sleeping)
        CooperativeScheduler::exit();

    CRITICAL_SECTION_EXIT
}

/**
 * Run the scheduled tasks.
 */
void CooperativeScheduler::run(){

    if (!__base_ctx_saved) { 

        __base_ctx_saved = true; 
        // Save the main loop context once every time run called
        CRITICAL_SECTION_ENTER
        xtensa_save_context(&__base_ctx); 
        CRITICAL_SECTION_EXIT
    }    

    if (nullptr != __finished) {
        Cooperative* done = __finished;
        __finished = nullptr;
        destroy_cooperative(done);
    }

    wake_due_sleepers(__i_dvc_ctrl.millis_now());

    // If nothing is running, start one
    if (__base_ctx_saved && !current && !m_ready.empty()) {

        Cooperative* next = static_cast<Cooperative*>(pick_next_ready());
        if (!next) return;

        CRITICAL_SECTION_ENTER
        current = next;
        next->state = CooperativeState::Running;
        xtensa_restore_context(&next->ctx); // never returns        
    }

    // __base_ctx_saved = false;
}

/**
 * Exit.
 */
void CooperativeScheduler::exit(){

    Cooperative* f = __i_cooperative_scheduler.current;

    CRITICAL_SECTION_ENTER
    if (f && f->state == CooperativeState::Finished) __finished = f;
    __i_cooperative_scheduler.current = nullptr;
    if(__base_ctx_saved){
        __base_ctx_saved = false;
        xtensa_restore_context(&__base_ctx); // jumps back main
    }
    CRITICAL_SECTION_EXIT
}

/**
 * Destroy Cooperative
 */
void CooperativeScheduler::destroy_cooperative(Cooperative* f) {

    if (f){

        __task_scheduler.releaseTask(f->task_id);
        CRITICAL_SECTION_ENTER 
        remove_from_sleepers(f);
        remove_from_ready(f);
        if(current == f) current = nullptr;
        pdiutil::safe_delete(f);
        CRITICAL_SECTION_EXIT
    }
}





/**
 * Yield other scheduler to manage pending work in this scheduler
 */
bool CooperativeScheduler::can_yield_from_othersched() {
    return !othersched_active && !current && !__i_preemptive_scheduler.is_task_context();
}

bool CooperativeScheduler::can_sleep_from_othersched() {
    return !othersched_active && !current && !__i_preemptive_scheduler.is_task_context();
}

void CooperativeScheduler::yield_from_othersched() {

    if (!can_yield_from_othersched()) return; // reject if already active
    othersched_active = true;

    // capture caller context as base to switch back and return control back to caller
    __base_ctx_saved = false;
    run();
    // safer side if exit of this scheduler missed
    __base_ctx_saved = false;

    othersched_active = false;
}

/**
 * Sleep other scheduler to manage pending work in this scheduler
 */
void CooperativeScheduler::sleep_from_othersched(uint32_t ms) {

    if (!can_sleep_from_othersched()) return; // reject if already active
    othersched_active = true;

    uint32_t exitms = __i_dvc_ctrl.millis_now() + ms;

    while ((int32_t)(__i_dvc_ctrl.millis_now() - exitms) < 0)
    {
        // capture caller context as base to switch back and return control back to caller
        __base_ctx_saved = false;
        run();
        // yield device level functionalities
        __i_dvc_ctrl.yield();
    }
    
    // safer side if exit of this scheduler missed
    __base_ctx_saved = false;

    othersched_active = false;
}

void Cooperative::suspend(){
    if (state == CooperativeState::Mute) return;
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.remove_from_ready(this);
    __i_cooperative_scheduler.remove_from_sleepers(this);
    state = CooperativeState::Mute;
    CRITICAL_SECTION_EXIT
}

void Cooperative::resume(){
    if (state != CooperativeState::Mute) return;
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.add_to_ready(this);
    CRITICAL_SECTION_EXIT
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
 * Ends a task waiting for its turn: off the ready and sleeping lists.
 */
void Cooperative::end_now(){
    CRITICAL_SECTION_ENTER
    __i_cooperative_scheduler.remove_from_ready(this);
    __i_cooperative_scheduler.remove_from_sleepers(this);
    state = CooperativeState::Finished;
    CRITICAL_SECTION_EXIT
}

/**
 * Ends the calling task: marked finished and switched back to the loop.
 */
void Cooperative::end_self(){
    if (__i_cooperative_scheduler.current != this) return;
    state = CooperativeState::Finished;
    CooperativeScheduler::exit();
}

/**
 * The record of the task the caller runs, preemptive or cooperative, nullptr on
 * the loop; every port supplies it, safe to ask before its schedulers are built.
 * A task counts only while the caller runs on its own stack, so an sdk callback
 * arriving meanwhile is never taken for it.
 */
iExecutive* pdi_running_executive(){
    uint32_t sp_now;
    asm volatile("mov %0, a1" : "=a"(sp_now));
    Preemptive* p = __i_preemptive_scheduler.current;
    if (nullptr != p && p->task_id >= 0 && nullptr != p->stack_raw &&
        sp_now >= reinterpret_cast<uintptr_t>(p->stack_raw) && sp_now < reinterpret_cast<uintptr_t>(p->stack)) return p;
    Cooperative* c = __i_cooperative_scheduler.current;
    if (nullptr != c && nullptr != c->stack_raw &&
        sp_now >= reinterpret_cast<uintptr_t>(c->stack_raw) && sp_now < reinterpret_cast<uintptr_t>(c->stack)) return c;
    return nullptr;
}

bool Cooperative::is_finished(){
    return state == CooperativeState::Finished;
}

void Cooperative::reap(){
    __i_cooperative_scheduler.destroy_cooperative(this);
}

CooperativeScheduler __i_cooperative_scheduler;
