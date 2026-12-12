/****************************** Program Process ********************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

One heap record per running program, linked in a list under the layer's own
lock: its pid, a copy of its arguments, who started it, and its status once it
ended. The task body keeps a jump point so exit from any depth ends the program
there, and the task's finalizer unloads it and frees a record nobody waits for.

Author          : Suraj I.
Created Date    : 12th Dec 2026
******************************************************************************/

#include <config/Config.h>

#ifdef ENABLE_PROGRAM_EXEC

#include "ProgramProcess.h"
#include <interface/pdi.h>
#include <interface/pdi/threading/iMutex.h>
#include <service_provider/session/SessionManager.h>

namespace {

program_rec_t *s_programs = nullptr;
iMutex *s_lock = nullptr;

/**
 * Names the caller as a maker: a task on its own context, else its session,
 * else the task the loop runs, else the loop itself.
 */
void programMaker(program_maker_t &_kind, int32_t &_id, uint32_t &_key) {
    _key = 0;
    pdiutil::task_id_t task = __task_scheduler.runningContextTaskId();
    if (task >= 0) {
        _kind = PROGRAM_MAKER_TASK;
        _id = task;
        return;
    }
    session_t *s = SessionManager::current();
    if (nullptr != s) {
        _kind = PROGRAM_MAKER_SESSION;
        _id = s->m_sid;
        _key = s->m_loginAt;
        return;
    }
    task = __task_scheduler.runningTaskId();
    _kind = (task >= 0) ? PROGRAM_MAKER_TASK : PROGRAM_MAKER_LOOP;
    _id = task;
}

/**
 * Whether the task or login that started a program has ended, so nobody is
 * left to wait for it.
 */
bool programMakerGone(const program_rec_t *_rec) {
    if (PROGRAM_MAKER_TASK == _rec->m_maker_kind) {
        return nullptr == __task_scheduler.get_task(_rec->m_maker_id);
    }
    if (PROGRAM_MAKER_SESSION == _rec->m_maker_kind) {
        return !SessionManager::isLogin((uint8_t)_rec->m_maker_id, _rec->m_maker_key);
    }
    return false;
}

/**
 * Frees a record and its argument copy.
 */
void programFree(program_rec_t *_rec) {
    pdiutil::safe_free_bytes(_rec->m_argv);
    pdiutil::safe_delete(_rec);
}

/**
 * Takes a record out of the list; the lock is held by the caller.
 */
void programUnlink(program_rec_t *_rec) {
    for (program_rec_t **at = &s_programs; nullptr != *at; at = &(*at)->m_next) {
        if (*at == _rec) {
            *at = _rec->m_next;
            return;
        }
    }
}

/**
 * The record of the program running the caller, or nullptr; the lock is held
 * by the caller.
 */
program_rec_t *programSelf() {
    pdiutil::task_id_t task = __task_scheduler.runningContextTaskId();
    if (task < 0) {
        return nullptr;
    }
    for (program_rec_t *rec = s_programs; nullptr != rec; rec = rec->m_next) {
        if (rec->m_pid == task) {
            return rec;
        }
    }
    return nullptr;
}

/**
 * Lets go of every program whose maker has ended: an ended one is freed, a
 * running one frees itself when it ends. The lock is held by the caller.
 */
void programReap() {
    program_rec_t **at = &s_programs;
    while (nullptr != *at) {
        program_rec_t *rec = *at;
        if (rec->m_waited && programMakerGone(rec)) {
            rec->m_waited = false;
            if (rec->m_done) {
                *at = rec->m_next;
                programFree(rec);
                continue;
            }
        }
        at = &rec->m_next;
    }
}

/**
 * Copies the arguments into one block, argv[argc] left null; the path stands
 * for argv[0] when none are given.
 */
char **programArgs(const char *_path, int &_argc, const char *const *_argv) {
    const char *const own[] = {_path};
    if (_argc <= 0 || nullptr == _argv) {
        _argc = 1;
        _argv = own;
    }
    size_t bytes = sizeof(char *) * (size_t)(_argc + 1);
    for (int i = 0; i < _argc; i++) {
        bytes += strlen((nullptr != _argv[i]) ? _argv[i] : "") + 1;
    }
    char **argv = (char **)pdiutil::safe_alloc_bytes(bytes);
    if (nullptr == argv) {
        return nullptr;
    }
    char *text = (char *)(argv + _argc + 1);
    for (int i = 0; i < _argc; i++) {
        const char *arg = (nullptr != _argv[i]) ? _argv[i] : "";
        size_t len = strlen(arg) + 1;
        memcpy(text, arg, len);
        argv[i] = text;
        text += len;
    }
    argv[_argc] = nullptr;
    return argv;
}

/**
 * Reads the image at _path and has the loader make it runnable; nullptr with
 * _err set when it cannot.
 */
program_t programLoad(iProgramLoaderInterface *_loader, const char *_path, int32_t &_err) {
    if (!__i_fs.isFileExist(_path)) {
        _err = PDI_ERR_NOT_FOUND;
        return nullptr;
    }
    int64_t fsize = __i_fs.getFileSize(_path);
    if (fsize <= 0) {
        _err = PDI_ERR_IO;
        return nullptr;
    }
    uint8_t *image = (uint8_t *)_loader->allocImage((uint32_t)fsize);
    if (nullptr == image) {
        _err = PDI_ERR_NO_MEM;
        return nullptr;
    }
    uint32_t pos = 0;
    int rd = __i_fs.readFile(_path, 512, [&](char *data, uint32_t size) -> bool {
        if (pos + size > (uint32_t)fsize) size = (uint32_t)fsize - pos;
        memcpy(image + pos, data, size);
        pos += size;
        return pos < (uint32_t)fsize;
    });
    if (rd < 0 || pos != (uint32_t)fsize) {
        _loader->freeImage(image);
        _err = PDI_ERR_IO;
        return nullptr;
    }
    if (!_loader->isImageValid(image, (uint32_t)fsize)) {
        _loader->freeImage(image);
        _err = PDI_ERR_INVALID_ARG;
        return nullptr;
    }
    _err = 0;
    program_t program = _loader->load(image, (uint32_t)fsize, _err);
    _loader->freeImage(image);
    if (nullptr == program && 0 == _err) {
        _err = PDI_ERR_FAILURE;
    }
    return program;
}

/**
 * Whether the one who started the program is done starting it, so the program
 * may run.
 */
bool programHasStarted(program_rec_t *_rec) {
    PDI_LOCK_GUARD(s_lock);
    return _rec->m_started;
}

/**
 * The task's end: unloads the program and marks it ended, freeing the record
 * when nobody waits for it.
 */
void programEnded(program_rec_t *_rec) {
    _rec->m_loader->unload(_rec->m_program);
    PDI_LOCK_GUARD(s_lock);
    _rec->m_done = true;
    if (!_rec->m_waited) {
        programUnlink(_rec);
        programFree(_rec);
    }
}

}

