/******************************** Posix Context *******************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

What the POSIX layer keeps for each caller: a shell session, a task, or a caller
with neither. A record is made on the heap at the caller's first call and freed
once its owner is found gone, so a build with no caller holds none.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#include "PosixContext.h"

#ifdef ENABLE_POSIX_API

#include <service_provider/session/SessionManager.h>
#include <utility/TaskScheduler.h>
#include "pdi_errno.h"
#ifdef ENABLE_CONTEXTUAL_EXECUTION
#include <interface/pdi.h>
#endif
#ifdef ENABLE_STORAGE_SERVICE
#include <interface/pdi/impl/modules/storage/VfsFileSystemInterfaceImpl.h>
#endif

static posix_ctx_t *s_contexts = nullptr;
static iMutex *s_lock = nullptr;

/**
 * @brief The lock of the layer's own lists and shared counts: records, open files,
 *        threads, keys and queues. It comes first in the lock order.
 * @return The lock pointer, made on its first use.
 */
iMutex *&posixLock()
{
    return s_lock;
}

/**
 * @brief Names the calling context: a task on its own context, else its session,
 *        else the task the loop runs, else none.
 * @param kind Set to the owner kind.
 * @param sid Set to the session id, 0 for any other owner.
 * @param key Set to the session's login time or the task id.
 */
static void posixOwner(uint8_t &kind, uint8_t &sid, uint32_t &key)
{
#ifdef ENABLE_CONTEXTUAL_EXECUTION
    pdiutil::task_id_t thread = __task_scheduler.runningContextTaskId();
    if (thread >= 0)
    {
        kind = POSIX_OWNER_THREAD;
        sid = 0;
        key = (uint32_t)thread;
        return;
    }
#endif
    session_t *s = SessionManager::current();
    if (nullptr != s && SESSION_STATE_FREE != s->m_state)
    {
        kind = POSIX_OWNER_SESSION;
        sid = s->m_sid;
        key = s->m_loginAt;
        return;
    }

    pdiutil::task_id_t id = __task_scheduler.runningTaskId();
    if (id >= 0)
    {
        kind = POSIX_OWNER_TASK;
        sid = 0;
        key = (uint32_t)id;
        return;
    }

    kind = POSIX_OWNER_NONE;
    sid = 0;
    key = 0;
}

/**
 * @brief Whether the owner of a record is gone: its session ended or logged in
 *        again, or its task ended.
 * @param ctx The record.
 * @return true when the record has no owner left.
 */
static bool posixOwnerGone(const posix_ctx_t *ctx)
{
    if (POSIX_OWNER_SESSION == ctx->m_kind)
    {
        return !SessionManager::isLogin(ctx->m_sid, ctx->m_key);
    }
    if (POSIX_OWNER_TASK == ctx->m_kind || POSIX_OWNER_THREAD == ctx->m_kind)
    {
        return nullptr == __task_scheduler.get_task((pdiutil::task_id_t)ctx->m_key);
    }
    return false;
}

/**
 * @brief Drops one descriptor's hold on an open file, closing the file once no
 *        descriptor names it.
 * @param ofd The open file.
 */
static void posixOfdDrop(posix_ofd_t *ofd)
{
    PDI_LOCK_GUARD(s_lock);
    if (nullptr == ofd || --ofd->m_refs > 0)
    {
        return;
    }
#ifdef ENABLE_STORAGE_SERVICE
    if (POSIX_OFD_FILE == ofd->m_kind && ofd->m_handle >= 0)
    {
        __i_fs.closeFile(ofd->m_handle);
    }
#endif
#ifdef ENABLE_NETWORK_SERVICE
    if (POSIX_OFD_SOCKET == ofd->m_kind)
    {
        posixSockFree(ofd->m_sock);
    }
#endif
    pdiutil::safe_delete(ofd);
}

/**
 * @brief Frees a record and closes every file it still holds.
 * @param ctx The record.
 */
