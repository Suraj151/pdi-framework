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

#include "pdi_mqueue.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"

static posix_mq_t *s_queues = nullptr;
static posix_mqd_t *s_mqds = nullptr;

/**
 * @brief Bytes one message slot of a queue takes: in use, priority, length,
 *        order sent, then the message.
 * @param queue The queue.
 * @return The bytes.
 */
static uint32_t posixMqSlot(const posix_mq_t *queue)
{
    return (uint32_t)POSIX_MQ_SLOT_HEADER + queue->m_msgsize;
}

/**
 * @brief Whether a name is one a queue may have.
 * @param name The name.
 * @return true for "/" and 1 to PDI_POSIX_MQ_NAME_MAX characters, no other "/".
 */
static bool posixMqName(const char *name)
{
    if (nullptr == name || FILE_SEPARATOR[0] != name[0])
    {
        return false;
    }
    size_t len = strlen(name + 1);
    if (0 == len || len > PDI_POSIX_MQ_NAME_MAX)
    {
        return false;
    }
    return nullptr == strchr(name + 1, FILE_SEPARATOR[0]);
}

/**
 * @brief The queue a name names, not counting one unlinked.
 * @param name The name.
 * @return The queue, or nullptr.
 */
static posix_mq_t *posixMqFind(const char *name)
{
    for (posix_mq_t *q = s_queues; nullptr != q; q = q->m_next)
    {
        if (!q->m_unlinked && 0 == strcmp(q->m_name, name))
        {
            return q;
        }
    }
    return nullptr;
}

/**
 * @brief Takes a queue out of the list and frees it.
 * @param queue The queue.
 */
static void posixMqFree(posix_mq_t *queue)
{
    for (posix_mq_t **link = &s_queues; nullptr != *link; link = &(*link)->m_next)
    {
        if (*link == queue)
        {
            *link = queue->m_next;
            break;
        }
    }
    pdiutil::safe_delete_array(queue->m_slots);
    pdiutil::safe_delete(queue);
}

/**
 * @brief Whether a descriptor is one the layer holds.
 * @param mqdes The descriptor.
 * @return true when it is, else false with EBADF set.
 */
static bool posixMqKnown(pdi_mqd_t mqdes)
{
    for (posix_mqd_t *d = s_mqds; nullptr != d && PDI_MQD_FAILED != mqdes; d = d->m_next)
    {
        if (d == mqdes)
        {
            return true;
        }
    }
    posixFail(EBADF);
    return false;
}

/**
 * @brief Opens a named queue, making it with O_CREAT.
 * @param name "/" and up to PDI_POSIX_MQ_NAME_MAX characters, no other "/".
 * @param oflag O_RDONLY, O_WRONLY or O_RDWR, with O_CREAT, O_EXCL and O_NONBLOCK.
 * @param mode Accepted and not used.
 * @param attr Its size when made, or nullptr for PDI_POSIX_MQ_MAXMSG messages of
 *        PDI_POSIX_MQ_MSGSIZE bytes.
 * @return The queue descriptor, or PDI_MQD_FAILED with pdi_errno set.
 */
