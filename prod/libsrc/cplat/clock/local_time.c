/**
 *******************************************************************************
 *  @file           local_time.c
 *  @brief          ローカル日時のキャッシュ、暦演算および整形を実装します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/local_time.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "clock_time_internal.h"

static_assert(sizeof(cplat_local_time) == 32, "cplat: local time must be 32 bytes");
static_assert(_Alignof(cplat_local_time) == 8, "cplat: local time must be 8-byte aligned");
static_assert(offsetof(cplat_local_time, utc) == 0, "cplat: local time UTC offset mismatch");
static_assert(offsetof(cplat_local_time, utc_offset_seconds) == 16, "cplat: local time UTC offset seconds mismatch");
static_assert(offsetof(cplat_local_time, year) == 20, "cplat: local time year offset mismatch");
static_assert(offsetof(cplat_local_time, month) == 22, "cplat: local time month offset mismatch");
static_assert(offsetof(cplat_local_time, day) == 23, "cplat: local time day offset mismatch");
static_assert(offsetof(cplat_local_time, hour) == 24, "cplat: local time hour offset mismatch");
static_assert(offsetof(cplat_local_time, minute) == 25, "cplat: local time minute offset mismatch");
static_assert(offsetof(cplat_local_time, second) == 26, "cplat: local time second offset mismatch");
static_assert(offsetof(cplat_local_time, weekday) == 27, "cplat: local time weekday offset mismatch");
static_assert(offsetof(cplat_local_time, is_dst) == 28, "cplat: local time DST offset mismatch");
static_assert(offsetof(cplat_local_time, ambiguous) == 29, "cplat: local time ambiguity offset mismatch");
static_assert(offsetof(cplat_local_time, state) == 30, "cplat: local time state offset mismatch");
static_assert(offsetof(cplat_local_time, reserved) == 31, "cplat: local time reserved offset mismatch");

static int clock_local_time_is_valid(const cplat_local_time *value);
static int clock_local_time_resolve(cplat_local_time *value);
static int clock_local_time_days_from_civil(const cplat_local_time *value, int64_t *days_out);
static int clock_local_time_get_resolved_utc(const cplat_local_time *value, cplat_utc_time *utc_out);
static void clock_local_time_write_digits(char *buffer, size_t *position, unsigned int value, unsigned int width);
static int clock_local_time_from_resolved(const cplat_internal_clock_local_resolution *resolution,
                                         const int64_t nanosecond, cplat_local_time *value_out);
static int clock_local_time_add_calendar(const cplat_local_time *value, const int operation, const int64_t amount,
                                         cplat_local_time *value_out);

static int clock_local_time_is_valid(const cplat_local_time *value)
{
    if (value == NULL || value->reserved != 0U || (value->state & 0xe0U) != 0U ||
        value->utc.tv_nsec < 0 || value->utc.tv_nsec >= CLOCK_TIME_NANOSECONDS_PER_SECOND)
    {
        return 0;
    }
    if ((value->state & CLOCK_LOCAL_STATE_CIVIL) != 0U &&
        (value->year < 1970U || value->year > 9999U || value->month < 1U || value->month > 12U || value->day < 1U ||
         value->hour > 23U || value->minute > 59U || value->second > 59U))
    {
        return 0;
    }
    if ((value->state & CLOCK_LOCAL_STATE_WEEKDAY) != 0U && value->weekday > 6U)
    {
        return 0;
    }
    if ((value->state & CLOCK_LOCAL_STATE_WEEKDAY) != 0U &&
        (value->state & CLOCK_LOCAL_STATE_CIVIL) == 0U)
    {
        return 0;
    }
    if ((value->state & CLOCK_LOCAL_STATE_AMBIGUOUS) != 0U && value->ambiguous > 1U)
    {
        return 0;
    }
    if ((value->state & CLOCK_LOCAL_STATE_AMBIGUOUS) != 0U && value->is_dst < 0)
    {
        return 0;
    }
    if (value->is_dst < -1 || value->is_dst > 1)
    {
        return 0;
    }
    if ((value->state & CLOCK_LOCAL_STATE_CIVIL) != 0U)
    {
        int days;
        if (cplat_internal_clock_days_in_month((int)value->year, (int)value->month, &days) != CPLAT_OK ||
            value->day > (uint8_t)days)
        {
            return 0;
        }
    }
    return 1;
}

static int clock_local_time_resolve(cplat_local_time *value)
{
    cplat_internal_clock_local_resolution resolution;
    cplat_local_time updated;
    int has_utc;
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int preserve_weekday;
    uint8_t prior_weekday;
    int ret;

    if (!clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    has_utc = (value->state & CLOCK_LOCAL_STATE_UTC) != 0U;
    preserve_weekday = (value->state & CLOCK_LOCAL_STATE_WEEKDAY) != 0U;
    prior_weekday = value->weekday;
    if ((value->state & CLOCK_LOCAL_STATE_CIVIL) != 0U)
    {
        year = (int)value->year;
        month = (int)value->month;
        day = (int)value->day;
        hour = (int)value->hour;
        minute = (int)value->minute;
        second = (int)value->second;
    }
    ret = cplat_internal_clock_local_resolve(year, month, day, hour, minute, second, value->utc.tv_nsec, has_utc,
                                            value->utc.tv_sec, (int)value->ambiguous, &resolution);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    ret = clock_local_time_from_resolved(&resolution, value->utc.tv_nsec, &updated);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    if (preserve_weekday != 0)
    {
        updated.weekday = prior_weekday;
        updated.state |= CLOCK_LOCAL_STATE_WEEKDAY;
    }
    *value = updated;
    return CPLAT_OK;
}

static int clock_local_time_days_from_civil(const cplat_local_time *value, int64_t *days_out)
{
    return cplat_internal_clock_days_from_civil((int)value->year, (int)value->month, (int)value->day, days_out);
}

static int clock_local_time_get_resolved_utc(const cplat_local_time *value, cplat_utc_time *utc_out)
{
    cplat_local_time copy;
    int ret;

    if (value == NULL || utc_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    copy = *value;
    if ((copy.state & CLOCK_LOCAL_STATE_UTC) == 0U)
    {
        ret = clock_local_time_resolve(&copy);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    *utc_out = copy.utc;
    return CPLAT_OK;
}

static void clock_local_time_write_digits(char *buffer, size_t *position, unsigned int value, unsigned int width)
{
    unsigned int divisor = 1U;
    unsigned int i;

    for (i = 1U; i < width; i++)
    {
        divisor *= 10U;
    }
    for (i = 0U; i < width; i++)
    {
        buffer[*position] = (char)('0' + ((value / divisor) % 10U));
        *position += 1U;
        if (divisor > 1U)
        {
            divisor /= 10U;
        }
    }
}

static int clock_local_time_from_resolved(const cplat_internal_clock_local_resolution *resolution,
                                          const int64_t nanosecond, cplat_local_time *value_out)
{
    cplat_local_time result;
    (void)memset(&result, 0, sizeof(result));
    result.utc.tv_sec = resolution->utc_seconds;
    result.utc.tv_nsec = nanosecond;
    result.utc_offset_seconds = resolution->utc_offset_seconds;
    result.year = (uint16_t)resolution->year;
    result.month = resolution->month;
    result.day = resolution->day;
    result.hour = resolution->hour;
    result.minute = resolution->minute;
    result.second = resolution->second;
    result.weekday = 0U;
    result.is_dst = resolution->is_dst;
    result.ambiguous = resolution->ambiguous;
    result.state = CLOCK_LOCAL_STATE_UTC | CLOCK_LOCAL_STATE_CIVIL | CLOCK_LOCAL_STATE_OFFSET |
                   CLOCK_LOCAL_STATE_AMBIGUOUS;
    result.reserved = 0U;
    *value_out = result;
    return CPLAT_OK;
}

static int clock_local_time_add_calendar(const cplat_local_time *value, const int operation, const int64_t amount,
                                         cplat_local_time *value_out)
{
    cplat_local_time copy;
    cplat_local_time result;
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int64_t days;
    int64_t target;
    int days_in_month;
    int ret;

    if (value == NULL || value_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (amount == 0)
    {
        *value_out = *value;
        return CPLAT_OK;
    }
    copy = *value;
    if ((copy.state & CLOCK_LOCAL_STATE_CIVIL) == 0U)
    {
        ret = clock_local_time_resolve(&copy);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    year = (int)copy.year;
    month = (int)copy.month;
    day = (int)copy.day;
    hour = (int)copy.hour;
    minute = (int)copy.minute;
    second = (int)copy.second;

    if (operation == 0)
    {
        int64_t target_seconds;
        ret = clock_local_time_days_from_civil(&copy, &days);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        if ((amount > 0 && days > INT64_MAX - amount) || (amount < 0 && days < INT64_MIN - amount))
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        target = days + amount;
        target_seconds = target * INT64_C(86400) + (int64_t)hour * INT64_C(3600) + (int64_t)minute * INT64_C(60) +
                         second;
        ret = cplat_internal_clock_civil_from_seconds(target_seconds, &year, &month, &day, &hour, &minute, &second);
        if (ret != CPLAT_OK || year < 1970 || year > 9999)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
    }
    else
    {
        int64_t month_index = (int64_t)year * INT64_C(12) + (int64_t)month - INT64_C(1);
        int64_t minimum = INT64_C(1970) * INT64_C(12);
        int64_t maximum = INT64_C(9999) * INT64_C(12) + INT64_C(11);
        if ((amount > 0 && amount > maximum - month_index) ||
            (amount < 0 && amount < minimum - month_index))
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        target = month_index + amount;
        year = (int)(target / INT64_C(12));
        month = (int)(target % INT64_C(12)) + 1;
        ret = cplat_internal_clock_days_in_month(year, month, &days_in_month);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        if (day > days_in_month)
        {
            day = days_in_month;
        }
    }
    (void)memset(&result, 0, sizeof(result));
    result.utc.tv_nsec = copy.utc.tv_nsec;
    result.year = (uint16_t)year;
    result.month = (uint8_t)month;
    result.day = (uint8_t)day;
    result.hour = (uint8_t)hour;
    result.minute = (uint8_t)minute;
    result.second = (uint8_t)second;
    result.is_dst = -1;
    result.ambiguous = copy.ambiguous;
    result.state = CLOCK_LOCAL_STATE_CIVIL;
    *value_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_from_civil(const int year, const int month, const int day, const int hour,
                                                       const int minute, const int second,
                                                       const int64_t nanosecond, cplat_local_time *value_out)
{
    return cplat_local_time_from_civil_with_ambiguous(year, month, day, hour, minute, second, nanosecond, 0,
                                                      value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_from_civil_with_ambiguous(
    const int year, const int month, const int day, const int hour, const int minute, const int second,
    const int64_t nanosecond, const int ambiguous, cplat_local_time *value_out)
{
    cplat_local_time result;
    int days;

    if (value_out == NULL || year < 1970 || year > 9999 || month < 1 || month > 12 || day < 1 || hour < 0 ||
        hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59 || nanosecond < 0 ||
        nanosecond >= CLOCK_TIME_NANOSECONDS_PER_SECOND || ambiguous < 0 || ambiguous > 1 ||
        cplat_internal_clock_days_in_month(year, month, &days) != CPLAT_OK || day > days)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    (void)memset(&result, 0, sizeof(result));
    result.utc.tv_nsec = nanosecond;
    result.year = (uint16_t)year;
    result.month = (uint8_t)month;
    result.day = (uint8_t)day;
    result.hour = (uint8_t)hour;
    result.minute = (uint8_t)minute;
    result.second = (uint8_t)second;
    result.is_dst = -1;
    result.ambiguous = (uint8_t)ambiguous;
    result.state = CLOCK_LOCAL_STATE_CIVIL;
    *value_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_from_utc(const cplat_utc_time *utc, cplat_local_time *value_out)
{
    cplat_local_time result;

    if (utc == NULL || value_out == NULL || !cplat_internal_clock_utc_is_normalized(utc))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    (void)memset(&result, 0, sizeof(result));
    result.utc = *utc;
    result.is_dst = -1;
    result.state = CLOCK_LOCAL_STATE_UTC;
    *value_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_now(cplat_local_time *value_out)
{
    cplat_utc_time utc;
    cplat_local_time result;
    int ret;

    if (value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    ret = cplat_utc_time_now(&utc);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    ret = cplat_local_time_from_utc(&utc, &result);
    if (ret == CPLAT_OK)
    {
        *value_out = result;
    }
    return ret;
}

#define CLOCK_LOCAL_CIVIL_GETTER(name, member, target_type)                                                        \
    /* Doxygen コメントは、ヘッダーに記載 */                                                                       \
    CPLAT_EXPORT int CPLAT_API name(cplat_local_time *value, target_type *value_out)                                \
    {                                                                                                               \
        cplat_local_time updated;                                                                                   \
        int ret;                                                                                                    \
        if (value == NULL || value_out == NULL || !clock_local_time_is_valid(value))                                \
        {                                                                                                           \
            return CPLAT_ERR_INVALID_ARGUMENT;                                                                      \
        }                                                                                                           \
        updated = *value;                                                                                           \
        if ((updated.state & CLOCK_LOCAL_STATE_CIVIL) == 0U)                                                        \
        {                                                                                                           \
            ret = clock_local_time_resolve(&updated);                                                               \
            if (ret != CPLAT_OK)                                                                                    \
            {                                                                                                       \
                return ret;                                                                                        \
            }                                                                                                       \
            *value = updated;                                                                                       \
        }                                                                                                           \
        *value_out = (target_type)updated.member;                                                                   \
        return CPLAT_OK;                                                                                            \
    }

