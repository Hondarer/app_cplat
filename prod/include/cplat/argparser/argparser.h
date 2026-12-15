/**
 *******************************************************************************
 *  @file           argparser.h
 *  @brief          汎用コマンド ライン オプション パーサー API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/07/11
 *  @version        1.0.0
 *
 *  コマンド ライン引数 (argc / argv) を解析する汎用パーサーです。\n
 *  フラグ、値付きオプション、位置引数を事前に登録し、解析結果を
 *  登録時に指定した格納先へ書き込みます。
 *
 *  以下の構文をサポートします。
 *  - フラグ : `-v` / `--verbose` (出現回数を格納)
 *  - 値付きオプション : `-o {value}` / `-o={value}` / `--option {value}` / `--option={value}`
 *  - 位置引数 : 登録順に割り当て
 *  - 可変長位置引数 : 位置引数列の末尾で複数の値を配列へ格納
 *  - 負の位置整数 : 次の位置引数が整数型の場合、`-1` などを位置引数として割り当て
 *
 *  短オプションの連結 (`-abc`) と `--` 区切りはサポートしません。
 *
 *  ダブル クオーテーションの除去とエスケープの解釈は、シェル (POSIX shell) や
 *  C ランタイム (MSVC CRT) が argv を生成する時点で行われます。\n
 *  `--option="a b"` のようにワード中間にクオートがある場合も、シェルはクオートを
 *  除去して `--option=a b` を argv に渡すため、空白を含む値は全構文で同一に取得できます。\n
 *  本 API は argv の文字列を無加工で扱い、クオートの独自解釈は行いません。\n
 *  see: https://pubs.opengroup.org/onlinepubs/9699919799/utilities/V3_chap02.html#tag_18_02 \n
 *  see: https://learn.microsoft.com/en-us/cpp/c-language/parsing-c-command-line-arguments
 *
 *  本 API はエラーを標準出力・標準エラーに出力しません。\n
 *  解析エラーの詳細は cplat_argparser_get_error() 系 API で取得し、
 *  表示は呼び出し側で行います。
 *
 *  @par 使用例
    @code{.c}
    #include <cplat/argparser/argparser.h>
    #include <limits.h>
    #include <stdio.h>
    #include <stdlib.h>

    int main(int argc, char *argv[])
    {
        cplat_console_init();
        if (cplat_argparser_init(argc, argv, "sample program") != CPLAT_OK)
        {
            fprintf(stderr, "引数の解析の準備に失敗しました。\n");
            return EXIT_FAILURE;
        }

        int need_help = 0;
        int count = 1; // 既定値は解析前に設定する
        const char *input = NULL;

        cplat_argparser_register_flag("-h", "--help", "ヘルプを表示する", &need_help);
        // 値の範囲は登録に書く。範囲の外の値は、解析の誤りとして通知される
        cplat_argparser_register_option_int_range("-c", "--count", "N", "繰り返し回数", 0, &count, 1, INT_MAX);
        cplat_argparser_register_positional_string("input", "入力ファイル",
                                                      CPLAT_ARGPARSER_REQUIRED, &input);

        if (cplat_argparser_get_register_error_count() > 0)
        { // オプションの登録に失敗した場合 (コーディング エラーの場合)
            cplat_argparser_print_register_error_messages(stderr);
            return EXIT_FAILURE;
        }

        int parse_result = cplat_argparser_parse();

        if (need_help != 0)
        {
            // 必須引数が省略されていても -h, --help を優先する
            cplat_argparser_print_usage(stdout);
            return EXIT_SUCCESS;
        }

        if (parse_result != CPLAT_OK)
        {
            cplat_argparser_print_error_messages(stderr);
            cplat_argparser_print_usage(stderr);
            return EXIT_FAILURE;
        }

        printf("count=%d input=%s\n", count, input);

        return EXIT_SUCCESS;
    }
    @endcode
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_ARGPARSER_H
#define CPLAT_ARGPARSER_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <cplat/base/result.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_ARGPARSER
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

/**
 *  @brief  登録フラグ: そのオプション/位置引数を必須とします。
 */
