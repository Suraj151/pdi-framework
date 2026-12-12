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

#ifndef _POSIX_CONTEXT_H_
#define _POSIX_CONTEXT_H_

#include "PosixDataTypes.h"
#include <interface/pdi/threading/iMutex.h>

#ifdef ENABLE_POSIX_API

/**
 * @brief The record whose descriptors, directories and streams the caller
 *        uses: its own, or for a thread the record of the caller that made it.
 * @return The record, or nullptr when the heap cannot hold one.
 */
posix_ctx_t *posixProcessContext();

/**
 * @brief Makes the record of a thread before it first runs, sharing the
 *        descriptors of a process record.
 * @param task The thread's task id.
 * @param process The record whose descriptors the thread uses.
 * @return The record, or nullptr when the heap cannot hold it.
 */
posix_ctx_t *posixThreadContextMake(pdiutil::task_id_t task, posix_ctx_t *process);

/**
 * @brief Whether the caller runs in a thread made by the layer.
 * @return true inside such a thread.
 */
bool posixInThread();

/**
 * @brief Gives the loop its turn from a thread, for ms or for one pass when 0,
 *        ending the thread once back if its session has ended. Outside a thread
 *        it does nothing.
 * @param ms How long, 0 for one pass.
 */
void posixThreadWait(uint32_t ms);

/**
 * @brief Calls the destructor of every key a record holds a value under, as its
 *        thread ends.
 * @param ctx The record.
 */
void posixKeysRun(posix_ctx_t *ctx);

/**
 * @brief Closes every queue descriptor a record holds, as its owner is gone.
 * @param ctx The record.
 */
void posixMqRelease(posix_ctx_t *ctx);

/**
 * @brief Writes out what a stream of a record still holds, straight through
 *        the record's own open file, and frees the stream; its descriptor is
 *        left to the record.
 * @param ctx The record the stream belongs to.
 * @param file The stream.
 */
void posixFileFree(posix_ctx_t *ctx, posix_file_t *file);

/**
 * @brief Replaces a text the caller's record holds with a heap copy of text.
 * @param held The record's field.
 * @param text The text, or nullptr to only free what is held.
 * @param len Bytes of text.
 * @return The copy, or nullptr when the heap cannot hold it.
 */
char *posixKeepText(char *&held, const char *text, size_t len);

#ifdef ENABLE_STORAGE_SERVICE
/**
 * @brief A path as the caller means it: a relative one joined to its working
 *        directory, as the shell resolves one.
 * @param path The path.
 * @return The path from the root.
 */
pdiutil::string posixPath(const char *path);
#endif

/**
 * @brief The record of the calling context, made on its first call.
 * @return The record, or nullptr when the heap cannot hold a new one.
 */
posix_ctx_t *posixContext();

/**
 * @brief The lock of the layer's own lists and shared counts: records, open files,
 *        threads, keys and queues. It comes first in the lock order.
 * @return The lock pointer, made on its first use.
 */
iMutex *&posixLock();

/**
 * @brief How many records the layer holds now.
 * @return The number of records.
 */
uint16_t posixContextCount();

/**
 * @brief Records an error number as the caller's error.
 * @param errnum The error number.
 * @return -1, what a failed call answers.
 */
int posixFail(int errnum);

/**
 * @brief Gives an open file the caller's lowest free descriptor from 3 up.
 * @param ofd The open file; on failure it is left to the caller.
 * @return The descriptor, or -1 with the caller's error set.
 */
int posixFdAdd(posix_ofd_t *ofd);

/**
 * @brief The open file a descriptor from 3 up names for the caller.
 * @param fd The descriptor.
 * @return The open file, or nullptr with EBADF set.
 */
posix_ofd_t *posixFdGet(int fd);

/**
 * @brief Lets go of a descriptor from 3 up, closing the file once no
 *        descriptor names it.
 * @param fd The descriptor.
 * @return 0, or -1 with EBADF set.
 */
int posixFdRelease(int fd);

/**
 * @brief Names an open file with one more descriptor, at the lowest free one
 *        from 3 up or at the one asked for.
 * @param ofd The open file.
 * @param fd The descriptor wanted, or -1 for the lowest free one.
 * @return The descriptor, or -1 with the caller's error set.
 */
int posixFdShare(posix_ofd_t *ofd, int fd);

/**
 * @brief Closes an open directory's cursor and frees it.
 * @param dir The open directory.
 * @return 0, or the code the framework answered.
 */
int32_t posixDirFree(posix_dir_t *dir);

/**
 * @brief The session stream a standard descriptor names.
 * @param fd 0, 1 or 2.
 * @return The stream, or nullptr when the caller has no session.
 */
iTerminalInterface *posixStdio(int fd);

/**
 * @brief The open file a descriptor names, a standard stream for 0 to 2 held
 *        in stdio.
 * @param fd The descriptor.
 * @param stdio Set to the standard descriptor 0 to 2 the call reaches, or -1.
 * @return The open file of a descriptor from 3 up, nullptr otherwise.
 */
posix_ofd_t *posixResolve(int fd, int &stdio);

#ifdef ENABLE_NETWORK_SERVICE
/**
 * @brief Receives from a socket, with the sender's address when asked.
 * @param ofd The socket's open file.
 * @param buf Destination.
 * @param count Capacity of buf in bytes.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param from Set to the sender's address when not null.
 * @param fromlen In: capacity of from; out: its length.
 * @return The bytes received, 0 once the peer ended its sending, or -1 with pdi_errno set.
 */
int32_t posixSockRecv(posix_ofd_t *ofd, void *buf, size_t count, int flags, void *from, uint32_t *fromlen);

/**
 * @brief Sends through a socket, to an address for a datagram socket.
 * @param ofd The socket's open file.
 * @param buf The bytes.
 * @param count How many.
 * @param flags 0 or PDI_MSG_DONTWAIT.
 * @param to The destination, or nullptr for the connected peer.
 * @param tolen The destination's length.
 * @return The bytes taken, or -1 with pdi_errno set.
 */
int32_t posixSockSend(posix_ofd_t *ofd, const void *buf, size_t count, int flags, const void *to, uint32_t tolen);

/**
 * @brief Closes a socket's connection, listener or datagram endpoint and frees it.
 * @param sock The socket.
 */
void posixSockFree(posix_sock_t *sock);

/**
 * @brief How many sockets every caller together holds, once the sockets of
 *        callers that are gone are closed.
 * @return The number of sockets.
 */
uint16_t posixSocketCount();

/**
 * @brief The socket a descriptor names for the caller.
 * @param fd The descriptor.
 * @param ofd Set to its open file.
 * @return The socket, or nullptr with EBADF or ENOTSOCK set.
 */
posix_sock_t *posixSocketOf(int fd, posix_ofd_t *&ofd);

/**
 * @brief Moves a connect under way on to connected, or to failed once it has
 *        taken longer than PDI_POSIX_CONNECT_MS, keeping the error for SO_ERROR.
 * @param sock The socket.
 */
void posixSockSettle(posix_sock_t *sock);
#endif

#endif

#endif
