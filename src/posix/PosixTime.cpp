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

#include "pdi_time.h"

#ifdef ENABLE_POSIX_API

#include "PosixContext.h"
#include <interface/pdi.h>
#include <service_provider/time/TimeServiceProvider.h>
#include <utility/DataTypeConversions.h>

/**
 * @brief The wall clock in seconds since the Unix epoch.
 * @param t Also set to the time when not null.
 * @return The time, or -1 with EAGAIN while the clock is not yet set.
 */
pdi_time_t pdi_time(pdi_time_t *t)
{
    if (!__time_service.isTimeValid())
    {
        return (pdi_time_t)posixFail(EAGAIN);
    }
    pdi_time_t now = (pdi_time_t)__time_service.now().m_epoch;
    if (nullptr != t)
    {
        *t = now;
    }
    return now;
}

/**
 * @brief The time of a clock.
 * @param clock PDI_CLOCK_REALTIME or PDI_CLOCK_MONOTONIC.
 * @param tp Set to the time.
 * @return 0, or -1 with pdi_errno set; EAGAIN for the wall clock while it is
 *         not yet set.
 */
int pdi_clock_gettime(pdi_clockid_t clock, struct pdi_timespec *tp)
{
    if (nullptr == tp)
    {
        return posixFail(EINVAL);
    }
    if (PDI_CLOCK_MONOTONIC == clock)
    {
        uint64_t us = __i_dvc_ctrl.micros_now();
        tp->tv_sec = (int64_t)(us / 1000000u);
        tp->tv_nsec = (int32_t)((us % 1000000u) * 1000u);
        return 0;
    }
    if (PDI_CLOCK_REALTIME != clock)
    {
        return posixFail(EINVAL);
    }
    if (!__time_service.isTimeValid())
    {
        return posixFail(EAGAIN);
    }
    tp->tv_sec = (int64_t)__time_service.now().m_epoch;
    tp->tv_nsec = 0;
    return 0;
}

/**
 * @brief The day of the year a calendar date falls on, 0 for the 1st of January.
 * @param year The year.
 * @param month 1 to 12.
 * @param day 1 to 31.
 * @return The day of the year.
 */
static int posixYearDay(int year, int month, int day)
{
    bool leap = (0 == year % 4 && 0 != year % 100) || 0 == year % 400;
    int yday = day - 1;
    for (int m = 1; m < month; m++)
    {
        yday += (2 == m) ? (leap ? 29 : 28) : 30 + ((m + (m >> 3)) & 1);
    }
    return yday;
}

/**
 * @brief The calendar fields of a time, in UTC.
 * @param t The time.
 * @param out Filled with the fields.
 * @return out, or nullptr with pdi_errno set; EOVERFLOW for a time before 1970
 *         or past what the framework's clock holds.
 */
struct pdi_tm *pdi_gmtime_r(const pdi_time_t *t, struct pdi_tm *out)
{
    if (nullptr == t || nullptr == out)
    {
        posixFail(EINVAL);
        return nullptr;
    }
    if (*t < 0 || *t > (pdi_time_t)UINT32_MAX)
    {
        posixFail(EOVERFLOW);
        return nullptr;
    }
    datetime_t when;
    EpochToDateTime((uint32_t)*t, when);
    out->tm_sec = when.m_second;
    out->tm_min = when.m_minute;
    out->tm_hour = when.m_hour;
    out->tm_mday = when.m_day;
    out->tm_mon = when.m_month - 1;
    out->tm_year = when.m_year - 1900;
    out->tm_wday = when.m_weekday;
    out->tm_yday = posixYearDay(when.m_year, when.m_month, when.m_day);
    out->tm_isdst = 0;
    return out;
}

/**
 * @brief The time the calendar fields name, in UTC. The fields are taken as
 *        given and must be in their ranges.
 * @param tm The fields.
 * @return The time, or -1 with pdi_errno set.
 */
pdi_time_t pdi_timegm(struct pdi_tm *tm)
{
    if (nullptr == tm)
    {
        return (pdi_time_t)posixFail(EINVAL);
    }
    if (tm->tm_mon < 0 || tm->tm_mon > 11 || tm->tm_mday < 1 || tm->tm_mday > 31 ||
        tm->tm_hour < 0 || tm->tm_hour > 23 || tm->tm_min < 0 || tm->tm_min > 59 ||
        tm->tm_sec < 0 || tm->tm_sec > 59 || tm->tm_year < 70 || tm->tm_year + 1900 > UINT16_MAX)
    {
        return (pdi_time_t)posixFail(EINVAL);
    }

    datetime_t when;
    when.m_year = (uint16_t)(tm->tm_year + 1900);
    when.m_month = (uint8_t)(tm->tm_mon + 1);
    when.m_day = (uint8_t)tm->tm_mday;
    when.m_hour = (uint8_t)tm->tm_hour;
    when.m_minute = (uint8_t)tm->tm_min;
    when.m_second = (uint8_t)tm->tm_sec;
    uint32_t epoch = DateTimeToEpoch(when);

    datetime_t back;
    EpochToDateTime(epoch, back);
    if (back.m_year != when.m_year || back.m_month != when.m_month || back.m_day != when.m_day)
    {
        return (pdi_time_t)posixFail((when.m_year >= POSIX_EPOCH_LAST_YEAR) ? EOVERFLOW : EINVAL);
    }
    tm->tm_wday = back.m_weekday;
    tm->tm_yday = posixYearDay(back.m_year, back.m_month, back.m_day);
    return (pdi_time_t)epoch;
}

/**
 * @brief Pauses the caller: a thread sleeps, giving the loop its turn; the loop
 *        never waits, so from it the call answers at once.
 * @param req How long.
 * @param rem Set to the time not slept when not null.
 * @return 0 when slept or for a pause of nothing, else -1 with EAGAIN and all of
 *         it in rem.
 */
int pdi_nanosleep(const struct pdi_timespec *req, struct pdi_timespec *rem)
{
    if (nullptr == req || req->tv_sec < 0 || req->tv_nsec < 0 || req->tv_nsec >= 1000000000)
    {
        return posixFail(EINVAL);
    }
    if (0 == req->tv_sec && 0 == req->tv_nsec)
    {
        return 0;
    }
    if (posixInThread())
    {
        uint64_t want = (uint64_t)req->tv_sec * 1000000u + (uint64_t)((req->tv_nsec + 999) / 1000);
        uint64_t start = __i_dvc_ctrl.micros_now();
        uint64_t slept = 0;
        while (slept < want)
        {
            uint64_t ms = (want - slept + 999) / 1000;
            posixThreadWait((ms > UINT32_MAX) ? UINT32_MAX : (uint32_t)ms);
            slept = __i_dvc_ctrl.micros_now() - start;
        }
        if (nullptr != rem)
        {
            rem->tv_sec = 0;
            rem->tv_nsec = 0;
        }
        return 0;
    }
    if (nullptr != rem)
    {
        *rem = *req;
    }
    return posixFail(EAGAIN);
}

#endif
