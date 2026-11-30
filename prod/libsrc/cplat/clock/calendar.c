/**
 *******************************************************************************
 *  @file           calendar.c
 *  @brief          先発グレゴリオ暦と Unix epoch の変換を実装します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/local_time.h>
#include <limits.h>
#include <stdint.h>

#include "clock_time_internal.h"

static int clock_calendar_is_leap_year_value(const int year);
static int clock_calendar_days_in_month_value(const int year, const int month);
static int64_t clock_calendar_floor_divide(const int64_t value, const int64_t divisor);

static int clock_calendar_is_leap_year_value(const int year)
{
    return (year % 4 == 0) && ((year % 100 != 0) || (year % 400 == 0));
}

static int clock_calendar_days_in_month_value(const int year, const int month)
{
    static const int days_per_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (month < 1 || month > 12)
    {
        return 0;
    }
    if (month == 2 && clock_calendar_is_leap_year_value(year))
    {
        return 29;
    }
    return days_per_month[month - 1];
}

static int64_t clock_calendar_floor_divide(const int64_t value, const int64_t divisor)
{
    int64_t quotient = value / divisor;
    const int64_t remainder = value % divisor;

    if (remainder < 0)
    {
        quotient -= INT64_C(1);
    }
    return quotient;
}

int cplat_internal_clock_is_leap_year(const int year, bool *leap_out)
{
    if (leap_out == NULL || year < 1 || year > 10000)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    *leap_out = clock_calendar_is_leap_year_value(year) != 0;
    return CPLAT_OK;
}

int cplat_internal_clock_days_in_month(const int year, const int month, int *days_out)
{
    int days;

    if (days_out == NULL || year < 1 || year > 10000 || month < 1 || month > 12)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    days = clock_calendar_days_in_month_value(year, month);
    *days_out = days;
    return CPLAT_OK;
}

int cplat_internal_clock_days_from_civil(const int year, const int month, const int day, int64_t *days_out)
{
    int64_t adjusted_year;
    int64_t era;
    int64_t year_of_era;
    int64_t day_of_year;
    int64_t day_of_era;
    int64_t days;

    if (days_out == NULL || year < 1 || year > 10000 || month < 1 || month > 12 || day < 1 ||
        day > clock_calendar_days_in_month_value(year, month))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    adjusted_year = (int64_t)year - (month <= 2 ? INT64_C(1) : INT64_C(0));
    era = clock_calendar_floor_divide(adjusted_year, INT64_C(400));
    year_of_era = adjusted_year - era * INT64_C(400);
    day_of_year = (INT64_C(153) * (month + (month > 2 ? -3 : 9)) + INT64_C(2)) / INT64_C(5) + day - 1;
    day_of_era = year_of_era * INT64_C(365) + year_of_era / INT64_C(4) - year_of_era / INT64_C(100) +
                 day_of_year;
    days = era * INT64_C(146097) + day_of_era - INT64_C(719468);
    *days_out = days;
    return CPLAT_OK;
}

int cplat_internal_clock_civil_from_seconds(const int64_t seconds, int *year_out, int *month_out, int *day_out,
                                            int *hour_out, int *minute_out, int *second_out)
{
    int64_t days = seconds / INT64_C(86400);
    int64_t remainder = seconds % INT64_C(86400);
    int64_t z;
    int64_t era;
    int64_t day_of_era;
    int64_t year_of_era;
    int64_t year;
    int64_t day_of_year;
    int64_t month_parameter;
    int64_t month;
    int64_t day;
    int64_t hour;
    int64_t minute;
    int64_t second;
    int result_year;
    int result_month;
    int result_day;
    int result_hour;
    int result_minute;
    int result_second;

    if (year_out == NULL || month_out == NULL || day_out == NULL || hour_out == NULL || minute_out == NULL ||
        second_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (remainder < 0)
    {
        days -= INT64_C(1);
        remainder += INT64_C(86400);
    }

    z = days + INT64_C(719468);
    era = clock_calendar_floor_divide(z, INT64_C(146097));
    day_of_era = z - era * INT64_C(146097);
    year_of_era = (day_of_era - day_of_era / INT64_C(1460) + day_of_era / INT64_C(36524) -
                   day_of_era / INT64_C(146096)) /
                  INT64_C(365);
    year = year_of_era + era * INT64_C(400);
    day_of_year = day_of_era -
                  (INT64_C(365) * year_of_era + year_of_era / INT64_C(4) - year_of_era / INT64_C(100));
    month_parameter = (INT64_C(5) * day_of_year + INT64_C(2)) / INT64_C(153);
    day = day_of_year - (INT64_C(153) * month_parameter + INT64_C(2)) / INT64_C(5) + INT64_C(1);
    month = month_parameter + (month_parameter < 10 ? INT64_C(3) : INT64_C(-9));
    year += month <= 2 ? INT64_C(1) : INT64_C(0);
    hour = remainder / INT64_C(3600);
    minute = (remainder % INT64_C(3600)) / INT64_C(60);
    second = remainder % INT64_C(60);

    if (year < INT_MIN || year > INT_MAX)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }
    result_year = (int)year;
    result_month = (int)month;
    result_day = (int)day;
    result_hour = (int)hour;
    result_minute = (int)minute;
    result_second = (int)second;

    *year_out = result_year;
    *month_out = result_month;
    *day_out = result_day;
    *hour_out = result_hour;
    *minute_out = result_minute;
    *second_out = result_second;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_calendar_days_in_month(const int year, const int month, int *days_out)
{
    int days;

    if (days_out == NULL || year < 1970 || year > 9999 || month < 1 || month > 12)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    days = clock_calendar_days_in_month_value(year, month);
    *days_out = days;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_calendar_is_leap_year(const int year, bool *leap_out)
{
    bool leap;

    if (leap_out == NULL || year < 1970 || year > 9999)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    leap = clock_calendar_is_leap_year_value(year) != 0;
    *leap_out = leap;
    return CPLAT_OK;
}
