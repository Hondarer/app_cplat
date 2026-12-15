/**
 *******************************************************************************
 *  @file           hashtable-required-size.c
 *  @brief          ハッシュ テーブル構築に必要なバッファー サイズを表示します。
 *  @author         Tetsuo Honda
 *  @date           2026/08/18
 *  @version        1.0.0
 *
 *  capacity / key_size / value_size から @ref cplat_hashtable_required_size
 *  の結果 (管理領域サイズとデータ領域サイズ) を、空白区切りで標準出力へ 1 行で出力します。\n
 *  既定はテーブル横断のタイムスタンプのみです。\n
 *  `--record-timestamp` を指定するとレコード単位のタイムスタンプと世代カウンターも持ち、
 *  管理領域が増加します。\n
 *  `--value-align` を指定すると固定長値をその境界へ整列させ、データ領域が増加します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/argparser/argparser.h>
#include <cplat/base/result.h>
#include <cplat/console/console.h>
#include <cplat/hashtable/hashtable.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

/** 構成検査を通す最小の有限 lifetime 値です。 */
#define HASHTABLE_REQUIRED_SIZE_LIFETIME 2U

typedef struct hashtable_required_size_options
{
    int capacity;
    int key_size;
    int value_size;
    int key_storage_size;
    int value_storage_size;
    int value_align;
    int variable_key;
    int variable_value;
    int need_help;
    int record_timestamp;
} hashtable_required_size_options;

static int register_options(hashtable_required_size_options *options);
static int validate_selected_size(const char *name, const int value);

