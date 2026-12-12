/********************************** POSIX time ********************************
This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The wall clock and the time since boot, the calendar fields of a time, and
pauses. A pause asked of the loop answers EAGAIN with nothing slept, as the loop
never waits.

Author          : Suraj I.
created Date    : 7th Dec 2026
******************************************************************************/

#ifndef _PDI_TIME_H_
#define _PDI_TIME_H_

#include "pdi_errno.h"

#ifdef ENABLE_POSIX_API

#define PDI_CLOCK_REALTIME 0    /* the wall clock, seconds since the Unix epoch */
#define PDI_CLOCK_MONOTONIC 1   /* the time since boot, never set back */

typedef int64_t pdi_time_t;
typedef int pdi_clockid_t;

struct pdi_timespec {
    int64_t tv_sec;
    int32_t tv_nsec;
};

struct pdi_tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;
    int tm_year;
    int tm_wday;
    int tm_yday;
    int tm_isdst;
};

/**
 * @brief The wall clock in seconds since the Unix epoch.
 * @param t Also set to the time when not null.
 * @return The time, or -1 with EAGAIN while the clock is not yet set.
 */
pdi_time_t pdi_time(pdi_time_t *t);

/**
 * @brief The time of a clock.
 * @param clock PDI_CLOCK_REALTIME or PDI_CLOCK_MONOTONIC.
 * @param tp Set to the time.
 * @return 0, or -1 with pdi_errno set; EAGAIN for the wall clock while it is
 *         not yet set.
 */
int pdi_clock_gettime(pdi_clockid_t clock, struct pdi_timespec *tp);

/**
 * @brief The calendar fields of a time, in UTC.
 * @param t The time.
 * @param out Filled with the fields.
 * @return out, or nullptr with pdi_errno set; EOVERFLOW for a time before 1970
 *         or past what the framework's clock holds.
 */
struct pdi_tm *pdi_gmtime_r(const pdi_time_t *t, struct pdi_tm *out);

/**
 * @brief The time the calendar fields name, in UTC. The fields are taken as
 *        given and must be in their ranges.
 * @param tm The fields.
 * @return The time, or -1 with pdi_errno set.
 */
pdi_time_t pdi_timegm(struct pdi_tm *tm);

/**
 * @brief Pauses the caller: a thread sleeps, giving the loop its turn; the loop
 *        never waits, so from it the call answers at once.
 * @param req How long.
 * @param rem Set to the time not slept when not null.
 * @return 0 when slept or for a pause of nothing, else -1 with EAGAIN and all of
 *         it in rem.
 */
int pdi_nanosleep(const struct pdi_timespec *req, struct pdi_timespec *rem);

#endif

#endif
