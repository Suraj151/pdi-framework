/****************************** Program Process ********************************
This file is part of the PDI Stack.

This is free software. You can redistribute it and/or modify it but without any
warranty.

A loaded program as a process: started on a task of its own with its arguments
and the terminal it prints to, ended by returning or by exit at any depth, and
its status kept for the one who started it to wait for. It needs only program
loading, so a build without the POSIX layer still runs programs with arguments
and an exit status.

Author          : Suraj I.
Created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _PROGRAM_PROCESS_H_
#define _PROGRAM_PROCESS_H_

#include <interface/pdi/modules/exec/iProgramLoaderInterface.h>

#ifdef ENABLE_PROGRAM_EXEC

/**
 * Load the program at _path and start it on a task of its own with _argc and
 * _argv, printing to _terminal, or to the caller's terminal when nullptr. A
 * program started with _waited keeps its status until the caller waits for it;
 * one started without frees itself when it ends. _started, when given, is
 * called with the program's id before the program runs. Returns PDI_OK with
 * _pid set, or the error that stopped it, the loader's own when the image would
 * not load.
 */
int32_t programSpawn(const char *_path, int _argc, const char *const *_argv, iTerminalInterface *_terminal, bool _waited, pdiutil::task_id_t &_pid, const pdiutil::function<void(pdiutil::task_id_t)> &_started = nullptr);

/**
 * The status of a program the caller started to wait for: PDI_OK with _status
 * once it ended, its record then freed, PDI_ERR_AGAIN while it runs, and
 * PDI_ERR_NOT_FOUND for a pid that is not such a program of the caller's.
 */
int32_t programWait(pdiutil::task_id_t _pid, int32_t &_status);

/**
 * End the calling program with _status from any depth of its calls. Returns
 * only when the caller is not a program.
 */
void programExit(int32_t _status);

/**
 * Whether the caller runs as a loaded program.
 */
bool programIsCaller();

/**
 * The address of a call a loaded program asks for by name, nullptr when the
 * device has none by that name. A program built for another major version of
 * the calls asks for a version name the device does not have and is refused.
 */
void *programExportedSymbol(const char *_name);

#endif // ENABLE_PROGRAM_EXEC

#endif // _PROGRAM_PROCESS_H_