int main(int argc, char **argv)
{
    hashtable_required_size_options options = {0};
    cplat_hashtable_config config = {0};
    size_t mgmt_size = 0;
    size_t data_size = 0;
    int ret;

    cplat_console_init();

    if (cplat_argparser_init(argc, argv,
                             "Print the management-region and data-region buffer sizes required to construct a hash "
                             "table.") != CPLAT_OK)
    {
        /* 診断の出力先がほかにないため、戻り値は明示的に破棄する。 */
        (void)fprintf(stderr, "引数の解析の準備に失敗しました。\n");
        return EXIT_FAILURE;
    }

    if (register_options(&options) != 0)
    {
        return EXIT_FAILURE;
    }

    ret = cplat_argparser_parse();

    if (options.need_help != 0)
    {
        if (cplat_argparser_print_usage(stdout) != CPLAT_OK || fflush(stdout) != 0 || ferror(stdout) != 0)
        {
            (void)fprintf(stderr,
                          "failed to write stdout.\n"); /* 診断の出力先がほかにないため、戻り値は明示的に破棄する */
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }

    if (ret != CPLAT_OK)
    {
        /* 終了コードはすでに失敗に決まっているため、この 2 つの表示の関数の戻り値は明示的に破棄する。 */
        (void)cplat_argparser_print_error_messages(stderr);
        (void)cplat_argparser_print_usage(stderr);
        return EXIT_FAILURE;
    }

    /*
     * 選択された形式のキーと値の大きさが、指定されていて正の値であることを検証する。
     * どの大きさが必要かは --variable-key と --variable-value の指定で変わり、登録の範囲では表せない。
     */
    if ((validate_selected_size((options.variable_key != 0) ? "--key-storage-size" : "--key-size",
                                (options.variable_key != 0) ? options.key_storage_size : options.key_size) != 0) ||
        (validate_selected_size((options.variable_value != 0) ? "--value-storage-size" : "--value-size",
                                (options.variable_value != 0) ? options.value_storage_size : options.value_size) != 0))
    {
        /* 終了コードはすでに失敗に決まっているため、戻り値は明示的に破棄する。 */
        (void)cplat_argparser_print_error_messages(stderr);
        return EXIT_FAILURE;
    }

    config.capacity = (size_t)options.capacity;

    /* キーの格納形式 (固定長または可変長文字列) に応じて設定を構成する。 */
    if (options.variable_key != 0)
    {
        config.key_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
        config.key_storage_size = (size_t)options.key_storage_size;
    }
    else
    {
        config.key_type = CPLAT_HASHTABLE_FIELD_FIXED_STRING;
        config.key_size = (size_t)options.key_size;
    }

    /* 値の格納形式 (固定長バイナリまたは可変長文字列) に応じて設定を構成する。 */
    if (options.variable_value != 0)
    {
        config.value_type = CPLAT_HASHTABLE_FIELD_VARIABLE_STRING;
        config.value_storage_size = (size_t)options.value_storage_size;
    }
    else
    {
        config.value_type = CPLAT_HASHTABLE_FIELD_BINARY;
        config.value_size = (size_t)options.value_size;
        config.value_align = (size_t)options.value_align;
    }

    /* タイムスタンプの記録範囲 (テーブル単位またはレコード単位) を設定する。 */
    if (options.record_timestamp != 0)
    {
        config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD;
    }
    else
    {
        config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE;
    }

    /* lifetime は削除済みエントリの寿命値であり管理領域・データ領域のサイズ計算には使われないため、構成検査を通す最小の有効値 (2) を設定する。 */
    config.lifetime = HASHTABLE_REQUIRED_SIZE_LIFETIME;

    /* 管理領域とデータ領域の必要バイト数を計算する。 */
    ret = cplat_hashtable_required_size(&config, &mgmt_size, &data_size);
    if (ret != CPLAT_OK)
    {
        /* 診断の出力先がほかにないため、戻り値は明示的に破棄する。 */
        (void)fprintf(stderr, "failed to compute required size: %d\n", ret);
        return EXIT_FAILURE;
    }

    if (printf("%zu %zu\n", mgmt_size, data_size) < 0)
    {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

/*
 * コマンド ライン オプションを登録する。
 * 登録エラー発生時は -1、正常時は 0 を返す。
 */
static int register_options(hashtable_required_size_options *options)
{
    /*
     * 登録の失敗はパーサーに記録され、直後の cplat_argparser_get_register_error_count() でまとめて検査するため、
     * この関数の登録の関数の戻り値は明示的に破棄する。
     */
    (void)cplat_argparser_register_flag("-h", "--help", "show this help", &options->need_help);
    (void)cplat_argparser_register_option_int_range("-c", "--capacity", "N", "number of slots",
                                                    CPLAT_ARGPARSER_REQUIRED, &options->capacity, 1, INT_MAX);
    (void)cplat_argparser_register_option_int("-k", "--key-size", "N", "bytes per fixed key", 0, &options->key_size);
    (void)cplat_argparser_register_option_int("-v", "--value-size", "N", "bytes per fixed value", 0,
                                              &options->value_size);
    (void)cplat_argparser_register_option_int(NULL, "--key-storage-size", "N", "bytes in variable key storage", 0,
                                              &options->key_storage_size);
    (void)cplat_argparser_register_option_int(NULL, "--value-storage-size", "N", "bytes in variable value storage", 0,
                                              &options->value_storage_size);
    (void)cplat_argparser_register_flag(NULL, "--variable-key", "store variable strings as keys",
                                        &options->variable_key);
    (void)cplat_argparser_register_flag(NULL, "--variable-value", "store variable strings as values",
                                        &options->variable_value);
    (void)cplat_argparser_register_option_int_range(NULL, "--value-align", "N",
                                                    "alignment boundary for fixed values (0 packs them)", 0,
                                                    &options->value_align, 0, INT_MAX);
    (void)cplat_argparser_register_flag(NULL, "--record-timestamp",
                                        "include per-record timestamps and generations in the management region",
                                        &options->record_timestamp);

    if (cplat_argparser_get_register_error_count() > 0)
    {
        /* 登録の失敗は直後の -1 で伝え、診断の出力先もほかにないため、戻り値は明示的に破棄する。 */
        (void)cplat_argparser_print_register_error_messages(stderr);
        return -1;
    }

    return 0;
}

/*
 * 選択された形式で必要な大きさのオプションが、指定されていて正の値であることを検証する。
 * 省略された場合は CPLAT_ERR_MISSING_REQUIRED、0 以下の場合は CPLAT_ERR_OUT_OF_RANGE を、
 * 引数解析の誤りとして記録して -1 を返す。問題がなければ 0 を返す。
 */
static int validate_selected_size(const char *name, const int value)
{
    int specified = 0;
    int error = CPLAT_OK;

    /* 名前は登録済みのオプションだけを渡すため、問い合わせは失敗しない。失敗した場合は省略として扱う。 */
    if (cplat_argparser_is_specified(name, &specified) != CPLAT_OK || specified == 0)
    {
        error = CPLAT_ERR_MISSING_REQUIRED;
    }
    else if (value <= 0)
    {
        error = CPLAT_ERR_OUT_OF_RANGE;
    }

    if (error == CPLAT_OK)
    {
        return 0;
    }

    /*
     * 記録の関数は、文言の複製に失敗しても誤りの種別を記録する。
     * 呼び出し元が続けて表示し、終了コードは失敗に決まっているため、戻り値は明示的に破棄する。
     */
    (void)cplat_argparser_set_validation_error(error, name, NULL);

    return -1;
}