#define CPLAT_ARGPARSER_REQUIRED (0x00000001U)

    /**
     *  @brief  引数パーサーを操作する不透明ハンドルです。
     */
    typedef struct cplat_argparser cplat_argparser;

    /**
     *  @brief  引数パーサーの生成オプションです。
     */
    typedef struct cplat_argparser_options
    {
        /**
         *  @brief  usage に表示するプログラム名です。
         *          NULL の場合は cplat_argparser_handle_create() 時に argv[0] のベース名で補完します。\n
         *          補完では、末尾の ".exe" を大文字小文字を区別せずに除去します。
         */
        const char *program_name;

        /**
         *  @brief  usage の冒頭に表示するプログラムの説明文です。NULL も指定できます。
         */
        const char *program_description;
    } cplat_argparser_options;

    /**
     *  @brief          引数パーサー ハンドルを生成します。
     *  @param[in]      argc     解析するコマンド ライン引数の個数です。1 以上を指定してください。
     *  @param[in]      argv     解析するコマンド ライン引数の配列です。NULL を渡してはなりません。\n
     *                           argv[0] はプログラム名として扱い、usage のプログラム名を求めます。
     *  @param[in]      options  生成オプションです。NULL の場合は既定設定を使用します。
     *  @return         成功時は生成したハンドルを返します。メモリを確保できない場合は NULL を返します。
     *
     *  @p argv は配列も要素の文字列も複製しません。ハンドルはポインターを保持するだけです。\n
     *  ハンドルを使用する間、および解析結果の文字列を参照する間は、
     *  @p argv とその要素文字列を有効なまま維持してください。
     *
     *  @p argc が 1 未満、または @p argv が NULL の場合も本関数は成功します。\n
     *  この場合は cplat_argparser_handle_parse() が @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  解析する引数を差し替える場合は、本関数でハンドルを生成し直してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT cplat_argparser *CPLAT_API cplat_argparser_handle_create(int argc, char *const *argv,
                                                                          const cplat_argparser_options *options);

    /**
     *  @brief          プロセス共有のパーサーを初期化します。
     *  @param[in]      argc         解析するコマンド ライン引数の個数です。1 以上を指定してください。
     *  @param[in]      argv         解析するコマンド ライン引数の配列です。NULL を渡してはなりません。\n
     *                               argv[0] はプログラム名として扱い、usage のプログラム名を求めます。
     *  @param[in]      description  プログラムの説明文です。NULL も指定できます。
     *  @retval         CPLAT_OK                 既定のパーサーを初期化しました。
     *  @retval         CPLAT_ERR_OUT_OF_MEMORY  既定のパーサーの確保、名前や説明の複製、
     *                                           または内部ロックの生成に失敗しました。
     *
     *  `cplat_console_init()` にならい、通常のコマンドで使う 1 インスタンスのみの用途では
     *  ハンドルを一切意識せずに済むようにするための入口です。\n
     *  本関数を呼ばずに無修飾 API (`cplat_argparser_register_flag()` 等、parser 引数を持たない
     *  関数群) をいきなり呼び出しても、既定のオプションで暗黙に初期化されます。\n
     *  複数ハンドルを扱う必要がある場合は cplat_argparser_handle_create() を使用してください。
     *
     *  @p argv は配列も要素の文字列も複製しません。パーサーはポインターを保持するだけです。\n
     *  パーサーを使用する間、および解析結果の文字列を参照する間は、
     *  @p argv とその要素文字列を有効なまま維持してください。
     *
     *  @p argc が 1 未満、または @p argv が NULL の場合も本関数は初期化を行います。\n
     *  この場合は cplat_argparser_parse() が @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  パーサーはプロセス共有です。\n
     *  本関数を 2 回目以降に呼び出すと、それまでに登録したオプション、解析結果、
     *  エラー情報をすべて破棄し、@p argc 、@p argv 、@p description を再適用します。\n
     *  同一プロセスで `main` 相当の処理を繰り返し実行する場合 (テストなど) は、
     *  この再初期化により登録の重複を避けられます。\n
     *  解析する引数を差し替える場合も、本関数を呼び出し直してオプションを登録し直してください。
     *
     *  @ref CPLAT_ERR_OUT_OF_MEMORY を返した場合、既定のパーサーは初期化されていない状態になり、
     *  @p argc と @p argv は適用されません。\n
     *  この状態でプロセス共有のパーサーを操作すると、引数なしのパーサーが新しく作られます。
     *
     *  @warning        パーサーを共有する複数の登録元がある場合、
     *                  あとから本関数を呼び出した側が、先に登録された内容を破棄します。\n
     *                  本関数はオプション登録より前に、単一のスレッドから呼び出してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_init(int argc, char *const *argv, const char *description);

    /**
     *  @brief          引数パーサー ハンドルを解放します。
     *  @param[in]      parser  cplat_argparser_handle_create() が返したハンドルです。NULL も指定できます。
     *
     *  cplat_argparser_handle_create() で得たハンドルは、プロセス終了時の自動解放を行いません。
     *  生成したハンドルは必ず本関数で解放してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_argparser_handle_dispose(cplat_argparser *parser);

    /**
     *  @brief          フラグ (値なしオプション) を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[out]     storage      出現回数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化し、出現ごとに 1 加算します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  フラグは同一コマンド ラインで複数回指定できます (例: `-v -v` で @p storage は 2)。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_flag(cplat_argparser *parser, const char *short_name,
                                                                    const char *long_name, const char *description,
                                                                    int *storage);

    /**
     *  @brief          フラグ (値なしオプション) を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[out]     storage      出現回数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化し、出現ごとに 1 加算します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_flag
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_flag(const char *short_name, const char *long_name,
                                                             const char *description, int *storage);

    /**
     *  @brief          int 値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_int_array() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int(cplat_argparser *parser,
                                                                          const char *short_name, const char *long_name,
                                                                          const char *value_name,
                                                                          const char *description, unsigned int flags,
                                                                          int *storage);

    /**
     *  @brief          int 値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int(const char *short_name, const char *long_name,
                                                                   const char *value_name, const char *description,
                                                                   unsigned int flags, int *storage);

    /**
     *  @brief          値の範囲を指定して、int 値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_int_array_range() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int_range(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int *storage, int min_value, int max_value);

    /**
     *  @brief          値の範囲を指定して、int 値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int_range(const char *short_name, const char *long_name,
                                                                         const char *value_name,
                                                                         const char *description, unsigned int flags,
                                                                         int *storage, int min_value, int max_value);

    /**
     *  @brief          int64_t 値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_option_int64_range() を使用してください。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_int64_array() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int64(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int64_t *storage);

    /**
     *  @brief          int64_t 値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_register_option_int64_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int64
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int64(const char *short_name, const char *long_name,
                                                                     const char *value_name, const char *description,
                                                                     unsigned int flags, int64_t *storage);

    /**
     *  @brief          値の範囲を指定して、int64_t 値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_int64_array_range() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int64_range(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int64_t *storage, int64_t min_value, int64_t max_value);

    /**
     *  @brief          値の範囲を指定して、int64_t 値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int64_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int64_range(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, int64_t *storage, int64_t min_value, int64_t max_value);

    /**
     *  @brief          uint64_t 値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_option_uint64_range() を使用してください。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_uint64_array() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_uint64(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, uint64_t *storage);

    /**
     *  @brief          uint64_t 値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_register_option_uint64_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_uint64
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_uint64(const char *short_name, const char *long_name,
                                                                      const char *value_name, const char *description,
                                                                      unsigned int flags, uint64_t *storage);

    /**
     *  @brief          値の範囲を指定して、uint64_t 値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_uint64_array_range() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_uint64_range(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, uint64_t *storage, uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          値の範囲を指定して、uint64_t 値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_uint64_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_uint64_range(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, uint64_t *storage, uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          文字列値を取るオプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。\n
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  同一コマンド ラインで複数回指定された場合は解析エラー
     *  (@ref CPLAT_ERR_DUPLICATE_OPTION) になります。\n
     *  複数回の指定を許可する場合は cplat_argparser_handle_register_option_string_array() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_string(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, const char **storage);

    /**
     *  @brief          文字列値を取るオプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               オプションが出現した場合のみ書き込みます。既定値は解析前に呼び出し側で設定してください。\n
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_string
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_string(const char *short_name, const char *long_name,
                                                                      const char *value_name, const char *description,
                                                                      unsigned int flags, const char **storage);

    /**
     *  @brief          複数回指定できる int 値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int_array(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int *storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          複数回指定できる int 値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int_array(const char *short_name, const char *long_name,
                                                                         const char *value_name,
                                                                         const char *description, unsigned int flags,
                                                                         int *storage, size_t capacity,
                                                                         size_t *count_out);

    /**
     *  @brief          値の範囲を指定して、複数回指定できる int 値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int_array_range(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int *storage, size_t capacity, size_t *count_out, int min_value,
        int max_value);

    /**
     *  @brief          値の範囲を指定して、複数回指定できる int 値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int_array_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int_array_range(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, int *storage, size_t capacity, size_t *count_out, int min_value, int max_value);

    /**
     *  @brief          複数回指定できる int64_t 値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_option_int64_array_range() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int64_array(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int64_t *storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          複数回指定できる int64_t 値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_register_option_int64_array_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int64_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int64_array(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, int64_t *storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          値の範囲を指定して、複数回指定できる int64_t 値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_int64_array_range(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, int64_t *storage, size_t capacity, size_t *count_out,
        int64_t min_value, int64_t max_value);

    /**
     *  @brief          値の範囲を指定して、複数回指定できる int64_t 値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_int64_array_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int64_array_range(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, int64_t *storage, size_t capacity, size_t *count_out, int64_t min_value, int64_t max_value);

    /**
     *  @brief          複数回指定できる uint64_t 値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_option_uint64_array_range() を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_uint64_array(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, uint64_t *storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          複数回指定できる uint64_t 値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_register_option_uint64_array_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_uint64_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_uint64_array(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, uint64_t *storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          値の範囲を指定して、複数回指定できる uint64_t 値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_uint64_array_range(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, uint64_t *storage, size_t capacity, size_t *count_out,
        uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          値の範囲を指定して、複数回指定できる uint64_t 値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_uint64_array_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_uint64_array_range(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, uint64_t *storage, size_t capacity, size_t *count_out, uint64_t min_value,
        uint64_t max_value);

    /**
     *  @brief          複数回指定できる文字列値オプションを登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。\n
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_option_string_array(
        cplat_argparser *parser, const char *short_name, const char *long_name, const char *value_name,
        const char *description, unsigned int flags, const char **storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          複数回指定できる文字列値オプションを、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      short_name   短いオプション名 (`-x` 形式) です。@p long_name を指定する場合は NULL も指定できます。
     *  @param[in]      long_name    長いオプション名 (`--xxx` 形式) です。@p short_name を指定する場合は NULL も指定できます。
     *  @param[in]      value_name   usage に表示する値の名前です。NULL の場合は "VALUE" を使用します。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 回以上の出現を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。\n
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_OCCURRENCES) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_option_string_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_string_array(
        const char *short_name, const char *long_name, const char *value_name, const char *description,
        unsigned int flags, const char **storage, size_t capacity, size_t *count_out);

    /**
     *  @brief          int 値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int(cplat_argparser *parser, const char *name,
                                                                              const char *description,
                                                                              unsigned int flags, int *storage);

    /**
     *  @brief          int 値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int(const char *name, const char *description,
                                                                       unsigned int flags, int *storage);

    /**
     *  @brief          値の範囲を指定して、int 値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int_range(cplat_argparser *parser,
                                                                                    const char *name,
                                                                                    const char *description,
                                                                                    unsigned int flags, int *storage,
                                                                                    int min_value, int max_value);

    /**
     *  @brief          値の範囲を指定して、int 値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int_range(const char *name, const char *description,
                                                                             unsigned int flags, int *storage,
                                                                             int min_value, int max_value);

    /**
     *  @brief          int64_t 値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_positional_int64_range() を使用してください。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int64(cplat_argparser *parser,
                                                                                const char *name,
                                                                                const char *description,
                                                                                unsigned int flags, int64_t *storage);

    /**
     *  @brief          int64_t 値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_register_positional_int64_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int64
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int64(const char *name, const char *description,
                                                                         unsigned int flags, int64_t *storage);

    /**
     *  @brief          値の範囲を指定して、int64_t 値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int64_range(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, int64_t *storage,
        int64_t min_value, int64_t max_value);

    /**
     *  @brief          値の範囲を指定して、int64_t 値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int64_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int64_range(const char *name,
                                                                               const char *description,
                                                                               unsigned int flags, int64_t *storage,
                                                                               int64_t min_value, int64_t max_value);

    /**
     *  @brief          uint64_t 値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_positional_uint64_range() を使用してください。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_uint64(cplat_argparser *parser,
                                                                                 const char *name,
                                                                                 const char *description,
                                                                                 unsigned int flags, uint64_t *storage);

    /**
     *  @brief          uint64_t 値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_register_positional_uint64_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_uint64
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_uint64(const char *name, const char *description,
                                                                          unsigned int flags, uint64_t *storage);

    /**
     *  @brief          値の範囲を指定して、uint64_t 値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_uint64_range(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, uint64_t *storage,
        uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          値の範囲を指定して、uint64_t 値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_uint64_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_uint64_range(const char *name,
                                                                                const char *description,
                                                                                unsigned int flags, uint64_t *storage,
                                                                                uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          文字列値の位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。\n
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  位置引数は登録順にコマンド ラインの非オプション トークンへ割り当てます。\n
     *  任意 (REQUIRED なし) の位置引数の後に必須の位置引数を登録した場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_string(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, const char **storage);

    /**
     *  @brief          文字列値の位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます。
     *  @param[out]     storage      解析した値の格納先です。NULL を渡してはなりません。\n
     *                               位置引数が出現した場合のみ書き込みます。
     *                               既定値は解析前に呼び出し側で設定してください。\n
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_string
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_string(const char *name, const char *description,
                                                                          unsigned int flags, const char **storage);

    /**
     *  @brief          可変長の int 値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int_array(cplat_argparser *parser,
                                                                                    const char *name,
                                                                                    const char *description,
                                                                                    unsigned int flags, int *storage,
                                                                                    size_t capacity, size_t *count_out);

    /**
     *  @brief          可変長の int 値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int_array(const char *name, const char *description,
                                                                             unsigned int flags, int *storage,
                                                                             size_t capacity, size_t *count_out);

    /**
     *  @brief          値の範囲を指定して、可変長の int 値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int_array_range(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, int *storage,
        size_t capacity, size_t *count_out, int min_value, int max_value);

    /**
     *  @brief          値の範囲を指定して、可変長の int 値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int_array_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int_array_range(const char *name,
                                                                                   const char *description,
                                                                                   unsigned int flags, int *storage,
                                                                                   size_t capacity, size_t *count_out,
                                                                                   int min_value, int max_value);

    /**
     *  @brief          可変長の int64_t 値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_positional_int64_array_range() を使用してください。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int64_array(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, int64_t *storage,
        size_t capacity, size_t *count_out);

    /**
     *  @brief          可変長の int64_t 値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  int64_t の全範囲 (`INT64_MIN` から `INT64_MAX`) の値を受け付けます。\n
     *  int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  値に用途上の範囲がある場合は cplat_argparser_register_positional_int64_array_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int64_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int64_array(const char *name,
                                                                               const char *description,
                                                                               unsigned int flags, int64_t *storage,
                                                                               size_t capacity, size_t *count_out);

    /**
     *  @brief          値の範囲を指定して、可変長の int64_t 値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_int64_array_range(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, int64_t *storage,
        size_t capacity, size_t *count_out, int64_t min_value, int64_t max_value);

    /**
     *  @brief          値の範囲を指定して、可変長の int64_t 値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、int64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_int64_array_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int64_array_range(
        const char *name, const char *description, unsigned int flags, int64_t *storage, size_t capacity,
        size_t *count_out, int64_t min_value, int64_t max_value);

    /**
     *  @brief          可変長の uint64_t 値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_handle_register_positional_uint64_array_range() を使用してください。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_uint64_array(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, uint64_t *storage,
        size_t capacity, size_t *count_out);

    /**
     *  @brief          可変長の uint64_t 値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  uint64_t の全範囲 (0 から `UINT64_MAX`) の値を受け付けます。\n
     *  uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、格納先を変更しません。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *  値に用途上の範囲がある場合は cplat_argparser_register_positional_uint64_array_range() を使用してください。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_uint64_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_uint64_array(const char *name,
                                                                                const char *description,
                                                                                unsigned int flags, uint64_t *storage,
                                                                                size_t capacity, size_t *count_out);

    /**
     *  @brief          値の範囲を指定して、可変長の uint64_t 値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  次に割り当てる位置引数が本関数で登録した項目の場合、`-5` のような負の数は、
     *  短いオプションではなく位置引数として扱います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_uint64_array_range(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, uint64_t *storage,
        size_t capacity, size_t *count_out, uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          値の範囲を指定して、可変長の uint64_t 値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。\n
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。\n
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @param[in]      min_value    値の下限です。この値を含みます。
     *  @param[in]      max_value    値の上限です。この値を含みます。@p min_value 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *                  @p min_value が @p max_value より大きい場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コマンド ラインに現れた値が @p min_value 以上、@p max_value 以下であることを検査します。値ごとに検査します。\n
     *  解析前に @p storage へ設定した既定値は検査しません。\n
     *  範囲の外の値と、uint64_t で表現できない値は解析エラー (@ref CPLAT_ERR_OUT_OF_RANGE) になり、
     *  格納先を変更しません。エラーの説明には、登録した範囲が入ります。
     *  符号 `-` で始まる値も、同じ解析エラーになります。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_uint64_array_range
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_uint64_array_range(
        const char *name, const char *description, unsigned int flags, uint64_t *storage, size_t capacity,
        size_t *count_out, uint64_t min_value, uint64_t max_value);

    /**
     *  @brief          可変長の文字列値位置引数を登録します。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。
     *                               cplat_argparser_handle_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  可変長位置引数は 1 件だけ登録でき、位置引数列の末尾に配置する必要があります。
     *  本関数の後に別の位置引数を登録した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_string_array(
        cplat_argparser *parser, const char *name, const char *description, unsigned int flags, const char **storage,
        size_t capacity, size_t *count_out);

    /**
     *  @brief          可変長の文字列値位置引数を、プロセス共有の既定パーサーへ登録します。
     *  @param[in]      name         usage に表示する位置引数の名前です。NULL を渡してはなりません。
     *  @param[in]      description  usage に表示する説明文です。NULL も指定できます。
     *  @param[in]      flags        登録フラグです。@ref CPLAT_ARGPARSER_REQUIRED を指定できます
     *                               (1 個以上の位置引数を必須とします)。
     *  @param[out]     storage      解析した値を出現順に格納する配列です。NULL を渡してはなりません。
     *                               格納する文字列は argv 内の文字列を指します (コピーしません)。
     *                               寿命は argv に従います。
     *  @param[in]      capacity     @p storage の要素数です。1 以上を指定してください。
     *                               出現数が @p capacity を超えた場合は解析エラー
     *                               (@ref CPLAT_ERR_TOO_MANY_ARGUMENTS) になります。
     *  @param[out]     count_out    出現数の格納先です。NULL を渡してはなりません。
     *                               cplat_argparser_parse() の開始時に 0 へ初期化します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  登録エラーは内部にも記録され、cplat_argparser_get_register_error_count() でも確認できます。
     *  @see            cplat_argparser_handle_register_positional_string_array
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_string_array(const char *name,
                                                                                const char *description,
                                                                                unsigned int flags,
                                                                                const char **storage, size_t capacity,
                                                                                size_t *count_out);

    /**
     *  @brief          コマンド ラインを解析し、登録済みの格納先に結果を書き込みます。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_UNKNOWN_OPTION 、
     *                  @ref CPLAT_ERR_MISSING_VALUE 、
     *                  @ref CPLAT_ERR_UNEXPECTED_VALUE 、
     *                  @ref CPLAT_ERR_INVALID_INTEGER 、
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  @ref CPLAT_ERR_MISSING_REQUIRED 、
     *                  @ref CPLAT_ERR_DUPLICATE_OPTION 、
     *                  @ref CPLAT_ERR_TOO_MANY_ARGUMENTS 、
     *                  @ref CPLAT_ERR_TOO_MANY_OCCURRENCES のいずれかを返します。\n
     *                  解析エラーの場合は、検出した種別に対応する結果コードを返します。\n
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT は、@p parser が NULL の場合、
     *                  または cplat_argparser_handle_create() に渡した argc が 1 未満か
     *                  argv が NULL の場合に返します。
     *
     *  解析対象は cplat_argparser_handle_create() で受け取った argc と argv です。\n
     *  argv[0] はプログラム名として扱い、argv[1] 以降を解析します。\n
     *  解析する引数を差し替える場合は、ハンドルを生成し直してください。
     *
     *  解析エラーの対象名と位置は cplat_argparser_handle_get_error_target()、
     *  cplat_argparser_handle_get_error_index() で取得し、表示用のメッセージは
     *  cplat_argparser_handle_get_error_message() で組み立てられます。\n
     *  種別は戻り値を保持していない場合でも cplat_argparser_handle_get_error() で再取得できます。\n
     *  解析エラー時、エラー検出より前に処理した格納先には値が書き込まれています。
     *
     *  本関数は同一ハンドルで繰り返し呼び出せます (同じ argc と argv を解析し直します)。\n
     *  呼び出しの開始時に、フラグの格納先を 0 に、複数値オプションの出現数を 0 に初期化し、
     *  前回のエラー状態をクリアします。\n
     *  値付きオプションと位置引数の格納先は出現時のみ書き込むため、
     *  既定値は毎回の解析前に呼び出し側で設定してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_parse(cplat_argparser *parser);

    /**
     *  @brief          プロセス共有の既定パーサーでコマンド ラインを解析します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_UNKNOWN_OPTION 、
     *                  @ref CPLAT_ERR_MISSING_VALUE 、
     *                  @ref CPLAT_ERR_UNEXPECTED_VALUE 、
     *                  @ref CPLAT_ERR_INVALID_INTEGER 、
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  @ref CPLAT_ERR_MISSING_REQUIRED 、
     *                  @ref CPLAT_ERR_DUPLICATE_OPTION 、
     *                  @ref CPLAT_ERR_TOO_MANY_ARGUMENTS 、
     *                  @ref CPLAT_ERR_TOO_MANY_OCCURRENCES のいずれかを返します。
     *
     *  解析対象は cplat_argparser_init() で受け取った argc と argv です。\n
     *  解析する引数を差し替える場合は、cplat_argparser_init() から呼び出し直してください。
     *
     *  @see            cplat_argparser_handle_parse
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_parse(void);

    /**
     *  @brief          登録した項目が、直前の解析でコマンド ラインに指定されたかどうかを取得します。
     *  @param[in]      parser         引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      name           登録した項目の名前です。NULL を渡してはなりません。
     *  @param[out]     specified_out  指定の有無の格納先です。NULL を渡してはなりません。\n
     *                                 指定された場合は 1、指定されなかった場合は 0 を格納します。
     *  @return         @p name の項目が登録されている場合は @ref CPLAT_OK を返します。
     *  @return         @p parser 、@p name 、@p specified_out のいずれかが NULL の場合は
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。@p specified_out の指す先を変更しません。
     *  @return         @p name の項目が登録されていない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
     *                  @p specified_out の指す先を変更しません。
     *
     *  省略できる項目の指定の有無を判定する場合に使用します。
     *  整数の格納先には「未指定」を表す値がないため、格納先の既定値との比較では判定しないでください。\n
     *  整数に限らず、フラグ、文字列、配列を含むすべての種類の項目に使用できます。
     *
     *  名前は、登録のときに渡した文字列と完全に一致するものを照合します。大文字と小文字を区別します。\n
     *  オプションは、短い名前 (`-c`) と長い名前 (`--count`) のどちらでも問い合わせでき、同じ結果になります。
     *  先頭の `-` と `--` を含めて渡してください。\n
     *  位置引数は、登録した名前 (`service_id`) を渡してください。
     *
     *  「指定された」とは、直前の解析で、その項目がコマンド ラインに 1 回以上現れたことです。\n
     *  フラグ、複数回指定できるオプション、可変長位置引数は、1 回以上現れていれば 1 です。\n
     *  解析の前に呼び出した場合は、@ref CPLAT_OK を返し、0 を格納します。\n
     *  解析が失敗した場合は、誤りを検出するまでに現れた項目について 1 を格納します。
     *  値の変換に失敗した項目も、現れていれば 1 です。\n
     *  次の解析の開始で、すべての項目が 0 に戻ります。
     *
     *  @par            使用例
     *  @code{.c}
     *  // 省略できる 64 bit の位置引数と、指定の有無の判定
     *  int64_t service_id = 0;
     *  int service_id_specified = 0;
     *
     *  (void)cplat_argparser_handle_register_positional_int64(parser, "service_id", "サービス ID。", 0, &service_id);
     *  // ... 登録の誤りの確認、解析、解析の誤りの処理 ...
     *
     *  if (cplat_argparser_handle_is_specified(parser, "service_id", &service_id_specified) != CPLAT_OK)
     *  {
     *      // 名前の誤り。コーディングの誤りとして扱う
     *  }
     *  if (service_id_specified != 0)
     *  {
     *      // service_id を使う処理
     *  }
     *  @endcode
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_is_specified(const cplat_argparser *parser, const char *name,
                                                                   int *specified_out);

    /**
     *  @brief          登録した項目が、プロセス共有の既定パーサーの直前の解析で指定されたかどうかを取得します。
     *  @param[in]      name           登録した項目の名前です。NULL を渡してはなりません。
     *  @param[out]     specified_out  指定の有無の格納先です。NULL を渡してはなりません。\n
     *                                 指定された場合は 1、指定されなかった場合は 0 を格納します。
     *  @return         @p name の項目が登録されている場合は @ref CPLAT_OK を返します。
     *  @return         @p name または @p specified_out が NULL の場合は
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。@p specified_out の指す先を変更しません。
     *  @return         @p name の項目が登録されていない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
     *                  @p specified_out の指す先を変更しません。
     *
     *  名前の照合の規則と、解析の前、解析の失敗の後、次の解析の後の結果は、
     *  cplat_argparser_handle_is_specified() と同じです。
     *
     *  @par            使用例
     *  @code{.c}
     *  int count = 1; // 既定値
     *  int count_specified = 0;
     *
     *  (void)cplat_argparser_register_option_int_range("-c", "--count", "N", "繰り返し回数", 0, &count, 1, INT_MAX);
     *  // ... 登録の誤りの確認、解析、解析の誤りの処理 ...
     *
     *  // "-c" と "--count" のどちらで問い合わせても、同じ結果になる
     *  if (cplat_argparser_is_specified("--count", &count_specified) == CPLAT_OK && count_specified != 0)
     *  {
     *      // --count が指定された場合の処理
     *  }
     *  @endcode
     *
     *  @see            cplat_argparser_handle_is_specified
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_is_specified(const char *name, int *specified_out);

    /**
     *  @brief          直前の cplat_argparser_handle_parse() の解析エラー種別を取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は
     *                          @ref CPLAT_OK を返します。
     *  @return         解析エラー種別を返します。解析が成功した場合と未解析の場合は
     *                  @ref CPLAT_OK を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_get_error(const cplat_argparser *parser);

    /**
     *  @brief          プロセス共有の既定パーサーの、直前の解析エラー種別を取得します。
     *  @return         解析エラー種別を返します。解析が成功した場合と未解析の場合は
     *                  @ref CPLAT_OK を返します。
     *  @see            cplat_argparser_handle_get_error
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_get_error(void);

    /**
     *  @brief          直前の解析エラーの対象名を取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は NULL を返します。
     *  @return         エラーの対象を示す文字列 (オプション名、位置引数名、または該当トークン) を返します。\n
     *                  エラーがない場合と対象がない場合は NULL を返します。\n
     *                  返却する文字列はハンドルが所有します。次回の cplat_argparser_handle_parse()、
     *                  cplat_argparser_handle_set_validation_error()、または
     *                  cplat_argparser_handle_dispose() まで有効です。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_argparser_handle_get_error_target(const cplat_argparser *parser);

    /**
     *  @brief          プロセス共有の既定パーサーの、直前の解析エラーの対象名を取得します。
     *  @return         エラーの対象を示す文字列 (オプション名、位置引数名、または該当トークン) を返します。\n
     *                  エラーがない場合と対象がない場合は NULL を返します。\n
     *                  返却する文字列はパーサーが所有します。次回の cplat_argparser_parse()、
     *                  cplat_argparser_set_validation_error()、cplat_argparser_init()、または
     *                  プロセス終了時の自動解放まで有効です。
     *  @see            cplat_argparser_handle_get_error_target
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_argparser_get_error_target(void);

    /**
     *  @brief          直前の解析エラーが発生した argv のインデックスを取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は -1 を返します。
     *  @return         エラーを起こしたトークンの argv インデックスを返します。\n
     *                  エラーがない場合と、特定のトークンに対応しないエラー
     *                  (必須引数の欠落など) の場合は -1 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_get_error_index(const cplat_argparser *parser);

    /**
     *  @brief          プロセス共有の既定パーサーの、直前の解析エラーが発生した argv のインデックスを取得します。
     *  @return         エラーを起こしたトークンの argv インデックスを返します。\n
     *                  エラーがない場合と、特定のトークンに対応しないエラー
     *                  (必須引数の欠落など) の場合は -1 を返します。
     *  @see            cplat_argparser_handle_get_error_index
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_get_error_index(void);

    /**
     *  @brief          直前の解析エラーの内容を人間可読の 1 行メッセージとして組み立てます。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[out]     buffer       メッセージの格納先バッファーです。NULL を渡してはなりません。\n
     *                               常に NUL 終端します。
     *  @param[in]      buffer_size  @p buffer のバイト数です。1 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。\n
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL の場合、@p buffer には
     *                  切り詰めたメッセージを格納します。UTF-8 の文字の途中では切りません。
     *
     *  本 API は組み立てた文字列を返すだけで、表示は行いません。表示は呼び出し側で行ってください。
     *
     *  解析で検出した @ref CPLAT_ERR_OUT_OF_RANGE のメッセージには、登録した値の範囲が入ります。\n
     *  - 下限と上限のどちらも型の端ではない場合: `value of '--port' must be between 1 and 65535`
     *  - 上限が型の最大値の場合: `value of '--workers' must be at least 1`
     *  - 下限が型の最小値の場合: `value of '--offset' must be at most 100`
     *  - 範囲のない登録の場合 (型の最小値から最大値): `value of 'arg1' is out of range`
     *
     *  cplat_argparser_handle_set_validation_error() で記録した @ref CPLAT_ERR_OUT_OF_RANGE は、
     *  説明の文を省略した場合、範囲を含まない `is out of range` のメッセージになります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_get_error_message(const cplat_argparser *parser, char *buffer,
                                                                        size_t buffer_size);

    /**
     *  @brief          プロセス共有の既定パーサーの、直前の解析エラーのメッセージを組み立てます。
     *  @param[out]     buffer       メッセージの格納先バッファーです。NULL を渡してはなりません。\n
     *                               常に NUL 終端します。
     *  @param[in]      buffer_size  @p buffer のバイト数です。1 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *  @see            cplat_argparser_handle_get_error_message
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_get_error_message(char *buffer, size_t buffer_size);

    /**
     *  @brief          コマンドが独自に行った検証の誤りを、解析の誤りとして記録します。
     *  @param[in]      parser   対象のハンドル。NULL を渡してはなりません。
     *  @param[in]      error    誤りの種類。@ref CPLAT_ERR_UNKNOWN_OPTION 、@ref CPLAT_ERR_MISSING_VALUE 、
     *                           @ref CPLAT_ERR_UNEXPECTED_VALUE 、@ref CPLAT_ERR_INVALID_INTEGER 、
     *                           @ref CPLAT_ERR_OUT_OF_RANGE 、@ref CPLAT_ERR_MISSING_REQUIRED 、
     *                           @ref CPLAT_ERR_DUPLICATE_OPTION 、@ref CPLAT_ERR_TOO_MANY_ARGUMENTS 、
     *                           @ref CPLAT_ERR_TOO_MANY_OCCURRENCES のいずれか。
     *  @param[in]      target   誤りのある項目の名前 (例: "--pid")。NULL 可。
     *  @param[in]      message  表示する説明の文 (UTF-8)。NULL の場合は @p error と @p target から既定の文を作ります。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  記録した誤りは、解析の誤りと同じく、@ref cplat_argparser_handle_get_error 、
     *  @ref cplat_argparser_handle_get_error_target 、@ref cplat_argparser_handle_get_error_message で参照でき、
     *  @ref cplat_argparser_handle_print_error_messages が同じ書式 (`error: <説明>` と空行) で表示します。
     *  誤りの位置 (@ref cplat_argparser_handle_get_error_index) は -1 です。\n
     *  すでに記録された誤り (解析の誤りを含む) は、この誤りで置き換えます。次の解析の開始、再初期化、ハンドルの破棄で消えます。\n
     *  @p target と @p message は複製して保持します。複製に失敗した場合も @p error は記録し
     *  (対象名がない場合は `?`、説明の文がない場合は既定の文で表示します)、@ref CPLAT_ERR_OUT_OF_MEMORY を返します。\n
     *  @p parser が NULL、または @p error が上の値のいずれでもない場合は、何も記録せず
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            スレッド セーフ
     *  同じハンドルへの同時の呼び出しはできません。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_set_validation_error(cplat_argparser *parser, int error,
                                                                           const char *target, const char *message);

    /**
     *  @brief          既定のパーサーへ、コマンドが独自に行った検証の誤りを記録します。
     *  @param[in]      error    誤りの種類。@ref cplat_argparser_handle_set_validation_error と同じ値のいずれか。
     *  @param[in]      target   誤りのある項目の名前 (例: "--pid")。NULL 可。
     *  @param[in]      message  表示する説明の文 (UTF-8)。NULL の場合は既定の文を作ります。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *  @see            cplat_argparser_handle_set_validation_error
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_set_validation_error(int error, const char *target, const char *message);

    /**
     *  @brief          プログラム名を取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は NULL を返します。
     *  @return         生成オプションの program_name を返します。\n
     *                  program_name が未指定の場合は、生成時の argv[0] から求めたベース名を返します。\n
     *                  いずれも得られない場合は NULL を返します。\n
     *                  返却する文字列はハンドルが所有します。cplat_argparser_handle_dispose() まで有効です。
     *
     *  argv[0] から求めるベース名では、Linux と Windows で同じ名前になるよう、
     *  末尾の ".exe" を大文字小文字を区別せずに除去します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  プログラム名はハンドルの生成時に確定し、以後は変更されません。\n
     *  そのため、同一 @p parser に対しても、cplat_argparser_handle_dispose() 以外の操作
     *  (本関数どうしを含む) と同時に呼び出せます。\n
     *  cplat_argparser_handle_dispose() とは同時に呼び出さないでください。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_argparser_handle_get_program_name(const cplat_argparser *parser);

    /**
     *  @brief          プロセス共有の既定パーサーの、プログラム名を取得します。
     *  @return         cplat_argparser_init() の argv[0] から求めたベース名を返します。\n
     *                  得られない場合は NULL を返します。\n
     *                  返却する文字列はパーサーが所有します。次回の cplat_argparser_init() または
     *                  プロセス終了時の自動解放まで有効です。
     *  @see            cplat_argparser_handle_get_program_name
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  プログラム名を変更するのは cplat_argparser_init() だけです。\n
     *  そのため、cplat_argparser_init() 以外のプロセス共有パーサーの操作 (本関数どうしを含む) と
     *  同時に呼び出せます。\n
     *  cplat_argparser_init() はプログラム名を解放して再設定するため、本関数と同時に呼び出さないでください。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_argparser_get_program_name(void);

    /**
     *  @brief          登録内容から usage 文字列を組み立てます。
     *  @param[in]      parser             引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[out]     buffer             usage 文字列の格納先バッファーです。\n
     *                                 NULL の場合は @p required_size_out への必要サイズの出力のみを行います
     *                                 (このとき @p required_size_out に NULL を渡してはなりません)。\n
     *                                 NULL でない場合は常に NUL 終端します。
     *  @param[in]      buffer_size        @p buffer のバイト数です。@p buffer が NULL でない場合は 1 以上を指定してください。
     *                                     @p buffer が NULL の場合は無視します。
     *  @param[out]     required_size_out  NUL 終端を含む必要バイト数の格納先です。不要な場合は NULL も指定できます。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。\n
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL の場合、@p buffer には
     *                  切り詰めた usage を格納し、@p required_size_out (NULL でない場合) に必要サイズを出力します。
     *
     *  本 API は組み立てた文字列を返すだけで、表示は行いません。\n
     *  解析の成否とは独立に、登録完了後であればいつでも呼び出せます。
     *  解析前のヘルプ表示にも、解析後に呼び出し側で行うバリデーションのエラー報告にも使用できます。
     *
     *  プログラム名は生成オプションの program_name、未指定の場合は初期化時に
     *  argv[0] から求めたベース名、いずれも得られない場合は "{program}" を使用します。\n
     *  argv[0] から求めるベース名では、Linux と Windows で同じ名前になるよう、
     *  末尾の ".exe" を大文字小文字を区別せずに除去します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_get_usage(const cplat_argparser *parser, char *buffer,
                                                                size_t buffer_size, size_t *required_size_out);

    /**
     *  @brief          プロセス共有の既定パーサーの登録内容から usage 文字列を組み立てます。
     *  @param[out]     buffer             usage 文字列の格納先バッファーです。\n
     *                                     NULL の場合は @p required_size_out への必要サイズの出力のみを行います
     *                                     (このとき @p required_size_out に NULL を渡してはなりません)。\n
     *                                     NULL でない場合は常に NUL 終端します。
     *  @param[in]      buffer_size        @p buffer のバイト数です。@p buffer が NULL でない場合は 1 以上を指定してください。
     *                                     @p buffer が NULL の場合は無視します。
     *  @param[out]     required_size_out  NUL 終端を含む必要バイト数の格納先です。不要な場合は NULL も指定できます。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *  @see            cplat_argparser_handle_get_usage
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_get_usage(char *buffer, size_t buffer_size, size_t *required_size_out);

    /**
     *  @brief          登録内容から組み立てた usage を指定ストリームへ出力します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      stream  出力先ストリームです (stdout / stderr など)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  内部で cplat_argparser_handle_get_usage() を用いて usage 文字列を組み立ててから
     *  @p stream へ書き出します。固定長バッファーによる切り詰めは発生しません。\n
     *  解析の成否とは独立に、登録完了後であればいつでも呼び出せます。\n
     *  @p stream への書き込みの失敗は戻り値で返しません。呼び出し元が @p stream を `ferror()` で検査してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_print_usage(const cplat_argparser *parser, FILE *stream);

    /**
     *  @brief          プロセス共有の既定パーサーの usage を指定ストリームへ出力します。
     *  @param[in]      stream  出力先ストリームです (stdout / stderr など)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
     *
     *  @p stream への書き込みの失敗は戻り値で返しません。呼び出し元が @p stream を `ferror()` で検査してください。
     *
     *  @see            cplat_argparser_handle_print_usage
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_print_usage(FILE *stream);

    /**
     *  @brief          直前の解析エラーのメッセージを指定ストリームへ出力します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      stream  出力先ストリームです (stdout / stderr など)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。\n
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL の場合、切り詰めたメッセージを出力した上で返します。
     *
     *  内部で cplat_argparser_handle_get_error_message() を用いてエラー メッセージを組み立ててから、
     *  "error: {メッセージ}\n" の形式で @p stream へ書き出し、続けて区切りの空行を出力します。\n
     *  エラーがない場合は何も出力しません。\n
     *  @p stream への書き込みの失敗は戻り値で返しません。呼び出し元が @p stream を `ferror()` で検査してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_print_error_messages(const cplat_argparser *parser, FILE *stream);

    /**
     *  @brief          プロセス共有の既定パーサーの、直前の解析エラーのメッセージを出力します。
     *  @param[in]      stream  出力先ストリームです (stdout / stderr など)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  @p stream への書き込みの失敗は戻り値で返しません。呼び出し元が @p stream を `ferror()` で検査してください。
     *
     *  @see            cplat_argparser_handle_print_error_messages
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_print_error_messages(FILE *stream);

    /**
     *  @brief          register 系呼び出しで発生したエラーの件数を取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は 0 を返します。
     *  @return         これまでに対象の @p parser へ行った register 系呼び出しのうち、
     *                  @ref CPLAT_OK 以外を返した回数を返します。
     *
     *  明示 API の各 cplat_argparser_handle_register_*() は個別に結果コードを返します。
     *  呼び出し側は戻り値を都度確認せずに
     *  すべての登録を終えた後、本関数でまとめて成否を判定できます。\n
     *  0 より大きい場合は cplat_argparser_handle_get_register_error() 系 API で詳細を取得できます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT size_t CPLAT_API cplat_argparser_handle_get_register_error_count(const cplat_argparser *parser);

    /**
     *  @brief          プロセス共有の既定パーサーの、register 系呼び出しで発生したエラーの件数を取得します。
     *  @return         これまでに行った register 系呼び出しのうち、@ref CPLAT_OK 以外を返した回数を返します。
     *  @see            cplat_argparser_handle_get_register_error_count
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT size_t CPLAT_API cplat_argparser_get_register_error_count(void);

    /**
     *  @brief          register 系呼び出しで発生した @p index 件目のエラーの結果コードを取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は @ref CPLAT_OK を返します。
     *  @param[in]      index   取得するエラーの番号 (0 起点、発生順)。
     *  @return         @p index 件目のエラーの結果コードを返します。\n
     *                  @p index が cplat_argparser_handle_get_register_error_count() 以上の場合は
     *                  @ref CPLAT_OK を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_get_register_error(const cplat_argparser *parser, size_t index);

    /**
     *  @brief          プロセス共有の既定パーサーの、register 系エラーの結果コードを取得します。
     *  @param[in]      index   取得するエラーの番号 (0 起点、発生順)。
     *  @return         @p index 件目のエラーの結果コードを返します。\n
     *                  @p index が cplat_argparser_get_register_error_count() 以上の場合は
     *                  @ref CPLAT_OK を返します。
     *  @see            cplat_argparser_handle_get_register_error
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_get_register_error(size_t index);

    /**
     *  @brief          register 系呼び出しで発生した @p index 件目のエラーの対象名を取得します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL の場合は NULL を返します。
     *  @param[in]      index   取得するエラーの番号 (0 起点、発生順)。
     *  @return         エラーの対象を示す文字列 (オプション名または位置引数名) を返します。\n
     *                  @p index が範囲外の場合と対象がない場合は NULL を返します。\n
     *                  返却する文字列はハンドルが所有します。cplat_argparser_handle_dispose() まで有効です。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_argparser_handle_get_register_error_target(const cplat_argparser *parser,
                                                                                        size_t index);

    /**
     *  @brief          プロセス共有の既定パーサーの、register 系エラーの対象名を取得します。
     *  @param[in]      index   取得するエラーの番号 (0 起点、発生順)。
     *  @return         エラーの対象を示す文字列 (オプション名または位置引数名) を返します。\n
     *                  @p index が範囲外の場合と対象がない場合は NULL を返します。\n
     *                  返却する文字列はパーサーが所有します。次回の cplat_argparser_init() または
     *                  プロセス終了時の自動解放まで有効です。
     *  @see            cplat_argparser_handle_get_register_error_target
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT const char *CPLAT_API cplat_argparser_get_register_error_target(size_t index);

    /**
     *  @brief          register 系呼び出しで発生した @p index 件目のエラーを人間可読の 1 行メッセージとして組み立てます。
     *  @param[in]      parser       引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      index       取得するエラーの番号 (0 起点、発生順)。
     *                              cplat_argparser_handle_get_register_error_count() 以上を指定してはなりません。
     *  @param[out]     buffer       メッセージの格納先バッファーです。NULL を渡してはなりません。\n
     *                               常に NUL 終端します。
     *  @param[in]      buffer_size  @p buffer のバイト数です。1 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。\n
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL の場合、@p buffer には
     *                  切り詰めたメッセージを格納します。UTF-8 の文字の途中では切りません。
     *
     *  本 API は組み立てた文字列を返すだけで、表示は行いません。表示は呼び出し側で行ってください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_get_register_error_message(const cplat_argparser *parser,
                                                                                 size_t index, char *buffer,
                                                                                 size_t buffer_size);

    /**
     *  @brief          プロセス共有の既定パーサーの、register 系エラーのメッセージを組み立てます。
     *  @param[in]      index        取得するエラーの番号 (0 起点、発生順)。
     *                               cplat_argparser_get_register_error_count() 以上を指定してはなりません。
     *  @param[out]     buffer       メッセージの格納先バッファーです。NULL を渡してはなりません。\n
     *                               常に NUL 終端します。
     *  @param[in]      buffer_size  @p buffer のバイト数です。1 以上を指定してください。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *  @see            cplat_argparser_handle_get_register_error_message
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_get_register_error_message(size_t index, char *buffer,
                                                                          size_t buffer_size);

    /**
     *  @brief          register 系呼び出しで発生したエラーのメッセージを指定ストリームへ全件出力します。
     *  @param[in]      parser  引数パーサー ハンドルです。NULL を渡してはなりません。
     *  @param[in]      stream  出力先ストリームです (stdout / stderr など)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。\n
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL の場合、切り詰めたメッセージを出力した上で返します。
     *                  複数のメッセージのうち 1 件でも切り詰めた場合、または組み立てに失敗した場合は、
     *                  最初に起きた失敗の結果コードを返します。残りのメッセージの出力は続けます。
     *
     *  内部で cplat_argparser_handle_get_register_error_message() を用いてエラー メッセージを組み立ててから、
     *  発生順にすべて "error: {メッセージ}\n" の形式で @p stream へ書き出し、
     *  最後に区切りの空行を出力します。\n
     *  エラーがない場合は何も出力しません。\n
     *  @p stream への書き込みの失敗は戻り値で返しません。呼び出し元が @p stream を `ferror()` で検査してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p parser ハンドルに対する操作は同時に実行できます。\n
     *  同一 @p parser に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_print_register_error_messages(const cplat_argparser *parser,
                                                                                    FILE *stream);

    /**
     *  @brief          プロセス共有の既定パーサーの、register 系エラーのメッセージを全件出力します。
     *  @param[in]      stream  出力先ストリームです (stdout / stderr など)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  @p stream への書き込みの失敗は戻り値で返しません。呼び出し元が @p stream を `ferror()` で検査してください。
     *
     *  @see            cplat_argparser_handle_print_register_error_messages
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  プロセス共有のパーサーに対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_argparser_print_register_error_messages(FILE *stream);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_ARGPARSER_H */
