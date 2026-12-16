/**
 *******************************************************************************
 *  @file           clock_local_rules_linux.c
 *  @brief          Linux の TZif と POSIX TZ 規則を解析します。
 *
 *  TZif と POSIX TZ の仕様に従います: see: https://man7.org/linux/man-pages/man5/tzfile.5.html
 *  TZ 環境変数の形式に従います: see: https://man7.org/linux/man-pages/man3/tzset.3.html
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>

#if defined(PLATFORM_LINUX)

    #include <cplat/crt/stdio.h>
    #include <cplat/crt/stdlib.h>
    #include <limits.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>

    #include "clock_time_internal.h"

    #define CLOCK_TZ_MAX_FILE_SIZE   (16U * 1024U * 1024U)
    #define CLOCK_TZ_MAX_TRANSITIONS (1U * 1024U * 1024U)
    #define CLOCK_TZ_MAX_NAME_SIZE   4096U
    #define CLOCK_TZ_MAX_OFFSETS     260U

    /** 設定のタイム ゾーン ディレクトリとゾーン名を連結したパスの容量 [byte] (終端 NUL を含む)。 */
    #define CLOCK_TZ_PATH_SIZE (CLOCK_TZ_MAX_NAME_SIZE * 2U)

typedef struct clock_tz_counts
{
    uint32_t isutcnt;
    uint32_t isstdcnt;
    uint32_t leapcnt;
    uint32_t timecnt;
    uint32_t typecnt;
    uint32_t charcnt;
} clock_tz_counts;

/* POSIX の TZ 規則の日付の形式。 */
typedef enum clock_tz_posix_rule_kind
{
    CLOCK_TZ_POSIX_RULE_ZERO_BASED_DAY = 0, /* n: 閏日を数える 0 起点の通日 */
    CLOCK_TZ_POSIX_RULE_JULIAN_DAY = 1,     /* Jn: 閏日を数えない 1 起点の通日 */
    CLOCK_TZ_POSIX_RULE_MONTH_WEEK_DAY = 2  /* Mm.w.d: 月、週、曜日 */
} clock_tz_posix_rule_kind;

typedef struct clock_tz_posix_rule
{
    clock_tz_posix_rule_kind kind;
    int first;
    int second;
    int third;
    int32_t seconds;
} clock_tz_posix_rule;

typedef struct clock_tz_posix
{
    int valid;
    int has_dst;
    int32_t standard_offset;
    int32_t daylight_offset;
    clock_tz_posix_rule start;
    clock_tz_posix_rule end;
} clock_tz_posix;

typedef struct clock_tz_rules
{
    const unsigned char *data;
    size_t data_size;
    const unsigned char *transitions;
    const unsigned char *transition_types;
    const unsigned char *types;
    uint32_t transition_count;
    uint32_t type_count;
    unsigned int time_width;
    int default_type;
    int has_transitions;
    clock_tz_posix tail;
    uint32_t padding;
} clock_tz_rules;

typedef struct clock_tz_candidate
{
    int64_t seconds;
    int32_t offset;
    int is_dst;
} clock_tz_candidate;

static uint32_t clock_tz_be32(const unsigned char *data);
static uint64_t clock_tz_be64(const unsigned char *data);
static int64_t clock_tz_signed_be(const unsigned char *data, unsigned int width);
static int clock_tz_read_counts(const unsigned char *header, clock_tz_counts *counts_out);
static int clock_tz_block_size(const clock_tz_counts *counts, unsigned int width, size_t *size_out);
static int clock_tz_parse_file(const unsigned char *data, size_t size, clock_tz_rules *rules_out);
static int clock_tz_read_file(const char *path, unsigned char **data_out, size_t *size_out);
static int clock_tz_get_environment(const char *name, char *buffer, size_t buffer_size, int *exists_out);
static int clock_tz_parse_name(const char **cursor_inout);
static int clock_tz_parse_hms(const char **cursor_inout, int allow_sign, int max_hour, int32_t *seconds_out);
static int clock_tz_parse_rule(const char **cursor_inout, clock_tz_posix_rule *rule_out);
static int clock_tz_parse_posix(const char *text, clock_tz_posix *posix_out);
static int clock_tz_has_posix_prefix(const char *text);
static int clock_tz_try_zone_file(const char *path, clock_tz_rules *rules_out, unsigned char **owned_data_out);
static int clock_tz_read_configured_rules(clock_tz_rules *rules_out, unsigned char **owned_data_out);
static int clock_tz_resolve_rules(clock_tz_rules *rules_out, unsigned char **owned_data_out);
static int clock_tz_is_leap_year(int year);
static int clock_tz_days_in_month(int year, int month);
static int clock_tz_weekday(int year, int month, int day);
static int clock_tz_posix_transition(const clock_tz_posix_rule *rule, const int year, const int32_t before_offset,
                                     int64_t *utc_out);
static int clock_tz_posix_type_at(const clock_tz_posix *posix, int64_t utc_seconds, int32_t *offset_out,
                                  int *is_dst_out);
static int clock_tz_type_at(const clock_tz_rules *rules, int64_t utc_seconds, int32_t *offset_out, int *is_dst_out);
static int clock_tz_add_offset(int32_t offset, int32_t *offsets, size_t *count);
static int clock_tz_collect_offsets(const clock_tz_rules *rules, int32_t *offsets_out, size_t *count_out);
static int clock_tz_civil_seconds(const int year, const int month, const int day, const int hour, const int minute,
                                  const int second, int64_t *seconds_out);
