/****************************** POSIX semaphores *****************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

Unnamed counting semaphores. The count lives in the semaphore itself, so one
needs no heap. A wait inside a thread gives the loop its turn until the count
rises; a wait from the loop answers EAGAIN, as the loop never waits.

Author          : Suraj I.
created Date    : 8th Dec 2026
******************************************************************************/

#ifndef _PDI_SEMAPHORE_H_
#define _PDI_SEMAPHORE_H_

#include "pdi_time.h"

#ifdef ENABLE_POSIX_API

#define PDI_SEM_VALUE_MAX 0x7FFF        /* the highest count a semaphore holds */

typedef struct {
    int32_t value;
    uint32_t magic;
} pdi_sem_t;

/**
 * @brief Readies a semaphore with a count.
 * @param sem The semaphore.
 * @param pshared Accepted; every caller of the layer shares memory.
 * @param value The count, at most PDI_SEM_VALUE_MAX.
 * @return 0, or -1 with pdi_errno set; EINVAL for a count too high.
 */
int pdi_sem_init(pdi_sem_t *sem, int pshared, uint32_t value);

/**
 * @brief Lets go of a semaphore.
 * @param sem The semaphore.
 * @return 0, or -1 with EINVAL for one not readied.
 */
int pdi_sem_destroy(pdi_sem_t *sem);

/**
 * @brief Takes one from the count, waiting in a thread while it is 0.
 * @param sem The semaphore.
 * @return 0, or -1 with pdi_errno set; EAGAIN from the loop while it is 0.
 */
int pdi_sem_wait(pdi_sem_t *sem);

/**
 * @brief Takes one from the count when it is above 0.
 * @param sem The semaphore.
 * @return 0, or -1 with EAGAIN while it is 0.
 */
int pdi_sem_trywait(pdi_sem_t *sem);

/**
 * @brief As pdi_sem_wait, until a wall clock time.
 * @param sem The semaphore.
 * @param abstime The wall clock time to stop waiting at.
 * @return 0, or -1 with pdi_errno set; ETIMEDOUT when the time came first.
 */
int pdi_sem_timedwait(pdi_sem_t *sem, const struct pdi_timespec *abstime);

/**
 * @brief Adds one to the count, letting a waiting thread go on.
 * @param sem The semaphore.
 * @return 0, or -1 with pdi_errno set; EOVERFLOW at PDI_SEM_VALUE_MAX.
 */
int pdi_sem_post(pdi_sem_t *sem);

/**
 * @brief The count.
 * @param sem The semaphore.
 * @param value Set to the count.
 * @return 0, or -1 with EINVAL.
 */
int pdi_sem_getvalue(pdi_sem_t *sem, int *value);

#endif

#endif