CLOCK_LOCAL_CIVIL_GETTER(cplat_local_time_get_year, year, int)
CLOCK_LOCAL_CIVIL_GETTER(cplat_local_time_get_month, month, int)
CLOCK_LOCAL_CIVIL_GETTER(cplat_local_time_get_day, day, int)
CLOCK_LOCAL_CIVIL_GETTER(cplat_local_time_get_hour, hour, int)
CLOCK_LOCAL_CIVIL_GETTER(cplat_local_time_get_minute, minute, int)
CLOCK_LOCAL_CIVIL_GETTER(cplat_local_time_get_second, second, int)

#undef CLOCK_LOCAL_CIVIL_GETTER

#define CLOCK_LOCAL_RESOLVED_GETTER(name, member, target_type, state_bit)                                          \
    /* Doxygen コメントは、ヘッダーに記載 */                                                                       \
    CPLAT_EXPORT int CPLAT_API name(cplat_local_time *value, target_type *value_out)                                \
    {                                                                                                               \
        cplat_local_time updated;                                                                                   \
        int ret;                                                                                                    \
        if (value == NULL || value_out == NULL || !clock_local_time_is_valid(value))                                \
        {                                                                                                           \
            return CPLAT_ERR_INVALID_ARGUMENT;                                                                      \
        }                                                                                                           \
        updated = *value;                                                                                           \
        if ((updated.state & (state_bit)) == 0U)                                                                    \
        {                                                                                                           \
            ret = clock_local_time_resolve(&updated);                                                               \
            if (ret != CPLAT_OK)                                                                                    \
            {                                                                                                       \
                return ret;                                                                                        \
            }                                                                                                       \
            *value = updated;                                                                                       \
        }                                                                                                           \
        *value_out = (target_type)updated.member;                                                                   \
        return CPLAT_OK;                                                                                            \
    }