/**
 * Load the program at _path and start it on a task of its own with _argc and
 * _argv, printing to _terminal, or to the caller's terminal when nullptr. A
 * program started with _waited keeps its status until the caller waits for it;
 * one started without frees itself when it ends. _started, when given, is
 * called with the program's id before the program runs. Returns PDI_OK with
 * _pid set, or the error that stopped it, the loader's own when the image would
 * not load.
 */
int32_t programSpawn(const char *_path, int _argc, const char *const *_argv, iTerminalInterface *_terminal, bool _waited, pdiutil::task_id_t &_pid, const pdiutil::function<void(pdiutil::task_id_t)> &_started) {
    _pid = -1;
    iProgramLoaderInterface *loader = getProgramLoader();
    if (nullptr == loader) {
        return PDI_ERR_NOT_SUPPORTED;
    }
    if (nullptr == _path || '\0' == _path[0]) {
        return PDI_ERR_INVALID_ARG;
    }
    program_rec_t *rec = pdiutil::safe_new<program_rec_t>();
    if (nullptr == rec) {
        return PDI_ERR_NO_MEM;
    }
    memset(rec, 0, sizeof(program_rec_t));
    rec->m_argc = _argc;
    rec->m_argv = programArgs(_path, rec->m_argc, _argv);
    if (nullptr == rec->m_argv) {
        programFree(rec);
        return PDI_ERR_NO_MEM;
    }
    int32_t err = 0;
    rec->m_loader = loader;
    rec->m_program = programLoad(loader, _path, err);
    if (nullptr == rec->m_program) {
        programFree(rec);
        return err;
    }
    rec->m_waited = _waited;
    programMaker(rec->m_maker_kind, rec->m_maker_id, rec->m_maker_key);

    pdiutil::task_id_t pid = __task_scheduler.register_task([rec]() {
        while (!programHasStarted(rec)) {
            __i_dvc_ctrl.wait(1);
        }
        if (0 == setjmp(rec->m_jump)) {
            rec->m_status = rec->m_loader->run(rec->m_program, rec->m_argc, rec->m_argv);
        }
    });
    if (pid < 0) {
        loader->unload(rec->m_program);
        programFree(rec);
        return PDI_ERR_FULL;
    }
    rec->m_pid = pid;
    __task_scheduler.setTaskStoppable(pid, false);
    __task_scheduler.setTaskName(pid, RODT_ATTR("exec"));
    __task_scheduler.setTaskFinalizer(pid, [rec](void *) { programEnded(rec); });
    {
        PDI_LOCK_GUARD(s_lock);
        programReap();
        rec->m_next = s_programs;
        s_programs = rec;
    }
    int sret = __task_scheduler.scheduleUnderExecSched(&__i_preemptive_scheduler, pid, TASK_MODE_PREEMPTIVE, loader->stackSize(), _terminal);
    if (0 != sret) {
        __task_scheduler.setTaskFinalizer(pid, nullptr);
        __task_scheduler.remove_task(pid);
        loader->unload(rec->m_program);
        {
            PDI_LOCK_GUARD(s_lock);
            programUnlink(rec);
        }
        programFree(rec);
        return sret;
    }
    _pid = pid;
    if (_started) {
        _started(pid);
    }
    {
        PDI_LOCK_GUARD(s_lock);
        rec->m_started = true;
    }
    return PDI_OK;
}