static int clock_tz_safe_add(int64_t left, int64_t right, int64_t *sum_out);
static int clock_tz_get_local_fields(int64_t utc_seconds, int32_t offset, int *year_out, int *month_out, int *day_out,
                                     int *hour_out, int *minute_out, int *second_out);
static int clock_tz_compare_civil(int year, int month, int day, int hour, int minute, int second, int other_year,
                                  int other_month, int other_day, int other_hour, int other_minute, int other_second);

int cplat_internal_clock_local_resolve(const int year, const int month, const int day, const int hour, const int minute,
                                       const int second, const int64_t nanosecond, const int has_utc,
                                       const int64_t known_utc_seconds,
                                       const cplat_local_time_ambiguous ambiguous_request,
                                       cplat_internal_clock_local_resolution *resolution_out)
{
    clock_tz_rules rules;
    unsigned char *owned_data = NULL;
    int32_t offsets[CLOCK_TZ_MAX_OFFSETS];
    size_t offset_count = 0U;
    clock_tz_candidate candidates[3];
    size_t candidate_count = 0U;
    int64_t civil_seconds = 0;
    int ret;
    size_t i;
    cplat_internal_clock_local_resolution result;

    if (resolution_out == NULL || nanosecond < 0 || nanosecond >= CLOCK_TIME_NANOSECONDS_PER_SECOND ||
        !cplat_internal_clock_local_ambiguous_is_valid(ambiguous_request) ||
        (has_utc == 0 &&
         (year < 1970 || year > 9999 || month < 1 || month > 12 || day < 1 || hour < 0 || hour > 23 || minute < 0 ||
          minute > 59 || second < 0 || second > 59 || day > clock_tz_days_in_month(year, month))))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (has_utc == 0)
    {
        ret = clock_tz_civil_seconds(year, month, day, hour, minute, second, &civil_seconds);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    ret = clock_tz_resolve_rules(&rules, &owned_data);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = clock_tz_collect_offsets(&rules, offsets, &offset_count);
    if (ret != CPLAT_OK)
    {
        cplat_free(owned_data);
        return ret;
    }

    if (has_utc != 0)
    {
        int resolved_year;
        int resolved_month;
        int resolved_day;
        int resolved_hour;
        int resolved_minute;
        int resolved_second;
        int32_t offset;
        int is_dst;
        ret = clock_tz_type_at(&rules, known_utc_seconds, &offset, &is_dst);
        if (ret != CPLAT_OK)
        {
            cplat_free(owned_data);
            return ret;
        }

        ret = clock_tz_get_local_fields(known_utc_seconds, offset, &resolved_year, &resolved_month, &resolved_day,
                                        &resolved_hour, &resolved_minute, &resolved_second);
        if (ret != CPLAT_OK || resolved_year < 1970 || resolved_year > 9999)
        {
            cplat_free(owned_data);
            return CPLAT_ERR_OUT_OF_RANGE;
        }

        if (month != 0 && clock_tz_compare_civil(year, month, day, hour, minute, second, resolved_year, resolved_month,
                                                 resolved_day, resolved_hour, resolved_minute, resolved_second) != 0)
        {
            cplat_free(owned_data);
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        ret = clock_tz_civil_seconds(resolved_year, resolved_month, resolved_day, resolved_hour, resolved_minute,
                                     resolved_second, &civil_seconds);
        if (ret != CPLAT_OK)
        {
            cplat_free(owned_data);
            return ret;
        }

        for (i = 0U; i < offset_count; i++)
        {
            int64_t candidate_utc;
            int32_t candidate_offset;
            int candidate_dst;
            int candidate_year;
            int candidate_month;
            int candidate_day;
            int candidate_hour;
            int candidate_minute;
            int candidate_second;

            if (clock_tz_safe_add(civil_seconds, -(int64_t)offsets[i], &candidate_utc) != CPLAT_OK)
            {
                continue;
            }

            ret = clock_tz_type_at(&rules, candidate_utc, &candidate_offset, &candidate_dst);
            if (ret != CPLAT_OK)
            {
                cplat_free(owned_data);
                return ret;
            }

            if (candidate_offset != offsets[i])
            {
                continue;
            }

            if (clock_tz_get_local_fields(candidate_utc, candidate_offset, &candidate_year, &candidate_month,
                                          &candidate_day, &candidate_hour, &candidate_minute,
                                          &candidate_second) != CPLAT_OK ||
                clock_tz_compare_civil(resolved_year, resolved_month, resolved_day, resolved_hour, resolved_minute,
                                       resolved_second, candidate_year, candidate_month, candidate_day, candidate_hour,
                                       candidate_minute, candidate_second) != 0)
            {
                continue;
            }

            candidates[candidate_count].seconds = candidate_utc;
            candidates[candidate_count].offset = candidate_offset;
            candidates[candidate_count].is_dst = candidate_dst;
            candidate_count++;

            if (candidate_count >= 3U)
            {
                break;
            }
        }

        if (candidate_count == 0U)
        {
            cplat_free(owned_data);
            return CPLAT_ERR_UNSUPPORTED;
        }

        if (candidate_count > 2U)
        {
            cplat_free(owned_data);
            return CPLAT_ERR_UNSUPPORTED;
        }

        if (candidate_count == 2U && candidates[0].seconds > candidates[1].seconds)
        {
            clock_tz_candidate temporary = candidates[0];
            candidates[0] = candidates[1];
            candidates[1] = temporary;
        }

        for (i = 0U; i < candidate_count; i++)
        {
            if (candidates[i].seconds == known_utc_seconds)
            {
                break;
            }
        }

        if (i == candidate_count)
        {
            cplat_free(owned_data);
            return CPLAT_ERR_UNSUPPORTED;
        }

        result.utc_seconds = known_utc_seconds;
        result.utc_offset_seconds = offset;
        result.year = resolved_year;
        result.month = (uint8_t)resolved_month;
        result.day = (uint8_t)resolved_day;
        result.hour = (uint8_t)resolved_hour;
        result.minute = (uint8_t)resolved_minute;
        result.second = (uint8_t)resolved_second;
        result.is_dst = (int8_t)is_dst;
        result.ambiguous =
            candidate_count == 2U && i == 1U ? CPLAT_LOCAL_TIME_AMBIGUOUS_LATER : CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER;
        (void)memset(result.padding, 0, sizeof(result.padding));
    }
    else
    {
        for (i = 0U; i < offset_count; i++)
        {
            int64_t candidate_utc;
            int32_t candidate_offset;
            int candidate_dst;
            int candidate_year;
            int candidate_month;
            int candidate_day;
            int candidate_hour;
            int candidate_minute;
            int candidate_second;
            size_t j;
            int duplicate = 0;

            if (clock_tz_safe_add(civil_seconds, -(int64_t)offsets[i], &candidate_utc) != CPLAT_OK)
            {
                continue;
            }

            ret = clock_tz_type_at(&rules, candidate_utc, &candidate_offset, &candidate_dst);
            if (ret != CPLAT_OK)
            {
                cplat_free(owned_data);
                return ret;
            }

            if (candidate_offset != offsets[i])
            {
                continue;
            }

            ret = clock_tz_get_local_fields(candidate_utc, candidate_offset, &candidate_year, &candidate_month,
                                            &candidate_day, &candidate_hour, &candidate_minute, &candidate_second);
            if (ret != CPLAT_OK ||
                clock_tz_compare_civil(year, month, day, hour, minute, second, candidate_year, candidate_month,
                                       candidate_day, candidate_hour, candidate_minute, candidate_second) != 0)
            {
                continue;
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
                cplat_free(owned_data);
                return CPLAT_ERR_UNSUPPORTED;
            }

            candidates[candidate_count].seconds = candidate_utc;
            candidates[candidate_count].offset = candidate_offset;
            candidates[candidate_count].is_dst = candidate_dst;
            candidate_count++;
        }

        if (candidate_count == 0U)
        {
            cplat_free(owned_data);
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        if (candidate_count == 2U && candidates[0].seconds > candidates[1].seconds)
        {
            clock_tz_candidate temporary = candidates[0];
            candidates[0] = candidates[1];
            candidates[1] = temporary;
        }

        i = candidate_count == 2U ? (size_t)ambiguous_request : 0U;
        result.utc_seconds = candidates[i].seconds;
        result.utc_offset_seconds = candidates[i].offset;
        result.year = year;
        result.month = (uint8_t)month;
        result.day = (uint8_t)day;
        result.hour = (uint8_t)hour;
        result.minute = (uint8_t)minute;
        result.second = (uint8_t)second;
        result.is_dst = (int8_t)candidates[i].is_dst;
        result.ambiguous = i == 1U ? CPLAT_LOCAL_TIME_AMBIGUOUS_LATER : CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER;
        (void)memset(result.padding, 0, sizeof(result.padding));
    }

    cplat_free(owned_data);
    *resolution_out = result;

    return CPLAT_OK;
}

static uint32_t clock_tz_be32(const unsigned char *data)
{
    return ((uint32_t)data[0] << 24U) | ((uint32_t)data[1] << 16U) | ((uint32_t)data[2] << 8U) | (uint32_t)data[3];
}

static uint64_t clock_tz_be64(const unsigned char *data)
{
    return ((uint64_t)clock_tz_be32(data) << 32U) | (uint64_t)clock_tz_be32(data + 4);
}

static int64_t clock_tz_signed_be(const unsigned char *data, const unsigned int width)
{
    if (width == 4U)
    {
        uint32_t value = clock_tz_be32(data);
        if ((value & UINT32_C(0x80000000)) != 0U)
        {
            return -INT64_C(1) - (int64_t)(~value);
        }

        return (int64_t)value;
    }
    else
    {
        uint64_t value = clock_tz_be64(data);
        if ((value & UINT64_C(0x8000000000000000)) != 0U)
        {
            return -INT64_C(1) - (int64_t)(~value);
        }

        return (int64_t)value;
    }
}

static int clock_tz_read_counts(const unsigned char *header, clock_tz_counts *counts_out)
{
    counts_out->isutcnt = clock_tz_be32(header + 20);
    counts_out->isstdcnt = clock_tz_be32(header + 24);
    counts_out->leapcnt = clock_tz_be32(header + 28);
    counts_out->timecnt = clock_tz_be32(header + 32);
    counts_out->typecnt = clock_tz_be32(header + 36);
    counts_out->charcnt = clock_tz_be32(header + 40);
    if (counts_out->timecnt > CLOCK_TZ_MAX_TRANSITIONS || counts_out->typecnt == 0U || counts_out->typecnt > 256U ||
        counts_out->charcnt > CLOCK_TZ_MAX_FILE_SIZE || counts_out->isutcnt > counts_out->typecnt ||
        counts_out->isstdcnt > counts_out->typecnt ||
        (counts_out->isutcnt != 0U && counts_out->isutcnt != counts_out->typecnt) ||
        (counts_out->isstdcnt != 0U && counts_out->isstdcnt != counts_out->typecnt))
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (counts_out->leapcnt != 0U)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    return CPLAT_OK;
}

static int clock_tz_block_size(const clock_tz_counts *counts, const unsigned int width, size_t *size_out)
{
    uint64_t size = (uint64_t)counts->timecnt * width + counts->timecnt + (uint64_t)counts->typecnt * 6U +
                    counts->charcnt + (uint64_t)counts->leapcnt * (width + 4U) + counts->isstdcnt + counts->isutcnt;
    if (size > SIZE_MAX || size > CLOCK_TZ_MAX_FILE_SIZE)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    *size_out = (size_t)size;

    return CPLAT_OK;
}

static int clock_tz_parse_file(const unsigned char *data, const size_t size, clock_tz_rules *rules_out)
{
    clock_tz_counts counts;
    size_t block_size;
    size_t offset = 44U;
    unsigned int width = 4U;
    unsigned char version;
    int ret;

    if (data == NULL || rules_out == NULL || size < 44U || data[0] != (unsigned char)'T' ||
        data[1] != (unsigned char)'Z' || data[2] != (unsigned char)'i' || data[3] != (unsigned char)'f')
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    version = data[4];
    if (version != 0U && version != (unsigned char)'2' && version != (unsigned char)'3' &&
        version != (unsigned char)'4')
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    ret = clock_tz_read_counts(data, &counts);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = clock_tz_block_size(&counts, 4U, &block_size);
    if (ret != CPLAT_OK || block_size > size - offset)
    {
        return CPLAT_ERR_CORRUPT_DESCRIPTOR;
    }

    if (version != 0U)
    {
        offset += block_size;
        if (offset > size || size - offset < 44U || data[offset] != (unsigned char)'T' ||
            data[offset + 1U] != (unsigned char)'Z' || data[offset + 2U] != (unsigned char)'i' ||
            data[offset + 3U] != (unsigned char)'f' || data[offset + 4U] != version)
        {
            return CPLAT_ERR_CORRUPT_DESCRIPTOR;
        }

        ret = clock_tz_read_counts(data + offset, &counts);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        width = 8U;
        offset += 44U;
        ret = clock_tz_block_size(&counts, width, &block_size);
        if (ret != CPLAT_OK || block_size > size - offset)
        {
            return CPLAT_ERR_CORRUPT_DESCRIPTOR;
        }
    }
    else
    {
        offset += 44U;
    }

    (void)memset(rules_out, 0, sizeof(*rules_out));
    rules_out->data = data;
    rules_out->data_size = size;
    rules_out->time_width = width;
    rules_out->transition_count = counts.timecnt;
    rules_out->type_count = counts.typecnt;
    rules_out->transitions = data + offset;
    rules_out->transition_types = rules_out->transitions + (size_t)counts.timecnt * width;
    rules_out->types = rules_out->transition_types + counts.timecnt;
    rules_out->has_transitions = counts.timecnt != 0U;
    rules_out->default_type = 0;

    {
        uint32_t i;
        int64_t previous = INT64_MIN;

        for (i = 0U; i < counts.timecnt; i++)
        {
            int64_t at = clock_tz_signed_be(rules_out->transitions + (size_t)i * width, width);
            if ((i != 0U && at <= previous) || rules_out->transition_types[i] >= counts.typecnt)
            {
                return CPLAT_ERR_CORRUPT_DESCRIPTOR;
            }

            previous = at;
        }

        for (i = 0U; i < counts.typecnt; i++)
        {
            if (rules_out->types[(size_t)i * 6U + 4U] > 1U)
            {
                return CPLAT_ERR_CORRUPT_DESCRIPTOR;
            }
        }
    }

    if (counts.timecnt != 0U && rules_out->transition_types[0] < counts.typecnt &&
        rules_out->types[(size_t)rules_out->transition_types[0] * 6U + 4U] != 0U)
    {
        uint32_t type;

        for (type = 0U; type < counts.typecnt; type++)
        {
            if (rules_out->types[(size_t)type * 6U + 4U] == 0U)
            {
                rules_out->default_type = (int)type;
                break;
            }
        }
    }

    offset += block_size;
    if (version != 0U && offset < size)
    {
        const unsigned char *footer = data + offset;
        size_t footer_size = size - offset;
        if (footer_size < 2U || footer[0] != (unsigned char)'\n' || footer[footer_size - 1U] != (unsigned char)'\n')
        {
            return CPLAT_ERR_CORRUPT_DESCRIPTOR;
        }

        if (footer_size > 2U)
        {
            char text[CLOCK_TZ_MAX_NAME_SIZE];
            size_t text_size = footer_size - 2U;
            if (text_size >= sizeof(text))
            {
                return CPLAT_ERR_UNSUPPORTED;
            }

            (void)memcpy(text, footer + 1U, text_size);
            text[text_size] = '\0';
            ret = clock_tz_parse_posix(text, &rules_out->tail);
            if (ret != CPLAT_OK)
            {
                return ret;
            }
        }
    }

    return CPLAT_OK;
}

static int clock_tz_read_file(const char *path, unsigned char **data_out, size_t *size_out)
{
    FILE *stream;
    cplat_error error;
    int64_t file_size;
    unsigned char *data;
    size_t read_count;

    stream = cplat_fopen(path, "rb", &error);
    if (stream == NULL)
    {
        return error.result != CPLAT_OK ? error.result : CPLAT_ERR_NOT_FOUND;
    }

    if (cplat_fseek(stream, INT64_C(0), SEEK_END) != 0)
    {
        (void)cplat_fclose(stream, NULL);
        return CPLAT_ERR_UNKNOWN;
    }

    file_size = cplat_ftell(stream);
    if (file_size < 44 || (uint64_t)file_size > CLOCK_TZ_MAX_FILE_SIZE ||
        cplat_fseek(stream, INT64_C(0), SEEK_SET) != 0)
    {
        (void)cplat_fclose(stream, NULL);
        return file_size >= 0 && (uint64_t)file_size > CLOCK_TZ_MAX_FILE_SIZE ? CPLAT_ERR_LIMIT_EXCEEDED
                                                                              : CPLAT_ERR_CORRUPT_DESCRIPTOR;
    }

    data = (unsigned char *)cplat_malloc((size_t)file_size);
    if (data == NULL)
    {
        (void)cplat_fclose(stream, NULL);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    read_count = cplat_fread(data, 1U, (size_t)file_size, stream, &error);
    if (read_count != (size_t)file_size || error.result != CPLAT_OK)
    {
        cplat_free(data);
        (void)cplat_fclose(stream, NULL);
        return error.result != CPLAT_OK ? error.result : CPLAT_ERR_CORRUPT_DESCRIPTOR;
    }

    if (cplat_fclose(stream, &error) != 0)
    {
        cplat_free(data);
        return error.result != CPLAT_OK ? error.result : CPLAT_ERR_UNKNOWN;
    }

    *data_out = data;
    *size_out = (size_t)file_size;

    return CPLAT_OK;
}

static int clock_tz_get_environment(const char *name, char *buffer, const size_t buffer_size, int *exists_out)
{
    cplat_error error;
    int ret = cplat_getenv(name, buffer, buffer_size, exists_out, &error);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return CPLAT_OK;
}

static int clock_tz_parse_name(const char **cursor_inout)
{
    const char *cursor = *cursor_inout;
    if (*cursor == '<')
    {
        cursor++;

        while (*cursor != '\0' && *cursor != '>')
        {
            cursor++;
        }

        if (*cursor != '>' || cursor == *cursor_inout + 1)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        cursor++;
    }
    else
    {
        const char *start = cursor;

        while ((*cursor >= 'A' && *cursor <= 'Z') || (*cursor >= 'a' && *cursor <= 'z'))
        {
            cursor++;
        }

        if (cursor - start < 3)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }
    }

    *cursor_inout = cursor;

    return CPLAT_OK;
}

static int clock_tz_parse_hms(const char **cursor_inout, const int allow_sign, const int max_hour, int32_t *seconds_out)
{
    const char *cursor = *cursor_inout;
    int sign = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int digits = 0;

    if (allow_sign != 0 && (*cursor == '+' || *cursor == '-'))
    {
        if (*cursor == '-')
        {
            sign = -1;
        }

        cursor++;
    }
    while (*cursor >= '0' && *cursor <= '9')
    {
        if (hour > max_hour * 10)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        hour = hour * 10 + (*cursor - '0');
        cursor++;
        digits++;
    }

    if (digits == 0 || hour > max_hour)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (*cursor == ':')
    {
        cursor++;

        if (cursor[0] < '0' || cursor[0] > '9' || cursor[1] < '0' || cursor[1] > '9')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        minute = (cursor[0] - '0') * 10 + (cursor[1] - '0');
        cursor += 2;

        if (minute > 59)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        if (*cursor == ':')
        {
            cursor++;

            if (cursor[0] < '0' || cursor[0] > '9' || cursor[1] < '0' || cursor[1] > '9')
            {
                return CPLAT_ERR_UNSUPPORTED;
            }

            second = (cursor[0] - '0') * 10 + (cursor[1] - '0');
            cursor += 2;

            if (second > 59)
            {
                return CPLAT_ERR_UNSUPPORTED;
            }
        }
    }

    *seconds_out = (int32_t)(sign * (hour * 3600 + minute * 60 + second));
    *cursor_inout = cursor;

    return CPLAT_OK;
}

static int clock_tz_parse_rule(const char **cursor_inout, clock_tz_posix_rule *rule_out)
{
    const char *cursor = *cursor_inout;
    int ret;

    (void)memset(rule_out, 0, sizeof(*rule_out));

    if (*cursor == 'M')
    {
        cursor++;
        rule_out->kind = CLOCK_TZ_POSIX_RULE_MONTH_WEEK_DAY;

        if (cursor[0] < '0' || cursor[0] > '9')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        rule_out->first = *cursor++ - '0';

        if (*cursor >= '0' && *cursor <= '9')
        {
            rule_out->first = rule_out->first * 10 + (*cursor++ - '0');
        }

        if (*cursor++ != '.' || cursor[0] < '0' || cursor[0] > '9')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        rule_out->second = *cursor++ - '0';

        if (*cursor++ != '.' || cursor[0] < '0' || cursor[0] > '9')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        rule_out->third = *cursor++ - '0';
        if (rule_out->first < 1 || rule_out->first > 12 || rule_out->second < 1 || rule_out->second > 5 ||
            rule_out->third > 6)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }
    }
    else if (*cursor == 'J')
    {
        cursor++;
        rule_out->kind = CLOCK_TZ_POSIX_RULE_JULIAN_DAY;

        if (cursor[0] < '0' || cursor[0] > '9')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        rule_out->first = *cursor++ - '0';

        if (*cursor >= '0' && *cursor <= '9')
        {
            rule_out->first = rule_out->first * 10 + (*cursor++ - '0');
        }

        if (*cursor >= '0' && *cursor <= '9')
        {
            rule_out->first = rule_out->first * 10 + (*cursor++ - '0');
        }

        if (rule_out->first < 1 || rule_out->first > 365)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }
    }
    else if (*cursor >= '0' && *cursor <= '9')
    {
        rule_out->kind = CLOCK_TZ_POSIX_RULE_ZERO_BASED_DAY;
        rule_out->first = *cursor++ - '0';

        while (*cursor >= '0' && *cursor <= '9')
        {
            rule_out->first = rule_out->first * 10 + (*cursor++ - '0');
        }

        if (rule_out->first < 0 || rule_out->first > 365)
        {
            return CPLAT_ERR_UNSUPPORTED;
        }
    }
    else
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    rule_out->seconds = 7200;

    if (*cursor == '/')
    {
        cursor++;
        ret = clock_tz_parse_hms(&cursor, 1, 167, &rule_out->seconds);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    *cursor_inout = cursor;

    return CPLAT_OK;
}

static int clock_tz_parse_posix(const char *text, clock_tz_posix *posix_out)
{
    const char *cursor = text;
    int32_t posix_offset;
    int ret;

    (void)memset(posix_out, 0, sizeof(*posix_out));
    ret = clock_tz_parse_name(&cursor);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = clock_tz_parse_hms(&cursor, 1, 24, &posix_offset);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    posix_out->standard_offset = -posix_offset;

    if (*cursor == '\0')
    {
        posix_out->valid = 1;
        posix_out->has_dst = 0;
        posix_out->daylight_offset = posix_out->standard_offset;
        return CPLAT_OK;
    }

    ret = clock_tz_parse_name(&cursor);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    posix_out->has_dst = 1;

    if (*cursor != ',' && *cursor != '\0')
    {
        ret = clock_tz_parse_hms(&cursor, 1, 24, &posix_offset);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        posix_out->daylight_offset = -posix_offset;
    }
    else
    {
        posix_out->daylight_offset = posix_out->standard_offset + 3600;
    }

    if (*cursor == ',')
    {
        cursor++;
        ret = clock_tz_parse_rule(&cursor, &posix_out->start);
        if (ret != CPLAT_OK || *cursor++ != ',')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        ret = clock_tz_parse_rule(&cursor, &posix_out->end);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    else if (*cursor == '\0')
    {
        /* Deriving the default requires the platform posixrules file; no generic rule is assumed here. */
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (*cursor != '\0')
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    posix_out->valid = 1;

    return CPLAT_OK;
}

static int clock_tz_has_posix_prefix(const char *text)
{
    const char *cursor = text;
    int32_t offset;

    if (clock_tz_parse_name(&cursor) != CPLAT_OK || clock_tz_parse_hms(&cursor, 1, 24, &offset) != CPLAT_OK)
    {
        return 0;
    }

    return 1;
}

static int clock_tz_try_zone_file(const char *path, clock_tz_rules *rules_out, unsigned char **owned_data_out)
{
    unsigned char *data = NULL;
    size_t size = 0U;
    int ret = clock_tz_read_file(path, &data, &size);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = clock_tz_parse_file(data, size, rules_out);
    if (ret != CPLAT_OK)
    {
        cplat_free(data);
        return ret;
    }

    *owned_data_out = data;

    return CPLAT_OK;
}

static int clock_tz_read_configured_rules(clock_tz_rules *rules_out, unsigned char **owned_data_out)
{
    char zone[CLOCK_TZ_MAX_NAME_SIZE];
    char zone_dir[CLOCK_TZ_MAX_NAME_SIZE];
    char path[CLOCK_TZ_PATH_SIZE];
    int has_zone = 0;
    int has_zone_dir = 0;
    int ret;

    ret = clock_tz_get_environment("TZ", zone, sizeof(zone), &has_zone);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (has_zone == 0)
    {
        return clock_tz_try_zone_file("/etc/localtime", rules_out, owned_data_out);
    }

    if (zone[0] == '\0')
    {
        (void)memset(rules_out, 0, sizeof(*rules_out));
        return clock_tz_parse_posix("UTC0", &rules_out->tail);
    }

    {
        int requires_file = zone[0] == ':';
        const char *zone_name = requires_file != 0 ? zone + 1 : zone;
        size_t zone_length;

        if (zone_name[0] == '\0')
        {
            return CPLAT_ERR_UNSUPPORTED;
        }

        ret = clock_tz_get_environment("TZDIR", zone_dir, sizeof(zone_dir), &has_zone_dir);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        if (zone_name[0] == '/')
        {
            zone_length = strlen(zone_name);
            if (zone_length + 1U > sizeof(path))
            {
                return CPLAT_ERR_BUFFER_TOO_SMALL;
            }

            (void)memcpy(path, zone_name, zone_length + 1U);
        }
        else
        {
            const char *directory = has_zone_dir != 0 ? zone_dir : "/usr/share/zoneinfo";
            size_t dir_length = strlen(directory);
            zone_length = strlen(zone_name);
            if (dir_length + zone_length + 2U > sizeof(path))
            {
                return CPLAT_ERR_BUFFER_TOO_SMALL;
            }

            (void)memcpy(path, directory, dir_length);
            path[dir_length] = '/';
            (void)memcpy(path + dir_length + 1U, zone_name, zone_length + 1U);
        }

        ret = clock_tz_try_zone_file(path, rules_out, owned_data_out);
        if (ret == CPLAT_OK || requires_file != 0 || zone_name[0] == '/' || ret != CPLAT_ERR_NOT_FOUND)
        {
            return ret;
        }

        (void)memset(rules_out, 0, sizeof(*rules_out));

        if (clock_tz_has_posix_prefix(zone) == 0)
        {
            return ret;
        }

        ret = clock_tz_parse_posix(zone, &rules_out->tail);
        if (ret == CPLAT_OK)
        {
            return CPLAT_OK;
        }

        return ret == CPLAT_ERR_UNSUPPORTED ? ret : CPLAT_ERR_UNSUPPORTED;
    }
}

static int clock_tz_resolve_rules(clock_tz_rules *rules_out, unsigned char **owned_data_out)
{
    return clock_tz_read_configured_rules(rules_out, owned_data_out);
}

static int clock_tz_is_leap_year(const int year)
{
    return (year % 4 == 0) && ((year % 100 != 0) || (year % 400 == 0));
}

static int clock_tz_days_in_month(const int year, const int month)
{
    static const int month_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (month < 1 || month > 12)
    {
        return 0;
    }

    if (month == 2 && clock_tz_is_leap_year(year) != 0)
    {
        return 29;
    }

    return month_days[month - 1];
}

static int clock_tz_weekday(const int year, const int month, const int day)
{
    int64_t days;

    if (cplat_internal_clock_days_from_civil(year, month, day, &days) != CPLAT_OK)
    {
        return -1;
    }

    return (int)((days + INT64_C(4) + INT64_C(7000000)) % INT64_C(7));
}

static int clock_tz_posix_transition(const clock_tz_posix_rule *rule, const int year, const int32_t before_offset,
                                     int64_t *utc_out)
{
    int day_of_year = 0;
    int month;
    int day;
    int64_t jan1;
    int64_t local_seconds;
    int ret;

    if (year < 1 || year > 10000 || rule == NULL || utc_out == NULL)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (rule->kind == CLOCK_TZ_POSIX_RULE_ZERO_BASED_DAY)
    {
        day_of_year = rule->first;
    }
    else if (rule->kind == CLOCK_TZ_POSIX_RULE_JULIAN_DAY)
    {
        day_of_year = rule->first - 1;

        if (clock_tz_is_leap_year(year) != 0 && rule->first >= 60)
        {
            day_of_year++;
        }
    }
    else if (rule->kind == CLOCK_TZ_POSIX_RULE_MONTH_WEEK_DAY)
    {
        const int first_weekday = clock_tz_weekday(year, rule->first, 1);
        int week = rule->second;
        day = 1 + (rule->third - first_weekday + 7) % 7 + (week - 1) * 7;
        if (week == 5 && day > clock_tz_days_in_month(year, rule->first))
        {
            day -= 7;
        }

        month = 1;
        while (month < rule->first)
        {
            day_of_year += clock_tz_days_in_month(year, month);
            month++;
        }

        day_of_year += day - 1;
    }
    else
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    ret = cplat_internal_clock_days_from_civil(year, 1, 1, &jan1);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (clock_tz_safe_add(jan1 * INT64_C(86400), (int64_t)day_of_year * INT64_C(86400), &local_seconds) != CPLAT_OK ||
        clock_tz_safe_add(local_seconds, rule->seconds, &local_seconds) != CPLAT_OK ||
        clock_tz_safe_add(local_seconds, -(int64_t)before_offset, utc_out) != CPLAT_OK)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    return CPLAT_OK;
}

static int clock_tz_posix_type_at(const clock_tz_posix *posix, const int64_t utc_seconds, int32_t *offset_out,
                                  int *is_dst_out)
{
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int64_t latest_transition = INT64_MIN;
    int latest_dst = 0;
    int base_year;
    int y;
    int ret;

    if (posix == NULL || posix->valid == 0 || offset_out == NULL || is_dst_out == NULL)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (posix->has_dst == 0)
    {
        *offset_out = posix->standard_offset;
        *is_dst_out = 0;
        return CPLAT_OK;
    }

    ret = cplat_internal_clock_civil_from_seconds(utc_seconds, &year, &month, &day, &hour, &minute, &second);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    base_year = year;
    for (y = base_year - 2; y <= base_year + 2; y++)
    {
        int64_t start;
        int64_t end;

        if (y < 1 || y > 10000)
        {
            continue;
        }

        ret = clock_tz_posix_transition(&posix->start, y, posix->standard_offset, &start);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = clock_tz_posix_transition(&posix->end, y, posix->daylight_offset, &end);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        if (start <= utc_seconds && start > latest_transition)
        {
            latest_transition = start;
            latest_dst = 1;
        }

        if (end <= utc_seconds && end > latest_transition)
        {
            latest_transition = end;
            latest_dst = 0;
        }
    }

    if (latest_transition == INT64_MIN)
    {
        latest_dst = 0;
    }

    *is_dst_out = latest_dst;
    *offset_out = latest_dst != 0 ? posix->daylight_offset : posix->standard_offset;

    return CPLAT_OK;
}

static int clock_tz_type_at(const clock_tz_rules *rules, const int64_t utc_seconds, int32_t *offset_out,
                            int *is_dst_out)
{
    uint32_t low = 0U;
    uint32_t high;
    uint32_t type_index;
    int64_t last_transition = INT64_MIN;

    if (rules->tail.valid != 0 && rules->transition_count == 0U)
    {
        return clock_tz_posix_type_at(&rules->tail, utc_seconds, offset_out, is_dst_out);
    }

    if (rules->transition_count != 0U)
    {
        last_transition = clock_tz_signed_be(
            rules->transitions + (size_t)(rules->transition_count - 1U) * rules->time_width, rules->time_width);

        if (rules->tail.valid != 0 && utc_seconds > last_transition)
        {
            return clock_tz_posix_type_at(&rules->tail, utc_seconds, offset_out, is_dst_out);
        }
    }

    high = rules->transition_count;
    while (low < high)
    {
        uint32_t middle = low + (high - low) / 2U;
        int64_t at = clock_tz_signed_be(rules->transitions + (size_t)middle * rules->time_width, rules->time_width);
        if (at <= utc_seconds)
        {
            low = middle + 1U;
        }
        else
        {
            high = middle;
        }
    }

    if (low == 0U)
    {
        type_index = (uint32_t)rules->default_type;
    }
    else
    {
        type_index = rules->transition_types[low - 1U];
    }

    if (type_index >= rules->type_count)
    {
        return CPLAT_ERR_CORRUPT_DESCRIPTOR;
    }

    *offset_out = (int32_t)clock_tz_signed_be(rules->types + (size_t)type_index * 6U, 4U);
    *is_dst_out = rules->types[(size_t)type_index * 6U + 4U] != 0U ? 1 : 0;

    return CPLAT_OK;
}

static int clock_tz_add_offset(const int32_t offset, int32_t *offsets, size_t *count)
{
    size_t i;

    for (i = 0U; i < *count; i++)
    {
        if (offsets[i] == offset)
        {
            return CPLAT_OK;
        }
    }

    if (*count >= CLOCK_TZ_MAX_OFFSETS)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    offsets[*count] = offset;
    *count += 1U;

    return CPLAT_OK;
}

static int clock_tz_collect_offsets(const clock_tz_rules *rules, int32_t *offsets_out, size_t *count_out)
{
    uint32_t i;
    size_t count = 0U;
    int ret;

    for (i = 0U; i < rules->type_count; i++)
    {
        int32_t offset = (int32_t)clock_tz_signed_be(rules->types + (size_t)i * 6U, 4U);
        ret = clock_tz_add_offset(offset, offsets_out, &count);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    if (rules->tail.valid != 0)
    {
        ret = clock_tz_add_offset(rules->tail.standard_offset, offsets_out, &count);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = clock_tz_add_offset(rules->tail.daylight_offset, offsets_out, &count);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }

    *count_out = count;

    return CPLAT_OK;
}

static int clock_tz_civil_seconds(const int year, const int month, const int day, const int hour, const int minute,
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

static int clock_tz_safe_add(const int64_t left, const int64_t right, int64_t *sum_out)
{
    if ((right > 0 && left > INT64_MAX - right) || (right < 0 && left < INT64_MIN - right))
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    *sum_out = left + right;

    return CPLAT_OK;
}

static int clock_tz_get_local_fields(const int64_t utc_seconds, const int32_t offset, int *year_out, int *month_out,
                                     int *day_out, int *hour_out, int *minute_out, int *second_out)
{
    int64_t local_seconds;

    if (clock_tz_safe_add(utc_seconds, offset, &local_seconds) != CPLAT_OK)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    return cplat_internal_clock_civil_from_seconds(local_seconds, year_out, month_out, day_out, hour_out, minute_out,
                                                   second_out);
}

static int clock_tz_compare_civil(const int year, const int month, const int day, const int hour, const int minute,
                                  const int second, const int other_year, const int other_month, const int other_day,
                                  const int other_hour, const int other_minute, const int other_second)
{
    const int left[] = {year, month, day, hour, minute, second};
    const int right[] = {other_year, other_month, other_day, other_hour, other_minute, other_second};
    size_t i;

    for (i = 0U; i < sizeof(left) / sizeof(left[0]); i++)
    {
        if (left[i] < right[i])
        {
            return -1;
        }

        if (left[i] > right[i])
        {
            return 1;
        }
    }

    return 0;
}

#endif /* PLATFORM_LINUX */