static void posixRelease(posix_ctx_t *ctx)
{
    posixMqRelease(ctx);
    while (nullptr != ctx->m_files)
    {
        posix_file_t *file = ctx->m_files;
        ctx->m_files = file->m_next;
        posixFileFree(ctx, file);
    }
    if (nullptr != ctx->m_fds)
    {
        for (uint8_t i = 0; i < PDI_POSIX_MAX_FDS; i++)
        {
            posixOfdDrop(ctx->m_fds[i]);
        }
        pdiutil::safe_delete_array(ctx->m_fds);
    }
    while (nullptr != ctx->m_dirs)
    {
        posix_dir_t *dir = ctx->m_dirs;
        ctx->m_dirs = dir->m_next;
        posixDirFree(dir);
    }
    pdiutil::safe_delete_array(ctx->m_text);
    pdiutil::safe_delete_array(ctx->m_value);
    pdiutil::safe_delete_array(ctx->m_ident);
    pdiutil::safe_delete_array(ctx->m_keys);
    pdiutil::safe_delete(ctx);
}

/**
 * @brief Frees the records whose owner is gone.
 */
static void posixSweep()
{
    posix_ctx_t **link = &s_contexts;
    while (nullptr != *link)
    {
        posix_ctx_t *ctx = *link;
        if (posixOwnerGone(ctx))
        {
            *link = ctx->m_next;
            for (posix_ctx_t *other = s_contexts; nullptr != other; other = other->m_next)
            {
                other->m_process = (other->m_process == ctx) ? nullptr : other->m_process;
            }
            posixRelease(ctx);
            continue;
        }
        link = &ctx->m_next;
    }
}

/**
 * @brief The record of the calling context, made on its first call.
 * @return The record, or nullptr when the heap cannot hold a new one.
 */
posix_ctx_t *posixContext()
{
    PDI_LOCK_GUARD(s_lock);
    uint8_t kind = POSIX_OWNER_NONE;
    uint8_t sid = 0;
    uint32_t key = 0;
    posixOwner(kind, sid, key);

    for (posix_ctx_t *ctx = s_contexts; nullptr != ctx; ctx = ctx->m_next)
    {
        if (ctx->m_kind == kind && ctx->m_sid == sid && ctx->m_key == key)
        {
            return ctx;
        }
    }

    posixSweep();

    posix_ctx_t *made = pdiutil::safe_new<posix_ctx_t>();
    if (nullptr == made)
    {
        return nullptr;
    }
    made->m_kind = kind;
    made->m_sid = sid;
    made->m_key = key;
    made->m_next = s_contexts;
    s_contexts = made;
    return made;
}

/**
 * @brief How many records the layer holds now.
 * @return The number of records.
 */
uint16_t posixContextCount()
{
    PDI_LOCK_GUARD(s_lock);
    uint16_t count = 0;
    for (posix_ctx_t *ctx = s_contexts; nullptr != ctx; ctx = ctx->m_next)
    {
        count++;
    }
    return count;
}

/**
 * @brief Records an error number as the caller's error.
 * @param errnum The error number.
 * @return -1, what a failed call answers.
 */
int posixFail(int errnum)
{
    posix_ctx_t *ctx = posixContext();
    if (nullptr != ctx)
    {
        ctx->m_err = 0;
    }
    pdi_errno = errnum;
    return -1;
}

/**
 * @brief Names an open file with one more descriptor, at the lowest free one
 *        from 3 up or at the one asked for.
 * @param ofd The open file.
 * @param fd The descriptor wanted, or -1 for the lowest free one.
 * @return The descriptor, or -1 with the caller's error set.
 */
