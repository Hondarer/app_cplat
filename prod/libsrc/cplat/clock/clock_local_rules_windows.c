/**
 *******************************************************************************
 *  @file           clock_local_rules_windows.c
 *  @brief          Win32 の dynamic timezone snapshot からローカル日時を解決します。
 *
 *  年別規則: see: https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-gettimezoneinformationforyear
 *  UTC からの変換: see: https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/error_internal.h>
    #include <cplat/base/windows_sdk.h>
    #include <limits.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>

    #include "clock_time_internal.h"

    #define CLOCK_WINDOWS_MAX_OFFSETS     (8U)
    #define CLOCK_WINDOWS_RULE_YEAR_COUNT (3U)

typedef struct clock_windows_year_rule
{
    int year;
    TIME_ZONE_INFORMATION information;
} clock_windows_year_rule;

typedef struct clock_windows_zone_snapshot
{
    DYNAMIC_TIME_ZONE_INFORMATION zone;
    clock_windows_year_rule rules[CLOCK_WINDOWS_RULE_YEAR_COUNT];
    size_t rule_count;
} clock_windows_zone_snapshot;

typedef struct clock_windows_candidate
{
    int64_t seconds;
    int32_t offset;
    int is_dst;
} clock_windows_candidate;

static int clock_windows_get_year_rule(DYNAMIC_TIME_ZONE_INFORMATION *zone, int year,
                                       TIME_ZONE_INFORMATION *information_out);
static int clock_windows_init_zone_snapshot(clock_windows_zone_snapshot *snapshot_out);
static int clock_windows_add_year_rules(clock_windows_zone_snapshot *snapshot, int year);
static int clock_windows_offsets(const TIME_ZONE_INFORMATION *information, int32_t *standard_out,
                                 int32_t *daylight_out);
static int clock_windows_add_offset(int32_t offset, int32_t *offsets, size_t *count);
static int clock_windows_collect_offsets(const clock_windows_zone_snapshot *snapshot, int32_t *offsets_out,
                                         size_t *count_out);
static int clock_windows_civil_seconds(int year, int month, int day, int hour, int minute, int second,
                                       int64_t *seconds_out);
static int clock_windows_system_time_from_seconds(int64_t seconds, SYSTEMTIME *system_time_out);
static int clock_windows_system_time_to_fields(const SYSTEMTIME *system_time, int *year_out, int *month_out,
                                               int *day_out, int *hour_out, int *minute_out, int *second_out);
static int clock_windows_local_for_utc(const DYNAMIC_TIME_ZONE_INFORMATION *zone, int64_t utc_seconds,
                                       SYSTEMTIME *local_out);
static int clock_windows_get_offset_and_dst(const clock_windows_zone_snapshot *snapshot, int year, int32_t offset,
                                            int *is_dst_out);
static int clock_windows_safe_add(int64_t left, int64_t right, int64_t *sum_out);
static int clock_windows_same_civil(const SYSTEMTIME *value, int year, int month, int day, int hour, int minute,
                                    int second);

int cplat_internal_clock_local_resolve(const int year, const int month, const int day, const int hour, const int minute,
                                       const int second, const int64_t nanosecond, const int has_utc,
                                       const int64_t known_utc_seconds,
                                       const cplat_local_time_ambiguous ambiguous_request,
                                       cplat_internal_clock_local_resolution *resolution_out)
{
    clock_windows_zone_snapshot snapshot;
    SYSTEMTIME local_system_time;
    int resolved_year = year;
    int resolved_month = month;
    int resolved_day = day;
    int resolved_hour = hour;
    int resolved_minute = minute;
    int resolved_second = second;
    int32_t offsets[CLOCK_WINDOWS_MAX_OFFSETS];
    size_t offset_count = 0U;
    clock_windows_candidate candidates[3];
    size_t candidate_count = 0U;
    int64_t civil_seconds;
    int ret;
    size_t i;
    cplat_internal_clock_local_resolution result;

    if (resolution_out == NULL || nanosecond < 0 || nanosecond >= CLOCK_TIME_NANOSECONDS_PER_SECOND ||
        !cplat_internal_clock_local_ambiguous_is_valid(ambiguous_request) ||
        (has_utc == 0 && (year < 1970 || year > 9999 || month < 1 || month > 12 || day < 1 || hour < 0 || hour > 23 ||
                          minute < 0 || minute > 59 || second < 0 || second > 59)))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = clock_windows_init_zone_snapshot(&snapshot);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (has_utc != 0)
    {
        int utc_year;
        int utc_month;
        int utc_day;
        int utc_hour;
        int utc_minute;
        int utc_second;
        ret = cplat_internal_clock_civil_from_seconds(known_utc_seconds, &utc_year, &utc_month, &utc_day, &utc_hour,
                                                      &utc_minute, &utc_second);
        if (ret != CPLAT_OK || utc_year < 1968 || utc_year > 10000)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
    }

    if (has_utc != 0)
    {
        ret = clock_windows_local_for_utc(&snapshot.zone, known_utc_seconds, &local_system_time);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = clock_windows_system_time_to_fields(&local_system_time, &resolved_year, &resolved_month, &resolved_day,
                                                  &resolved_hour, &resolved_minute, &resolved_second);
        if (ret != CPLAT_OK || resolved_year < 1970 || resolved_year > 9999)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }

        if (month != 0 && !clock_windows_same_civil(&local_system_time, year, month, day, hour, minute, second))
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }
    }
    else
    {
        int days;
        ret = cplat_internal_clock_days_in_month(year, month, &days);
        if (ret != CPLAT_OK || day > days)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }
    }

    ret = clock_windows_add_year_rules(&snapshot, resolved_year);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = clock_windows_civil_seconds(resolved_year, resolved_month, resolved_day, resolved_hour, resolved_minute,
                                      resolved_second, &civil_seconds);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = clock_windows_collect_offsets(&snapshot, offsets, &offset_count);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    for (i = 0U; i < offset_count; i++)
    {
        int64_t candidate_utc;
        SYSTEMTIME candidate_local;
        int is_dst;
        size_t j;
        int duplicate = 0;

        if (clock_windows_safe_add(civil_seconds, -(int64_t)offsets[i], &candidate_utc) != CPLAT_OK)
        {
            continue;
        }

        ret = clock_windows_local_for_utc(&snapshot.zone, candidate_utc, &candidate_local);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        if (!clock_windows_same_civil(&candidate_local, resolved_year, resolved_month, resolved_day, resolved_hour,
                                      resolved_minute, resolved_second))
        {
            continue;
        }

        ret = clock_windows_get_offset_and_dst(&snapshot, resolved_year, offsets[i], &is_dst);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        for (j = 0U; j < candidate_count; j++)
        {
            if (candidates[j].seconds == candidate_utc)
            {
                duplicate = 1;
                break;
            }
        }

        if (duplicate != 0)
        {
            continue;
        }

        if (candidate_count >= 3U)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        candidates[candidate_count].seconds = candidate_utc;
        candidates[candidate_count].offset = offsets[i];
        candidates[candidate_count].is_dst = is_dst;
        candidate_count++;
    }

    if (candidate_count == 0U)
    {
        return has_utc != 0 ? CPLAT_ERR_UNSUPPORTED : CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (candidate_count > 2U)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (candidate_count == 2U && candidates[0].seconds > candidates[1].seconds)
    {
        clock_windows_candidate temporary = candidates[0];
        candidates[0] = candidates[1];
        candidates[1] = temporary;
    }

    if (has_utc != 0)
    {
        for (i = 0U; i < candidate_count; i++)
        {
            if (candidates[i].seconds == known_utc_seconds)
            {
                break;
            }
        }

        if (i == candidate_count)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }
    }
    else
    {
        i = candidate_count == 2U ? (size_t)ambiguous_request : 0U;
    }

    result.utc_seconds = candidates[i].seconds;
    result.utc_offset_seconds = candidates[i].offset;
    result.year = resolved_year;
    result.month = (uint8_t)resolved_month;
    result.day = (uint8_t)resolved_day;
    result.hour = (uint8_t)resolved_hour;
    result.minute = (uint8_t)resolved_minute;
    result.second = (uint8_t)resolved_second;
    result.is_dst = (int8_t)candidates[i].is_dst;
    result.ambiguous =
        candidate_count == 2U && i == 1U ? CPLAT_LOCAL_TIME_AMBIGUOUS_LATER : CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER;
    (void)memset(result.padding, 0, sizeof(result.padding));
    *resolution_out = result;

    return CPLAT_OK;
}

static int clock_windows_get_year_rule(DYNAMIC_TIME_ZONE_INFORMATION *zone, const int year,
                                       TIME_ZONE_INFORMATION *information_out)
{
    if (year < 1 || year > 9999)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (GetTimeZoneInformationForYear((USHORT)year, zone, information_out) == FALSE)
    {
        return cplat_internal_error_report_windows_error(NULL, GetLastError());
    }

    return CPLAT_OK;
}

static int clock_windows_init_zone_snapshot(clock_windows_zone_snapshot *snapshot_out)
{
    (void)memset(snapshot_out, 0, sizeof(*snapshot_out));

    if (GetDynamicTimeZoneInformation(&snapshot_out->zone) == TIME_ZONE_ID_INVALID)
    {
        return cplat_internal_error_report_windows_error(NULL, GetLastError());
    }

    return CPLAT_OK;
}

static int clock_windows_add_year_rules(clock_windows_zone_snapshot *snapshot, const int year)
{
    TIME_ZONE_INFORMATION information;
    int adjacent_year;
    int ret;

    for (adjacent_year = year - 1; adjacent_year <= year + 1; adjacent_year++)
    {
        if (adjacent_year < 1 || adjacent_year > 9999)
        {
            continue;
        }

        ret = clock_windows_get_year_rule(&snapshot->zone, adjacent_year, &information);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        if (snapshot->zone.DynamicDaylightTimeDisabled != FALSE || information.DaylightDate.wMonth == 0U ||
            information.StandardDate.wMonth == 0U)
        {
            information.DaylightBias = information.StandardBias;
            (void)memset(&information.DaylightDate, 0, sizeof(information.DaylightDate));
            (void)memset(&information.StandardDate, 0, sizeof(information.StandardDate));
        }

        snapshot->rules[snapshot->rule_count].year = adjacent_year;
        snapshot->rules[snapshot->rule_count].information = information;
        snapshot->rule_count++;
    }

    return snapshot->rule_count != 0U ? CPLAT_OK : CPLAT_ERR_UNSUPPORTED;
}

static int clock_windows_offsets(const TIME_ZONE_INFORMATION *information, int32_t *standard_out, int32_t *daylight_out)
{
    int64_t standard = -((int64_t)information->Bias + information->StandardBias) * INT64_C(60);
    int64_t daylight = -((int64_t)information->Bias + information->DaylightBias) * INT64_C(60);
    if (standard < INT32_MIN || standard > INT32_MAX || daylight < INT32_MIN || daylight > INT32_MAX)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    *standard_out = (int32_t)standard;
    *daylight_out = (int32_t)daylight;

    return CPLAT_OK;
}

static int clock_windows_add_offset(const int32_t offset, int32_t *offsets, size_t *count)
{
    size_t i;

    for (i = 0U; i < *count; i++)
    {
        if (offsets[i] == offset)
        {
            return CPLAT_OK;
        }
    }

    if (*count >= CLOCK_WINDOWS_MAX_OFFSETS)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    offsets[*count] = offset;
    *count += 1U;

    return CPLAT_OK;
}

static int clock_windows_collect_offsets(const clock_windows_zone_snapshot *snapshot, int32_t *offsets_out,
                                         size_t *count_out)
{
    size_t count = 0U;
    size_t i;
    int ret;

    for (i = 0U; i < snapshot->rule_count; i++)
    {
        int32_t standard;
        int32_t daylight;
        ret = clock_windows_offsets(&snapshot->rules[i].information, &standard, &daylight);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = clock_windows_add_offset(standard, offsets_out, &count);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = clock_windows_add_offset(daylight, offsets_out, &count);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    *count_out = count;

    return CPLAT_OK;
}

static int clock_windows_civil_seconds(const int year, const int month, const int day, const int hour, const int minute,
                                       const int second, int64_t *seconds_out)
{
    int64_t days;
    int ret = cplat_internal_clock_days_from_civil(year, month, day, &days);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    *seconds_out = days * INT64_C(86400) + (int64_t)hour * INT64_C(3600) + (int64_t)minute * INT64_C(60) + second;

    return CPLAT_OK;
}

static int clock_windows_system_time_from_seconds(const int64_t seconds, SYSTEMTIME *system_time_out)
{
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int ret = cplat_internal_clock_civil_from_seconds(seconds, &year, &month, &day, &hour, &minute, &second);
    if (ret != CPLAT_OK || year < 1 || year > 10000)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    (void)memset(system_time_out, 0, sizeof(*system_time_out));
    system_time_out->wYear = (WORD)year;
    system_time_out->wMonth = (WORD)month;
    system_time_out->wDay = (WORD)day;
    system_time_out->wHour = (WORD)hour;
    system_time_out->wMinute = (WORD)minute;
    system_time_out->wSecond = (WORD)second;
    system_time_out->wMilliseconds = 0U;

    return CPLAT_OK;
}

static int clock_windows_system_time_to_fields(const SYSTEMTIME *system_time, int *year_out, int *month_out,
                                               int *day_out, int *hour_out, int *minute_out, int *second_out)
{
    if (system_time->wYear < 1U || system_time->wYear > 10000U || system_time->wMonth < 1U ||
        system_time->wMonth > 12U || system_time->wDay < 1U || system_time->wDay > 31U || system_time->wHour > 23U ||
        system_time->wMinute > 59U || system_time->wSecond > 59U)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    *year_out = (int)system_time->wYear;
    *month_out = (int)system_time->wMonth;
    *day_out = (int)system_time->wDay;
    *hour_out = (int)system_time->wHour;
    *minute_out = (int)system_time->wMinute;
    *second_out = (int)system_time->wSecond;

    return CPLAT_OK;
}

static int clock_windows_local_for_utc(const DYNAMIC_TIME_ZONE_INFORMATION *zone, const int64_t utc_seconds,
                                       SYSTEMTIME *local_out)
{
    SYSTEMTIME utc;
    int ret = clock_windows_system_time_from_seconds(utc_seconds, &utc);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (SystemTimeToTzSpecificLocalTimeEx(zone, &utc, local_out) == FALSE)
    {
        return cplat_internal_error_report_windows_error(NULL, GetLastError());
    }

    return CPLAT_OK;
}

static int clock_windows_get_offset_and_dst(const clock_windows_zone_snapshot *snapshot, const int year,
                                            const int32_t offset, int *is_dst_out)
{
    const TIME_ZONE_INFORMATION *information = NULL;
    int32_t standard;
    int32_t daylight;
    size_t i;

    for (i = 0U; i < snapshot->rule_count; i++)
    {
        if (snapshot->rules[i].year == year)
        {
            information = &snapshot->rules[i].information;
            break;
        }
    }

    if (information == NULL)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    {
        int ret = clock_windows_offsets(information, &standard, &daylight);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    if (daylight != standard && offset == daylight)
    {
        *is_dst_out = 1;
        return CPLAT_OK;
    }

    if (offset == standard)
    {
        *is_dst_out = 0;
        return CPLAT_OK;
    }

    return CPLAT_ERR_UNSUPPORTED;
}

static int clock_windows_safe_add(const int64_t left, const int64_t right, int64_t *sum_out)
{
    if ((right > 0 && left > INT64_MAX - right) || (right < 0 && left < INT64_MIN - right))
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    *sum_out = left + right;

    return CPLAT_OK;
}

static int clock_windows_same_civil(const SYSTEMTIME *value, const int year, const int month, const int day,
                                    const int hour, const int minute, const int second)
{
    return (int)value->wYear == year && (int)value->wMonth == month && (int)value->wDay == day &&
           (int)value->wHour == hour && (int)value->wMinute == minute && (int)value->wSecond == second;
}

#endif /* PLATFORM_WINDOWS */
