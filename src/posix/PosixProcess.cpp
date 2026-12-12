/******************************* POSIX process ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Who the caller is and where it stands: its task, user and group, its working
directory and umask, its environment, whether a descriptor is a terminal, and
pauses, each read from the session or the task running it; and starting a
loaded program, waiting for it and ending one.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "pdi_stat.h"
#include "pdi_stdlib.h"
#include "pdi_wait.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"
#include <service_provider/session/SessionManager.h>
#include <service_provider/session/Environment.h>
#include <utility/TaskScheduler.h>
#ifdef ENABLE_STORAGE_SERVICE
#include <interface/pdi/impl/modules/storage/VfsFileSystemInterfaceImpl.h>
#endif
#ifdef ENABLE_PROGRAM_EXEC
#include <interface/pdi/impl/modules/exec/ProgramProcess.h>
#endif

/**
 * @brief The id of the task running the caller, as ps shows it.
 * @return The id, 0 when no task is running.
 */
pdi_pid_t pdi_getpid()
{
    pdiutil::task_id_t id = -1;
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    id = __task_scheduler.runningContextTaskId();
#endif
    if (id < 0)
    {
        id = __task_scheduler.runningTaskId();
    }
    return (id >= 0) ? (pdi_pid_t)id : 0;
}

/**
 * @brief The user the caller acts as; 0, root, with no session.
 * @return The user id.
 */
pdi_uid_t pdi_getuid()
{
#ifdef ENABLE_AUTH_SERVICE
    return (pdi_uid_t)SessionManager::getCurrentUid();
#else
    return 0;
#endif
}

/**
 * @brief The group the caller acts as; 0 with no session.
 * @return The group id.
 */
pdi_gid_t pdi_getgid()
{
#ifdef ENABLE_AUTH_SERVICE
    return (pdi_gid_t)SessionManager::getCurrentGid();
#else
    return 0;
#endif
}

/**
 * @brief Whether a descriptor is a terminal: a standard stream of a session.
 * @param fd The descriptor.
 * @return 1, or 0 with pdi_errno set; ENOTTY for a file, EBADF for no descriptor.
 */
int pdi_isatty(int fd)
{
    bool stdio = (fd >= 0 && fd < POSIX_STDIO_FDS);
    if (!stdio)
    {
        posix_ofd_t *ofd = posixFdGet(fd);
        if (nullptr == ofd)
        {
            return 0;
        }
        if (POSIX_OFD_STDIO != ofd->m_kind)
        {
            posixFail(ENOTTY);
            return 0;
        }
    }
    session_t *s = SessionManager::current();
    if (nullptr == s || SESSION_STATE_FREE == s->m_state)
    {
        posixFail(EBADF);
        return 0;
    }
    return 1;
}

/**
 * @brief Pauses the caller. The loop never waits, so it answers at once.
 * @param seconds How long.
 * @return The seconds not slept: all of them, or 0 for a pause of nothing.
 */
unsigned int pdi_sleep(unsigned int seconds)
{
    struct pdi_timespec req;
    req.tv_sec = (int64_t)seconds;
    req.tv_nsec = 0;
    pdi_nanosleep(&req, nullptr);
    return seconds;
}

/**
 * @brief Pauses the caller. The loop never waits, so it answers at once.
 * @param usec How long, in microseconds.
 * @return 0 for a pause of nothing, else -1 with EAGAIN.
 */
int pdi_usleep(uint32_t usec)
{
    struct pdi_timespec req;
    req.tv_sec = (int64_t)(usec / 1000000u);
    req.tv_nsec = (int32_t)((usec % 1000000u) * 1000u);
    return pdi_nanosleep(&req, nullptr);
}

#ifdef ENABLE_STORAGE_SERVICE

/**
 * @brief Copies the caller's working directory into buf.
 * @param buf Destination.
 * @param size Capacity of buf in bytes.
 * @return buf, or nullptr with pdi_errno set; ERANGE when buf is too small.
 */
char *pdi_getcwd(char *buf, size_t size)
{
    if (nullptr == buf || 0 == size)
    {
        posixFail(EINVAL);
        return nullptr;
    }
    pdiutil::string cwd = SessionManager::getPWD();
    if (cwd.size() + 1 > size)
    {
        posixFail(ERANGE);
        return nullptr;
    }
    memcpy(buf, cwd.c_str(), cwd.size() + 1);
    return buf;
}

/**
 * @brief Makes a directory the caller's working directory.
 * @param path The directory.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_chdir(const char *path)
{
    if (nullptr == path || '\0' == path[0])
    {
        return posixFail(ENOENT);
    }
    pdiutil::string joined = posixPath(path);
    pdiutil::string target;
    if (!__i_fs.updatePathNotations(joined.c_str(), target))
    {
        return posixFail(__i_fs.isFileExist(joined.c_str()) ? ENOTDIR : ENOENT);
    }
    if (!__i_fs.checkAccess(target.c_str(), VfsFileSystemInterfaceImpl::VFS_ACCESS_X))
    {
        return posixFail(EACCES);
    }
    return SessionManager::changeDirectory(target.c_str()) ? 0 : posixFail(ENOENT);
}

/**
 * @brief Sets the permissions the caller's new files and directories leave out.
 * @param mask The bits to leave out.
 * @return The mask before.
 */