pdi_mqd_t pdi_mq_open(const char *name, int oflag, pdi_mode_t mode, const struct pdi_mq_attr *attr)
{
    PDI_LOCK_GUARD(posixLock());
    if (!posixMqName(name))
    {
        posixFail(nullptr != name && strlen(name) > PDI_POSIX_MQ_NAME_MAX + 1 ? ENAMETOOLONG : EINVAL);
        return PDI_MQD_FAILED;
    }
    posix_mq_t *queue = posixMqFind(name);
    if (nullptr != queue && (oflag & O_CREAT) && (oflag & O_EXCL))
    {
        posixFail(EEXIST);
        return PDI_MQD_FAILED;
    }
    if (nullptr == queue && !(oflag & O_CREAT))
    {
        posixFail(ENOENT);
        return PDI_MQD_FAILED;
    }
    posix_ctx_t *owner = posixProcessContext();
    posix_mqd_t *mqd = (nullptr != owner) ? pdiutil::safe_new<posix_mqd_t>() : nullptr;
    if (nullptr == mqd)
    {
        posixFail(ENOMEM);
        return PDI_MQD_FAILED;
    }

    if (nullptr == queue)
    {
        long maxmsg = (nullptr != attr) ? attr->mq_maxmsg : PDI_POSIX_MQ_MAXMSG;
        long msgsize = (nullptr != attr) ? attr->mq_msgsize : PDI_POSIX_MQ_MSGSIZE;
        if (maxmsg <= 0 || msgsize <= 0 || maxmsg > UINT16_MAX || msgsize > UINT16_MAX)
        {
            pdiutil::safe_delete(mqd);
            posixFail(EINVAL);
            return PDI_MQD_FAILED;
        }
        queue = pdiutil::safe_new<posix_mq_t>();
        if (nullptr != queue)
        {
            queue->m_maxmsg = (uint16_t)maxmsg;
            queue->m_msgsize = (uint16_t)msgsize;
            uint32_t bytes = (uint32_t)maxmsg * posixMqSlot(queue);
            queue->m_slots = pdiutil::safe_new_array<uint8_t>(bytes);
            if (nullptr == queue->m_slots)
            {
                pdiutil::safe_delete(queue);
            }
            else
            {
                memset(queue->m_slots, 0, bytes);
                memcpy(queue->m_name, name, strlen(name) + 1);
                queue->m_next = s_queues;
                s_queues = queue;
            }
        }
        if (nullptr == queue)
        {
            pdiutil::safe_delete(mqd);
            posixFail(ENOMEM);
            return PDI_MQD_FAILED;
        }
    }

    queue->m_opens++;
    mqd->m_queue = queue;
    mqd->m_flags = oflag & (O_ACCMODE | O_NONBLOCK);
    mqd->m_owner = owner;
    mqd->m_next = s_mqds;
    s_mqds = mqd;
    return mqd;
}

/**
 * @brief Takes a descriptor out of the list, freeing its queue when it was the
 *        last of an unlinked one.
 * @param mqdes The descriptor.
 */
static void posixMqDrop(posix_mqd_t *mqdes)
{
    for (posix_mqd_t **link = &s_mqds; nullptr != *link; link = &(*link)->m_next)
    {
        if (*link == mqdes)
        {
            *link = mqdes->m_next;
            break;
        }
    }
    posix_mq_t *queue = mqdes->m_queue;
    pdiutil::safe_delete(mqdes);
    if (nullptr != queue && 0 == --queue->m_opens && queue->m_unlinked)
    {
        posixMqFree(queue);
    }
}

/**
 * @brief Closes a queue descriptor; an unlinked queue goes with its last one.
 * @param mqdes The descriptor.
 * @return 0, or -1 with EBADF.
 */
int pdi_mq_close(pdi_mqd_t mqdes)
{
    PDI_LOCK_GUARD(posixLock());
    if (!posixMqKnown(mqdes))
    {
        return -1;
    }
    posixMqDrop(mqdes);
    return 0;
}

/**
 * @brief Removes a queue's name; it goes once no descriptor names it.
 * @param name The name.
 * @return 0, or -1 with pdi_errno set; ENOENT for no such queue.
 */
int pdi_mq_unlink(const char *name)
{
    PDI_LOCK_GUARD(posixLock());
    if (!posixMqName(name))
    {
        return posixFail(EINVAL);
    }
    posix_mq_t *queue = posixMqFind(name);
    if (nullptr == queue)
    {
        return posixFail(ENOENT);
    }
    queue->m_unlinked = true;
    if (0 == queue->m_opens)
    {
        posixMqFree(queue);
    }
    return 0;
}

/**
 * @brief Sends a message.
 * @param mqdes A descriptor open for writing.
 * @param msg The message.
 * @param len Its length, at most the queue's message size.
 * @param prio Its priority, below PDI_MQ_PRIO_MAX.
 * @return 0, or -1 with pdi_errno set; EAGAIN when full and the caller cannot
 *         wait, EMSGSIZE for a message too long.
 */
int pdi_mq_send(pdi_mqd_t mqdes, const char *msg, size_t len, unsigned prio)
{
    PDI_LOCK_GUARD(posixLock());
    if (!posixMqKnown(mqdes))
    {
        return -1;
    }
    if (O_RDONLY == (mqdes->m_flags & O_ACCMODE))
    {
        return posixFail(EBADF);
    }
    if (nullptr == msg && len > 0)
    {
        return posixFail(EINVAL);
    }
    if (prio >= PDI_MQ_PRIO_MAX)
    {
        return posixFail(EINVAL);
    }
    posix_mq_t *queue = mqdes->m_queue;
    if (len > queue->m_msgsize)
    {
        return posixFail(EMSGSIZE);
    }
    while (queue->m_count >= queue->m_maxmsg)
    {
        if ((mqdes->m_flags & O_NONBLOCK) || !posixInThread())
        {
            return posixFail(EAGAIN);
        }
        {
            PDI_LOCK_RELEASE(posixLock());
            posixThreadWait(0);
        }
        if (!posixMqKnown(mqdes))
        {
            return -1;
        }
    }
    uint32_t slot = posixMqSlot(queue);
    for (uint16_t i = 0; i < queue->m_maxmsg; i++)
    {
        uint8_t *s = queue->m_slots + (uint32_t)i * slot;
        if (0 != s[0])
        {
            continue;
        }
        uint32_t seq = ++queue->m_seq;
        s[0] = 1;
        s[1] = (uint8_t)prio;
        s[2] = (uint8_t)(len >> 8);
        s[3] = (uint8_t)len;
        memcpy(s + 4, &seq, sizeof(seq));
        if (len > 0)
        {
            memcpy(s + POSIX_MQ_SLOT_HEADER, msg, len);
        }
        queue->m_count++;
        break;
    }
    return 0;
}

