/********************************** POSIX wait ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Starting a loaded program and waiting for its status. A program runs on a task
of its own, prints to its starter's terminal, and keeps its status until the
one who started it waits for it. Without program loading every start answers
ENOSYS.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _PDI_WAIT_H_
#define _PDI_WAIT_H_

#include "pdi_unistd.h"

#ifdef ENABLE_POSIX_API

#define PDI_WNOHANG 1   /* waitpid answers 0 at once while the program runs */
#define PDI_WIFEXITED(status) (0 == ((status) & 0x7f))   /* the program ended by returning or by exit */
#define PDI_WEXITSTATUS(status) (((status) >> 8) & 0xff)   /* the status it returned or exited with */

/**
 * @brief Starts the program at a path on a task of its own.
 * @param pid Set to the program's id, when not nullptr.
 * @param path The program file.
 * @param argv Its arguments, ending with nullptr; nullptr gives it its path alone.
 * @return 0, or an error number: ENOENT for no file, ENOEXEC for a file that is
 *         not a program, ENOSYS without program loading.
 */
int pdi_spawn(pdi_pid_t *pid, const char *path, char *const argv[]);

/**
 * @brief Waits for a program the caller started to end. Off a context of its
 *        own the caller does not wait: it answers EAGAIN while the program runs.
 * @param pid The program's id.
 * @param status Set to its status, read with PDI_WEXITSTATUS, when not nullptr.
 * @param options PDI_WNOHANG to answer 0 at once while it runs.
 * @return The pid, 0 with PDI_WNOHANG while it runs, else -1 with pdi_errno
 *         set; ECHILD for no such program of the caller's, EINVAL for a pid
 *         that names no single program.
 */
pdi_pid_t pdi_waitpid(pdi_pid_t pid, int *status, int options);

#endif

#endif