int posixFdShare(posix_ofd_t *ofd, int fd)
{
    PDI_LOCK_GUARD(s_lock);
    posix_ctx_t *ctx = posixProcessContext();
    if (nullptr == ctx)
    {
        return posixFail(ENOMEM);
    }
    if (nullptr == ctx->m_fds)
    {
        ctx->m_fds = pdiutil::safe_new_array<posix_ofd_t *>(PDI_POSIX_MAX_FDS);
        if (nullptr == ctx->m_fds)
        {
            return posixFail(ENOMEM);
        }
        for (uint8_t i = 0; i < PDI_POSIX_MAX_FDS; i++)
        {
            ctx->m_fds[i] = nullptr;
        }
    }

    int slot = -1;
    if (fd >= 0)
    {
        slot = fd - POSIX_STDIO_FDS;
        if (slot < 0 || slot >= PDI_POSIX_MAX_FDS)
        {
            return posixFail(EBADF);
        }
        if (ctx->m_fds[slot] == ofd)
        {
            ofd->m_refs--;
            return fd;
        }
        posixOfdDrop(ctx->m_fds[slot]);
        ctx->m_fds[slot] = nullptr;
    }
    else
    {
        for (uint8_t i = 0; i < PDI_POSIX_MAX_FDS && slot < 0; i++)
        {
            slot = (nullptr == ctx->m_fds[i]) ? (int)i : -1;
        }
        if (slot < 0)
        {
            return posixFail(EMFILE);
        }
    }

    ctx->m_fds[slot] = ofd;
    return slot + POSIX_STDIO_FDS;
}

/**
 * @brief Gives an open file the caller's lowest free descriptor from 3 up.
 * @param ofd The open file; on failure it is left to the caller.
 * @return The descriptor, or -1 with the caller's error set.
 */
int posixFdAdd(posix_ofd_t *ofd)
{
    return posixFdShare(ofd, -1);
}

/**
 * @brief The open file a descriptor from 3 up names for the caller.
 * @param fd The descriptor.
 * @return The open file, or nullptr with EBADF set.
 */
posix_ofd_t *posixFdGet(int fd)
{
    posix_ctx_t *ctx = posixProcessContext();
    int slot = fd - POSIX_STDIO_FDS;
    if (nullptr == ctx || nullptr == ctx->m_fds || slot < 0 || slot >= PDI_POSIX_MAX_FDS || nullptr == ctx->m_fds[slot])
    {
        posixFail(EBADF);
        return nullptr;
    }
    return ctx->m_fds[slot];
}

/**
 * @brief Lets go of a descriptor from 3 up, closing the file once no
 *        descriptor names it.
 * @param fd The descriptor.
 * @return 0, or -1 with EBADF set.
 */
int posixFdRelease(int fd)
{
    posix_ofd_t *ofd = posixFdGet(fd);
    if (nullptr == ofd)
    {
        return -1;
    }
    posix_ctx_t *ctx = posixProcessContext();
    ctx->m_fds[fd - POSIX_STDIO_FDS] = nullptr;
    posixOfdDrop(ofd);
    return 0;
}

/**
 * @brief Closes an open directory's cursor and frees it.
 * @param dir The open directory.
 * @return 0, or the code the framework answered.
 */
int32_t posixDirFree(posix_dir_t *dir)
{
    int32_t rc = PDI_OK;
#ifdef ENABLE_STORAGE_SERVICE
    if (nullptr != dir && nullptr != dir->m_dir)
    {
        rc = __i_fs.closeDir(dir->m_dir);
    }
#endif
    pdiutil::safe_delete(dir);
    return rc;
}

/**
 * @brief Replaces a text the caller's record holds with a heap copy of text.
 * @param held The record's field.
 * @param text The text, or nullptr to only free what is held.
 * @param len Bytes of text.
 * @return The copy, or nullptr when the heap cannot hold it.
 */
char *posixKeepText(char *&held, const char *text, size_t len)
{
    pdiutil::safe_delete_array(held);
    if (nullptr == text)
    {
        return nullptr;
    }
    held = pdiutil::safe_new_array<char>(len + 1);
    if (nullptr != held)
    {
        memcpy(held, text, len);
        held[len] = '\0';
    }
    return held;
}