pdi_mode_t pdi_umask(pdi_mode_t mask)
{
    pdi_mode_t before = (pdi_mode_t)SessionManager::getCurrentUmask();
    SessionManager::setCurrentUmask((uint16_t)(mask & 0777));
    return before;
}

#endif

/**
 * @brief Starts the program at a path on a task of its own.
 * @param pid Set to the program's id, when not nullptr.
 * @param path The program file.
 * @param argv Its arguments, ending with nullptr; nullptr gives it its path alone.
 * @return 0, or an error number: ENOENT for no file, ENOEXEC for a file that is
 *         not a program, ENOSYS without program loading.
 */
int pdi_spawn(pdi_pid_t *pid, const char *path, char *const argv[])
{
#ifdef ENABLE_PROGRAM_EXEC
    if (nullptr == path || '\0' == path[0])
    {
        return EINVAL;
    }
    if (nullptr == getProgramLoader())
    {
        return ENOSYS;
    }
    int argc = 0;
    while (nullptr != argv && nullptr != argv[argc])
    {
        argc++;
    }
    pdiutil::task_id_t id = -1;
    int32_t rc = programSpawn(posixPath(path).c_str(), argc, argv, nullptr, true, id);
    if (PDI_OK == rc)
    {
        if (nullptr != pid)
        {
            *pid = (pdi_pid_t)id;
        }
        return 0;
    }
    if (PDI_ERR_INVALID_ARG == rc)
    {
        return ENOEXEC;
    }
    int err = pdi_err_to_errno(rc);
    return (0 != err) ? err : EIO;
#else
    return ENOSYS;
#endif
}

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
pdi_pid_t pdi_waitpid(pdi_pid_t pid, int *status, int options)
{
    if (pid <= 0)
    {
        return posixFail(EINVAL);
    }
#ifdef ENABLE_PROGRAM_EXEC
    for (;;)
    {
        int32_t ended = 0;
        int32_t rc = programWait((pdiutil::task_id_t)pid, ended);
        if (PDI_OK == rc)
        {
            if (nullptr != status)
            {
                *status = (int)((ended & 0xff) << 8);
            }
            return pid;
        }
        if (PDI_ERR_AGAIN != rc)
        {
            return posixFail(ECHILD);
        }
        if (0 != (options & PDI_WNOHANG))
        {
            return 0;
        }
        if (__task_scheduler.runningContextTaskId() < 0)
        {
            return posixFail(EAGAIN);
        }
        if (posixInThread())
        {
            posixThreadWait(1);
        }
        else
        {
            __i_dvc_ctrl.wait(1);
        }
    }
#else
    return posixFail(ECHILD);
#endif
}

/**
 * @brief Ends the calling program with a status, from any depth of its calls.
 *        It returns only when the caller is not a loaded program.
 * @param status The status its starter reads, of which the low 8 bits count.
 */
void pdi_exit(int status)
{
#ifdef ENABLE_PROGRAM_EXEC
    programExit(status & 0xff);
#endif
}

#ifdef ENABLE_CMD_SERVICE

/**
 * @brief The value of an environment variable. The text is held for the caller
 *        until its next call to this function.
 * @param name The variable.
 * @return The value, or nullptr when the variable is not set.
 */
const char *pdi_getenv(const char *name)
{
    if (nullptr == name || '\0' == name[0])
    {
        return nullptr;
    }
    pdiutil::string value;
    if (!Environment::get(name, value))
    {
        return nullptr;
    }
    posix_ctx_t *ctx = posixContext();
    if (nullptr == ctx)
    {
        posixFail(ENOMEM);
        return nullptr;
    }
    const char *held = posixKeepText(ctx->m_value, value.c_str(), value.size());
    if (nullptr == held)
    {
        posixFail(ENOMEM);
    }
    return held;
}

/**
 * @brief Sets an environment variable for the caller's session.
 * @param name The variable.
 * @param value Its value.
 * @param overwrite 0 to keep a value already set.
 * @return 0, or -1 with pdi_errno set; EINVAL for a name that is not one,
 *         ENOTSUP with no session, ENOMEM when the session holds no more.
 */
int pdi_setenv(const char *name, const char *value, int overwrite)
{
    if (nullptr == name || nullptr == value || !Environment::isValidName(name))
    {
        return posixFail(EINVAL);
    }
    pdiutil::string had;
    if (0 == overwrite && Environment::get(name, had))
    {
        return 0;
    }
    if (nullptr == SessionManager::current())
    {
        return posixFail(ENOTSUP);
    }
    pdi_err_t rc = Environment::set(name, value);
    if (CMD_ERROR_FAILED == rc)
    {
        return posixFail(ENOMEM);
    }
    return (PDI_OK == rc) ? 0 : pdi_set_error(rc);
}

/**
 * @brief Drops an environment variable from the caller's session.
 * @param name The variable.
 * @return 0, or -1 with pdi_errno set; EINVAL for a name that is not one.
 */
int pdi_unsetenv(const char *name)
{
    if (nullptr == name || !Environment::isValidName(name))
    {
        return posixFail(EINVAL);
    }
    Environment::unset(name);
    return 0;
}

#endif

#endif