CLOCK_LOCAL_RESOLVED_GETTER(cplat_local_time_get_is_dst, is_dst, int, CLOCK_LOCAL_STATE_AMBIGUOUS)
CLOCK_LOCAL_RESOLVED_GETTER(cplat_local_time_get_ambiguous, ambiguous, int, CLOCK_LOCAL_STATE_AMBIGUOUS)
CLOCK_LOCAL_RESOLVED_GETTER(cplat_local_time_get_offset_seconds, utc_offset_seconds, int32_t,
                            CLOCK_LOCAL_STATE_OFFSET)

#undef CLOCK_LOCAL_RESOLVED_GETTER

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_get_weekday(cplat_local_time *value, int *weekday_out)
{
    cplat_local_time updated;
    int64_t days;
    int weekday;
    int ret;

    if (value == NULL || weekday_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    updated = *value;
    if ((updated.state & CLOCK_LOCAL_STATE_WEEKDAY) == 0U)
    {
        if ((updated.state & CLOCK_LOCAL_STATE_CIVIL) == 0U)
        {
            ret = clock_local_time_resolve(&updated);
            if (ret != CPLAT_OK)
            {
                return ret;
            }
        }
        ret = clock_local_time_days_from_civil(&updated, &days);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        weekday = (int)((days + INT64_C(4)) % INT64_C(7));
        if (weekday < 0)
        {
            weekday += 7;
        }
        updated.weekday = (uint8_t)weekday;
        updated.state |= CLOCK_LOCAL_STATE_WEEKDAY;
        *value = updated;
    }
    *weekday_out = (int)updated.weekday;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_get_nanosecond(cplat_local_time *value, int64_t *nanosecond_out)
{
    if (value == NULL || nanosecond_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    *nanosecond_out = value->utc.tv_nsec;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_get_utc(cplat_local_time *value, cplat_utc_time *utc_out)
{
    cplat_local_time updated;
    int ret;

    if (value == NULL || utc_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    updated = *value;
    if ((updated.state & CLOCK_LOCAL_STATE_UTC) == 0U)
    {
        ret = clock_local_time_resolve(&updated);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        *value = updated;
    }
    *utc_out = updated.utc;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_get_civil(cplat_local_time *value, int *year_out, int *month_out,
                                                      int *day_out, int *hour_out, int *minute_out, int *second_out,
                                                      int64_t *nanosecond_out)
{
    cplat_local_time updated;
    int ret;

    if (value == NULL || year_out == NULL || month_out == NULL || day_out == NULL || hour_out == NULL ||
        minute_out == NULL || second_out == NULL || nanosecond_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    updated = *value;
    if ((updated.state & CLOCK_LOCAL_STATE_CIVIL) == 0U)
    {
        ret = clock_local_time_resolve(&updated);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        *value = updated;
    }
    *year_out = (int)updated.year;
    *month_out = (int)updated.month;
    *day_out = (int)updated.day;
    *hour_out = (int)updated.hour;
    *minute_out = (int)updated.minute;
    *second_out = (int)updated.second;
    *nanosecond_out = updated.utc.tv_nsec;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_complete(cplat_local_time *value)
{
    cplat_local_time updated;
    int64_t days;
    int weekday;
    int ret;

    if (value == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (value->state == CLOCK_LOCAL_STATE_ALL)
    {
        return CPLAT_OK;
    }
    updated = *value;
    if ((updated.state & (CLOCK_LOCAL_STATE_UTC | CLOCK_LOCAL_STATE_CIVIL | CLOCK_LOCAL_STATE_OFFSET |
                          CLOCK_LOCAL_STATE_AMBIGUOUS)) !=
        (CLOCK_LOCAL_STATE_UTC | CLOCK_LOCAL_STATE_CIVIL | CLOCK_LOCAL_STATE_OFFSET |
         CLOCK_LOCAL_STATE_AMBIGUOUS))
    {
        ret = clock_local_time_resolve(&updated);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    if ((updated.state & CLOCK_LOCAL_STATE_WEEKDAY) == 0U)
    {
        ret = clock_local_time_days_from_civil(&updated, &days);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        weekday = (int)((days + INT64_C(4)) % INT64_C(7));
        if (weekday < 0)
        {
            weekday += 7;
        }
        updated.weekday = (uint8_t)weekday;
        updated.state |= CLOCK_LOCAL_STATE_WEEKDAY;
    }
    *value = updated;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_set_ambiguous(cplat_local_time *value, const int ambiguous)
{
    cplat_local_time updated;
    int ret;

    if (value == NULL || ambiguous < 0 || ambiguous > 1 || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    updated = *value;
    if ((updated.state & CLOCK_LOCAL_STATE_CIVIL) == 0U)
    {
        ret = clock_local_time_resolve(&updated);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    updated.ambiguous = (uint8_t)ambiguous;
    updated.state &= (uint8_t)(~(CLOCK_LOCAL_STATE_UTC | CLOCK_LOCAL_STATE_OFFSET | CLOCK_LOCAL_STATE_AMBIGUOUS) & 0xffU);
    updated.utc.tv_sec = 0;
    updated.is_dst = -1;
    ret = clock_local_time_resolve(&updated);
    if (ret == CPLAT_OK)
    {
        *value = updated;
    }
    return ret;
}

static int clock_local_time_combine_span(const cplat_local_time *value, const cplat_timespan *span,
                                         const int subtract, cplat_local_time *value_out)
{
    cplat_local_time result;
    cplat_utc_time utc;
    int ret;

    if (value == NULL || span == NULL || value_out == NULL || !clock_local_time_is_valid(value) ||
        !cplat_internal_clock_timespan_is_normalized(span) || cplat_timespan_is_infinity(*span))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (cplat_timespan_is_zero(*span))
    {
        *value_out = *value;
        return CPLAT_OK;
    }
    ret = clock_local_time_get_resolved_utc(value, &utc);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    ret = subtract != 0 ? cplat_utc_time_subtract_timespan(&utc, span, &utc)
                        : cplat_utc_time_add_timespan(&utc, span, &utc);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    ret = cplat_local_time_from_utc(&utc, &result);
    if (ret == CPLAT_OK)
    {
        *value_out = result;
    }
    return ret;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_add_timespan(const cplat_local_time *value, const cplat_timespan *span,
                                                         cplat_local_time *value_out)
{
    return clock_local_time_combine_span(value, span, 0, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_subtract_timespan(const cplat_local_time *value,
                                                              const cplat_timespan *span,
                                                              cplat_local_time *value_out)
{
    return clock_local_time_combine_span(value, span, 1, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_add_days(const cplat_local_time *value, const int64_t days,
                                                     cplat_local_time *value_out)
{
    return clock_local_time_add_calendar(value, 0, days, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_add_months(const cplat_local_time *value, const int64_t months,
                                                       cplat_local_time *value_out)
{
    return clock_local_time_add_calendar(value, 1, months, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_add_years(const cplat_local_time *value, const int64_t years,
                                                      cplat_local_time *value_out)
{
    int64_t months;
    if (years > INT64_MAX / INT64_C(12) || years < INT64_MIN / INT64_C(12))
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }
    months = years * INT64_C(12);
    return clock_local_time_add_calendar(value, 2, months, value_out);
}

static int clock_local_time_compare_values(const cplat_local_time *left, const cplat_local_time *right,
                                           cplat_utc_time *left_utc, cplat_utc_time *right_utc)
{
    int ret = clock_local_time_get_resolved_utc(left, left_utc);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    return clock_local_time_get_resolved_utc(right, right_utc);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_difference(const cplat_local_time *left, const cplat_local_time *right,
                                                       cplat_timespan *span_out)
{
    cplat_utc_time left_utc;
    cplat_utc_time right_utc;
    cplat_timespan result;
    int ret;

    if (span_out == NULL || !clock_local_time_is_valid(left) || !clock_local_time_is_valid(right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    ret = clock_local_time_compare_values(left, right, &left_utc, &right_utc);
    if (ret != CPLAT_OK)
    {
        return ret;
    }
    ret = cplat_utc_time_difference(&left_utc, &right_utc, &result);
    if (ret == CPLAT_OK)
    {
        *span_out = result;
    }
    return ret;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_compare(const cplat_local_time *left, const cplat_local_time *right,
                                                    int *order_out)
{
    cplat_utc_time left_utc;
    cplat_utc_time right_utc;
    int ret;

    if (order_out == NULL || !clock_local_time_is_valid(left) || !clock_local_time_is_valid(right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    ret = clock_local_time_compare_values(left, right, &left_utc, &right_utc);
    if (ret == CPLAT_OK)
    {
        ret = cplat_utc_time_compare(&left_utc, &right_utc, order_out);
    }
    return ret;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_equals(const cplat_local_time *left, const cplat_local_time *right,
                                                   bool *equal_out)
{
    int order;
    int ret;

    if (equal_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    ret = cplat_local_time_compare(left, right, &order);
    if (ret == CPLAT_OK)
    {
        *equal_out = order == 0;
    }
    return ret;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_get_day_of_year(cplat_local_time *value, int *day_out)
{
    cplat_local_time updated;
    int64_t first_day;
    int64_t current_day = 0;
    int ret;

    if (value == NULL || day_out == NULL || !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    updated = *value;
    if ((updated.state & CLOCK_LOCAL_STATE_CIVIL) == 0U)
    {
        ret = clock_local_time_resolve(&updated);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    ret = cplat_internal_clock_days_from_civil((int)updated.year, 1, 1, &first_day);
    if (ret == CPLAT_OK)
    {
        ret = clock_local_time_days_from_civil(&updated, &current_day);
    }
    if (ret == CPLAT_OK)
    {
        *day_out = (int)(current_day - first_day + INT64_C(1));
        *value = updated;
    }
    return ret;
}

/* Doxygen コメントは、ヘッダーに記載 */

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_local_time_format_rfc3339(cplat_local_time *value, const int fractional_digits,
                                                           char *buffer_out, const size_t buffer_size)
{
    cplat_local_time updated;
    char local_buffer[40];
    size_t position = 0U;
    size_t required;
    unsigned int offset_magnitude;
    unsigned int offset_hours;
    unsigned int offset_minutes;
    int64_t fractional_nanosecond;
    int64_t divisor;
    int offset_seconds;
    int ret;
    int i;

    if (value == NULL || buffer_out == NULL || fractional_digits < 0 || fractional_digits > 9 ||
        !clock_local_time_is_valid(value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    updated = *value;
    if ((updated.state & CLOCK_LOCAL_STATE_CIVIL) == 0U ||
        (updated.state & CLOCK_LOCAL_STATE_OFFSET) == 0U)
    {
        ret = clock_local_time_resolve(&updated);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    offset_seconds = updated.utc_offset_seconds;
    if (offset_seconds <= -86400 || offset_seconds >= 86400 || offset_seconds % 60 != 0)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }
    clock_local_time_write_digits(local_buffer, &position, (unsigned int)updated.year, 4U);
    local_buffer[position++] = '-';
    clock_local_time_write_digits(local_buffer, &position, updated.month, 2U);
    local_buffer[position++] = '-';
    clock_local_time_write_digits(local_buffer, &position, updated.day, 2U);
    local_buffer[position++] = 'T';
    clock_local_time_write_digits(local_buffer, &position, updated.hour, 2U);
    local_buffer[position++] = ':';
    clock_local_time_write_digits(local_buffer, &position, updated.minute, 2U);
    local_buffer[position++] = ':';
    clock_local_time_write_digits(local_buffer, &position, updated.second, 2U);
    if (fractional_digits > 0)
    {
        local_buffer[position++] = '.';
        fractional_nanosecond = updated.utc.tv_nsec;
        divisor = INT64_C(100000000);
        for (i = 0; i < fractional_digits; i++)
        {
            local_buffer[position++] = (char)('0' + ((fractional_nanosecond / divisor) % 10));
            fractional_nanosecond %= divisor;
            divisor /= INT64_C(10);
        }
    }
    local_buffer[position++] = offset_seconds < 0 ? '-' : '+';
    offset_magnitude = (unsigned int)(offset_seconds < 0 ? -offset_seconds : offset_seconds);
    offset_hours = offset_magnitude / 3600U;
    offset_minutes = (offset_magnitude % 3600U) / 60U;
    clock_local_time_write_digits(local_buffer, &position, offset_hours, 2U);
    local_buffer[position++] = ':';
    clock_local_time_write_digits(local_buffer, &position, offset_minutes, 2U);
    local_buffer[position] = '\0';
    required = position + 1U;
    if (buffer_size < required)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }
    (void)memcpy(buffer_out, local_buffer, required);
    *value = updated;
    return CPLAT_OK;
}