#ifdef ENABLE_STORAGE_SERVICE
/**
 * @brief A path as the caller means it: a relative one joined to its working
 *        directory, as the shell resolves one.
 * @param path The path.
 * @return The path from the root.
 */
pdiutil::string posixPath(const char *path)
{
    if (nullptr == path || FILE_SEPARATOR[0] == path[0])
    {
        return (nullptr != path) ? pdiutil::string(path) : pdiutil::string();
    }
    pdiutil::string full = SessionManager::getPWD();
    __i_fs.appendFileSeparator(full);
    full += path;
    return full;
}
#endif

/**
 * @brief Writes out what a stream of a record still holds, straight through
 *        the record's own open file, and frees the stream; its descriptor is
 *        left to the record.
 * @param ctx The record the stream belongs to.
 * @param file The stream.
 */
void posixFileFree(posix_ctx_t *ctx, posix_file_t *file)
{
    if (nullptr == file)
    {
        return;
    }
#ifdef ENABLE_STORAGE_SERVICE
    int slot = file->m_fd - POSIX_STDIO_FDS;
    if (file->m_writing && file->m_len > 0 && nullptr != ctx && nullptr != ctx->m_fds &&
        slot >= 0 && slot < PDI_POSIX_MAX_FDS && nullptr != ctx->m_fds[slot] &&
        POSIX_OFD_FILE == ctx->m_fds[slot]->m_kind)
    {
        __i_fs.writeFileHandle(ctx->m_fds[slot]->m_handle, file->m_buf, file->m_len);
    }
#endif
    pdiutil::safe_delete_array(file->m_buf);
    pdiutil::safe_delete(file);
}

#ifdef ENABLE_NETWORK_SERVICE
/**
 * @brief How many sockets every caller together holds, once the sockets of
 *        callers that are gone are closed.
 * @return The number of sockets.
 */
uint16_t posixSocketCount()
{
    posixSweep();
    uint16_t count = 0;
    for (posix_ctx_t *ctx = s_contexts; nullptr != ctx; ctx = ctx->m_next)
    {
        for (uint8_t i = 0; nullptr != ctx->m_fds && i < PDI_POSIX_MAX_FDS; i++)
        {
            posix_ofd_t *ofd = ctx->m_fds[i];
            if (nullptr == ofd || POSIX_OFD_SOCKET != ofd->m_kind)
            {
                continue;
            }
            bool first = true;
            for (uint8_t j = 0; j < i && first; j++)
            {
                first = (ctx->m_fds[j] != ofd);
            }
            count += first ? 1 : 0;
        }
    }
    return count;
}
#endif

/**
 * @brief The record whose descriptors, directories and streams the caller
 *        uses: its own, or for a thread the record of the caller that made it.
 * @return The record, or nullptr when the heap cannot hold one.
 */
posix_ctx_t *posixProcessContext()
{
    posix_ctx_t *ctx = posixContext();
    return (nullptr != ctx && nullptr != ctx->m_process) ? ctx->m_process : ctx;
}

/**
 * @brief Makes the record of a thread before it first runs, sharing the
 *        descriptors of a process record.
 * @param task The thread's task id.
 * @param process The record whose descriptors the thread uses.
 * @return The record, or nullptr when the heap cannot hold it.
 */
posix_ctx_t *posixThreadContextMake(pdiutil::task_id_t task, posix_ctx_t *process)
{
    posix_ctx_t *made = pdiutil::safe_new<posix_ctx_t>();
    if (nullptr == made)
    {
        return nullptr;
    }
    made->m_kind = POSIX_OWNER_THREAD;
    made->m_key = (uint32_t)task;
    made->m_process = (nullptr != process && nullptr != process->m_process) ? process->m_process : process;
    made->m_next = s_contexts;
    s_contexts = made;
    return made;
}

#endif
