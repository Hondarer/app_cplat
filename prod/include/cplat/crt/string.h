/**
 *******************************************************************************
 *  @file           string.h
 *  @brief          string 系の CRT 関数を抽象化する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/04/22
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

#ifndef CPLAT_CRT_STRING_H
#define CPLAT_CRT_STRING_H

#include <stddef.h>
#include <stdarg.h>
#include <wchar.h>
#include <cplat/base/compiler.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_CRT
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          バッファー サイズ付き安全 strcpy (`strcpy_s` / `strlcpy` 相当) です。
     *  @param[out]     dest       コピー先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      src        コピー元文字列。NULL を渡してはなりません。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  バッファー不足時は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_strcpy(char *dest, size_t dest_size, const char *src);

    /**
     *  @brief          バッファー サイズ付き安全 strncpy です。
     *  @param[out]     dest       コピー先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      src        コピー元文字列 (null 終端)。NULL を渡してはなりません。
     *  @param[in]      count      コピーする最大文字数。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  コピー長が @p dest_size 以上の場合はエラーを返さず @p dest_size - 1 バイトに切り詰めて
     *  常に null 終端し、@ref CPLAT_OK を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_strncpy(char *dest, size_t dest_size, const char *src, size_t count);

    /**
     *  @brief          バッファー サイズ付き安全 strcat (`strcat_s` / `strlcat` 相当) です。
     *  @param[in,out]  dest       連結先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      src        連結する文字列。NULL を渡してはなりません。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  バッファー不足時は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_strcat(char *dest, size_t dest_size, const char *src);

    /**
     *  @brief          バッファー サイズ付き安全 strncat (`strncat_s` 相当) です。
     *  @param[in,out]  dest       連結先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      src        連結する文字列。NULL を渡してはなりません。
     *  @param[in]      count      @p src から連結する最大文字数。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  バッファー不足時は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  @p src から連結するのは先頭 @p count 文字までであり、結果は常に null 終端されます。\n
     *  連結結果が @p dest に収まらない場合は @p dest を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_strncat(char *dest, size_t dest_size, const char *src, size_t count);

    /**
     *  @brief          文字列を区切り文字で分割します (`strtok_r` / `strtok_s` ラッパー)。
     *  @param[in,out]  str      最初の呼び出しでは分割対象の文字列、2 回目以降は NULL を渡します。\n
     *                           分割対象の文字列は本関数によって書き換えられます。
     *  @param[in]      delim    区切り文字の集合 (null 終端)。NULL を渡してはなりません。
     *  @param[in,out]  saveptr  解析状態の保持先。NULL を渡してはなりません。\n
     *                           同一の分割操作を通じて同じポインターを渡してください。
     *  @return         次のトークンへのポインター。トークンがない場合は NULL を返します。
     *
     *  再入可能でない `strtok` の代替です。\n
     *  Linux では `strtok_r`、Windows では `strtok_s` を呼び出します。名前が異なるだけで意味は同じです。
     *
     *  @attention      本関数は @ref CPLAT_OK 系の戻り値規約の適用対象外です。
     *                  トークンへのポインターを返し、終了を NULL で表します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT char *CPLAT_API cplat_strtok_r(char *str, const char *delim, char **saveptr);

    /**
     *  @brief          1 行を空白で分け、各項目の先頭を配列へ格納します。
     *
     *  項目の個数に上限がある形式 (固定の個数、または末尾の項目を省略できる形式) に使用します。\n
     *  項目は、空白を含まない 1 [byte] 以上の並びです。\n
     *  項目を区切る空白は、半角空白 (0x20)、タブ (0x09)、垂直タブ (0x0B)、改ページ (0x0C)、復帰 (0x0D) の
     *  5 文字に固定します。判定はロケールの設定に依存しません。\n
     *  0x80 以上のバイトは空白として扱わないため、UTF-8 の文字の途中では分割しません。
     *  全角空白 (U+3000) は項目の一部です。\n
     *  連続する空白は 1 つの区切りです。行頭と行末の空白は無視します。空の項目はありません。
     *
     *  改行 (LF、0x0A) は区切りに含めません。LF を含む文字列は 1 行ではないものとして拒否します。\n
     *  複数の行にまたがる文字列が渡されたときに、項目の数が偶然一致して成功する経路を閉じるためです。\n
     *  @ref cplat_line_buffer_read で読んだ行には LF が含まれません。
     *
     *  成功時は、各項目の直後の空白 1 文字を NUL に書き換えます。\n
     *  各項目は NUL で終わる通常の文字列になり、@ref cplat_strcpy や `cplat_parse_*` へそのまま渡せます。\n
     *  失敗時は @p line 、@p fields 、@p field_count_out の指す先を変更しません。\n
     *  項目の不足は判定しません。呼び出し側が @p field_count_out の値を、期待する個数と比べてください。
     *
     *  @param[in,out]  line             分割する 1 行。NUL で終わる、書き換えてよい文字列を渡します。
     *                                   NULL を渡してはなりません。
     *  @param[out]     fields           各項目の先頭を格納する配列。NULL を渡してはなりません。\n
     *                                   成功時は、先頭から項目の個数だけ書き込みます。残りの要素は変更しません。
     *  @param[in]      fields_capacity  @p fields の要素数。1 以上を指定します。
     *  @param[out]     field_count_out  項目の個数の格納先。NULL を渡してはなりません。\n
     *                                   項目のない行 (空の行、空白だけの行) では 0 を格納します。
     *  @return         項目が 0 個以上、@p fields_capacity 個以下の場合は @ref CPLAT_OK を返します。
     *  @return         @p line 、@p fields 、@p field_count_out のいずれかが NULL の場合、
     *                  または @p fields_capacity が 0 の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  @return         @p line が LF を含む場合は @ref CPLAT_ERR_MULTIPLE_LINES を返します。
     *  @return         項目が @p fields_capacity 個を超える場合は @ref CPLAT_ERR_TOO_MANY_ARGUMENTS を返します。\n
     *                  LF を含み、かつ項目が @p fields_capacity 個を超える行では、
     *                  @ref CPLAT_ERR_MULTIPLE_LINES を返します。
     *
     *  @par            使用例
     *  @code{.c}
     *  // "server01 192.168.1.10 8080" を、名前、アドレス、ポート番号に読み込む
     *  char *fields[3];
     *  size_t field_count = 0U;
     *  sample_server server;
     *
     *  int rc = cplat_line_split_fields(line, fields, 3U, &field_count); // 4 個以上あれば失敗
     *  if (rc == CPLAT_OK && field_count != 3U)
     *  {
     *      rc = SAMPLE_ERR_FIELD_COUNT; // 項目の不足。利用側が定めるエラー
     *  }
     *  if (rc == CPLAT_OK)
     *  {
     *      rc = cplat_strcpy(server.name, sizeof server.name, fields[0]); // 収まらなければ失敗
     *  }
     *  if (rc == CPLAT_OK)
     *  {
     *      rc = cplat_strcpy(server.address, sizeof server.address, fields[1]);
     *  }
     *  if (rc == CPLAT_OK)
     *  {
     *      rc = cplat_parse_uint16_range(&server.port, fields[2], 10, 1U, 65535U);
     *  }
     *  if (rc == CPLAT_OK)
     *  {
     *      *server_out = server; // すべて成功した場合だけ反映
     *  }
     *  @endcode
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。解析の状態を関数の内部に持ちません。\n
     *  同じ行を複数のスレッドから同時に分割する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_line_split_fields(char *line, char **fields, size_t fields_capacity,
                                                       size_t *field_count_out);

    /**
     *  @brief          1 行から、項目を先頭から 1 個ずつ取り出します。
     *
     *  「コマンド名と残り全部」の形の入力と、末尾に任意の個数の項目が続く形式に使用します。\n
     *  項目と空白の定義、および LF を含む文字列を拒否する点は、@ref cplat_line_split_fields と同じです。
     *
     *  項目を取り出した場合は、項目の直後の空白 1 文字を NUL に書き換え、
     *  @p cursor の指す現在位置を、続く空白を読み飛ばした位置 (次の項目の先頭、または行の終端の NUL) へ進めます。\n
     *  進めた後の現在位置は、残りの文字列の先頭です。
     *  残りを 1 つの文字列として使う場合は、現在位置をそのまま使用してください。残りの末尾の空白は取り除きません。
     *
     *  項目の有無は、戻り値で判定します。\n
     *  現在位置から行末までに項目がない場合は @ref CPLAT_ERR_EOF を返します。
     *  行末に達した後に続けて呼び出しても、同じく @ref CPLAT_ERR_EOF を返します。\n
     *  @ref CPLAT_ERR_EOF は、行を読む @ref cplat_line_buffer_read が「読む行がない」ことを表すのと同じ結果コードです。
     *
     *  呼び出しのたびに、現在位置から行末までの LF の有無を確かめます。
     *  LF の判定は、項目の有無の判定より先に行います。
     *
     *  @param[in,out]  cursor     行の中の現在位置を指すポインターの格納先。
     *                             最初の呼び出しの前に、行の先頭を設定します。\n
     *                             @p cursor と、@p cursor の指す現在位置に NULL を渡してはなりません。\n
     *                             行は NUL で終わる、書き換えてよい文字列です。
     *  @param[out]     field_out  取り出した項目の先頭の格納先。NULL を渡してはなりません。\n
     *                             行末まで項目がない場合は NULL を格納します。
     *  @return         項目を取り出した場合は @ref CPLAT_OK を返します。
     *  @return         現在位置から行末までに項目がない場合は @ref CPLAT_ERR_EOF を返します。\n
     *                  @p field_out の指す先に NULL を格納し、現在位置を行の終端の NUL へ進めます。
     *                  行は書き換えません。
     *  @return         @p cursor 、@p cursor の指す現在位置、@p field_out のいずれかが NULL の場合は
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *                  行、現在位置、@p field_out の指す先を変更しません。
     *  @return         現在位置から行末までに LF を含む場合は @ref CPLAT_ERR_MULTIPLE_LINES を返します。
     *                  行、現在位置、@p field_out の指す先を変更しません。
     *
     *  @par            使用例
     *  @code{.c}
     *  // "2 entry_no_2 200 define_2-1 define2-2" のように、決まった項目の後に任意の個数の項目が続く行
     *  char *cursor = line;
     *  char *field = NULL;
     *  size_t define_count = 0U;
     *
     *  int rc = cplat_line_next_field(&cursor, &field); // 番号。項目がなければ CPLAT_ERR_EOF
     *  if (rc == CPLAT_OK)
     *  {
     *      rc = cplat_parse_uint32(&entry.number, field, 10);
     *  }
     *  // ... 名前と値も同じ形で取り出す ...
     *
     *  // 残りの項目を、なくなるまで取り出す
     *  if (rc == CPLAT_OK)
     *  {
     *      while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
     *      {
     *          if (define_count >= SAMPLE_DEFINE_MAX)
     *          {
     *              rc = SAMPLE_ERR_FIELD_COUNT; // 項目が多すぎる。利用側が定めるエラー
     *              break;
     *          }
     *          rc = cplat_strcpy(entry.defines[define_count], sizeof entry.defines[0], field);
     *          if (rc != CPLAT_OK)
     *          {
     *              break;
     *          }
     *          define_count++;
     *      }
     *      if (rc == CPLAT_ERR_EOF)
     *      {
     *          rc = CPLAT_OK; // 行末まで読めた
     *      }
     *  }
     *  @endcode
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。解析の状態を関数の内部に持ちません。\n
     *  同じ行を複数のスレッドから同時に分割する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_line_next_field(char **cursor, char **field_out);

    /**
     *  @brief          行のコメントを取り除きます。
     *
     *  1 行を読んだ後、項目に分ける前に使用します。\n
     *  コメントの開始文字は `#` に固定です。
     *  行頭にある `#` と、空白の直後にある `#` だけを、コメントの開始として扱い、そこから行末までを取り除きます。\n
     *  空白は、@ref cplat_line_split_fields と同じ 5 文字
     *  (半角空白、タブ、垂直タブ、改ページ、復帰) です。全角空白 (U+3000) は空白ではありません。\n
     *  項目の途中にある `#` (`color#2` や `300#` など) は、コメントの開始として扱いません。項目の一部です。\n
     *  引用符とエスケープは解釈しません。引用符の中にあっても、空白の直後の `#` はコメントの開始です。
     *  `\#` の `#` は、項目の途中の `#` です。
     *
     *  コメントがある場合は、コメントを始める最初の `#` の 1 文字だけを NUL に書き換えます。\n
     *  `#` の前の空白は取り除きません。項目の分割が行末の空白を無視するためです。\n
     *  領域は広げません。同じ行に 2 回呼び出しても、結果は変わりません。\n
     *  @ref cplat_line_buffer の `length` は更新しません。
     *  取り除いた後の長さが必要な場合は、呼び出し側が `strlen` で求めてください。
     *
     *  LF を含む文字列は 1 行ではないものとして拒否します。コメントの中の LF も対象です。
     *
     *  @param[in,out]  line  1 行。NUL で終わる、書き換えてよい文字列を渡します。NULL を渡してはなりません。\n
     *                        コメントがある場合は、コメントを始める `#` を NUL に書き換えます。
     *  @return         コメントを取り除いた場合、またはコメントがない場合は @ref CPLAT_OK を返します。
     *                  コメントのない行は変更しません。
     *  @return         @p line が NULL の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  @return         @p line が LF を含む場合は @ref CPLAT_ERR_MULTIPLE_LINES を返します。@p line を変更しません。
     *
     *  @par            使用例
     *  @code{.c}
     *  // 行コメント、行末コメント、空行のある定義ファイルを読む
     *  cplat_line_buffer line;
     *  int rc;
     *
     *  cplat_line_buffer_init(&line);
     *  while ((rc = cplat_line_buffer_read(&line, fp, 0U, NULL)) == CPLAT_OK)
     *  {
     *      sample_entry entry;
     *
     *      rc = cplat_line_strip_comment(line.data);
     *      if (rc != CPLAT_OK)
     *      {
     *          break;
     *      }
     *      if (cplat_line_is_blank(line.data) != 0)
     *      {
     *          continue; // 空行、行コメント、空白とコメントだけの行
     *      }
     *      rc = parse_entry_line(line.data, &entry); // 項目分割と変換
     *      if (rc != CPLAT_OK)
     *      {
     *          break; // 誤りのある行の番号は line.lines_read
     *      }
     *      // entry を使う処理
     *  }
     *  cplat_line_buffer_dispose(&line);
     *  // ループの後の rc が CPLAT_ERR_EOF であれば、ファイルの終わりまで読めています。
     *  @endcode
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。解析の状態を関数の内部に持ちません。\n
     *  同じ行を複数のスレッドから同時に書き換える場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_line_strip_comment(char *line);

    /**
     *  @brief          行が空行であるかどうかを判定します。
     *
     *  空行は、項目が 1 個もない行です。長さ 0 の行と、空白だけの行が該当します。\n
     *  空白は、@ref cplat_line_split_fields と同じ 5 文字
     *  (半角空白、タブ、垂直タブ、改ページ、復帰) です。全角空白 (U+3000) は空白ではありません。\n
     *  LF は空白に含めません。LF を含む行は空行ではないと判定するため、読み飛ばされずに後続の項目の分割へ渡り、
     *  そこで @ref CPLAT_ERR_MULTIPLE_LINES として検出されます。
     *
     *  コメントは判定しません。行コメントを空行として扱うには、先に @ref cplat_line_strip_comment を呼び出してください。\n
     *  本関数が 1 を返す行は、@ref cplat_line_split_fields で項目の個数が 0 になり、
     *  @ref cplat_line_next_field の最初の呼び出しが @ref CPLAT_ERR_EOF を返す行と一致します。
     *
     *  @param[in]      line  判定する 1 行 (NUL 終端)。書き換えません。\n
     *                        NULL を指定できます。NULL の場合は 0 を返します。
     *                        後続の関数が @ref CPLAT_ERR_INVALID_ARGUMENT として検出します。
     *  @return         長さ 0 の行、または空白だけの行の場合は 1 を返します。
     *  @return         空白以外の文字を 1 文字以上含む行の場合は 0 を返します。
     *                  LF を含む行と、@p line が NULL の場合も 0 を返します。
     *  @note           戻り値は共通結果コードではなく、判定の結果そのものです。
     *
     *  @par            使用例
     *  @code{.c}
     *  rc = cplat_line_strip_comment(line.data); // 先にコメントを取り除く
     *  if (rc == CPLAT_OK && cplat_line_is_blank(line.data) != 0)
     *  {
     *      continue; // 空行、行コメント、空白とコメントだけの行を読み飛ばす
     *  }
     *  @endcode
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_line_is_blank(const char *line);

    /**
     *  @brief          文字列を複製します (`strdup` / `_strdup` ラッパー)。
     *  @param[in]      src  複製元の文字列 (null 終端)。NULL を渡した場合は NULL を返します。
     *  @return         複製した文字列へのポインター。確保に失敗した場合は NULL を返します。
     *
     *  MSVC では `strdup` が非推奨 (C4996) であり `_strdup` が正の名前です。\n
     *  本関数はその名前の差異を吸収します。
     *
     *  返却した領域は @ref cplat_free で解放してください。
     *
     *  @attention      本関数は @ref CPLAT_OK 系の戻り値規約の適用対象外です。
     *                  複製した領域へのポインターを返し、失敗を NULL で表します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT char *CPLAT_API cplat_strdup(const char *src);

    /**
     *  @brief          大文字小文字を無視して 2 つの文字列を比較します。
     *  @param[in]      lhs  比較する 1 つ目の文字列。NULL を指定できます。
     *  @param[in]      rhs  比較する 2 つ目の文字列。NULL を指定できます。
     *  @return         @p lhs が小さいとき -1、一致するとき 0、@p lhs が大きいとき 1 を返します。
     *
     *  POSIX の `strcasecmp` と Windows の `_stricmp` の名前差と locale 差を吸収します。\n
     *  ASCII の `A` から `Z` だけを対応する小文字へ畳み、`setlocale` には依存しません。\n
     *  非 ASCII バイトは符号なしバイトとして比較し、Unicode の大文字小文字畳み込みはしません。\n
     *  両方 NULL のときは 0、@p lhs のみ NULL のときは -1、@p rhs のみ NULL のときは 1 を返します。
     *
     *  @attention      本関数は @ref CPLAT_OK 系の戻り値規約の適用対象外です。
     *                  比較結果そのものを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_strcasecmp(const char *lhs, const char *rhs);

    /**
     *  @brief          大文字小文字を無視して、先頭の指定バイト数まで文字列を比較します。
     *  @param[in]      lhs    比較する 1 つ目の文字列。NULL を指定できます。
     *  @param[in]      rhs    比較する 2 つ目の文字列。NULL を指定できます。
     *  @param[in]      count  比較する最大バイト数。0 のときは引数が NULL であっても 0 を返します。
     *  @return         @p lhs が小さいとき -1、一致するとき 0、@p lhs が大きいとき 1 を返します。
     *
     *  POSIX の `strncasecmp` と Windows の `_strnicmp` の名前差と locale 差を吸収します。\n
     *  比較規則は @ref cplat_strcasecmp と同じです。\n
     *  @p count が 0 でないとき、両方 NULL なら 0、@p lhs のみ NULL なら -1、@p rhs のみ NULL なら 1 を返します。
     *
     *  @attention      本関数は @ref CPLAT_OK 系の戻り値規約の適用対象外です。
     *                  比較結果そのものを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_strncasecmp(const char *lhs, const char *rhs, size_t count);

    /**
     *  @brief          バッファー サイズ付き安全 wcscpy (`wcscpy_s` 相当) です。
     *  @param[out]     dest       コピー先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ (wchar_t 単位)。0 を渡してはなりません。
     *  @param[in]      src        コピー元ワイド文字列。NULL を渡してはなりません。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  バッファー不足時は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_wcscpy(wchar_t *dest, size_t dest_size, const wchar_t *src);

    /**
     *  @brief          文字列から書式化データを読み取ります (`sscanf` の危険な書式を拒否する版)。
     *  @param[in]      buffer  スキャン対象の文字列。NULL を渡してはなりません。
     *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[out]     ...     変換結果の格納先。
     *  @return         変換した項目数を返します。最初の変換の前に入力が尽きた場合は EOF を返します。
     *  @return         拒否する変換指定を書式が含む場合は、入力を読まずに EOF を返します。
     *
     *  @warning        標準の `sscanf` と異なり、次の変換指定を含む書式を拒否します。\n
     *                  拒否した場合は、入力を読まず、格納先を変更せず、EOF を返します。\n
     *                  戻り値は、必ず期待する変換数と比べてください。\n
     *                  - 幅のない `%s`、`%[`、`%S` (`%ls`、`%l[` を含みます)\n
     *                  - 割り当て修飾子 `m` を含む変換指定 (`%ms` など)
     *
     *  @warning        拒否されない書式にも、使ってはならないものがあります。\n
     *                  使ってよい変換指定は、型に収まる幅を付けた整数 (`%2x`、`%4d` など)、
     *                  幅を省略した `%c`、`%n`、`%%`、`*` を付けた読み飛ばしだけです。\n
     *                  文字列の取り出しには @ref cplat_line_split_fields または @ref cplat_line_next_field と
     *                  @ref cplat_strcpy を、幅を決められない数値には `cplat_parse_*` を使ってください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_sscanf(const char *buffer, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(scanf, 2, 3)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          文字列から書式化データを読み取ります (@ref cplat_sscanf の `va_list` 版)。
     *  @param[in]      buffer  スキャン対象の文字列。NULL を渡してはなりません。
     *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      args    書式引数リスト。
     *  @return         変換した項目数を返します。最初の変換の前に入力が尽きた場合は EOF を返します。
     *  @return         拒否する変換指定を書式が含む場合は、入力を読まずに EOF を返します。
     *
     *  @warning        標準の `sscanf` と異なり、次の変換指定を含む書式を拒否します。\n
     *                  拒否した場合は、入力を読まず、格納先を変更せず、EOF を返します。\n
     *                  戻り値は、必ず期待する変換数と比べてください。\n
     *                  - 幅のない `%s`、`%[`、`%S` (`%ls`、`%l[` を含みます)\n
     *                  - 割り当て修飾子 `m` を含む変換指定 (`%ms` など)
     *
     *  @warning        拒否されない書式にも、使ってはならないものがあります。\n
     *                  使ってよい変換指定は、型に収まる幅を付けた整数 (`%2x`、`%4d` など)、
     *                  幅を省略した `%c`、`%n`、`%%`、`*` を付けた読み飛ばしだけです。\n
     *                  文字列の取り出しには @ref cplat_line_split_fields または @ref cplat_line_next_field と
     *                  @ref cplat_strcpy を、幅を決められない数値には `cplat_parse_*` を使ってください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vsscanf(const char *buffer, const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(scanf, 2, 0)))
#endif /* COMPILER_GCC */
        ;

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CRT_STRING_H */