/**
 * @brief Receives the oldest message of the highest priority.
 * @param mqdes A descriptor open for reading.
 * @param msg Destination, at least the queue's message size.
 * @param len Capacity of msg in bytes.
 * @param prio Set to the message's priority when not null.
 * @return The message's length, or -1 with pdi_errno set; EAGAIN when empty and
 *         the caller cannot wait, EMSGSIZE for a buffer below the message size.
 */
int32_t pdi_mq_receive(pdi_mqd_t mqdes, char *msg, size_t len, unsigned *prio)
{
    PDI_LOCK_GUARD(posixLock());
    if (!posixMqKnown(mqdes))
    {
        return -1;
    }
    if (O_WRONLY == (mqdes->m_flags & O_ACCMODE))
    {
        return posixFail(EBADF);
    }
    posix_mq_t *queue = mqdes->m_queue;
    if (nullptr == msg || len < queue->m_msgsize)
    {
        return posixFail(EMSGSIZE);
    }
    while (0 == queue->m_count)
    {
        if ((mqdes->m_flags & O_NONBLOCK) || !posixInThread())
        {
            return posixFail(EAGAIN);
        }
        {
            PDI_LOCK_RELEASE(posixLock());
            posixThreadWait(0);
        }
        if (!posixMqKnown(mqdes))
        {
            return -1;
        }
    }
    uint32_t slot = posixMqSlot(queue);
    uint8_t *best = nullptr;
    uint32_t bestseq = 0;
    for (uint16_t i = 0; i < queue->m_maxmsg; i++)
    {
        uint8_t *s = queue->m_slots + (uint32_t)i * slot;
        if (0 == s[0])
        {
            continue;
        }
        uint32_t seq = 0;
        memcpy(&seq, s + 4, sizeof(seq));
        if (nullptr == best || s[1] > best[1] || (s[1] == best[1] && seq < bestseq))
        {
            best = s;
            bestseq = seq;
        }
    }
    uint16_t got = (uint16_t)((best[2] << 8) | best[3]);
    if (got > 0)
    {
        memcpy(msg, best + POSIX_MQ_SLOT_HEADER, got);
    }
    if (nullptr != prio)
    {
        *prio = best[1];
    }
    best[0] = 0;
    queue->m_count--;
    return got;
}

/**
 * @brief A queue's size, its descriptor's flags and how many messages it holds.
 * @param mqdes The descriptor.
 * @param attr Set to the attributes.
 * @return 0, or -1 with pdi_errno set.
 */
int pdi_mq_getattr(pdi_mqd_t mqdes, struct pdi_mq_attr *attr)
{
    PDI_LOCK_GUARD(posixLock());
    if (!posixMqKnown(mqdes))
    {
        return -1;
    }
    if (nullptr == attr)
    {
        return posixFail(EINVAL);
    }
    attr->mq_flags = mqdes->m_flags & O_NONBLOCK;
    attr->mq_maxmsg = mqdes->m_queue->m_maxmsg;
    attr->mq_msgsize = mqdes->m_queue->m_msgsize;
    attr->mq_curmsgs = mqdes->m_queue->m_count;
    return 0;
}

/**
 * @brief Closes every queue descriptor a record holds, as its owner is gone.
 * @param ctx The record.
 */
void posixMqRelease(posix_ctx_t *ctx)
{
    PDI_LOCK_GUARD(posixLock());
    posix_mqd_t *d = s_mqds;
    while (nullptr != d)
    {
        posix_mqd_t *next = d->m_next;
        if (d->m_owner == ctx)
        {
            posixMqDrop(d);
        }
        d = next;
    }
}

#endif