/**
 * The status of a program the caller started to wait for: PDI_OK with _status
 * once it ended, its record then freed, PDI_ERR_AGAIN while it runs, and
 * PDI_ERR_NOT_FOUND for a pid that is not such a program of the caller's.
 */
int32_t programWait(pdiutil::task_id_t _pid, int32_t &_status) {
    program_maker_t kind = PROGRAM_MAKER_LOOP;
    int32_t id = -1;
    uint32_t key = 0;
    programMaker(kind, id, key);
    PDI_LOCK_GUARD(s_lock);
    programReap();
    for (program_rec_t *rec = s_programs; nullptr != rec; rec = rec->m_next) {
        if (rec->m_pid != _pid || !rec->m_waited || rec->m_maker_kind != kind || rec->m_maker_id != id || rec->m_maker_key != key) {
            continue;
        }
        if (!rec->m_done) {
            return PDI_ERR_AGAIN;
        }
        _status = rec->m_status;
        programUnlink(rec);
        programFree(rec);
        return PDI_OK;
    }
    return PDI_ERR_NOT_FOUND;
}

/**
 * End the calling program with _status from any depth of its calls. Returns
 * only when the caller is not a program.
 */
void programExit(int32_t _status) {
    program_rec_t *rec = nullptr;
    {
        PDI_LOCK_GUARD(s_lock);
        rec = programSelf();
        if (nullptr != rec) {
            rec->m_status = _status;
        }
    }
    if (nullptr != rec) {
        longjmp(rec->m_jump, 1);
    }
}

/**
 * Whether the caller runs as a loaded program.
 */
bool programIsCaller() {
    PDI_LOCK_GUARD(s_lock);
    return nullptr != programSelf();
}

#ifndef ENABLE_POSIX_API
/**
 * The address of a call a loaded program asks for by name, nullptr when the
 * device has none by that name. A program built for another major version of
 * the calls asks for a version name the device does not have and is refused.
 */
void *programExportedSymbol(const char *_name) {
    return nullptr;
}
#endif

#endif // ENABLE_PROGRAM_EXEC
