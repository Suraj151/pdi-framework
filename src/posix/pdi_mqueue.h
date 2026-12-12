/****************************** POSIX message queues *************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Named message queues held on the heap, shared by every caller of the layer. A
message of a higher priority is received first, messages of one priority in the
order sent. A full queue refuses a message, it never drops one. A send to a
full queue or a receive from an empty one waits inside a thread and answers
EAGAIN from the loop or on a non-blocking queue descriptor.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#ifndef _PDI_MQUEUE_H_
#define _PDI_MQUEUE_H_

#include "pdi_fcntl.h"
#include "pdi_time.h"

#ifdef ENABLE_POSIX_API

#define PDI_MQ_PRIO_MAX 32      /* priorities are 0 to one less than this */

typedef struct posix_mqd_t *pdi_mqd_t;

#define PDI_MQD_FAILED ((pdi_mqd_t)-1)  /* what a failed pdi_mq_open answers */

struct pdi_mq_attr {
    long mq_flags;
    long mq_maxmsg;
    long mq_msgsize;
    long mq_curmsgs;
};

/**
 * @brief Opens a named queue, making it with O_CREAT.
 * @param name "/" and up to PDI_POSIX_MQ_NAME_MAX characters, no other "/".
 * @param oflag O_RDONLY, O_WRONLY or O_RDWR, with O_CREAT, O_EXCL and O_NONBLOCK.
 * @param mode Accepted and not used.
 * @param attr Its size when made, or nullptr for PDI_POSIX_MQ_MAXMSG messages of
 *        PDI_POSIX_MQ_MSGSIZE bytes.
 * @return The queue descriptor, or PDI_MQD_FAILED with pdi_errno set.
 */
pdi_mqd_t pdi_mq_open(const char *name, int oflag, pdi_mode_t mode = 0600, const struct pdi_mq_attr *attr = nullptr);

/**
 * @brief Closes a queue descriptor; an unlinked queue goes with its last one.
 * @param mqdes The descriptor.
 * @return 0, or -1 with EBADF.
 */
int pdi_mq_close(pdi_mqd_t mqdes);

/**
 * @brief Removes a queue's name; it goes once no descriptor names it.
 * @param name The name.
 * @return 0, or -1 with pdi_errno set; ENOENT for no such queue.
 */
int pdi_mq_unlink(const char *name);

/**
 * @brief Sends a message.
 * @param mqdes A descriptor open for writing.
 * @param msg The message.
 * @param len Its length, at most the queue's message size.
 * @param prio Its priority, below PDI_MQ_PRIO_MAX.
 * @return 0, or -1 with pdi_errno set; EAGAIN when full and the caller cannot
 *         wait, EMSGSIZE for a message too long.
 */
int pdi_mq_send(pdi_mqd_t mqdes, const char *msg, size_t len, unsigned prio);

/**
 * @brief Receives the oldest message of the highest priority.
 * @param mqdes A descriptor open for reading.
 * @param msg Destination, at least the queue's message size.
 * @param len Capacity of msg in bytes.
 * @param prio Set to the message's priority when not null.
 * @return The message's length, or -1 with pdi_errno set; EAGAIN when empty and
 *         the caller cannot wait, EMSGSIZE for a buffer below the message size.
 */
int32_t pdi_mq_receive(pdi_mqd_t mqdes, char *msg, size_t len, unsigned *prio);

/**
 * @brief A queue's size, its descriptor's flags and how many messages it holds.
 * @param mqdes The descriptor.
 * @param attr Set to the attributes.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_mq_getattr(pdi_mqd_t mqdes, struct pdi_mq_attr *attr);

#endif

#endif
