# cplat API チート シート

## 概要

本チート シートは、`app/` 配下のコードで生の CRT / POSIX / Win32 API を書こうとしたときに、対応する cplat の代替関数を素早く引くための一覧です。  
同時に、cplat が公開する API 全体を用途から引ける逆引き辞書でもあります。  
規範本文と根拠は [coding-guideline.md](coding-guideline.md) の「[ラッパーの設計方針](coding-guideline.md#ラッパーの設計方針)」「[危険な標準関数とマクロの代替](coding-guideline.md#危険な標準関数とマクロの代替)」に集約されています。  
本チート シートは対応表の抽出であり、規範としての正本は `coding-guideline.md` です。  
各機能が満たす要件と、その解決策としての機能の説明は [機能仕様](functional-spec/README.md) を参照してください。  
公開 API の宣言とシグネチャは、[`prod/include/`](../prod/include/) 配下のヘッダーを正本とします。  
コード、コーディング規範、または本チート シートに不一致がある場合は、正本を確認したうえで同じ変更の中で一致させてください。

表は 3 種類に分かれます。

- **危険な標準関数とマクロの代替**: 境界検査または失敗通知を欠く標準関数とマクロで、`app/` 配下の管理対象コードでの直接使用を禁止しています。
- **プラットフォーム抽象ラッパー**: 危険ではないものの、Linux / Windows の挙動差 (共有モード、UTF-8 パス、64bit オフセットなど) を吸収するために cplat 側で提供しているラッパーです。
- **独自機能 API**: 単一の生 API とは 1 対 1 で対応しない cplat 独自の機能です。「生の構文」列には、対応する生の関数がある場合はその名前を、ない場合は用途を記載します。

外部 OSS 由来のコード (`app/lua`、`app/sqlite`、`app/cjson`、`app/zlib`、`app/openssl`) はいずれの表も対象外です。

> [!NOTE]
> `memcpy` / `memmove` / `memset` / `strcmp` / `strncmp` / `memcmp` / 単純な `malloc` 呼出 / `printf` など、両プラットフォームで挙動が同じで境界検査の欠落もない関数には、cplat はラッパーを作りません。
> 詳細は [coding-guideline.md の「ラッパーを作らないもの」](coding-guideline.md#ラッパーを作らないもの) を参照してください。

## 危険な標準関数とマクロの代替

対象ヘッダー: `cplat/crt/string.h`、`cplat/crt/stdio.h`、`cplat/crt/stdlib.h`、`cplat/crt/select.h`、`cplat/base/error_message.h`

### 文字列操作

Table: 危険な標準文字列操作 API と cplat 代替関数

| 生 API | 問題 | cplat 代替 |
|---|---|---|
| `strcpy` | コピー先の容量を受け取らず、境界を検査しません。 | `cplat_strcpy(dest, dest_size, src)` |
| `strncpy` | コピー元が `count` 以上のとき null 終端しません。`count` は宛先容量ではなく最大コピー文字数 | 文字列全体をコピーするなら `cplat_strcpy`、意図的に切り詰めるなら `cplat_strncpy(dest, dest_size, src, count)` |
| `strcat` | 連結先の容量を受け取らず、境界を検査しません。 | `cplat_strcat(dest, dest_size, src)` |
| `strncat` | 連結先の容量を受け取らない。`count` は連結元から読む最大文字数であり、終端の 1 バイトも別に必要 | `cplat_strncat(dest, dest_size, src, count)` |
| `wcscpy` | `strcpy` と同じ | `cplat_wcscpy(dest, dest_size, src)` |
| `strdup` / `_strdup` | MSVC では `strdup` が非推奨 (C4996) であり名前が異なります。 | `cplat_strdup(src)` |
| `strtok` | 解析状態をライブラリ内の静的変数に持ち、再入できません。 | `cplat_strtok_r(str, delim, saveptr)`。空白区切りの場合は `cplat_line_split_fields` / `cplat_line_next_field` ([空白で区切られた行を項目に分ける](#空白で区切られた行を項目に分ける) を参照) |
| `strtok_r` / `strtok_s` | Linux と Windows で名前が異なり、直接呼び出すと呼び出し側にプラットフォームごとの分岐が必要になります。 | 同上 |
| `gets` | 宛先の容量を指定できません。C11 で標準から削除された | `cplat_line_buffer_read` (既定)、`cplat_fgets` (固定長) |

### 書式化・行入力

Table: 標準の書式化・行入力 API と cplat 代替関数

| 生 API | 問題 | cplat 代替 |
|---|---|---|
| `fgets` | 切り詰めと EOF を戻り値で区別できず、改行の有無を呼び出し側が判定する必要がある | `cplat_line_buffer_read` (既定)、`cplat_fgets` (固定長) |
| `sprintf` / `vsprintf` | 出力先の容量を受け取らず、境界を検査しません。 | `cplat_snprintf(dest, dest_size, format, ...)` / `cplat_vsnprintf` |
| `snprintf` / `vsnprintf` | 境界は検査するが、切り詰めの検出を呼び出し側の戻り値検査に委ねている | `cplat_snprintf` / `cplat_vsnprintf` (戻り値は文字数ではなく共通結果コード) |
| `scanf` / `fscanf` と各 `v*` 版 | 幅を指定しない `%s` が境界外書き込みを起こす。幅のない数値は桁あふれを起こし、項目の切れ目も見落とす。書式と入力が合わないと、行の途中まで読んだ状態で戻る | `cplat_line_buffer_read` で 1 行を読んでから解析する |
| `sscanf` / `vsscanf` | 幅を指定しない `%s` が境界外書き込みを起こす。幅のない数値は桁あふれを起こし、項目の切れ目も見落とす | `cplat_sscanf(buffer, format, ...)` / `cplat_vsscanf`。用途は固定幅の数値と区切り文字の照合に限る |

`cplat_sscanf` と `cplat_vsscanf` は、標準の `sscanf` と異なり、次の変換指定を含む書式を拒否します。  
拒否した場合は、入力を読まず、格納先を変更せず、`EOF` を返します。戻り値は、必ず期待する変換数と比べてください。

- 幅のない `%s`、`%[`、`%S` (`%ls`、`%l[` を含みます)
- 割り当て修飾子 `m` を含む変換指定 (`%ms` など)

代入を抑止する `*` が付いた変換指定 (`%*s` など) は拒否しません。  
使ってよい変換指定は、型に収まる幅を付けた整数 (`%2x`、`%4d` など)、幅を省略した `%c`、`%n`、`%%`、`*` を付けた読み飛ばしだけです。  
呼び出しの直前には、`安全な scanf 書式:` で始まるコメントで、書式が安全である理由を記載します。  
詳細は [cplat コーディング規範](coding-guideline.md) の「scanf 系ラッパー」を参照してください。

### 数値変換

Table: 標準数値変換 API と cplat 代替関数

| 生 API | 問題 | cplat 代替 |
|---|---|---|
| `atoi` / `atol` / `atoll` / `atof` | 変換の失敗を通知せず、範囲外の入力が未定義動作になります。 | `cplat_parse_int` / `cplat_parse_int64` / `cplat_parse_double` |
| `strtol` / `strtoll` / `strtoul` / `strtoull` / `strtod` | 完全消費と `errno` の検査を呼び出し側に委ねており、検査を省略しても失敗が表面化しません。 | `cplat_parse_int` / `cplat_parse_int64` / `cplat_parse_uint64` / `cplat_parse_double` |

固定幅整数には、符号付きの `cplat_parse_int8` / `cplat_parse_int16` / `cplat_parse_int32` / `cplat_parse_int64` と、符号なしの `cplat_parse_uint8` / `cplat_parse_uint16` / `cplat_parse_uint32` / `cplat_parse_uint64` を使用します。  
基本整数型には `cplat_parse_char` / `cplat_parse_schar` / `cplat_parse_uchar`、`cplat_parse_short` / `cplat_parse_ushort`、`cplat_parse_int` / `cplat_parse_uint`、`cplat_parse_longlong` / `cplat_parse_ulonglong` を使用します。  
基本型の API は対応する固定幅整数の API へ委譲し、最終的な解析は符号付き・符号なしの 64 bit で行います。  
char 系は 8 bit、short 系は 16 bit、int 系は 32 bit、long long 系は 64 bit とし、char は符号付きです。  
対象環境は x86_64 の Linux/GCC と Windows/MSVC です。  
基本整数型への変換は、失敗時に出力先を変更しません。

8 / 16 / 32 bit の変換は、値が型の範囲に収まることを確認し、成功時だけ出力先を更新します。

`cplat_parse_uint8` / `cplat_parse_uint16` / `cplat_parse_uint32` / `cplat_parse_uint64` は、先頭空白の後の負号を、`"-0"` も含めて範囲外エラーとして拒否します。

`strtoull` が負値を符号なしの折り返し値として受け付ける挙動とは異なります。  
幅が処理系に依存する `long` を返す変換 API は提供しません。

値に用途上の下限と上限がある場合は、範囲付きの関数を使用します。変換の後に、利用側で範囲を検査しません。  
整数の変換関数のそれぞれに、名前の末尾へ `_range` を付けた関数があります。`cplat_parse_double` にはありません。

Table: 範囲を指定する整数変換の関数

| 結果の型 | 関数 |
|---|---|
| 固定幅の符号付き整数 | `cplat_parse_int8_range` / `cplat_parse_int16_range` / `cplat_parse_int32_range` / `cplat_parse_int64_range` |
| 固定幅の符号なし整数 | `cplat_parse_uint8_range` / `cplat_parse_uint16_range` / `cplat_parse_uint32_range` / `cplat_parse_uint64_range` |
| 基本整数型 | `cplat_parse_char_range` / `cplat_parse_schar_range` / `cplat_parse_uchar_range`、`cplat_parse_short_range` / `cplat_parse_ushort_range`、`cplat_parse_int_range` / `cplat_parse_uint_range`、`cplat_parse_longlong_range` / `cplat_parse_ulonglong_range` |

シグネチャは、対応する関数の引数の後に、下限 `min_value` と上限 `max_value` を加えた形です (例: `cplat_parse_uint16_range(value_out, text, base, min_value, max_value)`)。下限と上限の型は、結果の型と同じです。  
下限と上限は、どちらもその値を含みます。値が範囲の外にある場合は、型の範囲を超える場合と同じく `CPLAT_ERR_OUT_OF_RANGE` を返します。  
下限が上限より大きい場合は `CPLAT_ERR_INVALID_ARGUMENT` を返します。  
文字列の解釈の規則は、対応する関数と同じです。範囲付きの関数は、すべての型で、失敗時に出力先を変更しません。

### 空白で区切られた行を項目に分ける

対象ヘッダー: `cplat/crt/string.h`

Table: 空白で区切られた行を項目に分ける関数

| 目的 | cplat API | 要点 |
|---|---|---|
| 1 行を空白で分け、各項目の先頭を配列に格納する | `cplat_line_split_fields(line, fields, fields_capacity, field_count_out)` | 項目の個数に上限がある形式に使う。項目が `fields_capacity` 個を超えると `CPLAT_ERR_TOO_MANY_ARGUMENTS` を返す。項目の不足は判定しないため、利用側が `*field_count_out` を期待する個数と比べる。失敗時は行と出力を変更しない |
| 1 行から、項目を先頭から 1 個ずつ取り出す | `cplat_line_next_field(cursor, field_out)` | 「コマンド名と残り全部」の形と、末尾に任意の個数の項目が続く形式に使う。項目がなくなると `CPLAT_ERR_EOF` を返し、`*field_out` に NULL を格納する。取り出した後の `*cursor` は、残りの文字列の先頭を指す |

- 行は NUL で終わる、書き換えてよい文字列です。どちらの関数も、項目の直後の空白 1 文字を NUL に書き換えます。各項目は `cplat_strcpy` や `cplat_parse_*` へそのまま渡せます。
- 項目を区切る空白は、半角空白、タブ、垂直タブ、改ページ、復帰の 5 文字に固定で、ロケールの設定に依存しません。0x80 以上のバイトと全角空白は、項目の一部です。
- 連続する空白は 1 つの区切りです。行頭と行末の空白は無視します。引用符とエスケープは解釈しません。
- 改行 (LF) を含む入力は 1 行ではないものとして扱い、`CPLAT_ERR_MULTIPLE_LINES` を返します。標準入力やファイルは、`cplat_line_buffer_read` で 1 行を読んでから分割します。
- 項目がなくなるまで取り出す処理は、`while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)` の形で書きます。ループを抜けた後の `rc` が `CPLAT_ERR_EOF` であれば、行末まで読めています。

使用例は [cplat コーディング規範](coding-guideline.md) の「空白区切りの項目分割」を参照してください。

### 行のコメントを取り除く、空行を判定する

対象ヘッダー: `cplat/crt/string.h`

Table: 行のコメントを取り除く関数と空行を判定する関数

| 目的 | cplat API | 要点 |
|---|---|---|
| 行のコメントを取り除く | `cplat_line_strip_comment(line)` | コメントを始める `#` の 1 文字を NUL に書き換える。`#` の前の空白は残る。コメントのない行は変更しない。領域は広げない。LF を含む行は `CPLAT_ERR_MULTIPLE_LINES` を返し、行を変更しない |
| 空行を判定する | `cplat_line_is_blank(line)` | 長さ 0 の行、または空白だけの行であれば 1、そうでなければ 0 を返す。戻り値は共通結果コードではない。LF を含む行と NULL は 0。コメントは判定しない |

> [!IMPORTANT]
> コメントの開始文字は `#` に固定です。行頭にある `#` と、空白 (項目分割と同じ 5 文字) の直後にある `#` だけが、コメントの開始です。  
> 項目の途中にある `#` (`color#2`、`300#` など) は項目の一部で、取り除きません。  
> 引用符とエスケープは解釈しません。引用符の中にあっても、空白の直後の `#` から後ろを取り除きます。

- 1 行を読んだ後、項目に分ける前に、`cplat_line_strip_comment`、`cplat_line_is_blank` の順で呼び出します。行コメントは、コメントを取り除いた後に空行として読み飛ばせます。
- `cplat_line_is_blank` が 1 を返す行は、`cplat_line_split_fields` で項目の個数が 0 になる行と一致します。
- `cplat_line_buffer` の `len` は更新されません。取り除いた後の長さは `strlen` で求めます。

使用例は [cplat コーディング規範](coding-guideline.md) の「行のコメントと空行の読み飛ばし」を参照してください。

### エラー文字列化

Table: 標準エラー文字列化 API と cplat 代替関数

| 生 API | 問題 | cplat 代替 |
|---|---|---|
| `strerror` | 戻り値の生存期間が処理系依存で、スレッド セーフとは限らない。再入可能版は `strerror_r` と `strerror_s` で名前と引数が異なります。 | `cplat_error_message(buf, buf_size, &error)` |

### メモリ確保

Table: 標準メモリ確保 API と cplat 代替関数

| 生 API | 問題 | cplat 代替 |
|---|---|---|
| `malloc` | 単一オブジェクト、バイト バッファーの確保に使用します。長さ 0 の戻り値が処理系定義 | `cplat_malloc(size)` (ゼロ初期化しない) / `cplat_malloc_zerofill(size)` (ゼロ初期化する) |
| `calloc` | `malloc(count * size)` は乗算の回り込みを検出しません。 | `cplat_calloc(count, size)` (乗算オーバーフローを検査し、ゼロ初期化する) |
| `realloc` | 失敗時の受け方と長さ 0 の扱いを呼び出し側に委ねている | `cplat_realloc(ptr, count, size)` / `cplat_realloc_zerofill(ptr, old_count, count, size)` |
| `free` | 共有ライブラリの境界をまたぐと、確保側と解放側で C ランタイムのヒープが一致しない場合がある | `cplat_free(ptr)` |

> [!IMPORTANT]
> `cplat_realloc` / `cplat_realloc_zerofill` は要素数とサイズを分けて受け取る 3 引数 (`_zerofill` 版は 4 引数) であり、`realloc(ptr, size)` を機械的に置換すると引数の位置に不整合が生じます。
> `cplat_realloc(ptr, 0, size)` は元の領域を解放せずに NULL を返します。標準の `realloc(ptr, 0)` とは異なる扱いです。

### ファイル記述子集合

Table: ファイル記述子集合操作マクロと cplat 代替マクロ

| 生 API | 問題 | cplat 代替 |
|---|---|---|
| `FD_SET` | 追加する FD が集合の容量に収まるかを検査せず、Linux では集合の領域外へ書き込む。Windows では満杯の集合への追加を通知せず破棄する | `CPLAT_FD_SET(fd, &set)` (追加できない場合は `CPLAT_ASSERT` で異常終了) |

`CPLAT_FD_SET()` が検査する上限はプラットフォームで異なります。  
Linux は FD の値が `0` 以上 `FD_SETSIZE` 未満であること、Windows は集合が保持する SOCKET の数が `FD_SETSIZE` 未満であることを検査します。

## プラットフォーム抽象ラッパー

危険関数には該当しませんが、Linux / Windows の挙動差を吸収するため、`app/` 配下のコードでは生 API ではなくラッパーを使用します。

### 標準 I/O・ファイル操作

対象ヘッダー: `cplat/crt/stdio.h`

Table: 標準 I/O・ファイル操作 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `fopen` | `cplat_fopen(path, modes, detail_out)` | パスは UTF-8 を受け取り、Windows 内部で `_wfsopen` を `_SH_DENYNO` 指定で呼び出し Linux と同じ共有可の既定にします。不正な UTF-8 は置換せず、結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知します。 |
| `freopen` | `cplat_freopen(path, modes, stream, detail_out)` | `fopen` と同じ共有モード吸収。テキスト/バイナリ モード フラグは元の `stream` を引き継ぐ。不正な UTF-8 は置換せず、結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知します。 |
| `fclose` | `cplat_fclose(stream, detail_out)` | OS エラー詳細を `detail_out` へ格納する以外は元の戻り値規約 (0/EOF) を保持 |
| `fflush` | `cplat_fflush(stream, detail_out)` | 同上 |
| `gets` / `fgets` | `cplat_line_buffer_init(buffer)`、`cplat_line_buffer_read(buffer, stream, max_size, detail_out)`、`cplat_line_buffer_dispose(buffer)` | `cplat_line_buffer` を初期化し、行ごとに再利用して最後に破棄します。終端の NUL を含む上限 (0 を指定すると 4096 バイト) を超えた行は読み捨てます。この領域で最初に読む行だけ、行頭の UTF-8 BOM を除去します。途中の NUL も `len` に含めます。 |
| `fgets` | `cplat_fgets(dest, dest_size, stream, detail_out)` | ヒープを使えない経路や固定長で足りる用途に使います。宛先に収まらない行は行末まで読み捨て、宛先を空にして `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。NUL の検出には `cplat_line_buffer_read` を使います。 |
| `fread` | `cplat_fread(buffer, size, count, stream, detail_out)` | 同上 |
| `fwrite` | `cplat_fwrite(buffer, size, count, stream, detail_out)` | 同上 |
| `remove` / `_wremove` | `cplat_remove(path, detail_out)` | パスは UTF-8。不正な UTF-8 は置換せず、結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知します。 |
| `rename` / `_wrename` / `MoveFileExW` | `cplat_rename(oldpath, newpath, detail_out)` | 既存のファイルを置き換えます。ディレクトリは空のディレクトリだけを置き換え、既存のファイルへの改名は失敗します。Windows でも、置き換え先が削除の共有を許して開かれている間に置き換えられます (`cplat_file_open` は許し、`cplat_fopen` は許しません。FAT32、exFAT、一部のネットワーク共有では失敗します)。どちらかのパスに不正な UTF-8 がある場合、置換せず結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知します。 |
| `fprintf` | `cplat_fprintf(stream, format, ...)` | 素通しに近いが `detail_out` 系 API との整合のため統一 |
| `vfprintf` | `cplat_vfprintf(stream, format, args)` | 同上 |
| `fseek` | `cplat_fseek(stream, offset, whence)` | `offset` が 64bit (`int64_t`) 対応 |
| `ftell` | `cplat_ftell(stream)` | 戻り値が 64bit (`int64_t`) 対応 |

`cplat_line_buffer_read` と `cplat_fgets` は LF と CRLF を取り除き、単独の CR は本文に残します。

書式指定パスでファイルを開く/削除する用途には `cplat_fopen_fmt` / `cplat_vfopen_fmt` / `cplat_remove_fmt` / `cplat_vremove_fmt` を使用します。  
一意な一時ファイルの作成には `cplat_fopen_temp(prefix, modes, path_out, path_size, detail_out)` を使用します。  
`cplat_fopen_temp` が返す `path_out` は、Windows でも長さによらず接頭辞のない通常の形 (`C:/...`) で、そのまま `cplat_remove` などへ渡せます。  
Windows のパスを受け取る cplat の API は、`\\?\` の接頭辞を付けなくても拡張パスの上限 (`PLATFORM_LONG_PATH_WCHAR_COUNT`) まで扱えます。  
Windows では、これらのパス変換を厳密に行い、不正な UTF-8 を置換しません。  
`stdio` ラッパーとメモリ マップド ファイル (後述) のどちらを使うべきかの選定基準は [fileio-api-selection-guideline.md](fileio-api-selection-guideline.md) を参照してください。

### 低レベル fd 操作

対象ヘッダー: `cplat/crt/fcntl.h`、`cplat/crt/unistd.h`

Table: 低レベル ファイル記述子操作 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `open` / `_wopen` | `cplat_open(path, flags, mode, detail_out)` | パスは UTF-8。Windows は `_wsopen_s` を `_SH_DENYNO` 指定で呼び出し Linux と同じ既定にします。不正な UTF-8 は置換せず、結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知します。 |
| `lseek` / `_lseeki64` | `cplat_lseek(fd, offset, whence, detail_out)` | `offset` が 64bit 対応。`fd` が負の場合は OS API を呼ばず -1 を返す |
| `close` / `_close` | `cplat_close(fd, detail_out)` | `fd` が負の場合は OS API を呼ばず -1 を返す |
| `dup` / `_dup` | `cplat_dup(fd, detail_out)` | 同上 |
| `dup2` / `_dup2` | `cplat_dup2(oldfd, newfd, detail_out)` | 成功時の戻り値を Windows の `_dup2` に合わせて常に 0 とする (POSIX `dup2` は `newfd` を返す) |
| `read` / `_read` | `cplat_read(fd, buf, count, detail_out)` | Windows では 1 回の呼び出しで読み取れる上限が `INT_MAX` バイトであり、超過分は切り詰められる |
| `write` / `_write` | `cplat_write(fd, buf, count, detail_out)` | 同上 (書き込み上限) |
| `access` / `_waccess` | `cplat_access(path, mode, detail_out)` | パスは UTF-8。不正な UTF-8 は置換せず、結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知します。 |
| `isatty` | `cplat_isatty(stream)` | 引数がファイル記述子ではなく `cplat_stream` 列挙型。Windows は `GetFileType`/`GetConsoleMode` の組み合わせで判定 |

書式指定パスで開く/アクセス確認する用途には `cplat_open_fmt` / `cplat_vopen_fmt` / `cplat_access_fmt` / `cplat_vaccess_fmt` を使用します。  
Windows では、これらのパス変換を厳密に行い、不正な UTF-8 を置換しません。

### ファイル システム

対象ヘッダー: `cplat/crt/sys/stat.h`

Table: ファイル システム操作 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `stat` / `_wstat64` | `cplat_stat(stat_out, detail_out, path)` | パスは UTF-8。不正な UTF-8 は結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知し、OS API を呼びません。`stat_out` の型は `cplat_file_stat_t` (Linux: `struct stat`、Windows: `struct _stat64`)。Windows の `st_atime` / `st_mtime` / `st_ctime` は UTC の Unix 秒 |
| `mkdir` / `_wmkdir` | `cplat_mkdir(path, detail_out)` | パスは UTF-8。不正な UTF-8 は結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知し、OS API を呼びません。Linux は 0755 を指定し、umask が適用される。Windows は権限を指定しない |
| (`mkdir -p` 相当) | `cplat_makedirs(path, detail_out)` | 中間ディレクトリを再帰的に作成。既存および競合生成のディレクトリはべき等に成功扱い。中間または末尾に非ディレクトリがある場合は `CPLAT_ERR_UNKNOWN` (要因 `CPLAT_CAUSE_NOT_A_DIRECTORY`) を返し、作成失敗時は途中まで作成したディレクトリを削除せずその失敗の結果コードと詳細を返す。不正な UTF-8 は `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知する。作成するディレクトリの権限は `cplat_mkdir()` と同じ。Windows では、`\\?\` と `\\.\` で始まるパスの動作は保証しない |
| `rmdir` / `_wrmdir` | `cplat_rmdir(path, detail_out)` | パスは UTF-8。不正な UTF-8 は結果コード `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` で通知し、OS API を呼びません。中間ディレクトリの再帰削除はしません。 |
| `S_ISREG(st.st_mode)` / `(st.st_mode & _S_IFMT) == _S_IFREG` | `cplat_file_stat_is_regular(file_stat)` | 通常ファイルなら 1、それ以外と NULL は 0。値だけを参照するため共通結果コードの適用対象外 |

最終更新日時の取得と設定は `cplat/crt/file.h` の `cplat_file_get_modified_timestamp` / `cplat_file_set_modified_timestamp` (ハンドル版) と `cplat_file_get_path_modified_timestamp` / `cplat_file_set_path_modified_timestamp` (パス版) を使用します。  
`cplat_stat` の `st_mtime` が秒精度であるのに対し、これらは `cplat_utc_time` でサブ秒も扱います。秒部は同じ Unix epoch UTC です。

ファイルの作り直しを検出するには、`cplat_file_get_id` (ハンドル版) と `cplat_file_get_path_id` (パス版) で `cplat_file_id` を取得し、`cplat_file_id_equals` で比べます。  
`cplat_file_id` は、ボリュームの識別子 `volume` と、16 バイトのファイルの識別子 `index` の組です。同じ機械の中で比べるためだけに使い、保存や通信には使いません。Windows の FAT 系では、値が時間の経過で変わる場合があります。

所有者だけが読み書きできる権限でファイルを作成するには、`cplat_file_open` のフラグに `CPLAT_FILE_OPEN_OWNER_ONLY | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_CREATE` を指定します。  
Linux ではモード 0600 で作成し、umask によらず 0600 にそろえて確かめます。Windows では継承しない DACL で、実行ユーザー、Administrators、SYSTEM だけを許可して作成し、作成後に確かめます。  
権限を設定できない場合と確かめられない場合は、作成したファイルを削除して失敗を返します。ファイル システムが所有者または権限を保持できない場合は `CPLAT_ERR_UNSUPPORTED` を返します。  
プロセス横断のロックを所有者限定にする指定は、「スレッドと同期プリミティブ」の節の `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を参照してください。

別のファイルの所有者、グループ、権限を引き継ぐには `cplat_file_copy_security(src_path, dst_path, detail_out)` を使用します。  
Linux では uid、gid、ファイル モードを、Windows では所有者、グループ、DACL と DACL の継承の保護の有無を引き継ぎます。

書式指定パスを使う用途には `cplat_stat_fmt` / `cplat_vstat_fmt` / `cplat_mkdir_fmt` / `cplat_vmkdir_fmt` を使用します。  
これら 8 関数 (`cplat_stat`、`cplat_stat_fmt`、`cplat_vstat_fmt`、`cplat_mkdir`、`cplat_mkdir_fmt`、`cplat_vmkdir_fmt`、`cplat_makedirs`、`cplat_rmdir`) は、不正な UTF-8 のパスを受け取ると `CPLAT_ERR_INVALID_ENCODING` と詳細 `EILSEQ` を返し、後続の OS 呼び出しを行いません。

### パスの操作

対象ヘッダー: `cplat/crt/path.h`

Table: パスの操作 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `PATH_MAX` (POSIX) / `MAX_PATH` (Win32) | `PLATFORM_PATH_SIZE` | OS 固有の短いパスの容量 [byte] (終端 NUL を含む)。Linux は `PATH_MAX`、Windows は `MAX_PATH` |
| (短いパスの要素数) | `PLATFORM_PATH_WCHAR_COUNT` | OS 固有の短いパスの要素数 [wchar_t] (終端 NUL を含む)。`PLATFORM_PATH_SIZE` と同じ値 |
| (UTF-8 のバッファーの大きさ) | `PLATFORM_PATH_UTF8_SIZE` | `PLATFORM_PATH_SIZE` の長さのパスを UTF-8 で格納できる大きさ [byte]。Windows では従来の短いパスの上限 |
| (拡張パスの要素数) | `PLATFORM_LONG_PATH_WCHAR_COUNT` | 拡張パスの要素数 [wchar_t] (終端 NUL を含む)。Linux は `PATH_MAX`、Windows は 32768 (UTF-16 の要素数) |
| (長いパスの UTF-8 のバッファーの大きさ) | `PLATFORM_LONG_PATH_UTF8_SIZE` | 長いパスを UTF-8 で受け取る領域の大きさ [byte]。Linux は `PATH_MAX`、Windows は 98304。長いパスを扱う領域はヒープに確保し、スタックには置かない |
| `"/"` / `"\\"` | `PLATFORM_PATH_SEP` / `PLATFORM_PATH_SEP_CHR` | 区切りの文字列 `"/"` と文字 `'/'`。全プラットフォームで同じ |
| `"/dev/null"` (POSIX) / `"NUL"` (Win32) | `PLATFORM_NULL_DEVICE_PATH` | 標準入出力を破棄する null device のパス |
| (絶対パスの判定) | `cplat_path_is_absolute(path)` | 絶対パスなら 1、相対パスや NULL や空文字列は 0。ファイル システムにはアクセスしない純粋な文字列判定。Linux は先頭が `/`、Windows は `X:\`・`X:/` または `\\`・`//` で始まるパスを絶対パスとする。共通結果コードの適用対象外 |
| (区切りの置換) | `cplat_path_normalize_sep(path)` | `\` を `/` へその場で置き換え、`path` を返す。環境変数や設定ファイルから得たパスに使う |
| `realpath` (POSIX) / `GetFullPathNameW` (Win32) | `cplat_path_get_full(path_out, path_size, detail_out, path)` | 絶対パスにし、区切りを `/` にする。Linux はシンボリック リンクを可能な範囲で解決し、できない場合は `.` と `..` を解消した文字列を返す |
| (絶対パスにしてからの文字列の比較) | `cplat_path_equal(lhs, rhs, equal_out, detail_out)` | 両方を `cplat_path_get_full` で絶対パスにして文字列として比較する。Windows は UTF-16 へ変換し OS の大文字の表で Unicode の大文字と小文字を区別せず、シンボリック リンクを解決しない。Linux は `realpath()` が成功した場合にリンクを解決した文字列を、失敗した場合は正規化済みの絶対パスをバイト列で比較する。両 OS ともハード リンクによる同一性は判定しない。実体の同一性は `cplat_path_is_same_file` で判定する |
| `stat` の `st_dev`・`st_ino` の比較 (POSIX) / `GetFileInformationByHandleEx(FileIdInfo)` の比較 (Win32) | `cplat_path_is_same_file(lhs, rhs, same_out, detail_out)` | 2 つのパスが同じファイル システムの実体を指すかを、ファイルの識別子で判定する。ハード リンク、シンボリック リンク (リンク先で比べる)、相対パスと絶対パス、Windows の大文字と小文字の違いを同じ実体とみなす。ディレクトリも比べられる。どちらかが存在しない場合は `CPLAT_OK` と `*same_out = 0` を返す。Windows は 128 ビットのファイル識別子とボリュームのシリアル番号で比べ、アクセス権 0 と全共有モードで開く |
| `statvfs` (POSIX) / `GetDiskFreeSpaceExW` (Win32) | `cplat_path_get_disk_space(path, space_out, detail_out)` | パスがあるディスクの全体の容量、空き容量、呼び出したユーザーが使える空き容量を、バイト数で取得する。既存のファイルとディレクトリのどちらも指定できる。存在しないパスは `CPLAT_ERR_NOT_FOUND`。書き込めるかの判断には、空き容量ではなく、使える空き容量 (`available_size`) を使う |
| `getenv("TMPDIR")` (POSIX) / `GetTempPath2W`・`GetTempPathW` (Win32) | `cplat_path_get_temp_dir(path_out, path_size, detail_out)` | 一時ディレクトリの絶対パス。末尾の区切りは付かない。Linux は `TMPDIR` が未設定または空なら `/tmp`。Windows は `GetTempPath2W` を優先し、SYSTEM は `SystemTemp`、未設定なら既定の場所 (`C:\\Windows\\SystemTemp`)、機能がない場合と SYSTEM 以外は `GetTempPathW` の規則を使う。`TMP` (未設定または空なら `TEMP`) の完全なパスが末尾の区切りを含めて 262 文字以上の場合は、OS の関数を呼ばずにそのパスを使う (長いパスを宣言したプロセスで OS の関数が戻らないため。SYSTEM でも `SystemTemp` にならない) |
| `basename` (GNU) | `cplat_path_basename(path)` | 最後の区切りの次を指すポインターを返す。入力を変更せず、複製もしない |
| `dirname` (POSIX) | `cplat_path_dirname(path_out, path_size, detail_out, path)` | 親ディレクトリを `path_out` へ格納する。入力を変更しない。区切りがなければ `"."` |
| (拡張子の取得) | `cplat_path_extension(path)` | ベース名の最後の `.` 以降を指すポインターを返す (`.` を含む)。先頭が `.` の名前のその `.` は、拡張子としない |
| (拡張子の除去) | `cplat_path_strip_extension(path_out, path_size, detail_out, path)` | 拡張子を除いた文字列を `path_out` へ格納する |

出力するパスの区切りは、全プラットフォームで `/` です。入力は `/` を推奨し、Windows では `\` も受け付けます。  
`cplat_path_basename`、`cplat_path_dirname`、`cplat_path_extension`、`cplat_path_strip_extension` は、Linux でも `\` を区切りとして扱います。`__FILE__` など Windows 由来のパスを解析できるようにするための例外です。  
ポインターを返す `cplat_path_normalize_sep`、`cplat_path_basename`、`cplat_path_extension` は、共通結果コードの適用対象外です。

パスの連結には、次の API を使用します。

Table: パスの連結 API

| 用途 | cplat API | 要点 |
|---|---|---|
| 断片をそのまま連結する | `cplat_path_concat(path_out, path_size, detail_out, ...)` | 可変長マクロ。断片は 1 個以上 16 個以下。区切りは補わない |
| 区切りを補って連結する | `cplat_path_join(path_out, path_size, detail_out, ...)` | 可変長マクロ。断片は 1 個以上 16 個以下。断片の間の区切りを 1 つにする。断片の途中の `\` は正規化しない |
| 断片が 17 個以上、または個数を実行時に決める | `cplat_path_concat_n` / `cplat_path_join_n` | 個数を引数で渡す |
| `va_list` で渡す | `cplat_vpath_concat_n` / `cplat_vpath_join_n` | ラッパーを作る場合に使う |

結果が `path_out` に収まらない場合は、`CPLAT_ERR_BUFFER_TOO_SMALL` を返します。

### 環境変数

対象ヘッダー: `cplat/crt/stdlib.h`

Table: 環境変数操作 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `getenv` | `cplat_getenv(name, buf, buf_size, exists_out, detail_out)` | Windows は `_dupenv_s` を使用し MSVC セキュリティ警告を回避。`buf` に NULL を渡すと存在確認のみ行う |
| `setenv` | `cplat_setenv(name, value, overwrite, detail_out)` | Linux は `setenv`、Windows は `_putenv_s` を使用。設定は呼び出し元プロセスにのみ反映 |
| `unsetenv` | `cplat_unsetenv(name, detail_out)` | Linux は `unsetenv`、Windows は値に空文字列を指定した `_putenv_s` を使用 |

### 大文字小文字を無視する比較

対象ヘッダー: `cplat/crt/string.h`

Table: 大文字小文字を無視する文字列比較 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `strcasecmp` / `_stricmp` | `cplat_strcasecmp(lhs, rhs)` | 名前とヘッダーが異なります。cplat は ASCII の `A`〜`Z` だけを畳み、`setlocale` に依存しません。戻り値は -1 / 0 / 1 |
| `strncasecmp` / `_strnicmp` | `cplat_strncasecmp(lhs, rhs, count)` | 同上。先頭 `count` バイトまで比較します。 |

`strcmp` / `strncmp` / `memcmp` にはラッパーを作りません。

### 時刻変換

対象ヘッダー: `cplat/crt/time.h`

Table: 時刻変換 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `gmtime` (非再入版) | `cplat_gmtime(utc_tm, timep)` | Linux は `gmtime_r`、Windows は `gmtime_s` を使用しスレッド セーフにします。 |
| `localtime` (非再入版) | `cplat_localtime(local_tm, timep)` | Linux は `localtime_r`、Windows は `localtime_s` を使用 |
| `ctime` (非再入版) | `cplat_ctime(buf, buf_size, timep)` | Linux は `ctime_r`、Windows は `ctime_s` を使用。`buf_size` は改行と終端 NUL を含めて 26 以上が必要。配列は `CPLAT_CTIME_TEXT_SIZE` で宣言します (「クロック」の時刻文字列の配列の表を参照) |

### Win32 UTF-8 ラッパー (Windows 専用)

対象ヘッダー: `cplat/win32/win32.h`

Win32 API はネイティブでは ANSI (現在のコード ページ) または UTF-16 のいずれかを扱い、UTF-8 を直接受け取りません。  
`*U` サフィックスのラッパーは、UTF-8 文字列と Win32 の UTF-16 API の境界を吸収します。

Table: Win32 生 API と cplat UTF-8 ラッパー API の対応

| 生 API (ANSI/Wide 版) | cplat 代替 (UTF-8 版) |
|---|---|
| `CreateFileA` / `CreateFileW` | `CreateFileU` |
| `CreateNamedPipeA` / `CreateNamedPipeW` | `CreateNamedPipeU` |
| `GetModuleFileNameA` / `GetModuleFileNameW` | `GetModuleFileNameU` |
| `WriteConsoleA` / `WriteConsoleW` | `WriteConsoleU` |
| `GetVolumePathNameA` / `GetVolumePathNameW` | `GetVolumePathNameU` |
| `GetVolumeInformationA` / `GetVolumeInformationW` | `GetVolumeInformationU` |
| `LoadLibraryA` / `LoadLibraryW` | `LoadLibraryU` |
| `CreateProcessA` / `CreateProcessW` | `CreateProcessU` |
| `OpenSCManagerA` / `OpenSCManagerW` | `OpenSCManagerU` |
| `CreateServiceA` / `CreateServiceW` | `CreateServiceU` |
| `OpenServiceA` / `OpenServiceW` | `OpenServiceU` |
| `ChangeServiceConfig2A` / `ChangeServiceConfig2W` | `ChangeServiceConfig2U` (`lpInfo` は `SERVICE_DESCRIPTIONA *`、`lpDescription` は UTF-8) |
| `RegisterServiceCtrlHandlerExA` / `RegisterServiceCtrlHandlerExW` | `RegisterServiceCtrlHandlerExU` |
| `StartServiceCtrlDispatcherA` / `StartServiceCtrlDispatcherW` | `StartServiceCtrlDispatcherU` (サービス エントリは `SERVICE_TABLE_ENTRYU` を使用) |

引数名と文字列以外の型の表記は W 版と同じです。  
文字列は UTF-8 の `const char *` または `char *` とし、文字列バッファーの容量と書き込み数はバイト数で扱います。  
`CreateProcessU` の `lpCommandLine` は読み取り専用で、`lpStartupInfo` 内の文字列は UTF-16 のままです。  
`SERVICE_TABLE_ENTRYU` のメンバーは `lpServiceName` と `lpServiceProc` で、サービス メイン関数は `LPSERVICE_MAIN_FUNCTIONW` のままです。  
`GetModuleFileNameU` は、出力先が不足する場合に UTF-8 の文字の境界で切り詰め、W 版と同じく `nSize` を返します。

UTF-8 と UTF-16 の境界変換には `cplat/crt/wchar_conv.h` の 6 関数を使用します。不正な UTF-8 と対になっていない UTF-16 サロゲートは置換せず、`CPLAT_ERR_INVALID_ENCODING` で通知します。引数の誤り、メモリ確保の失敗、バッファー不足、不正な文字列はそれぞれ異なる結果コードで判定できます。バッファー版は `count_out` に NUL 終端を含む書き込み数を返し、失敗時は 0 を格納します。  
結果コードから Win32 の最終エラーへの対応は、引数不正が `ERROR_INVALID_PARAMETER`、確保失敗が `ERROR_OUTOFMEMORY`、容量不足が `ERROR_INSUFFICIENT_BUFFER`、不正な文字列が `ERROR_NO_UNICODE_TRANSLATION` です。

適用範囲は `CreateFileU` などのファイル ハンドル系に限らず、`app/cplat/docs/coding-guideline.md` の該当節を参照してください。

### クロック

対象ヘッダー: `cplat/clock/clock.h`、`timespan.h`、`monotonic_time.h`、`deadline.h`、`utc_time.h`、`local_time.h`

Table: 時間幅・時刻点の API 群

| 用途 | API | 選択基準 |
|---|---|---|
| 時間幅の生成・判定 | `cplat_timespan_zero` / `cplat_timespan_infinity` / `cplat_timespan_is_zero` / `cplat_timespan_is_infinity` / `cplat_timespan_from_parts` / `cplat_timespan_normalize` | 有限値、ゼロ、無期限を区別します。`from_parts` は数値を正規化し、`normalize` は既存値の無期限表現を維持します |
| 設定の時間項目 | `cplat_timespan_control` / `cplat_timespan_setting` | 設定の時間項目で、既定値、時間幅、無効を制御種別で区別します。ゼロ初期化は既定値の選択で、時間幅 0 とは区別します |
| 時間幅の単位変換 | `cplat_timespan_from_nanoseconds` / `to_nanoseconds` / `from_microseconds` / `to_microseconds` / `from_milliseconds` / `to_milliseconds` / `from_seconds` / `to_seconds` | ns・us・ms・s を使います。整数への変換は端数を 0 方向へ切り捨てます |
| 時間幅の演算 | `cplat_timespan_add` / `subtract` / `negate` / `compare` / `equals` | 数値演算や順序比較では無期限を使用できません。戻り値と出力引数を分けます |
| 単調時刻 | `cplat_monotonic_time_from_parts` / `normalize` / `now` / `add_timespan` / `subtract_timespan` / `difference` / `compare` / `equals` | 期限や経過時間に使用します。同じ OS 起動内で得た単調時刻だけを比較します |
| 待機の期限 | `cplat_deadline` / `cplat_deadline_from_timespan` / `cplat_deadline_remaining` / `cplat_deadline_remaining_wait_milliseconds`、`cplat_timespan_is_valid_timeout` / `cplat_timespan_to_wait_milliseconds` | 待機の時間幅 (無期限または 0 以上) から単調時刻の期限を作り、残り時間と OS の待機に渡すミリ秒を求めます。時間幅 0 の期限は時計を読まずに期限切れとし、残り時間 0 とミリ秒 0 は期限切れを表します。ミリ秒は端数を切り上げて `INT32_MAX` で飽和させ、無期限は -1 です |
| UTC 時刻 | `cplat_utc_time_from_parts` / `normalize` / `now` / `add_timespan` / `subtract_timespan` / `difference` / `compare` / `equals` / `format_rfc3339` | Unix/POSIX epoch の時刻点です。単調時刻とは異なる型で、相互に演算できません |
| ローカル日時 | `cplat_local_time_from_civil` / `from_civil_with_ambiguous` / `from_utc` / `now` / `get_*` / `complete` / `set_ambiguous` | UTC と年月日時分秒を保持し、必要な属性を OS の時刻規則で補完します。重複する時刻の先後は `cplat_local_time_ambiguous` (`CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER` / `_LATER`) で指定します |
| 暦補助 | `cplat_local_time_add_timespan` / `subtract_timespan` / `add_days` / `add_months` / `add_years` / `difference` / `compare` / `equals` / `get_day_of_year`、`cplat_calendar_days_in_month` / `is_leap_year` | 固定時間幅の演算と暦の加算を使い分けます。 |

Linux の単調時刻は `CLOCK_MONOTONIC`、Windows は `QueryUnbiasedInterruptTimePrecise` を使います。通常のスレッド待機中は進み、OS が休止として時計を止めた時間を含めない単調時刻を提供します。時計を止めない休止では、休止の時間も経過に含まれ、休止より短い待機は復帰の直後に終わります。どちらになるかは、機器、OS、休止の方式によります。UTC の取得は Linux の `CLOCK_REALTIME` と Windows の `GetSystemTimePreciseAsFileTime` の値を Unix/POSIX epoch へ変換し、どちらも 1 マイクロ秒より細かい値を返します。

時間幅と時刻点の各型は 16 バイト、ローカル日時型は 40 バイトです。OS・CRT・C++ 標準ライブラリとの境界では、各 API の型と単位へ値として変換し、異なる構造体ポインターをキャストしません。

時刻を文字列へ変換する関数の出力先は、各関数を宣言する公開ヘッダーの定数で配列を宣言し、容量には配列の `sizeof` を渡します。  
定数は終端 NUL を含む推奨サイズで、変換に必要な最大の容量を 8 バイト単位に切り上げた値です。関数は実際の出力に必要な容量 (最小容量) で判定します。

Table: 時刻文字列の配列の推奨サイズと最小容量 (バイト)

| 関数 | 配列宣言に使う定数 | 推奨サイズ | 最小容量 (終端 NUL を含む) |
|---|---|---:|---|
| `cplat_ctime` | `CPLAT_CTIME_TEXT_SIZE` | 32 | 26 (改行を含む) |
| `cplat_utc_time_format_rfc3339` | `CPLAT_UTC_TIME_RFC3339_TEXT_SIZE` | 32 | 小数秒 0 桁で 21、9 桁で 31 |
| `cplat_local_time_format_rfc3339` | `CPLAT_LOCAL_TIME_RFC3339_TEXT_SIZE` | 40 | 小数秒 0 桁で 26、9 桁で 36 |

小数秒が 1 から 9 桁の場合の最小容量は、小数秒なしの値に小数点の 1 バイトと桁数を加えた値です。

```c
char text[CPLAT_CTIME_TEXT_SIZE];
int result = cplat_ctime(text, sizeof(text), &timestamp);

char utc_text[CPLAT_UTC_TIME_RFC3339_TEXT_SIZE];
result = cplat_utc_time_format_rfc3339(&utc, 9, utc_text, sizeof(utc_text));
```

### メモリ マップド ファイル

対象ヘッダー: `cplat/mmap/mmap.h`

Table: メモリ マップド ファイル API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `mmap()` (POSIX) / `CreateFileMapping` +`MapViewOfFile` (Win32) | `cplat_mmap_attach(...)` | ファイル オープンとマッピングを一括し、新規作成時のサイズ指定と所有ハンドル化を行います。 |
| `munmap()` (POSIX) / `UnmapViewOfFile` +`CloseHandle` (Win32) | `cplat_mmap_detach(...)` | マップと所有ハンドルをまとめて解放します。 |
| `msync(MS_SYNC)` (POSIX) / `FlushViewOfFile` +`FlushFileBuffers` (Win32) | `cplat_mmap_flush(...)` | - |

`stdio` ラッパーとの使い分けは [fileio-api-selection-guideline.md](fileio-api-selection-guideline.md) を参照してください。

### ネットワーク バイト オーダー

本節、「IPv4 アドレス」節、「ソケット」節が扱う `net` カテゴリの要件と機能は [ネットワーク (net) 機能仕様](functional-spec/net.md)、公開面の方針は [コーディング規範](coding-guideline.md#net-カテゴリの公開面の方針) を参照してください。

対象ヘッダー: `cplat/net/byteorder.h`

Table: ネットワーク バイト オーダー変換 API と cplat 代替関数

| 生 API | cplat 代替 |
|---|---|
| `htons` | `cplat_hton16` |
| `ntohs` | `cplat_ntoh16` |
| `htonl` | `cplat_hton32` |
| `ntohl` | `cplat_ntoh32` |
| `htobe64` (glibc) | `cplat_hton64` |
| `be64toh` (glibc) | `cplat_ntoh64` |

`cplat_hton16`/`hton32`/`hton64` 系はシフト演算とバイト列再構成のみで実装され、ソケット ヘッダーへの依存を持ちません。

### IPv4 アドレス

対象ヘッダー: `cplat/net/endpoint.h`

Table: IPv4 アドレス操作 API と cplat 代替関数

| 生 API | cplat 代替 |
|---|---|
| `getifaddrs()` / `GetAdaptersAddresses()` | `cplat_net_local_ipv4_addresses(...)` (稼働中の自局の IPv4 を列挙。NULL と容量 0 で件数だけを取得) |
| `ioctl(SIOCGIFMTU)` / `GetIpInterfaceEntry()` の `NlMtu` | `cplat_net_local_ipv4_mtu(address, mtu_out)` (自局の IPv4 アドレスを持つ NIC の MTU。`CPLAT_IPV4_ADDR_ANY` でループバックを除く最小値。上限なしは `UINT32_MAX`) |
| `inet_pton(AF_INET, ...)` | `cplat_ipv4_parse(...)` |
| `getaddrinfo()` | `cplat_ipv4_resolve(...)` |
| `inet_ntop(AF_INET, ...)` | `cplat_ipv4_to_string(...)` |

`cplat_ipv4_resolve` は、名前解決の失敗時に `CPLAT_ERR_NOT_FOUND` (ホスト名が見つからない場合)、`CPLAT_ERR_BUSY` (一時的な失敗)、`CPLAT_ERR_OUT_OF_MEMORY` (メモリ不足)、または `CPLAT_ERR_UNKNOWN` (その他の失敗) を返し、Windows でソケットの初期化に失敗した場合は対応する結果コードを返します。

`struct sockaddr_in` は公開面に出さず、独自型 `cplat_ipv4_endpoint` (ネットワーク バイト オーダーの address/port) で置換します。

### ソケット

対象ヘッダー: `cplat/net/socket.h`

IPv4 ソケットの生成、接続、送受信、待機は cplat のソケット API を使用します。

Table: ソケット操作 API と cplat 代替関数

| 生 API | cplat 代替 |
|---|---|
| `socket()` | `cplat_socket_open(...)` |
| `close()` (POSIX) / `closesocket()` (Winsock) | `cplat_socket_close(...)` |
| `shutdown(SHUT_RDWR)` | `cplat_socket_shutdown(...)` |
| `bind()` | `cplat_socket_bind(...)` |
| UDP のソケットの `setsockopt(SO_EXCLUSIVEADDRUSE)` (Windows) と `bind()` | `cplat_socket_bind_udp_exclusive(...)` (同じアドレスとポートを、ほかのソケットが使えない状態にする。UDP 専用) |
| `listen()` | `cplat_socket_listen(...)` |
| `accept()` | `cplat_socket_accept(...)` |
| `connect()` | `cplat_socket_connect(...)` (`EINPROGRESS`/`WSAEWOULDBLOCK` を `CPLAT_ERR_IN_PROGRESS` に統一) |
| `getsockopt(SO_ERROR)` | `cplat_socket_get_pending_error(...)` |
| `getsockopt(SO_RCVBUF)` | `cplat_socket_get_receive_buffer_size(...)` (Linux の取得値は設定値の 2 倍) |
| `setsockopt(SO_RCVBUF)` | `cplat_socket_set_receive_buffer_size(...)` (Linux は設定値を 2 倍にして保持し、`net.core.rmem_max` で切り詰める) |
| `fcntl(O_NONBLOCK)` (POSIX) / `ioctlsocket(FIONBIO)` (Winsock) | `cplat_socket_set_nonblocking(...)` |
| `setsockopt(SO_REUSEADDR)` | `cplat_socket_set_reuse_address(...)` |
| `setsockopt(SO_BROADCAST)` | `cplat_socket_set_broadcast(...)` |
| `setsockopt(IPPROTO_TCP, TCP_NODELAY)` | `cplat_socket_set_nodelay(...)` |
| `setsockopt(IP_MULTICAST_IF)` | `cplat_socket_set_multicast_interface(...)` |
| `setsockopt(IP_MULTICAST_TTL)` | `cplat_socket_set_multicast_ttl(...)` (0〜255) |
| `setsockopt(IP_ADD_MEMBERSHIP)` / `IP_DROP_MEMBERSHIP` | `cplat_socket_join_multicast_group(...)` / `cplat_socket_leave_multicast_group(...)` |
| `send()` | `cplat_socket_send(...)` |
| `recv()` | `cplat_socket_recv(...)` |
| `sendto()` | `cplat_socket_sendto(...)` |
| `recvfrom()` | `cplat_socket_recvfrom(...)` |
| `sendmmsg()` (Linux) | `cplat_socket_watch_sendto_multi(...)` (登録したソケットだけ。Windows は `sendto()` を先頭から順に繰り返す) |
| `poll()` (Linux) / `WSAPoll()` (Winsock) | `cplat_socket_wait_readable(...)` / `cplat_socket_wait_writable(...)` / `cplat_socket_wait_readable_multi(...)` | `cplat_timespan` で待機時間を指定します。ゼロは即時確認、有限値は期限付き、無期限値は期限なしの待機です。 |
| 解除できる受信・送信待機 | `cplat_socket_wait_cancel_create/signal/reset/dispose(...)`、`cplat_socket_watch_attach/detach(...)`、`cplat_socket_watch_wait_readable_multi(...)` / `cplat_socket_watch_wait_writable(...)` | 登録中は非ブロッキング。解除通知は待機前にも有効で、OS 通知が失敗しても最大 50 [ms] の状態確認で検出します |
| 登録中の送受信と接続 | `cplat_socket_watch_send/sendto/sendto_multi/send_all/recv_all/connect(...)` | 1 回の送受信は `CPLAT_ERR_WOULD_BLOCK` を返します。`sendto_multi` は最大 `CPLAT_SOCKET_SENDTO_MULTI_MAX` 個のデータグラムを 1 回で送り、先頭から連続して送れた数を返します。全量処理は解除、完了、全体期限の順で確認します |

`cplat_socket_send_all`/`cplat_socket_recv_all` は複数回の `send`/`recv` をループさせる合成 API です。  
Linux の `cplat_socket_send`/`cplat_socket_send_all` は、切断済みの接続への送信による SIGPIPE を送信単位で抑制し、送信エラーは結果コードと `cplat_error` で通知します。  
`cplat_socket_set_multicast_ttl` は送るマルチキャスト パケットにだけ `IP_MULTICAST_TTL` を適用し、ユニキャストとブロードキャストには影響しません。  
`cplat_socket_close` は閉じる処理が失敗しても通知しません (直前エラーの保存と復元は行います)。  
解除できる待機を伴うソケットを停止する場合は、`cplat_socket_wait_cancel_signal` で待機を解除し、登録を使うすべての呼び出しが戻った後に、`cplat_socket_watch_detach` で登録を解き、`cplat_socket_close` でソケットを閉じてから `cplat_socket_wait_cancel_dispose` で解除オブジェクトを破棄します。

### ローカル接続の相手の識別と名前付きパイプ

対象ヘッダー: `cplat/net/socket_linux.h` (Linux 専用)、`cplat/net/named_pipe_windows.h` (Windows 専用)

どちらのヘッダーもアンブレラ ヘッダー `cplat.h` に含まれません。`#if defined(PLATFORM_LINUX)` または `#if defined(PLATFORM_WINDOWS)` の中で個別にインクルードします。

Table: ローカル接続の相手の識別と名前付きパイプの API と cplat 代替関数

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `getsockopt(SO_PEERCRED)` (Linux) | `cplat_socket_linux_get_peer_account(sock, kind, id_out, detail_out)` | 接続済みの `AF_UNIX` のソケットの相手の実効 uid または実効 gid を `cplat_account_id` で返します。`SO_PEERCRED` が成功を返す、接続していないソケットと待ち受けのソケットも、失敗 (詳細は `ENOTCONN`) にします。`AF_UNIX` 以外は `CPLAT_ERR_UNSUPPORTED` です |
| `ImpersonateNamedPipeClient()` + `OpenThreadToken()` + `RevertToSelf()` / `GetSecurityInfo(OWNER_SECURITY_INFORMATION)` (Win32) | `cplat_named_pipe_get_peer_account(pipe, kind, id_out, detail_out)` | サーバー側とクライアント側のどちらのハンドルも渡せます。サーバー側では 1 [byte] 以上を読んだ後に呼び出します (読む前は `CPLAT_ERR_WOULD_BLOCK` で失敗する場合があります)。偽装を解除できない場合は、戻らずにプロセスを異常終了させます。クライアント側では、パイプの所有者をサーバーのユーザーとして返します。クライアント側でグループを指定すると `CPLAT_ERR_UNSUPPORTED` です |
| `CreateNamedPipeW()` (Win32) | `cplat_named_pipe_create(name, flags, allowed_client, pipe_out, detail_out)` | 双方向のバイト ストリームを、重ね合わせ入出力で作成します。リモートからの接続は常に拒否し、ハンドルは継承しません。`CPLAT_NAMED_PIPE_OWNER_ONLY` は実行ユーザー、LocalSystem、Administrators だけに接続を許可し、所有者をプロセスのユーザーに設定します。`allowed_client` にユーザーまたはグループを指定すると、読み書きの接続を追加で許可します (不要な場合は `NULL`)。`CPLAT_NAMED_PIPE_FIRST_INSTANCE` は同じ名前のパイプがあれば `CPLAT_ERR_BUSY` を返します |

相手が自身と同じユーザーかは、`cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, ...)` の結果と `cplat_account_id_equals` で比べます。  
比べる前に、両方の取得が `CPLAT_OK` であることを確かめてください。ゼロ初期化した識別子どうしは等しいと判定されます。

### プロセス内メモリ ロック

対象ヘッダー: `cplat/runtime/memory_lock.h`

Table: プロセス内メモリ ロック API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `mlock()` (POSIX) / `VirtualLock()` (Win32) | `cplat_memory_lock_range(...)` | - |
| `munlock()` (POSIX) / `VirtualUnlock()` (Win32) | `cplat_memory_unlock_range(...)` | - |
| `explicit_bzero()` (glibc) / `SecureZeroMemory()` (Win32) | `cplat_secure_zero(...)` | コンパイラによるデッド ストア除去が起きないことを保証します。単なる `memset` の代替ではありません。 |
| `mlockall()` (Linux) | `cplat_memory_lock_self(...)` | Windows には相当 API が無いため、`VirtualQuery` で列挙し各領域へ `VirtualLock` を適用する合成実装 (参照カウント管理付き) |
| `munlockall()` (Linux) | `cplat_memory_lock_scope_release(...)` | Windows では各範囲へ `VirtualUnlock` を参照カウント管理で適用 |

scope API の設計や結果コードの詳細は [memory-lock.md](memory-lock.md) を参照してください。

### ホスト情報

対象ヘッダー: `cplat/runtime/host.h`

Table: ホスト情報取得 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `gethostname()` (POSIX) / `GetComputerNameExW(ComputerNameDnsHostname)` (Win32) | `cplat_host_get_name(name_out, name_size)` | 返る値は UTF-8 です。Windows は Winsock を使わず DNS ホスト名を取得します。不正な UTF-16 は置換せず `CPLAT_ERR_INVALID_ENCODING` を返します。FQDN であることは保証しません。推奨配列サイズは `CPLAT_HOST_NAME_SIZE` |

### 表示言語

対象ヘッダー: `cplat/locale/ui_language.h`

Table: 表示言語取得 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `getenv("LC_ALL" / "LC_MESSAGES" / "LANG")` (POSIX) / `GetUserPreferredUILanguages(MUI_LANGUAGE_NAME)` (Win32) | `cplat_ui_language_get_tag(tag_out, tag_size)` | 環境変数を両プラットフォームで優先し、Windows では環境変数で決定できない場合に OS の表示言語を使用します。`C` と `POSIX` の指定と、決定できない場合はニュートラル (空文字列) です。推奨配列サイズは `CPLAT_UI_LANGUAGE_TAG_SIZE` |

返る言語タグは、言語を小文字、表記体系を先頭だけ大文字、地域を大文字にした `ja`、`ja-JP`、`zh-Hans-CN` の表記です。  
書式に使用する地域設定 (`GetUserDefaultLocaleName`) ではなく表示言語を対象とし、プロセスのロケール設定 (`setlocale`) は変更しません。  
結果は保持しないため、プロセス内で使い続ける値は利用側で保持します。

### モジュール / プロセス情報

対象ヘッダー: `cplat/runtime/module.h`、`cplat/runtime/process.h`

Table: モジュール・プロセス情報取得 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `dladdr()` (POSIX) / `GetModuleHandleEx` +`GetModuleFileName` (Win32) | `cplat_module_get_path(...)` | 関数アドレスから所属モジュールの完全なパスを取得。Windows は拡張パス上限 (32767 文字) まで取得でき、確保失敗時は `CPLAT_ERR_OUT_OF_MEMORY`、不正な UTF-16 は `CPLAT_ERR_INVALID_ENCODING` を返す |
| `readlink("/proc/self/exe")` (Linux) / `GetModuleFileName(NULL, ...)` (Win32) | `cplat_process_get_executable_path(...)` | Windows は拡張パス上限 (32767 文字) まで取得でき、確保失敗時は `CPLAT_ERR_OUT_OF_MEMORY`、不正な UTF-16 は `CPLAT_ERR_INVALID_ENCODING` を返す |
| `getpid()` (POSIX) / `GetCurrentProcessId()` (Win32) | `cplat_process_get_pid()` | - |
| `gettid()` (Linux) / `GetCurrentThreadId()` (Win32) | `cplat_process_get_tid()` | 同時に存在するスレッドの間で一意な識別子です。Linux では `syscall(SYS_gettid)` を使用します。C ランタイムの前提は [cplat の前提](prerequisites.md) を参照してください |
| `fork()` +`execve()` (POSIX) / `CreateProcess()` (Win32) | `cplat_process_start(...)` | stdio リダイレクト、環境変数上書き、作業ディレクトリ指定、起動ユーザーの指定 (`identity`。[アカウントと起動用のトークン](#アカウントと起動用のトークン-account) 参照) を共通オプション構造体 `cplat_process_options` に集約。Linux では子プロセスの PATH を glibc `execvp` に準じた規則 (空文字列の PATH は既定値 `"/bin:/usr/bin"`、`shell_route` が `CPLAT_PROCESS_SHELL_ROUTE_NEVER` のときは `ENOEXEC` で `/bin/sh` を起動しない) で探索する。プログラムがないなど、起動できない場合は、両 OS とも失敗を返す ([起動の失敗と段階](#起動の失敗と段階) 参照)。Windows では UTF-8 入力を厳密に変換し、不正な UTF-8 は `CPLAT_ERR_INVALID_ENCODING` を返す |
| `waitpid()` (POSIX) / `WaitForSingleObject()` (Win32) | `cplat_process_wait(process, timeout)` | `cplat_timespan` で待機時間を指定します。ゼロは即時確認、有限値は期限付き、無期限値は期限なしの待機です。 |
| `WIFEXITED(status)` / `WEXITSTATUS(status)` / `WTERMSIG(status)` (POSIX) / `GetExitCodeProcess()` (Win32) | `cplat_process_get_exit_status(process, status_out)` | 終わり方の種別、終了コード、異常終了の値を `cplat_process_exit_status` に格納します。Linux は `waitpid()` の状態から決め、Windows は OS の終了の値から種別を推定します ([終了の値](#終了の値) 参照)。失敗した場合は `status_out` を変えません |
| `fork()` の戻り値 (POSIX) / `PROCESS_INFORMATION.dwProcessId` (Win32) | `cplat_process_get_child_pid(...)` | `cplat_process_start` で起動した子プロセスの PID を返す。子の終了後も、ハンドルの破棄までは起動時の PID を返す |
| `kill(SIGKILL)` (POSIX) / `TerminateProcess()` (Win32) | `cplat_process_terminate(...)` | 子孫の管理を有効にして起動したプロセスでは、プロセス グループ (Linux) またはジョブ (Windows) の全体を終了させます。それ以外は直接の子だけを終了させます。終了の完了は待ちません。 |
| `system()` | `cplat_process_run_shell_sync(...)` | コマンド文字列を解析せず、常にシェルへ渡します。Linux は `/bin/sh -c`、Windows はシステム ディレクトリの `cmd.exe` を `/d /s /c` で起動します。環境変数 `COMSPEC` と `PATH` には従いません。`termination_scope` の指定に関係なく子孫まで終了させ、`shell_route` は参照しません。`options` は NULL を渡せます (ゼロ初期化と同じです)。`options` を渡す場合、`argv` は NULL でなければなりません。期限と戻り値は `cplat_process_run_sync` と同じです。`status_out` に格納するのはシェルの終わり方です ([終了の値](#終了の値) 参照) |
| `popen()` | 同期の実行 (`cplat_process_run_sync` / `cplat_process_run_shell_sync`) の `CPLAT_PROCESS_STDIO_CALLBACK` と `output_fn` / `output_context` | 標準出力または標準エラー出力の `mode` に `CPLAT_PROCESS_STDIO_CALLBACK` を指定すると、実行中の出力を `output_fn` へ渡します。非同期の起動 (`cplat_process_start`) では使えません。非同期で出力を受け取る場合は `CPLAT_PROCESS_STDIO_NATIVE_HANDLE` を使います。`cplat_process_start` や標準入力への `CALLBACK`、`output_fn` が NULL のままの `CALLBACK` は `CPLAT_ERR_INVALID_ARGUMENT` です |

#### 起動の失敗と段階

起動の関数 (`cplat_process_start`、`cplat_process_run_sync`、`cplat_process_run_shell_sync`、`cplat_process_windows_start_with_logon`、`cplat_session_process_start`) は、末尾の引数 `stage_out` と `detail_out` に、失敗した段階と OS のエラーの詳細を格納します。どちらも NULL を渡せます。

```c
cplat_process_start_stage stage;
cplat_error detail;
int ret = cplat_process_start(&options, &process, &stage, &detail);

if (ret == CPLAT_ERR_NOT_FOUND && stage == CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY)
{
    fprintf(stderr, "作業ディレクトリがありません: %s\n", options.working_directory);
}
```

Table: 起動の失敗の例

| 原因 | 戻り値 | 段階 (`CPLAT_PROCESS_START_STAGE_` を省略) |
|---|---|---|
| プログラムがない | `CPLAT_ERR_NOT_FOUND` | `EXECUTE` |
| 実行する権限がない | `CPLAT_ERR_PERMISSION_DENIED` | `EXECUTE` |
| 作業ディレクトリがない | `CPLAT_ERR_NOT_FOUND` | `WORKING_DIRECTORY` |
| ユーザーを切り替える権限がない | `CPLAT_ERR_PERMISSION_DENIED` | `IDENTITY` |
| 標準入出力に渡した番号が開いていない | `CPLAT_ERR_UNKNOWN` | `STDIO` |
| 指定した優先度にする権限がない | `CPLAT_ERR_PERMISSION_DENIED` | `PRIORITY` |
| 引数の誤り、メモリの不足、終了要求による取りやめ | 原因に応じた結果コード | `PREPARE` |

戻り値が失敗で、段階が `NONE` の場合は、起動した後の失敗 (期限切れなど) です。  
シェルに渡したコマンド文字列の中でコマンドが見つからない場合は、起動の失敗ではなく、シェルが決めた終了コードになります。

#### 終了の値

`cplat_process_get_exit_status`、`cplat_process_run_sync`、`cplat_process_run_shell_sync`、`cplat_elevated_process_run_if_needed`、`cplat_elevated_process_run_with_result`、`cplat_elevated_process_run_piped` は、子プロセスの終了の値を `cplat_process_exit_status` で返します。

Table: `cplat_process_exit_status` の値

| `kind` | `exit_code` | `abnormal_code` |
|---|---|---|
| `CPLAT_PROCESS_EXIT_KIND_NONE` (終了していない、起動していない、または値を取得できない) | `EXIT_FAILURE` | 0 |
| `CPLAT_PROCESS_EXIT_KIND_EXITED` (通常の終了) | プログラムが返した終了コード | 0 |
| `CPLAT_PROCESS_EXIT_KIND_ABNORMAL` (異常終了) | `EXIT_FAILURE` | Linux はシグナルの番号、Windows は OS の終了の値 |

成功かどうかは、戻り値が `CPLAT_OK` で、`exit_code` が 0 であることで判定できます。異常終了の原因が必要な場合だけ、`kind` と `abnormal_code` を調べます。

```c
cplat_process_exit_status status;
int ret = cplat_process_run_sync(&options, timeout, &status, NULL, NULL);

if (ret != CPLAT_OK)
{
    /* 起動の失敗、期限切れなど。status.kind は CPLAT_PROCESS_EXIT_KIND_NONE です。 */
}
else if (status.kind == CPLAT_PROCESS_EXIT_KIND_ABNORMAL)
{
    fprintf(stderr, "異常終了しました: %u\n", (unsigned int)status.abnormal_code);
}
else if (status.exit_code != 0)
{
    fprintf(stderr, "終了コード: %d\n", status.exit_code);
}
```

完了を待つ関数と権限を昇格する関数は、失敗を返す場合に `CPLAT_PROCESS_EXIT_KIND_NONE` の値を格納します。昇格が不要な場合 (`*handled_out` が 0) も同じです。`cplat_process_get_exit_status` は、失敗を返す場合に格納先を変えません。

cplat が強制終了した子プロセスは、どちらの OS でも `CPLAT_PROCESS_EXIT_KIND_ABNORMAL` です。`abnormal_code` は、Linux では 9 (`SIGKILL`)、Windows では `CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE` (`0xE0435054`) です。

Windows の種別は、終了の値からの推定です。推定に使う値の範囲と、推定が外れる場合は、[実行時支援 (runtime) 機能仕様](functional-spec/runtime.md) と `cplat/runtime/process.h` を参照してください。

`cplat_process_run_shell_sync` が返すのは、シェルの終わり方です。中のコマンドがシグナルで終了し、シェルが 128 以上の終了コードを返した場合は、`CPLAT_PROCESS_EXIT_KIND_EXITED` です。コマンドの異常終了を確実に見分ける場合は、`cplat_process_run_sync` でコマンドを直接起動します。

#### 終了と待機

`cplat_process_dispose` はハンドルを閉じますが、その失敗を通知しません。`cplat_process_run_sync` は子プロセスを起動して指定した時間幅で終了を待ちます。子孫の管理が有効でない場合、期限切れでは直接の子だけを直ちに強制終了し、`CPLAT_ERR_TIMEOUT` を返します。

`termination_scope` が `CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS` の場合と、`cplat_process_run_shell_sync` では、期限切れで次の順に処理します。猶予時間が 0 より大きい場合は、終了を依頼してから、その時間を上限に直接の子の終了を待ちます。終了の依頼は、Linux ではグループへ `SIGTERM`、Windows ではグループへ `CTRL_BREAK_EVENT` です。その後、直接の子がすでに終了していても、残った子孫を終了させるためにグループまたはジョブの全体を強制終了します。直接の子の回収は、`CPLAT_PROCESS_TERMINATE_WAIT_MS` (3000 [ms]) を上限に待ちます。戻り値は `CPLAT_ERR_TIMEOUT` です。

Linux で、自分でプロセス グループを抜けた子孫 (`setsid()` や `setpgid()` を呼ぶもの) は終了させられません。Windows の終了の依頼は、親とコンソールを共有するプロセスにだけ届きます。

子孫の管理を有効にした `cplat_process_run_sync` と `cplat_process_run_shell_sync` は、待機中に親が終了要求を受けると、期限切れと同じ手順 (終了の依頼、猶予、強制終了、回収) を直ちに始めます。子を回収できた場合は `CPLAT_OK` を返し、終わり方に応じた終了の値を格納します。終了要求コールバックを登録していない親が終了要求を受けてから、親が終了するまでの間に、これらの同期の実行を新しく呼ぶと、子を起動せずに `CPLAT_ERR_CANCELED` を返します。この間には、終了の保留の間と、Windows で時間の上限があるコンソール制御イベントの後に既存の手順へ進む間の両方を含みます。Linux で親が終了処理を準備した後に `exec` せずに `fork()` した子プロセスから呼び出した場合は、ロックと初期化処理に触れず、子を起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。

`system()` が待機中に行うシグナルの設定変更は行いません。ハンドラーの設置と終了の保留は、[cplat の前提](prerequisites.md) を参照してください。

`shell_route` に `CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE` を指定すると、OS が直接実行できないファイルだけをシェル経由で実行します。見つからないコマンドはシェルへ回しません。Linux では、`execve()` が `ENOEXEC` で失敗したファイルを `/bin/sh` にパスと残りの引数を渡して実行します。

Windows で、`argv[0]` の拡張子が `.bat` または `.cmd` (大文字と小文字を区別しない) のバッチ ファイルを `cplat_process_start` または `cplat_process_run_sync` に渡した場合、ゼロ初期化の指定 (`shell_route` が `CPLAT_PROCESS_SHELL_ROUTE_NEVER`) では起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。`CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE` を指定すると、システム ディレクトリの `cmd.exe` を `/d /s /c` で起動して実行します。環境変数 `COMSPEC` には従いません。パスまたは引数が拒否する文字 (二重引用符 (`"`)、`%`、`!`、`^`、`&`、`|`、`<`、`>`、`(`、`)`、復帰、改行) を含む場合は、起動せずに `CPLAT_ERR_INVALID_ARGUMENT` を返します。拡張子のない名前には `.exe` だけを補い、バッチ ファイルは拡張子を明示した場合だけ対象になります。

主な型と定数: `cplat_process_exit_status`、`cplat_process_exit_kind` (`CPLAT_PROCESS_EXIT_KIND_NONE` / `_EXITED` / `_ABNORMAL`)、`cplat_process_start_stage` (`CPLAT_PROCESS_START_STAGE_NONE` / `_PREPARE` / `_IDENTITY` / `_WORKING_DIRECTORY` / `_STDIO` / `_EXECUTE` / `_PRIORITY`)、`cplat_process_termination_scope` (`CPLAT_PROCESS_TERMINATION_SCOPE_CHILD` / `_DESCENDANTS`)、`cplat_process_shell_route` (`CPLAT_PROCESS_SHELL_ROUTE_NEVER` / `_NON_EXECUTABLE_FILE`)、`cplat_process_output_stream` (`CPLAT_PROCESS_OUTPUT_STREAM_STDOUT` / `_STDERR`)、`cplat_process_output_fn` (取り込んだ出力を受け取るコールバック)、`CPLAT_PROCESS_STDIO_CALLBACK` (`cplat_process_stdio_mode`。同期の実行の標準出力と標準エラー出力だけで使えます)。

ゼロ初期化した `cplat_process_options` は、Windows のバッチ ファイルを除き、子孫の管理、シェルへの回送、出力の取り込みを行いません。

Table: `cplat_process_options` に加えた項目

| 項目 | 型 | ゼロ初期化の意味 | 内容 |
|---|---|---|---|
| `termination_scope` | `cplat_process_termination_scope` | 直接の子だけ (`CPLAT_PROCESS_TERMINATION_SCOPE_CHILD`) | `CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS` を指定すると、子を独立したプロセス グループ (Linux) またはジョブ (Windows) に入れて起動します。 |
| `termination_grace_period` | `cplat_timespan` | 0 (依頼せずに強制終了) | 終了の依頼から強制終了までの猶予時間です。0 以上の有限の値を指定します。0 より大きい値は、`termination_scope` が `CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS` の場合だけ指定できます。 |
| `shell_route` | `cplat_process_shell_route` | シェルへ回さない (`CPLAT_PROCESS_SHELL_ROUTE_NEVER`) | `CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE` を指定すると、OS が直接実行できないファイルをシェル経由で実行します。 |
| `output_fn` | `cplat_process_output_fn` | NULL (取り込まない) | `stdout_spec` または `stderr_spec` の `mode` が `CPLAT_PROCESS_STDIO_CALLBACK` の場合に、出力を受け取るコールバックです。NULL のまま `CALLBACK` を指定すると `CPLAT_ERR_INVALID_ARGUMENT` です。 |
| `output_context` | `void *` | NULL | `output_fn` へ渡す任意のポインターです。 |
| `priority` | `int` | 指定しない (`CPLAT_PROCESS_PRIORITY_DEFAULT`) | 子の優先度です。値は [実行優先度 (両 OS 共通)](#実行優先度-両-os-共通) と同じです。指定した優先度にできない場合は、プログラムを実行せずに `CPLAT_ERR_PERMISSION_DENIED` を返します。 |

`cplat_process_run_shell_sync` は `termination_scope` の指定に関係なく子孫まで終了させます。そのため、呼び出し側の `termination_scope` が `CPLAT_PROCESS_TERMINATION_SCOPE_CHILD` のままでも、猶予時間を指定できます。

### 実行優先度 (両 OS 共通)

対象ヘッダー: `cplat/runtime/process_priority.h`

プロセス全体の優先度を上げ下げする場合は、この API を使います。スレッドの指定、ほかのプロセスの指定、I/O の優先度などの細かい調整には、[Linux 専用](#実行優先度-linux-専用) と [Windows 専用](#実行優先度-windows-専用) の API を使います。

Table: 両 OS に共通する実行優先度 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| 全スレッドへの `sched_setattr()` (Linux) / `SetPriorityClass()` (Win32) | `cplat_process_set_priority(priority, detail_out)` | 自プロセスの全体に設定します。権限が不足する場合は、変えた優先度を元に戻して `CPLAT_ERR_PERMISSION_DENIED` を返します (Linux の一般ユーザーでは、一部のスレッドを戻せないことがあります)。Linux でスレッドが作られ続けて設定し終えられない場合は `CPLAT_ERR_BUSY` を返します |
| `sched_getattr()` (Linux) / `GetPriorityClass()` (Win32) | `cplat_process_get_priority(priority_out, detail_out)` | Linux はメイン スレッドの値、Windows は優先度クラスに対応する名前付きの値を返します |
| 起動した子への `setpriority()` (Linux) / `CreateProcess()` の優先度クラス (Win32) | `cplat_process_options` の `priority` | プログラムの実行を始める前に設定します |

値は `int` で、大きいほど優先します。名前付きの値は `CPLAT_PROCESS_PRIORITY_IDLE` (1)、`_BELOW_NORMAL` (10)、`_NORMAL` (20)、`_ABOVE_NORMAL` (27)、`_HIGH` (34)、`_MAX` (40)、`_REALTIME` (101)、`_REALTIME_MAX` (199) です。1 から 40 と 101 から 199 の間の値も指定できます。  
Linux の一般ユーザーは、既定の設定では、下げた優先度を元に戻せません。  
リアルタイムの優先度は、待たずに動き続ける処理に使うと、ほかの処理が進まなくなります。危険の詳細はヘッダーのコメントを参照してください。

### 実行優先度 (Linux 専用)

対象ヘッダー: `cplat/runtime/process_priority_linux.h`

Table: Linux の実行優先度 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `sched_setscheduler()` / `sched_getscheduler()` + `sched_getparam()` | `cplat_process_priority_linux_set_policy(...)` / `cplat_process_priority_linux_get_policy(...)` | ポリシーは cplat 独自の列挙型で指定し、`SCHED_RESET_ON_FORK` は独立した引数で扱います |
| `sched_setattr()` / `sched_getattr()` (`SCHED_DEADLINE`) | `cplat_process_priority_linux_set_deadline(...)` / `cplat_process_priority_linux_get_deadline(...)` | ラッパーがない版では `syscall()` で呼び出します。C ランタイムの前提は [cplat の前提](prerequisites.md) を参照してください |
| `setpriority(PRIO_PROCESS)` / `getpriority(PRIO_PROCESS)` | `cplat_process_priority_linux_set_nice(...)` / `cplat_process_priority_linux_get_nice(...)` | 範囲外の nice 値は丸めずに拒否します。取得値の -1 を失敗と区別します |
| `ioprio_set()` / `ioprio_get()` | `cplat_process_priority_linux_set_io_priority(...)` / `cplat_process_priority_linux_get_io_priority(...)` | クラスとレベルを別の引数で扱います |
| `sched_setattr()` / `sched_getattr()` (`SCHED_FLAG_UTIL_CLAMP`) | `cplat_process_priority_linux_set_utilization_clamp(...)` / `cplat_process_priority_linux_get_utilization_clamp(...)` | ポリシーを変えずにクランプだけを変更します。非対応のカーネルでは `CPLAT_ERR_UNSUPPORTED` を返します |

ID はスレッド ID として扱い、0 は呼び出しスレッドです。PID を渡すと、そのプロセスのメイン スレッドだけが変わります。  
権限不足は `CPLAT_ERR_PERMISSION_DENIED`、対象不在は `CPLAT_ERR_NOT_FOUND` で通知します。

### スタック サイズの上限 (Linux 専用)

対象ヘッダー: `cplat/runtime/stack_limit_linux.h`

Table: Linux のスタック サイズの資源上限 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `getrlimit(RLIMIT_STACK)` | `cplat_stack_limit_linux_get(...)` | `RLIM_INFINITY` を `CPLAT_STACK_LIMIT_LINUX_UNLIMITED` (`UINT64_MAX`) で返します |
| `getrlimit(RLIMIT_STACK)` + `setrlimit(RLIMIT_STACK)` | `cplat_stack_limit_linux_raise_to_hard_limit(...)` | ソフト リミットをハード リミットまで引き上げます。すでに等しい場合は `CPLAT_SKIPPED` を返します |

引き上げはメイン スレッドのスタックにだけ適用されます。他のスレッドは、作成時にスタック サイズを指定してください。

### 実行優先度 (Windows 専用)

対象ヘッダー: `cplat/runtime/process_priority_windows.h`

Table: Windows の実行優先度 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `SetPriorityClass()` / `GetPriorityClass()` | `cplat_process_priority_windows_set_class(...)` / `cplat_process_priority_windows_get_class(...)` | `REALTIME` の黙った格下げを検出し、元のクラスへ戻して `CPLAT_ERR_PERMISSION_DENIED` を返します。復元に失敗した場合は、元のクラスへ戻らないことがあります |
| `SetPriorityClass(PROCESS_MODE_BACKGROUND_BEGIN / END)` | `cplat_process_priority_windows_begin_background_mode(...)` / `cplat_process_priority_windows_end_background_mode(...)` | 自プロセス専用です。二重の開始とモード外での終了は `CPLAT_SKIPPED` を返します |
| `SetProcessInformation()` / `GetProcessInformation()` (`ProcessMemoryPriority`) | `cplat_process_priority_windows_set_memory_priority(...)` / `cplat_process_priority_windows_get_memory_priority(...)` | - |
| `SetProcessInformation()` / `GetProcessInformation()` (`ProcessPowerThrottling`) | `cplat_process_priority_windows_set_power_throttling(...)` / `cplat_process_priority_windows_get_power_throttling(...)` | 実行速度の抑制 (EcoQoS) だけを扱い、他の制御を保ちます |
| `SetProcessPriorityBoost()` / `GetProcessPriorityBoost()` | `cplat_process_priority_windows_set_priority_boost(...)` / `cplat_process_priority_windows_get_priority_boost(...)` | OS の「無効にするか」と逆の意味の「有効か」で扱います |
| `SetThreadPriority()` / `GetThreadPriority()` | `cplat_process_priority_windows_set_thread_priority(...)` / `cplat_process_priority_windows_get_thread_priority(...)` | 対象をスレッド ID で指定します |

ID 0 は自プロセスまたは呼び出しスレッドです。それ以外の ID は関数内で開いて操作し、閉じます。  
対象を開けない場合と特権が不足する場合は `CPLAT_ERR_PERMISSION_DENIED`、存在しない ID は `CPLAT_ERR_NOT_FOUND` で通知します。

### 暗号論的乱数

対象ヘッダー: `cplat/crypto/random.h`

Table: 暗号論的乱数生成 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `RAND_bytes()` (OpenSSL, Linux) / `BCryptGenRandom()` (CNG, Windows) | `cplat_random_bytes(dest, dest_size)` | 全バイト充足を保証 (部分成功なし)。`rand()` のような予測可能な擬似乱数の使用は明示的に禁止 |

### 暗号化・復号

対象ヘッダー: `cplat/crypto/crypto.h`

Table: 暗号化・復号 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| HKDF-SHA-256 (RFC 5869) | `cplat_hkdf_sha256(...)` | 入力鍵から 1 ～ 8,160 バイトの鍵を導出。ソルトと用途情報は省略可能 |
| `EVP_EncryptInit_ex` +`EVP_EncryptUpdate` +`EVP_EncryptFinal_ex` (OpenSSL) / `BCryptEncrypt` (CNG) | `cplat_crypto_encrypt(...)` | AES-256-GCM 固定のワンショット API に集約し、暗号文+タグ連結フォーマットを標準化。平文長と非 NULL の AAD 長は `INT_MAX` バイト、鍵導出のパスフレーズ長は `UINT32_MAX` バイトを上限とし、超過時は `CPLAT_ERR_OUT_OF_RANGE` を返す |
| `EVP_DecryptInit_ex` +`EVP_DecryptUpdate` +`EVP_DecryptFinal_ex` (OpenSSL) / `BCryptDecrypt` (CNG) | `cplat_crypto_decrypt(...)` | 同上。タグ検証を内包し、認証タグ不一致時は `CPLAT_ERR_AUTHENTICATION_FAILED` を返す (失敗時の出力バッファー内容は使用不可) |

Windows の実装は、CNG のハンドルの解放に失敗した場合にプロセスを異常終了します (`cplat_passphrase_to_key` を含む)。  
解放の失敗は内部状態の破壊を示すためです。Linux の実装は、OpenSSL の解放関数が失敗を返さないため、異常終了しません。

### 正規表現

対象ヘッダー: `cplat/regex/regex.h`

POSIX の照合 3 関数は、UTF-8 文字列を扱う cplat の正規表現 API へ置き換えます。

Table: 正規表現操作 API と cplat 代替関数

| 生 API | cplat 代替 |
|---|---|
| `regcomp()` | `cplat_regex_create(...)` |
| `regexec()` | `cplat_regex_search(...)` (部分一致) / `cplat_regex_matches(...)` (全体一致) |
| `regfree()` | `cplat_regex_dispose(...)` |

置換 (`cplat_regex_replace`)、イテレーター (`cplat_regex_iter_*`)、分割 (`cplat_regex_split`) は POSIX regex にない機能で、対応する単一の生 API はありません。  
フラグの対応関係、文字モデル、制限事項の詳細は [正規表現 (regex) 機能仕様](functional-spec/regex.md) を参照してください。

### コンソール制御 (Windows 専用)

対象ヘッダー: `cplat/console/console.h`

Table: Windows コンソール制御 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `SetConsoleOutputCP` +`SetConsoleCP` +`SetConsoleMode(ENABLE_VIRTUAL_TERMINAL_PROCESSING)` (Win32) | `cplat_console_init(...)` | Linux では無処理。UTF-8 出力と VT100 制御シーケンスを有効化する複数 API 呼び出しを集約。設定に失敗しても通知せず、診断が有効な場合に限り診断ログへ記録 |
| `AttachConsole()` (Win32) | `cplat_console_attach_parent(...)` | UAC 昇格後の親コンソール再接続に特化。`AttachConsole` の失敗に加え、標準入力・標準出力・標準エラー出力のいずれかを接続できなかった場合も失敗を返す (`attached_out` は戻り値によらず、親コンソールへ接続していれば 1、していなければ 0) |
| `WriteConsoleU` + `WriteFile` (Win32) / `write(fd, ...)` (POSIX) | `cplat_console_write(...)` | 再接続後に CRT ストリーム (`printf`/`fprintf`) 経由の書き込みが失敗する現象 (実機で確認・原因未特定) を回避する直接書き込み。ただし、`ERROR_INVALID_HANDLE` による間欠的な書き込み失敗 (実機で確認・原因未特定) は発生する |

`cplat_console_dispose()` は `cplat_console_init` が変更したコード ページ/モードを元に戻す後始末です。復元に失敗しても通知せず、診断が有効な場合に限り診断ログへ記録します。

### 圧縮・展開

対象ヘッダー: `cplat/compress/compress.h`

Table: 圧縮・展開 API と cplat 代替ラッパーの差異

| 生 API | cplat 代替 | 差異の要点 |
|---|---|---|
| `deflateInit2` +`deflate` +`deflateEnd` (両 OS 共通の app/zlib) | `cplat_compress(...)` | ワンショット API に集約。先頭 8 バイトへ元サイズ (ネットワーク バイト オーダー) を付加する独自フォーマットで統一 |
| `inflateInit2` +`inflate` +`inflateEnd` (両 OS 共通の app/zlib) | `cplat_decompress(...)` | 同上。`CPLAT_COMPRESS_MAX_UNCOMPRESSED_SIZE` までチャンク分割で展開し、ストリーム破損・途中打ち切り・宣言長との不一致は `CPLAT_ERR_CORRUPT_DATA` を返す |

### DLL エクスポート マクロ (Windows 専用)

対象ヘッダー: `cplat/base/dll_exports.h`

関数ではなくプリプロセッサ マクロですが、生のコンパイラ拡張構文を直接使わせず経由させる 1 対 1 の対応です。

Table: DLL エクスポート・インポート構文と cplat マクロの対応

| 生の構文 | cplat 代替 |
|---|---|
| `__declspec(dllexport)` / `__declspec(dllimport)` (Win32)、`__attribute__((visibility("default")))` (Linux/GCC) | `CPLAT_DLL_EXPORT(prefix)` |
| `__stdcall` (Win32) | `CPLAT_DLL_API(prefix)` (Linux では空) |

リンク方式や動的ライブラリの成果物構成は [link-policy.md](link-policy.md) を参照してください。

### プラットフォームとアーキテクチャーの検出

本節と「コンパイラの検出、属性、便利マクロ」節が扱う分岐の書き方の規範は [platform-abstraction-guideline.md](platform-abstraction-guideline.md) を参照してください。

対象ヘッダー: `cplat/base/platform.h`

cplat は 64 ビット環境専用です。  
`platform.h` はポインターの幅を `static_assert` で検査し、32 ビット環境ではコンパイル時にエラーとします。

Table: プラットフォームおよびアーキテクチャー検出マクロの対応

| 生の構文 | cplat 代替 |
|---|---|
| `#if defined(__linux__)` | `#ifdef PLATFORM_LINUX` |
| `#if defined(_WIN32) \|\| defined(_WIN64)` | `#ifdef PLATFORM_WINDOWS` |
| プラットフォーム名を文字列で得たい (`#if` で分岐して個別にリテラルを書く) | `PLATFORM_NAME` ("Windows"/"Linux"/"Unknown") |
| アーキテクチャー名を文字列で得たい | `ARCH_NAME` ("x64"/"Unknown") |

### コンパイラの検出、属性、便利マクロ

対象ヘッダー: `cplat/base/compiler.h`、`cplat/base/attribute.h`、`cplat/base/macro.h`

Table: コンパイラ検出、属性、便利マクロの対応

| 生の構文 | cplat 代替 |
|---|---|
| `#if defined(_MSC_VER)` | `#ifdef COMPILER_MSVC` |
| `#if defined(__GNUC__) && !defined(__clang__)` | `#ifdef COMPILER_GCC` |
| コンパイラ名/バージョンを文字列や数値で得たい | `COMPILER_NAME` / `COMPILER_VERSION` |
| `__attribute__((always_inline))` (GCC) / `__forceinline` (MSVC) | `CPLAT_FORCE_INLINE` (`attribute.h`) |
| `__attribute__((noinline))` (GCC) / `__declspec(noinline)` (MSVC) | `CPLAT_NO_INLINE` (`attribute.h`) |
| `__attribute__((noreturn))` (GCC) / `__declspec(noreturn)` (MSVC) | `CPLAT_NO_RETURN` (`attribute.h`) |
| `_Thread_local` (C, GCC) / `thread_local` (C++, GCC) / `__declspec(thread)` (MSVC) | `CPLAT_THREAD_LOCAL` (`attribute.h`) |
| `__attribute__((format(printf, i, j)))` (GCC と Clang) | `CPLAT_PRINTF_FORMAT(i, j)` (`attribute.h`。関数の宣言の末尾) |
| `__attribute__((format(scanf, i, j)))` (GCC と Clang) | `CPLAT_SCANF_FORMAT(i, j)` (`attribute.h`。関数の宣言の末尾) |
| `_Printf_format_string_` (MSVC の SAL) | `CPLAT_PRINTF_FORMAT_STRING` (`attribute.h`。書式の引数の型の前) |
| `_Scanf_format_string_` (MSVC の SAL) | `CPLAT_SCANF_FORMAT_STRING` (`attribute.h`。書式の引数の型の前) |
| `/* fall through */`、`__attribute__((fallthrough))`、`[[fallthrough]]` | `CPLAT_FALLTHROUGH;` (`attribute.h`) |
| 配列の要素数を求める (`sizeof(a) / sizeof(a[0])`、`_countof`、`_Countof`) | `CPLAT_COUNTOF(array)` (`macro.h`。`size_t` の整数定数式。ポインターを渡すとコンパイル エラーになる処理系がある。MSVC の C は検出しない。要素が 1 [byte] の `char` の配列の容量は `sizeof(配列)`) |
| 引数のマクロを展開してから文字列化する (`#` を 2 段のマクロで書く) | `CPLAT_STRINGIFY(token)` (`macro.h`) |
| 引数のマクロを展開してからトークンを連結する (`##` を 2 段のマクロで書く) | `CPLAT_CONCAT(left, right)` (`macro.h`) |
| 構造体のメンバーの大きさ (`sizeof(((type *)0)->member)`) | `CPLAT_SIZEOF_MEMBER(type, member)` (`macro.h`。整数定数式) |

### Windows SDK の取り込み順序 (Windows 専用)

対象ヘッダー: `cplat/base/windows_sdk.h`

Table: Windows SDK ヘッダー取り込み構文と cplat ヘッダーの差異

| 生の構文 | cplat 代替 | 差異の要点 |
|---|---|---|
| `#include <windows.h>` を先に取り込む | `#include <cplat/base/windows_sdk.h>` | `winsock2.h`/`ws2tcpip.h` を `windows.h` より先に取り込む正しい順序を保証し、レガシ `winsock.h` との衝突を防ぐ |

## 独自機能 API (単一の生 API と 1 対 1 対応しない)

次は cplat 独自の機能で、単一の生 API とは 1 対 1 で対応しません。  
「生の構文」列には、対応する生の関数がある場合はその名前を、ない場合は用途を記載します。  
「生の構文」列を主キーとした逆引きはできませんが、cplat が公開する API を用途から引けるようにするため掲載します。

### ハッシュ テーブル

対象ヘッダー: `cplat/hashtable/hashtable.h`

通常の `cplat_hashtable_create` は、構築時に指定したレコード数とストレージ容量を固定します。  
内部確保した領域を自動拡張する場合は、`cplat_hashtable_growth_config` で上限を指定し、`cplat_hashtable_create_growable` で構築します。  
上限の 0 は上限なしです。

自動拡張版では、`cplat_hashtable_add` と `cplat_hashtable_upsert` がレコード数、キー ストレージ、値ストレージを拡張します。  
`cplat_hashtable_update` と `cplat_hashtable_update_rec` は値ストレージだけを拡張します。  
断片化だけが原因なら、容量を増やさず同容量で再構築します。  
`cplat_hashtable_insert_direct`、外部領域、`cplat_hashtable_attach` は自動拡張の対象外です。

自動再構築が発生した書き込みでは、取得済みの設定、キー、値、管理領域、データ領域への参照がすべて無効になります。  
永続化した領域を `cplat_hashtable_attach` で再接続しても、自動拡張設定は復元されません。

固定レコード数、固定ストレージ容量、遅延削除を持つハッシュ テーブルです。  
単一の標準 API とは対応しません。

キーと値は個別にバイナリ (`CPLAT_HASHTABLE_FIELD_BINARY`)、固定長 NUL 終端文字列、可変長 NUL 終端文字列を選択できます。  
通常の `cplat_hashtable_create` では、可変長文字列の容量を `key_storage_size` または `value_storage_size` で指定し、自動拡張しません。  
断片化で連続領域が不足すると、合計空き容量が足りていても `CPLAT_ERR_STORAGE_FULL` です。  
必要に応じて `cplat_hashtable_compact` を明示的に呼び出してから再試行します。  
格納先の確保は、空き領域を管理する空きリストの先着適合で行い、空きブロックの個数を H として O(H) です。  
断片化がなければ H は 1 のため、実質 O(1) で完了します。  
格納済みブロックの配置は、`cplat_hashtable_compact`、`cplat_hashtable_resize`、`cplat_hashtable_rebuild_into`、または自動再構築で変わります。  
`cplat_hashtable_compact` は同一のストレージ内で、ほかの操作は移行先の領域へ詰め直します。  
確保は空き領域だけを使うため、対象レコード以外のブロックを動かしません。  
取得済みの可変長参照が無効になるのは、そのフィールドの更新・回収・再利用、`cplat_hashtable_compact`、`cplat_hashtable_clear`、`cplat_hashtable_resize`、`cplat_hashtable_rebuild_into`、自動再構築、`cplat_hashtable_dispose` です。  
空きリストは可変長ストレージ 1 個につき `capacity + 1` 要素を占め、必要バッファー サイズに含まれます。  
必要バッファー サイズは `cplat_hashtable_required_size` で求めてください。  
ストレージの管理方式は [hashtable 可変長ストレージの管理方式](doxybook2_internal/Files/libsrc/cplat/hashtable/hashtable-storage-allocator.md) を参照してください。  
バイナリ値は `value_size` バイトのバイト列として `memcpy` で授受します。  
値の格納境界は設定の `value_align` で決まります。  
既定の `0` では値を隙間なく並べ、値への参照を返す API も型のアラインメントを保証しないため、型付きポインターとして直接参照せず `memcpy` で取り出します。  
`value_align` に非 0 (2 の冪、`CPLAT_HASHTABLE_VALUE_ALIGN_MAX` 以下) を指定すると、値をその境界へ整列させ、`buf_data` にも同じ境界を要求します。  
この場合に限り、値への参照を境界を満たす型のポインターとして直接参照できます。  
可変長値では `value_align` は `0` でなければなりません。

固定長文字列を追加または更新するときは、NUL 終端文字列をそのまま渡します。  
未使用部分は内部で 0 埋めするため、呼び出し側で固定長まで fill する必要はありません。

可変長フィールドへの参照は、そのフィールドの更新、回収、再利用、または `compact`、`clear`、`dispose` まで有効です。  
別のレコードや別のフィールドを更新しただけでは無効になりません。  
安全に保持する場合は、固定長文字列と可変長文字列のどちらも `*_copy` を使います。  
`dest == NULL`、`dest_size == 0` で NUL を含む必要量を照会できます。  
バイナリも `*_copy` で取得できます。必要量は、キーでは有効長、値では `value_size` です。

バイナリ キーは `key_size` を上限とし、レコードごとに有効長を持ちます。  
有効長を受け取らない関数は `key_size` を有効長として扱います。  
`key_size` より短いキーは、`_with_key_size` の付く関数へ有効長と一緒に渡します。呼び出し側で `key_size` まで 0 埋めする必要はありません。  
キーは有効長と有効長までのバイト列がともに等しい場合に一致するため、末尾の 0 だけが異なるキーも有効長が異なれば別のキーです。  
`_with_key_size` の関数は、バイナリ キー以外のテーブルでは `CPLAT_ERR_INVALID_ARGUMENT`、有効長が `key_size` を超えると `CPLAT_ERR_OUT_OF_RANGE` です。  
格納済みキーの有効長は、`cplat_hashtable_get_key_ref` の `key_size_out` または `cplat_hashtable_get_key_copy` の必要量で得られます。

テーブルは変更時刻と世代カウンターの両方を持ちます。  
変更時刻は実時刻のため時計の巻き戻しで逆行しますが、世代カウンターは変更のたびに 1 ずつ増える単調な値です。  
変更の前後関係を判定する場合は世代カウンターを比較し、変更時刻は表示と外部システムとの相関に使います。

レコード番号は内部スロットの 1 相対番号であり、有効期間を持つ内部キーです。  
永続化した番号を別の機会に突き合わせる用途は対象外です。  
`cplat_hashtable_delete` で直ちに空へ戻ったレコード、`cplat_hashtable_push_deleted` で寿命に到達したレコード、`cplat_hashtable_purge_deleted` の削除済みレコード、`cplat_hashtable_clear` のすべて、`reuse_deleted` が非 0 のときに `cplat_hashtable_add` が追い出した削除済みレコード、および `cplat_hashtable_dispose` をまたぐと、番号は無効になりえます。  
`cplat_hashtable_find_recno` で得た番号は、これらを挟まない範囲で使います。  
空へ戻ったスロットと追い出されたスロットは、別のキーへ再利用されます。

Table: ハッシュ テーブル操作における用途別 cplat API

| 用途 | cplat API |
|---|---|
| 必要バッファー サイズを求める | `cplat_hashtable_required_size` / `cplat_hashtable_buffer_size` |
| 管理中バッファーの先頭を得る | `cplat_hashtable_buffer_ref` |
| 構築 / 自動拡張版の構築 / 再接続 / 破棄 | `cplat_hashtable_create` / `cplat_hashtable_create_growable` / `cplat_hashtable_attach` / `cplat_hashtable_dispose` |
| 設定を読む | `cplat_hashtable_get_config_ref` / `cplat_hashtable_get_config_val` |
| 追加 / 更新 / 削除 | `cplat_hashtable_add` / `cplat_hashtable_update` / `cplat_hashtable_update_rec` / `cplat_hashtable_delete` / `cplat_hashtable_delete_rec` |
| 無ければ追加、あれば更新 | `cplat_hashtable_upsert`。新規追加か既存更新かは `inserted_out` で返る。重複も未登録もエラーにしない |
| 削除済み同一キーの追加方針 | `CPLAT_HASHTABLE_ADD_DELETED_OVERWRITE` は新しい値で復活 / `CPLAT_HASHTABLE_ADD_DELETED_REVIVE` は削除前の値で復活 |
| 空きがない場合に削除済みを再利用 | 設定 `reuse_deleted` を非 0 にする。既定値は 0 (0 のままでは自動拡張テーブルも削除済みを再利用せず拡張を選ぶ) |
| レコード番号を指定して直接書き込む | `cplat_hashtable_insert_direct` |
| バイナリ キーを有効長を指定して扱う | `cplat_hashtable_add_with_key_size` / `cplat_hashtable_upsert_with_key_size` / `cplat_hashtable_insert_direct_with_key_size` / `cplat_hashtable_update_with_key_size` / `cplat_hashtable_find_value_ref_with_key_size` / `cplat_hashtable_find_value_copy_with_key_size` / `cplat_hashtable_find_recno_with_key_size` / `cplat_hashtable_find_timestamp_ref_with_key_size` / `cplat_hashtable_find_timestamp_val_with_key_size` / `cplat_hashtable_find_generation_with_key_size` / `cplat_hashtable_delete_with_key_size` |
| 検索 | `cplat_hashtable_find_value_ref` / `cplat_hashtable_find_value_copy` / `cplat_hashtable_find_recno` / `cplat_hashtable_find_timestamp_ref` / `cplat_hashtable_find_timestamp_val` |
| レコード番号から読む | `cplat_hashtable_get_key_ref` / `cplat_hashtable_get_key_copy` / `cplat_hashtable_get_value_ref` / `cplat_hashtable_get_value_copy` / `cplat_hashtable_get_status` / `cplat_hashtable_get_timestamp_ref` / `cplat_hashtable_get_timestamp_val` |
| テーブル横断の変更時刻 | `cplat_hashtable_get_table_timestamp_ref` / `cplat_hashtable_get_table_timestamp_val` |
| 世代カウンターを読む | `cplat_hashtable_get_table_generation` / `cplat_hashtable_get_generation` / `cplat_hashtable_find_generation` |
| タイムスタンプと世代カウンターの粒度 | `CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE` / `CPLAT_HASHTABLE_TIMESTAMP_SCOPE_RECORD`。テーブル横断の世代カウンターは粒度に関わらず常に有効 |
| 固定長値の格納境界 | 設定 `value_align`。上限は `CPLAT_HASHTABLE_VALUE_ALIGN_MAX` |
| 占有状況 | `cplat_hashtable_count_status` / `cplat_hashtable_count` / `cplat_hashtable_deleted_count` / `cplat_hashtable_empty_count`。永続化領域の保持カウンターから取得するため、スロットを走査せず O(1) で完了 |
| 状態で絞って走査する | `cplat_hashtable_next_record`。`CPLAT_HASHTABLE_SCAN_IN_USE` / `_DELETED` / `_EMPTY` のビット和で対象を選ぶ。列挙の終了はエラーではなく `has_record_out` が 0 |
| レコード数とストレージ容量を変える | 内部確保は `cplat_hashtable_resize`、外部領域は `cplat_hashtable_rebuild_into` |
| 削除の加齢と回収 | `cplat_hashtable_push_deleted` / `cplat_hashtable_purge_deleted` / `cplat_hashtable_clear` |
| 可変長ストレージの明示的な圧縮 | `cplat_hashtable_compact`。キーと値を一括して圧縮し、取得済みの可変長参照を無効化。capacity を N、空きブロックの個数を H、使用バイト数を U として O(N log H + U) |
| 寿命無限 | `CPLAT_HASHTABLE_LIFETIME_INFINITE` |
| 整合性検査 | `cplat_hashtable_validate` |

`cplat_hashtable_add` と `cplat_hashtable_insert_direct` は、既存キーとの衝突を `CPLAT_ERR_DUPLICATE_KEY` で通知します。  
`cplat_hashtable_insert_direct` の指定スロットが空でない場合は、`CPLAT_ERR_DUPLICATE_DEFINITION` です。

`cplat_hashtable_attach` は、呼び出し引数の不正を `CPLAT_ERR_INVALID_ARGUMENT`、領域の容量不足を `CPLAT_ERR_BUFFER_TOO_SMALL`、保存ヘッダーの版の不一致を `CPLAT_ERR_VERSION_MISMATCH`、それ以外の保存ヘッダーの不正を `CPLAT_ERR_CORRUPT_DESCRIPTOR` で通知します。

`cplat_hashtable_resize` と `cplat_hashtable_rebuild_into` で変えられるのは、`capacity`、`key_storage_size`、`value_storage_size` の 3 つだけです。  
ほかの項目が現在の設定と異なる場合は `CPLAT_ERR_INVALID_ARGUMENT` です。  
拡大ではレコード番号を保存し、縮小では保存しません。縮小後は `cplat_hashtable_find_recno` で取り直します。  
レコードは 1 件も捨てません。使用中が収まらない場合、および `reuse_deleted` が `0` で削除済みが収まらない場合は `CPLAT_ERR_LIMIT_EXCEEDED` です。  
`reuse_deleted` が非 0 のときだけ、`cplat_hashtable_add` の追い出しと同じ規則で削除済みを古い順に空へ戻します。  
可変長ストレージは移行時に詰め直し、詰めた後の使用量が新しい容量を超える場合は `CPLAT_ERR_STORAGE_FULL` です。  
`cplat_hashtable_resize` は内部確保のテーブル専用で、外部領域のテーブルには `CPLAT_ERR_UNSUPPORTED` を返します。

`cplat_hashtable_create_growable` では、レコード容量または可変長キー・値ストレージの不足時に自動拡張 (連続領域だけが不足し総空き容量が足りる場合は同容量へ詰め直し) が起きます。  
`lifetime` が 3 以上で `cplat_hashtable_push_deleted` が追いつかない場合 (または無限)、かつ `reuse_deleted` が 0 のときに異なるキーの追加と削除を繰り返すと、削除済みスロットが再利用されず `max_capacity` または確保限界までレコード容量が増え続けます。  
避ける方法 (寿命 2・`reuse_deleted` 非 0・定期回収・上限設定) と詳細は、`cplat/hashtable/hashtable.h` の `cplat_hashtable_create_growable` の説明を参照してください。

### 文字列カタログ

対象ヘッダー: `cplat/string_catalog/string_catalog.h`、`cplat/string_catalog/catalog.h`、`cplat/string_catalog/argument.h`、`cplat/string_catalog/language.h`

文字列キーごとに引数の型と項目メタデータ、言語別の文言を定義し、実行時に値を差し込んで文字列を組み立てます。  
言語別のリソースには語順だけを持たせ、値の表現は引数の種別が決めます。単一の標準 API とは対応しません。

カタログはライブラリが保持しません。利用側が `cplat_string_catalog_entry` の配列と任意のインデックス表を `cplat_string_catalog` にまとめ、呼び出しごとに渡します。  
配列と項目が参照する引数定義、説明文は複製せず参照だけを保持するため、指す領域はカタログを使用する間ずっと有効である必要があります。

Table: 文字列カタログ操作における用途別 cplat API

| 用途 | cplat の API |
|---|---|
| 出力言語の設定 | `cplat_string_catalog_set_language` |
| 出力言語の取得 | `cplat_string_catalog_get_language` |
| 言語タグから出力言語への対応付け | `cplat_string_catalog_language_from_tag` |
| 文字列の組み立て | `cplat_string_catalog_format` |
| 文字列の組み立て (`va_list` 版) | `cplat_string_catalog_vformat` |
| カタログの点検 | `cplat_string_catalog_verify` |
| 文字列キーに対応する項目の取得 | `cplat_string_catalog_get_entry` |
| 分類値の取得 | `cplat_string_catalog_get_category` |
| ID の取得 | `cplat_string_catalog_get_id` |
| 備考の取得 | `cplat_string_catalog_get_note` |

`cplat_string_catalog_get_entry` は、文字列キーごとの省略可能な `id`、引数の種別・名前・説明、分類値、必須の `brief`、省略可能な `details` と `remarks`、書式、備考をまとめて参照するために使用します。未設定の `id`、`details`、`remarks` は NULL です。返されるポインターはカタログ配列の要素を指し、呼び出し側で解放してはなりません。

出力言語はプロセスで 1 つです。組み立ての API に言語引数はありません。  
選択中の言語の要素が NULL の場合は、ニュートラル言語の要素へフォールバックします。ニュートラル言語の要素は NULL にできません。

出力言語を設定していないプロセスでは、最初の参照時に `cplat_ui_language_get_tag` の結果から出力言語を決定します。  
決定は 1 回だけ行い、`cplat_string_catalog_set_language` による設定はこの決定より優先します。  
言語タグを利用側で明示的に指定する場合は `cplat_string_catalog_language_from_tag` を使用します。対応する言語が存在しない場合はニュートラル言語を格納し、`CPLAT_ERR_NOT_FOUND` を返します。

書式は位置指定 (`{0}` から `{49}`) とエスケープだけです。インデックスは 10 進数 2 桁までで、先行ゼロを認めません。  
引数の個数の上限は `CPLAT_STRING_CATALOG_ARGUMENT_MAX` (50) です。

文字列キー (`cplat_string_catalog_entry::key`) は、処理から項目を参照する識別子です。  
ID (`cplat_string_catalog_entry::id`) と分類値 (`cplat_string_catalog_entry::category`) はライブラリが解釈しません。ID は処理では意味を持たない補足の文字列です。分類値の意味と有効な範囲は利用側が決めます。

`cplat_string_catalog_verify` は、すべての定義が一意な文字列キー、書式、引数の個数、引数の種別とメタデータ、インデックス表からの到達、ニュートラル言語の資源の条件を満たすことを確認します。  
条件を満たさない定義を検出した場合は `CPLAT_ERR_MALFORMED_DEFINITION` を返し、最初の 1 件の文字列キーと言語を出力引数へ書き出します。

カタログ定義 (JSONC) から列挙、カタログの表、型付きラッパーを書き出す生成器を `bin_internal/string_catalog_gen.py` に置いています。  
設計の詳細は [string_catalog モジュール](../prod/libsrc/cplat/string_catalog/README.md) を参照してください。

### 文字列カタログの条件式フィルター

対象ヘッダー: `cplat/string_catalog/filter.h`

条件式リストをポインターを含まないフィルター オブジェクトへコンパイルし、カタログへ関連付けたスロットで、文字列キーと引数値が条件に一致するかを判定します。  
一致の有無にかかわらず文字列を組み立て、一致結果を出力引数で返します。一致したトレースをどう扱うかは利用側が決めます。

Table: 文字列カタログの条件式フィルターにおける用途別 cplat API

| 用途 | cplat の API |
|---|---|
| 条件式リストのコンパイル | `cplat_string_catalog_filter_compile` |
| 行の置換、挿入、削除 | `cplat_string_catalog_filter_compile_line` / `cplat_string_catalog_filter_insert_line` / `cplat_string_catalog_filter_remove_line` |
| フィルター オブジェクトの検証と情報取得 | `cplat_string_catalog_filter_validate` / `cplat_string_catalog_filter_get_info` |
| 行のデコンパイル | `cplat_string_catalog_filter_decompile_line` |
| スロットの作成と破棄 | `cplat_string_catalog_filter_slot_create` / `cplat_string_catalog_filter_slot_dispose` |
| スロットを作成したカタログの取得 | `cplat_string_catalog_filter_slot_get_catalog` |
| フィルター オブジェクトの適用と取得 | `cplat_string_catalog_filter_slot_apply` / `cplat_string_catalog_filter_slot_snapshot` |
| 適用せずに確かめ、型が合わない比較要素の警告を取得 | `cplat_string_catalog_filter_slot_check` |
| 行の有効、無効と無効にした原因の取得 | `cplat_string_catalog_filter_slot_get_line_error` |
| 行の自然文での表現 | `cplat_string_catalog_filter_slot_describe_line` |
| 引数値によらない判定 | `cplat_string_catalog_filter_slot_test` |
| 判定と文字列の組み立て | `cplat_string_catalog_filter_slot_format` / `cplat_string_catalog_filter_slot_vformat` |
| カタログの識別値の計算 | `cplat_string_catalog_filter_get_catalog_id` |
| ソース領域への公開と情報取得 | `cplat_string_catalog_filter_source_publish` / `cplat_string_catalog_filter_source_get_info` |
| スロットへのソース領域と書き込み側の排他の結び付け、取り込み状態の取得 | `cplat_string_catalog_filter_slot_attach_source` / `cplat_string_catalog_filter_slot_get_source_status` |

フィルター オブジェクトのバイト数は `CPLAT_STRING_CATALOG_FILTER_IMAGE_SIZE` で行数の上限と行幅から求めます。  
ソース領域のバイト数は `CPLAT_STRING_CATALOG_FILTER_SOURCE_SIZE` で求めます。コマンド `string-catalog-filter-required-size` でも、行数の上限と行幅から表示できます。スロットは判定付きの組み立てのたびに版番号を比べ、変化した場合に取り込みます。  
条件式を編集する利用側は、公開や適用の前に `cplat_string_catalog_filter_slot_check` で型の不一致と同名の引数の型区分の混在を確かめ、警告を人へ表示します。`cplat_string_catalog_filter_slot_describe_line` も、型区分が混在する引数を説明文の末尾に注記します。  
分類値の名前 (`cplat_string_catalog_filter_category_names`) は、スロットの作成時に `cplat_string_catalog_filter_slot_create` へ渡します。作成後は変更できません。  
設計の詳細は [文字列カタログの条件式フィルターの設計](proposals/string-catalog-filter-design.md) を参照してください。

### スレッドと同期プリミティブ

対象ヘッダー: `cplat/sync/sync.h`

Table: スレッドおよび同期プリミティブと cplat API の対応

| 生の構文 | cplat API | 補足 |
|---|---|---|
| `pthread_mutex_t` (POSIX) / `CRITICAL_SECTION` (Win32) | `cplat_local_lock_create` / `cplat_local_lock_lock` / `cplat_local_lock_unlock` / `cplat_local_lock_dispose` | プロセス内ミューテックス。`lock` の `cplat_timespan` 引数で即時・期限付き・無期限を指定します。 |
| `pthread_cond_t` (POSIX) / `CONDITION_VARIABLE` (Win32) | `cplat_condvar_create` / `cplat_condvar_wait` / `cplat_condvar_signal` / `cplat_condvar_broadcast` / `cplat_condvar_dispose` | プロセス内条件変数。`wait` の `cplat_timespan` 引数で即時・期限付き・無期限を指定します。 |
| `pthread_rwlock_t` (POSIX) / `SRWLOCK` (Win32) | `cplat_local_rwlock_create` / `cplat_local_rwlock_lock_shared` / `cplat_local_rwlock_lock_exclusive` / `cplat_local_rwlock_unlock_shared` / `cplat_local_rwlock_unlock_exclusive` / `cplat_local_rwlock_dispose` | プロセス内読み書きロック。ロック取得関数の `cplat_timespan` 引数で即時・期限付き・無期限を指定します。 |
| `pthread_create` +`pthread_join` +`pthread_detach` (POSIX) / `CreateThread` +`WaitForSingleObject` +`CloseHandle` (Win32) | `cplat_thread_create` / `cplat_thread_join` / `cplat_thread_detach` | スレッド生成・待機・切り離しです。`join` の `cplat_timespan` 引数で即時・期限付き・無期限を指定します。`cplat_thread_detach` は切り離しの失敗を通知しません。 |
| `dlopen` + `RTLD_NOLOAD` + `RTLD_NODELETE` (POSIX) / `GetModuleHandleExW` + `FreeLibraryAndExitThread` (Win32) | `cplat_thread_create_holding_module` | `cplat_thread_create` と同じシグネチャで、スレッド関数を含むライブラリへの参照を保持します。利用者がスレッドの終了前にライブラリをアンロードしても、スレッドの実行が継続します。 |
| `open` + `flock` (POSIX) / `CreateFile` + `LockFileEx` (Win32) | `cplat_interprocess_lock_open` / `cplat_interprocess_lock_lock` / `cplat_interprocess_lock_unlock` / `cplat_interprocess_lock_dispose` | ロック ファイル バックエンドで実装したプロセス横断ミューテックス。`identity` はファイル パス (無ければ作成、NULL と空文字列は `CPLAT_ERR_INVALID_ARGUMENT`、開いている間は削除・改名禁止)、確保失敗時は `CPLAT_ERR_OUT_OF_MEMORY`。`flags` は 0 または `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` です (表の後の説明を参照)。`lock` の `cplat_timespan` 引数で即時・期限付き・無期限を指定します。プロセス間受け渡しには `_export_descriptor` / `_import_descriptor` を使用します。`cplat_interprocess_lock_dispose` は破棄の途中の失敗を通知しません。 |
| プロセス横断読み書きロックを取得したい (POSIX/Win32 に単一の生 API なし) | `cplat_interprocess_rwlock_open` / `_lock_shared` / `_lock_exclusive` / `_unlock` / `_dispose` | ロック ファイル バックエンドで実装。`identity` はファイル パス (無ければ作成、NULL と空文字列は `CPLAT_ERR_INVALID_ARGUMENT`、開いている間は削除・改名禁止)、確保失敗時は `CPLAT_ERR_OUT_OF_MEMORY`。`flags` は 0 または `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` です (表の後の説明を参照)。ロック取得関数の `cplat_timespan` 引数で即時・期限付き・無期限を指定します。`cplat_interprocess_rwlock_dispose` は破棄の途中の失敗を通知しません。 |
| `pthread_once` (POSIX) / `InitOnceExecuteOnce` (Win32) | `cplat_call_once(flag, func)` | - |
| `sleep`/`usleep`/`nanosleep` (POSIX) / `Sleep` (Win32) | `cplat_sleep(duration)` | `cplat_timespan` で待機時間を指定します。ゼロは OS 待機なしで成功し、無期限値も指定できます。Linux はシグナルで中断されても同じ単調期限まで待機を続けます。OS の待機に失敗した場合は、時間が過ぎる前にエラーを返します。間隔を空けて繰り返すループでは戻り値を確かめてください。 |
| `sched_yield` (POSIX) / `SwitchToThread` (Win32) | `cplat_thread_yield()` | 実行可能な他のスレッドへ CPU を譲ります。他のスレッドがない場合は即時に戻ります。Windows の譲渡先は現在のプロセッサで実行可能なスレッドに限ります。完了待ちには条件変数または `cplat_sleep()` を使用してください。 |
| `_Atomic` / `<stdatomic.h>` (C11、GCC) ・`<intrin.h>` の Interlocked 系 (MSVC) | `cplat_atomic_load_<型>` / `_store_<型>` / `_exchange_<型>` / `_compare_exchange_<型>` / `_fetch_add_<型>` / `_fetch_sub_<型>` / `cplat_atomic_thread_fence` (対象ヘッダー: `cplat/sync/atomic.h`) | ロックを取らない共有状態の読み書き (統計カウンター、フラグ、世代番号など) に使用。型は `u8`/`i32`/`u32`/`i64`/`u64`/`ptr` (`u8` と `ptr` に `_fetch_add`/`_fetch_sub` はなし)。初期化は `CPLAT_ATOMIC_INIT()` または `{0}`。MSVC の C17 モードは `_Atomic`/`<stdatomic.h>` を持たないため代替します。`volatile` は同期を保証しないため、同期には使わず本 API を使用してください。 |

プロセス横断のロックを所有者限定にするには、`cplat_interprocess_lock_open(identity, flags, lock)` と `cplat_interprocess_rwlock_open(identity, flags, lock)` の `flags` に `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を指定します。  
ロック ファイルを、Linux ではモード 0600、Windows では所有者を実行ユーザーにした、継承しない DACL で作成し、作成したファイルと既存のファイルの両方を、開いた後に確かめます。  
所有者限定でない場合とアクセスが拒否された場合は `CPLAT_ERR_PERMISSION_DENIED`、ファイル システムが所有者または権限を保持できない場合は `CPLAT_ERR_UNSUPPORTED` を返します。確認を満たさないファイルは、権限を直さず、削除もしません。  
`flags` に定義していないビットがある場合は、ファイルを開かずに `CPLAT_ERR_INVALID_ARGUMENT` を返します。  
`flags` はディスクリプターに記録され、`_import_descriptor` は同じ指定で開きます。形式の版が異なるディスクリプターは `CPLAT_ERR_VERSION_MISMATCH` です。

Windows の期限付きの待機は、API によって使う OS の関数が異なり、時間切れの細かさも異なります。  
どの待機も、指定した時間より早く時間切れになりません。

Table: Windows の期限付きの待機で使う OS の関数と時間切れの細かさ

| cplat API | 使う OS の関数 | 時間切れの細かさ |
|---|---|---|
| `cplat_sleep`、`cplat_local_lock_lock`、`cplat_interprocess_lock_lock`、`cplat_interprocess_rwlock_lock_shared` / `_lock_exclusive`、有効なソケットがない `cplat_socket_wait_readable_multi` | 高分解能のタイマー (`CreateWaitableTimerExW`、`SetWaitableTimer`、`WaitForMultipleObjects`) | OS の時計の刻みに左右されません。ロックは、1 ミリ秒と残り時間の短いほうの間隔で取得を試みます |
| `cplat_thread_join`、`cplat_process_wait`、`cplat_process_run_sync`、`cplat_process_run_shell_sync`、`cplat_socket_watch_wait_readable_multi` / `_wait_writable` / `_send_all` / `_recv_all` / `_connect`、IPC の送受信 | 待つハンドルと高分解能のタイマーを、`WaitForMultipleObjects` で同時に待ちます | OS の時計の刻みに左右されません。終了や到着と時間切れが同時の場合は、終了や到着を返します |
| `cplat_condvar_wait`、`cplat_local_rwlock_lock_shared` / `_lock_exclusive` | `SleepConditionVariableSRW`、`SleepConditionVariableCS` | OS の時計の刻み (既定で約 15.6 ミリ秒) の分だけ遅れることがあります |
| `cplat_socket_wait_readable` / `_wait_writable`、有効なソケットがある `cplat_socket_wait_readable_multi` | `WSAPoll` | 同上 |

高分解能のタイマーの作成、設定、待機に失敗した場合は、OS のエラーに対応する結果コードを返します。`Sleep` による待機には切り替えません。

Windows の高分解能のタイマーは、待機が終わる直前に、OS の割り込みを増やすことがあります。短い間隔の待機を繰り返すと、CPU が休む時間が減り、消費電力が増える可能性があります。電池で動く機器では、短い間隔の待機を繰り返さず、通知を待つ方法を使ってください。消費電力の値は測っていません。

期限付きのロックは、取得できるまで約 1 ミリ秒ごとに取得を試みます。長く待つ場合も、この間隔は変わりません。

### コマンド ライン引数の解析

対象ヘッダー: `cplat/argparser/argparser.h`

`getopt`/`getopt_long` (POSIX) に相当する機能を、Windows でも同じ API で使えるように提供します。

Table: コマンド ライン引数解析における用途別 cplat API

| 用途 | cplat API |
|---|---|
| パーサーを argc/argv とともに生成/初期化します (`cplat_argparser_init` は確保や複製の失敗で `CPLAT_ERR_OUT_OF_MEMORY` を返す)。 | `cplat_argparser_handle_create` / `cplat_argparser_init` / `cplat_argparser_handle_dispose` |
| フラグ/オプション/位置引数を登録します。 | `cplat_argparser_register_flag` / `_register_option_int` / `_register_option_int_array` / `_register_option_string` / `_register_option_string_array` / `_register_positional_int` / `_register_positional_int_array` / `_register_positional_string` / `_register_positional_string_array` |
| `int` に収まらない整数の値を登録します。 | `int64_t`: `cplat_argparser_register_option_int64` / `_register_option_int64_array` / `_register_positional_int64` / `_register_positional_int64_array`。`uint64_t`: `cplat_argparser_register_option_uint64` / `_register_option_uint64_array` / `_register_positional_uint64` / `_register_positional_uint64_array` (符号 `-` で始まる値は `CPLAT_ERR_OUT_OF_RANGE`) |
| 整数の値を、用途上の範囲とともに登録します。 | 上の整数の登録関数 12 個の名前の末尾に `_range` を付けた関数 (`cplat_argparser_register_option_int_range` / `_register_option_int64_array_range` / `_register_positional_uint64_range` など)。引数の末尾に下限 `min_value` と上限 `max_value` を加える。範囲の外の値は解析の誤り `CPLAT_ERR_OUT_OF_RANGE` になり、既定の説明に範囲が入る (例: `value of '--port' must be between 1 and 65535`)。格納先の既定値は検査しない。下限が上限より大きい登録は `CPLAT_ERR_INVALID_ARGUMENT` |
| 登録エラーを確認します。 | `cplat_argparser_get_register_error` / `_get_register_error_count` / `_get_register_error_target` / `_get_register_error_message` / `_print_register_error_messages` |
| 初期化時に受け取ったコマンド ラインを解析します。 | `cplat_argparser_parse` |
| 解析エラーを確認します。 | `cplat_argparser_get_error` / `_get_error_index` / `_get_error_target` / `_get_error_message` / `_print_error_messages` |
| 項目が指定されたかを確認します。 | `cplat_argparser_is_specified(name, specified_out)` / `cplat_argparser_handle_is_specified(parser, name, specified_out)` (登録した名前の完全一致。オプションは短い名前と長い名前のどちらでもよい。指定されていれば 1、されていなければ 0 を格納する。登録されていない名前は `CPLAT_ERR_NOT_FOUND`。解析の前は 0) |
| 独自の検証の誤りを記録します。 | `cplat_argparser_handle_set_validation_error` / `cplat_argparser_set_validation_error` (置き換え、次の解析開始、再初期化、破棄で消去。位置は `-1`。複製の一部に失敗しても記録して `CPLAT_ERR_OUT_OF_MEMORY` を返し、対象名欠落は `?`、文欠落は既定文で表示) |
| プログラム名を取得します。 | `cplat_argparser_get_program_name` |
| 使用方法を表示します。 | `cplat_argparser_get_usage` / `cplat_argparser_print_usage` |

整数の登録関数は、ハンドルを渡す版 (`cplat_argparser_handle_register_*`) を含めて 48 個あります。型 (`int`、`int64`、`uint64`)、項目の種類 (`option`、`option_*_array`、`positional`、`positional_*_array`)、範囲の有無 (`_range`) の組み合わせです。  
省略できる項目の指定の有無は、格納先の既定値との比較ではなく、`cplat_argparser_is_specified` で判定します。  
使用例は [cplat コーディング規範](coding-guideline.md) の「引数解析の整数の値と指定の有無」を参照してください。

### 対話的プロンプト

対象ヘッダー: `cplat/prompt/prompt.h`、`cplat/prompt/pinned_prompt.h`

`fgets(stdin)`/`readline` (POSIX) や `ReadConsole` (Win32) を直接使う代わりに使用します。  
通常プロンプトと固定プロンプトの入力関数には、初期化した行バッファーへのポインター `cplat_line_buffer *line` を渡します。  
確定した入力は改行を除いて切り詰めずに格納します。BOM は取り除かず、`lines_read` は変更しません。  
端末でない入力がプロンプト作成時に設定した上限を超えると、行末まで読み捨てて `CPLAT_ERR_LIMIT_EXCEEDED` を返します。次の呼び出しでは次の行を読み取ります。

Table: 対話的プロンプト入力における用途別 cplat API

| 用途 | cplat API |
|---|---|
| 1 行の対話的入力を読み取る | `cplat_prompt_create` / `cplat_prompt_readline` / `cplat_prompt_readline_at` / `cplat_prompt_readline_fmt` / `cplat_prompt_readline_fmt_at` / `cplat_prompt_dispose` |
| 入力欄に初期値を入れた状態で 1 行の対話的入力を読み取る (既存の値を編集させる) | `cplat_prompt_readline_with_initial` / `cplat_prompt_readline_with_initial_at` / `cplat_pinned_prompt_readline_with_initial` / `cplat_pinned_prompt_readline_with_initial_at` |
| 画面下部に固定したプロンプトへ入力しつつ、その上にログを流す | `cplat_pinned_prompt_create` / `cplat_pinned_prompt_readline` / `cplat_pinned_prompt_readline_fmt` / `cplat_pinned_prompt_readline_with_initial` / `cplat_pinned_prompt_write` / `cplat_pinned_prompt_printf` / `cplat_pinned_prompt_status_enable` / `cplat_pinned_prompt_status_set` / `cplat_pinned_prompt_stop_input` / `cplat_pinned_prompt_dispose` |
| 待機中の画面下部固定プロンプトの入力待機を別スレッドから中止する | `cplat_pinned_prompt_stop_input` |
| 入力中の語を補完する (候補が 1 つに定まると灰色で表示し、Tab または → で確定する) | `cplat_prompt_completion_set` / `cplat_pinned_prompt_completion_set` / `cplat_prompt_completions_add` |

### トレース

対象ヘッダー: `cplat/trace/tracer.h`、`cplat/trace/trace_file.h`、`cplat/trace/syslog.h`、`cplat/trace/eventlog.h`、`cplat/trace/etw.h`

Linux syslog、Windows イベント ログ、ETW を個別に呼び出す代わりに、共通のトレーサー API へ集約します。

`cplat_tracer_create` 直後は、すべての出力先のレベルが `CPLAT_TRACE_LEVEL_NONE` (無効) です。  
出力するには、`cplat_tracer_start` の前に出力先ごとのレベルを設定します。

Table: トレース機能における用途別 cplat API

| 用途 | cplat API |
|---|---|
| トレーサーを生成しレベル別に出力を開始/停止します (`cplat_tracer_dispose` は登録簿からの削除などの失敗を通知せず、解放が完了したときだけ `*handle` を NULL にする)。 | `cplat_tracer_create` / `cplat_tracer_start` / `cplat_tracer_stop` / `cplat_tracer_dispose` |
| 出力先ごとのレベルを設定/取得する (標準エラー、ファイル、OS ログ、ETW) | `cplat_tracer_set_stderr_level` / `_get_stderr_level` / `_set_file_level` / `_get_file_level` / `_set_os_level` / `_get_os_level` / `_set_etw_level` / `_get_etw_level` |
| トレーサーの名前/識別子/ファイル名を設定/取得します。 | `cplat_tracer_set_name` / `_get_name` / `_get_identifier` / `_set_file_name` / `_get_file_name` / `_get_file_identifier` |
| メッセージを出力する (ソース ファイル名/行番号を自動付与するマクロ) | `cplat_tracer_write` / `cplat_tracer_writef` |
| バイナリ データを 16 進数で出力する (同上) | `cplat_tracer_write_hex` / `cplat_tracer_write_hexf` |
| `va_list` 版や、ソース位置を自前で制御したい場合の低レベル関数 | `cplat_tracer_writef_at` / `cplat_tracer_vwritef_at` / `cplat_tracer_write_hexf_at` / `cplat_tracer_vwrite_hexf_at` |
| 出力フックを追加/削除します (`cplat_tracer_remove_hook` は停止中でない場合やエントリ不在時は何もせず通知しない)。 | `cplat_tracer_set_hook` / `cplat_tracer_call_next_hook` / `cplat_tracer_remove_hook` |
| トレーサーの状態を取得します。 | `cplat_tracer_get_state` |
| syslog (RFC5424 系、Linux 専用) の書き込みシンクを扱います (`cplat_syslog_sink_dispose` は記述子を閉じる処理の失敗を通知しない)。 | `cplat_syslog_sink_create` / `cplat_syslog_sink_write` / `cplat_syslog_sink_rename` / `cplat_syslog_sink_dispose` |
| Windows イベント ログの書き込みシンクを扱います (`cplat_eventlog_sink_dispose` は登録の解除の失敗を通知しない)。 | `cplat_eventlog_register_source` / `cplat_eventlog_sink_create` / `cplat_eventlog_sink_write` / `cplat_eventlog_sink_dispose` / `cplat_eventlog_unregister_source` |
| ETW (TraceLogging) の書き込みシンクを扱います (`cplat_etw_session_stop` は停止の要求が失敗しても通知せず、先にトレースを閉じてから処理スレッドを待つ。閉じる処理も失敗した場合は最大 5 秒待ち、資源を解放せずに戻る)。 | `cplat_etw_provider_create` / `cplat_etw_provider_write` / `cplat_etw_provider_dispose` / `cplat_etw_session_start` / `cplat_etw_session_stop` / `cplat_etw_session_check_access` |
| ローテーション付きファイルへ同期書き込みするシンクを扱います。OS バッファーへ委ねる場合は `CPLAT_TRACE_FILE_SINK_OS_BUFFERED` を指定します。ローテーション後の新しい現在ファイルの open 失敗だけは `CPLAT_OK` とし、後続の `cplat_trace_file_sink_write` で追記で開き直します (ほかの世代更新・close・共有ロック解放などの失敗は `CPLAT_ERR_UNKNOWN`)。`cplat_trace_file_sink_dispose` はファイルを閉じる処理の失敗を通知しません。 | `cplat_trace_file_sink_create` / `cplat_trace_file_sink_write` / `cplat_trace_file_sink_dispose` |

### 管理者権限の確認と昇格

対象ヘッダー: `cplat/runtime/elevated_process.h`

`GetTokenInformation(TokenElevation)`/`geteuid() == 0` の判定 (実 UID を返す `getuid() == 0` による誤判定を含む) や、UAC による自己再起動を直接書く代わりに使用します。  
`uid == 0` という判定方法自体が Windows には存在しないため、判定の目的である「管理者権限を保有しているか」に着目し、生 API の違いを個別に吸収するのではなく本 API へ抽象化してください。

Table: 管理者権限の確認と昇格における用途別 cplat API

| 用途 | cplat API |
|---|---|
| 現在のプロセスが管理者権限で実行されているか確認します。 | `cplat_elevated_process_is_elevated` |
| 必要な場合のみ管理者権限で自己を再起動します。 | `cplat_elevated_process_run_if_needed` / `cplat_elevated_process_run_with_result` / `cplat_elevated_process_run_piped` |
| 昇格プロセスの実行結果を受け渡しします。 | `cplat_elevated_process_extract_result_target` / `cplat_elevated_process_report_result` |
| 昇格プロセスの標準出力と標準エラー出力を、呼び出し元へ逐次受け渡します。 | `cplat_elevated_process_run_piped` / `cplat_elevated_process_attach_output_pipes` |

権限を昇格する 3 つの関数は、昇格したプロセスの終了の値を `cplat_process_exit_status` で返します ([終了の値](#終了の値) 参照)。`*handled_out` が 0 の場合は、昇格が不要で、処理はまだ行われていません。`*handled_out` を先に調べてください。

`cplat_elevated_process_attach_output_pipes` が失敗を返した場合、標準ストリームと Win32 の標準ハンドルの状態は不定です。  
呼び出し元は、標準出力と標準エラー出力に頼らずにプロセスを終了します。  
昇格プロセスは、呼び出し元が作成した名前付きパイプを名前で開きます。開けない場合、`cplat_elevated_process_attach_output_pipes` は失敗を返します。  
同じユーザーのまま昇格する場合と、別の管理者アカウントの資格情報を入力して昇格する場合の両方を、Windows 11 (24H2) で確認しています。

### プロセス終了時の共通フック

対象ヘッダー: `cplat/runtime/shutdown.h`

`atexit`、シグナル ハンドラー、`SetConsoleCtrlHandler` を個別に登録する代わりに使用します。

Table: プロセス終了時共通フックにおける用途別 cplat API

| 用途 | cplat API |
|---|---|
| 終了コードを保ったままプロセスを終了します。 | `cplat_exit(code)` |
| 終了時に呼び出されるコールバックを LIFO で登録します。 | `cplat_shutdown_register` |
| Ctrl+C 等の終了要求を受け取るコールバックを登録します。 | `cplat_shutdown_request_register` |

`cplat_shutdown_invoke_for_test` / `cplat_shutdown_request_invoke_for_test` / `cplat_shutdown_reset_for_test` はテスト専用で、本番コードからは呼び出しません。

終了処理の状態はプロセスに属し、子プロセスへ引き継ぎません。  
Linux で親が終了処理を準備した後に `exec` せずに `fork()` した子プロセスでは、`exit()` と `cplat_exit()` は親が登録した終了コールバックと内部の後始末を呼ばず、`cplat_shutdown_register` と `cplat_shutdown_request_register` はロックと初期化処理に触れずに `CPLAT_ERR_UNSUPPORTED` を返します。詳細は [cplat の前提](prerequisites.md#fork-した子プロセス) を参照してください。

### 継続が危険な状態での異常終了

対象ヘッダー: `cplat/runtime/abort.h`

標準の `assert` や `abort()` の直接呼び出しの代わりに使用します。  
`CPLAT_ASSERT` は `NDEBUG` の定義有無に関わらず条件を 1 回評価します。  
`CPLAT_ABORT` は文字列リテラルで理由を指定し、無条件に異常終了します。  
どちらも発生位置を標準エラー出力へ書き出し、登録したコールバックを呼び出してから `abort()` します。

Table: 継続が危険な状態での異常終了における用途別 cplat API

| 用途 | cplat API |
|---|---|
| 条件が偽の場合にプロセスを異常終了します。 | `CPLAT_ASSERT(condition)` |
| 理由を指定して無条件にプロセスを異常終了します。 | `CPLAT_ABORT("理由")` |
| 異常終了の直前に呼び出されるコールバックを LIFO で登録します。 | `cplat_abort_register` |
| 種別、メッセージ、発生位置を指定して異常終了の処理を実行します (通常は `CPLAT_ASSERT` または `CPLAT_ABORT` から呼び出します)。 | `cplat_abort_at(kind, message, file, line, function)` |
| 異常終了の理由と発生位置をコールバックへ渡します。 | `cplat_abort_event`、`cplat_abort_fn` |
| 条件の失敗 (1) と無条件の異常終了 (2) を区別します。 | `cplat_abort_kind`、`CPLAT_ABORT_KIND_ASSERTION_FAILED`、`CPLAT_ABORT_KIND_REQUESTED` |

引数の不正や外部入力の不正など、呼び出し元が回復できる失敗には使用せず、結果コードで返します。  
異常終了では shutdown コールバックを実行しません。

### 動的シンボル解決

対象ヘッダー: `cplat/runtime/sym_loader.h`

`dlopen` + `dlsym` (POSIX) / `LoadLibraryU` + `GetProcAddress` (Win32) を直接呼ぶ代わりに使用します。  
JSONC 設定ファイルから、1 つの機能に対する複数の移譲先を読み、使えた先だけを書いた順で保持します。

Table: 動的シンボル解決における用途別 cplat API

| 用途 | cplat API |
|---|---|
| 使えた移譲先の件数を取得します。 | `cplat_sym_loader_count` |
| 添字で移譲先のアドレスを取得し、成功時に関数ポインター型へ変換します。 | `cplat_sym_loader_get` |
| ローダーを初期化/破棄します。 | `cplat_sym_loader_init` / `cplat_sym_loader_dispose` |
| 明示的既定値かどうかを確認します。 | `cplat_sym_loader_is_default` |
| 内部失敗が有効かを確認します。有効な失敗は、この取得では解消しません。 | `cplat_sym_loader_is_failed` |
| 利用側の列を表示します。内部失敗や解放待ちはエラーです。 | `cplat_sym_loader_info` |
| 診断の件数を取得します。 | `cplat_sym_loader_reject_count` |
| 診断のライブラリ名、関数名、理由 (`cplat_sym_loader_reject_reason`) を取得します。 | `cplat_sym_loader_reject_get` |

### アカウントと起動用のトークン (account)

対象ヘッダー: `cplat/account/account.h`、`cplat/account/account_token.h`、`cplat/runtime/process.h`

ユーザーとグループの識別子 (Linux は uid / gid、Windows は SID) の取得、名前や文字列との相互変換、比較と、別ユーザーとして子プロセスを起動するための起動用のトークンを扱います。  
`getuid()` / `getpwnam_r()` / `getgrnam_r()` (POSIX) や `GetTokenInformation()` / `LookupAccountNameW()` / `LogonUserW()` (Win32) を直接書く代わりに使用します。

Table: アカウントと起動用のトークンにおける用途別 cplat API

| 用途 | cplat API |
|---|---|
| 現在のプロセスのユーザーまたはグループの識別子を取得する (実 ID または実効 ID) | `cplat_account_get_current(kind, which, id_out, detail_out)` |
| 名前から識別子を取得する | `cplat_account_lookup_name(name, kind, id_out, detail_out)` |
| 識別子から名前を取得する (Windows は `ドメイン\名前`) | `cplat_account_get_name(name_out, name_size, detail_out, id)` |
| 識別子を OS 固有の書式の文字列にする | `cplat_account_id_to_string(text_out, text_size, id)` |
| OS 固有の書式の文字列から識別子を作る | `cplat_account_id_from_string(id_out, text, kind)` |
| 識別子同士を比較する (等しければ 1、そうでなければ 0) | `cplat_account_id_equals(left, right)` |
| 名前とパスワードで起動用のトークンを取得する (Windows 専用。`cplat/account/account_token_windows.h`) | `cplat_account_token_windows_logon(name, password, token_out, detail_out)` |
| 識別子からパスワードなしで起動用のトークンを取得する | `cplat_account_token_from_id(id, token_out, detail_out)` |
| トークンのユーザーの識別子を取得する | `cplat_account_token_get_id(token, id_out, detail_out)` |
| トークンを破棄する (NULL は何もしない) | `cplat_account_token_dispose(token)` |
| 別ユーザーとして子プロセスを起動する (両 OS 共通。トークンで指定) | `cplat_process_start()` の `cplat_process_options` の `identity` |
| 名前とパスワードを指定して子プロセスを起動する (Windows 専用。`cplat/runtime/process_windows.h`) | `cplat_process_windows_start_with_logon(options, process_out, stage_out, detail_out)` |

主な型と定数: `cplat_account_id` (値型。`kind`、`size`、`value`)、`cplat_account_kind` (`CPLAT_ACCOUNT_KIND_NONE` / `_USER` / `_GROUP`)、`cplat_account_current` (`CPLAT_ACCOUNT_CURRENT_REAL` / `_EFFECTIVE`)、`CPLAT_ACCOUNT_ID_VALUE_SIZE`、`CPLAT_ACCOUNT_ID_TEXT_SIZE`、`CPLAT_ACCOUNT_NAME_SIZE`、`cplat_account_token` (内容は非公開)、`cplat_process_identity` (`token`、`flags`、`pad`)、`CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT`、`cplat_process_windows_logon_options` (`name`、`password`、`flags`、`pad`、`process`)、`CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE` (Windows 専用)。

Table: 起動ユーザーの指定 (`cplat_process_identity`) と Windows 専用起動の OS の差

| 指定 | Linux | Windows |
|---|---|---|
| `identity.token == NULL` (ゼロ初期化の既定) | 現在のユーザーで起動する | 同左 |
| `identity.token != NULL` | 子プロセスで補助グループ、gid、uid の順に切り替える。起動する側は起動時に root、または `CAP_SETUID` と `CAP_SETGID` の両方が必要。切り替えに失敗した場合は、段階 `IDENTITY` の失敗を返す ([起動の失敗と段階](#起動の失敗と段階) 参照) | `CreateProcessAsUserW` で起動する。呼び出し元に `SeAssignPrimaryTokenPrivilege` が必要 (LocalSystem のサービスなど)。必要な特権がない場合は `CPLAT_ERR_PERMISSION_DENIED` |
| `CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT` (`token != NULL` のとき) | `HOME`、`USER`、`LOGNAME`、`SHELL` を起動先のユーザーの値にする | プロファイルと環境変数を用意する |
| `cplat_process_windows_start_with_logon` (Windows 専用) | 提供しない (`PLATFORM_WINDOWS` のみ宣言) | `CreateProcessWithLogonW` で起動する。LocalSystem からは使えない。`CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE` で `LOGON_WITH_PROFILE` を指定する。子孫までの終了とは併用不可 |

OS の差と注意点:

- 識別子の文字列は OS 固有の書式で、OS 間で互換性がありません。昇格の有無は識別子から判定できません。管理者権限の判定は、[管理者権限の確認と昇格](#管理者権限の確認と昇格) の `cplat_elevated_process_is_elevated` を使います。
- Windows 専用のヘッダー (`cplat/account/account_token_windows.h`、`cplat/runtime/process_windows.h`) は、`#if defined(PLATFORM_WINDOWS)` の中でのみインクルード・呼び出しを行います。`cplat.h` には含まれません。
- Linux の `cplat_account_token_from_id` は取得時に特権を検査しませんが、起動時に root または `CAP_SETUID` と `CAP_SETGID` の両方が必要です。
- Windows の `cplat_account_token_windows_logon` は取得に特別な権限が不要ですが、取得したトークンでの起動には `SeAssignPrimaryTokenPrivilege` が必要です。管理者として実行したプロセスと一般ユーザーのプロセスからは、`cplat_process_windows_start_with_logon` を使います。
- Windows で `cplat_account_token_from_id` が得るトークンは、パスワードを持たないため、別の機器のネットワーク共有を使えません。DPAPI と EFS は、同じユーザーが先にパスワードでログオンしていれば使える場合がありますが、再起動の直後は失敗します。呼び出し元に `SeTcbPrivilege` が必要です (LocalSystem のサービスなど)。
- トークンは `cplat_process_start()` へ渡した後も呼び出し側が所有し、`cplat_account_token_dispose` で破棄します。同じトークンを複数の起動に使えます。
- Windows の `cplat_process_windows_start_with_logon` は、コマンド ラインが 1024 文字を超えると `CPLAT_ERR_LIMIT_EXCEEDED` を返します。
- `cplat_process_dispose` は、Windows でプロファイルを読み込んだ場合に解放します。子プロセスの終了を待ってから破棄してください。
- `cplat_process_windows_start_with_logon` に同期実行版とシェル コマンド文字列版はありません。終了を待つ場合は返したハンドルを `cplat_process_wait` と `cplat_process_get_exit_status` に渡します。

### ログイン セッション (session)

対象ヘッダー: `cplat/session/session_id.h`、`cplat/session/session.h`、`cplat/session/session_windows.h` (Windows 専用)

ログイン セッション (Windows は Remote Desktop Services のセッション、Linux は systemd-logind のセッション) の識別子、列挙、セッションのユーザーのトークンの取得、セッション上での GUI プロセスの起動を扱います。  
サービス (Windows は LocalSystem、Linux は root) から、ユーザーの画面へプロセスを起動する用途です。  
`WTSEnumerateSessionsW()` / `WTSQueryUserToken()` / `CreateProcessAsUserW()` (Win32) や `sd_get_sessions()` / `sd_session_get_*()` (systemd) を直接書く代わりに使用します。

Table: ログイン セッションにおける用途別 cplat API

| 用途 | cplat API |
|---|---|
| 文字列 (空でない英数字) からセッション識別子を作る | `cplat_session_id_from_string(id_out, text)` |
| セッション識別子同士を比較する (等しければ 1、そうでなければ 0) | `cplat_session_id_equals(left, right)` |
| セッションを列挙する (`count_out` は総数。`capacity` が不足すると `CPLAT_ERR_BUFFER_TOO_SMALL`) | `cplat_session_enumerate(sessions_out, capacity, count_out, detail_out)` |
| 物理コンソールで前面のセッションを取得する | `cplat_session_get_active_console(session_id_out, detail_out)` |
| セッションにログイン中のユーザーの通常のトークンを取得する | `cplat_session_token_open_user(session_id, token_out, detail_out)` |
| セッションにログイン中のユーザーの昇格したトークンを取得する (Windows 専用。`cplat/session/session_windows.h`) | `cplat_session_windows_token_open_elevated(session_id, token_out, detail_out)` |
| 名前とパスワードで、セッション向けのトークンを取得する (Windows 専用。`cplat/session/session_windows.h`) | `cplat_session_windows_token_logon(session_id, name, password, token_out, detail_out)` |
| 識別子から、セッション向けのトークンを S4U ログオンで取得する (Windows 専用。`cplat/session/session_windows.h`) | `cplat_session_windows_token_from_id(session_id, id, token_out, detail_out)` |
| セッションの画面上でプロセスを起動する | `cplat_session_process_start(options, process_out, stage_out, detail_out)` |

トークンの破棄は、[アカウントと起動用のトークン (account)](#アカウントと起動用のトークン-account) の `cplat_account_token_dispose` を使います。起動したプロセスの待機、終了状態の取得、破棄は、`cplat_process_start()` で起動した場合と同じです。

主な型と定数: `cplat_session_id` (値型。`text`)、`CPLAT_SESSION_ID_TEXT_SIZE`、`cplat_session_info` (`session_id`、`state`、`flags`、`user`)、`cplat_session_state` (`CPLAT_SESSION_STATE_ACTIVE` / `_DISCONNECTED` / `_NO_USER` / `_OTHER`)、`CPLAT_SESSION_FLAG_REMOTE`、`cplat_session_process_options` (`session_id`、`flags`、`pad`、`token`、`desktop`、`process`)、`CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT`。

Table: セッション上の起動の OS の差

| 項目 | Linux | Windows |
|---|---|---|
| 列挙の対象 | `user` クラスと `greeter` のセッション。`greeter` は `CPLAT_SESSION_STATE_NO_USER` | 待ち受け (`WTSListen`) を除くセッション。ユーザー名が空のセッションは `CPLAT_SESSION_STATE_NO_USER` |
| セッション識別子 | logind のセッション ID (63 文字まで。超えるセッションは列挙に含めない) | 10 進のセッション番号 |
| `cplat_session_token_open_user` | セッションのユーザーの通常のトークンを返す | `SeTcbPrivilege` が必要。通常のトークンを返す |
| `cplat_session_windows_token_open_elevated` (Windows 専用) | 提供しない (`PLATFORM_WINDOWS` のみ宣言) | `SeTcbPrivilege` が必要。昇格版を持たないユーザーは `CPLAT_ERR_NOT_FOUND` |
| `cplat_session_process_start` | トークンのユーザーへ ID を切り替えて起動する。起動する側は root、または `CAP_SETUID` と `CAP_SETGID` が必要。`desktop` は NULL を指定する | `CreateProcessAsUserW` で起動する。`SeAssignPrimaryTokenPrivilege` が必要。`desktop` が NULL の場合は `winsta0\default` |

OS の差と注意点:

- `process.identity` は全体をゼロのままにします。ユーザーはトークンで決まります。
- `cplat_session_process_start` は、対象のセッション向けに `cplat_session_token_open_user` (Windows では `session_windows.h` の 3 関数を含む) で得たトークンだけを受け付けます。`cplat_account_token_*` で得たトークンや別のセッション向けのトークンは `CPLAT_ERR_PERMISSION_DENIED`、NULL は `CPLAT_ERR_INVALID_ARGUMENT` です。
- 既定では、起動先のユーザーのプロファイルと環境変数を用意します。`CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT` で無効にできます。
- Linux の子プロセスには、`XDG_SESSION_ID`、`XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS`、`DISPLAY` (得られる場合) を、`HOME`、`USER`、`LOGNAME`、`SHELL` に加えて渡します。`WAYLAND_DISPLAY` と `XAUTHORITY` は加えません。不足する環境変数は `process.env_overrides` で指定します。GNOME の Xorg のセッションでは `DISPLAY` の指定が必要で、`XAUTHORITY` は不要でした。GNOME の Wayland のセッションでは、追加の指定なしで表示できました (Oracle Linux 9.9、systemd 252 で確認)。
- Windows で別ユーザーのプロセスが同じデスクトップに描画している間は、プロセスの間の分離が弱くなります (ウィンドウ メッセージやクリップボードで互いに操作できます)。
- `cplat_session_windows_token_open_elevated` で得た昇格トークンでの起動は、UAC の確認画面を出さずに管理者権限の GUI を起動します。信頼できない呼び出し元へ渡さないでください。
- Windows で `cplat_session_windows_token_from_id` が得るトークンには、パスワードなしのトークン (`cplat_account_token_from_id`) と同じ制約があります。別の機器のネットワーク共有は使えず、DPAPI と EFS は再起動の直後に失敗します。

自プロセスの昇格との使い分け:

Table: 昇格の API の使い分け

| 目的 | 使う API | 呼び出し元と UAC の確認画面 |
|---|---|---|
| 自プロセスを管理者権限で再起動する | `cplat_elevated_process_*` ([管理者権限の確認と昇格](#管理者権限の確認と昇格)) | 対話中のユーザー。UAC の確認画面を経る |
| サービスから、セッションのユーザーの画面へ管理者権限のプロセスを起動する | `cplat_session_windows_token_open_elevated` と `cplat_session_process_start` (Windows 専用) | サービス。確認画面を経ない |

### サービス (service)

対象ヘッダー: `cplat/service/service.h`

Linux systemd と Windows SCM (Service Control Manager) を共通構成で扱うプロセス グローバル API です。  
コマンド ライン引数の解析や自動権限昇格は含まず、個別のサービス操作・停止抽象・状態通知を提供します。

Table: サービス基盤における用途別 cplat API

| 用途 | cplat API |
|---|---|
| Linux の常駐実行前に `SIGHUP` をブロックする (スレッド・トレーサー開始前に呼び出し) | `cplat_service_prepare_run()` |
| OS へサービスを登録する (自動昇格なし、`options` は NULL 可。ウォッチドッグの期限もここで決まる) | `cplat_service_install(def, options)` |
| OS からサービスを停止・解除する (自動昇格なし) | `cplat_service_uninstall(def)` |
| OS サービス マネージャー管理下で常駐実行する | `cplat_service_run(def, exit_code_out)` |
| フォアグラウンドのコンソール モードで実行する | `cplat_service_run_console(def, exit_code_out)` |
| 停止要求が届くか指定時間まで待機する (`CPLAT_OK` / `CPLAT_ERR_TIMEOUT`)。`on_run` の進行として数える | `cplat_service_wait_for_stop(timeout)` |
| 停止要求済みかを即時判定する (`1` / `0`) | `cplat_service_stop_requested()` |
| 停止を要求し待機中スレッドへ通知する (べき等) | `cplat_service_request_stop()` |
| サービスの状態テキストを通知する (Linux は `sd_notify("STATUS=...")`) | `cplat_service_set_status_text(text)` |

主な型と定数: `cplat_service_definition`、`cplat_service_install_options`、`cplat_service_event_type` (`CPLAT_SERVICE_EVENT_POWER_SUSPEND` / `_POWER_RESUME` / `_SESSION_LOGON` / `_SESSION_LOGOFF` / `_PRESHUTDOWN` / `_SESSION_CONNECT` / `_SESSION_DISCONNECT` / `_SESSION_LOCK` / `_SESSION_UNLOCK`)、`cplat_service_event_info` (`type`、`flags`、`session_id`、`user`。値型で、コールバックから戻った後もコピーして保持できる。セッションのイベント以外は `flags` が 0、`session_id` が空文字列、`user` の `kind` が `CPLAT_ACCOUNT_KIND_NONE`)、`CPLAT_SERVICE_EVENT_FLAG_REMOTE` (リモートからのセッション)、`cplat_service_on_start_fn`、`cplat_service_on_run_fn`、`cplat_service_on_stop_fn`、`cplat_service_on_event_fn`、`cplat_service_on_reload_fn`。

ウォッチドッグの注意点:

- 両 OS とも、`on_run` の進行を期限 (`cplat_service_install_options.watchdog_timeout`、既定 30 秒) まで確認できない場合に、サービスを異常終了させます。その後の再起動は、自動再起動の設定に従います。
- `on_run` は、`cplat_service_wait_for_stop` から戻った後、期限の半分より短い時間で次の `cplat_service_wait_for_stop` を呼びます。時間のかかる処理では、途中で時間幅 0 の `cplat_service_wait_for_stop` を呼びます。`cplat_service_stop_requested` は、進行として数えません。
- Windows の `cplat_service_install` は、`DWORD` のミリ秒に収まらない期限 (約 49.7 日を超える値) に `CPLAT_ERR_INVALID_ARGUMENT` を返します。
- Windows の `cplat_service_run` は、登録のときに保存した期限が正しくない場合や、監視を始められない場合に、`on_start` を呼ばずに `CPLAT_ERR_UNKNOWN` を返します。
- 休止していた時間は期限に数えません。logind に接続できない環境と、Windows のモダン スタンバイの制限は、[サービス イベントのタイミング](service-events.md#ウォッチドッグ) を参照してください。

### プロセス間通信 (ipc)

対象ヘッダー: `cplat/ipc/ipc.h` (`cplat.h` は取り込まないため、個別に取り込みます)  
リンクするライブラリ: `cplat_ipc` (`libcplat` とは別の共有ライブラリ `libcplat_ipc.so` / `libcplat_ipc.dll`)  
実行時の配置の選択: `app/cplat/prod/runtime-bundle.mk` を取り込む前に `CPLAT_RUNTIME_BUNDLE_IPC := 1` を設定した場合だけ、実行ファイルのディレクトリへ複製します。

同一ホスト上のプロセス間で同期的に要求を送り、応答を受け取る汎用ローカル IPC 基盤です。  
Linux は Unix ドメイン ソケット、Windows は名前付きパイプを使用します。通信方式の指定はありません。

Table: 空間スコープの使い分け

| 空間スコープ | 用途 | 相手の確認 |
|---|---|---|
| `CPLAT_IPC_SCOPE_USER` | 同じユーザーのプロセスの間の通信 | 両側が、相手のユーザーが自身と同じであることを確かめる |
| `CPLAT_IPC_SCOPE_SYSTEM` | サービスと、異なるユーザーのプロセスの間の通信 | クライアントが、サーバーのユーザーが `server_user` (未設定時は Linux の root、Windows の LocalSystem) であることを確かめる。サーバーが接続を許す範囲は、`access_policy` で指定する |
| `CPLAT_IPC_SCOPE_CUSTOM` | 自動テストなどの隔離 | `CPLAT_IPC_SCOPE_USER` と同じ |

相手が異なる場合と確かめられない場合、クライアントの関数は要求を送らずに `CPLAT_ERR_PERMISSION_DENIED` を返し、サーバーは応答を返さずに切断します。  
処理側の関数は、要求したユーザーの識別子を引数 `peer_user` で受け取ります。

Table: プロセス間通信における用途別 cplat API

| 用途 | cplat API |
|---|---|
| 単発接続で同期要求を送信し応答を受け取る | `cplat_ipc_call(endpoint, method_id, request_data, request_size, response_buffer, response_size, response_size_out, status_out, timeout, detail_out)` |
| 持続接続クライアントを開く | `cplat_ipc_client_open(endpoint, timeout, client_out, detail_out)` |
| 持続接続上で同期要求を送信し応答を受け取る | `cplat_ipc_client_call(client, method_id, request_data, request_size, response_buffer, response_size, response_size_out, status_out, timeout, detail_out)` |
| 持続接続クライアントを閉じて破棄する | `cplat_ipc_client_close(client)` |
| 汎用 IPC サーバーを生成する (待ち受けはまだ開始しない) | `cplat_ipc_server_create(endpoint, options, server_out, detail_out)` |
| サーバーへメソッド ハンドラーを登録する | `cplat_ipc_server_register_handler(server, method_id, handler, user_context)` |
| サーバーの待ち受けとワーカー スレッド プールを開始する | `cplat_ipc_server_start(server, detail_out)` |
| サーバーを停止し稼働中スレッドの終了を期限付きで待機する | `cplat_ipc_server_stop(server, timeout, detail_out)` |
| サーバー ハンドルを破棄する (稼働中は期限なしで停止を待つ) | `cplat_ipc_server_dispose(server)` |

主な型と定数: `cplat_ipc_endpoint`、`cplat_ipc_scope` (`CPLAT_IPC_SCOPE_USER` / `_SYSTEM` / `_CUSTOM`)、`cplat_ipc_access_mode` (`CPLAT_IPC_ACCESS_CURRENT_USER` / `_GROUP` / `_AUTHENTICATED_USERS`)、`cplat_ipc_access_policy`、`cplat_ipc_client`、`cplat_ipc_server`、`cplat_ipc_handler_fn`、`cplat_ipc_server_options`、`CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE`、`CPLAT_IPC_DEFAULT_WORKER_COUNT`、`CPLAT_IPC_DEFAULT_MAX_CONNECTIONS`、`CPLAT_IPC_DEFAULT_IDLE_TIMEOUT_SECONDS`、`CPLAT_IPC_DEFAULT_IO_TIMEOUT_SECONDS`、`CPLAT_IPC_DEFAULT_STOP_TIMEOUT_SECONDS`、`CPLAT_IPC_MAX_HANDLERS`。

**サービスと、一般ユーザーのコマンドが通信する**: サーバーは、接続を許す範囲を指定します。

```c
cplat_ipc_endpoint endpoint = {0};
cplat_ipc_server_options options = {0};

endpoint.scope = CPLAT_IPC_SCOPE_SYSTEM;
endpoint.namespace_name = "backup";
endpoint.target_name = "control";
options.access_policy.mode = CPLAT_IPC_ACCESS_AUTHENTICATED_USERS;

ret = cplat_ipc_server_create(&endpoint, &options, &server, &error);
```

クライアントは、同じ `endpoint` を `cplat_ipc_call` または `cplat_ipc_client_open` に渡します。

グループに許可する場合は、グループの識別子を設定します。

```c
options.access_policy.mode = CPLAT_IPC_ACCESS_GROUP;
ret = cplat_account_lookup_name("backup-operators", CPLAT_ACCOUNT_KIND_GROUP, &options.access_policy.group, &error);
```

サービスを専用のユーザーで動かす場合は、サーバーとクライアントの両方で、そのユーザーを指定します。

```c
ret = cplat_account_lookup_name("backup-svc", CPLAT_ACCOUNT_KIND_USER, &endpoint.server_user, &error);
```

**管理者だけに許す操作を提供する**: root または LocalSystem のサービスが、`CPLAT_IPC_SCOPE_SYSTEM` の宛先を `CPLAT_IPC_ACCESS_CURRENT_USER` で待ち受けます。接続できるのは、Linux では root、Windows では LocalSystem と昇格した管理者だけです。

```c
endpoint.scope = CPLAT_IPC_SCOPE_SYSTEM;
endpoint.namespace_name = "backup";
endpoint.target_name = "admin";
options.access_policy.mode = CPLAT_IPC_ACCESS_CURRENT_USER;
```

> [!WARNING]
> `CPLAT_IPC_SCOPE_USER` では、Windows の昇格の有無とログオンを区別しません。  
> 昇格したサーバーが提供する操作は、昇格していない同じユーザーのプログラムも、昇格の確認を経ずに使えます。

### 共有ライブラリのロード/アンロード フック

対象ヘッダー: `cplat/base/shared_lib_lifecycle.h`

`__attribute__((constructor/destructor))` (Linux/GCC) と `DllMain` (Win32) という異なる仕組みを直接書く代わりに、共通のコールバック規約に統一します。  
エクスポートされる関数はなく、呼び出し側が `onLoad`/`onUnload` を実装するヘッダー オンリーの仕組みです。

### 文字符号の定数

対象ヘッダー: `cplat/base/char_code.h`

US-ASCII、RFC 3629 (UTF-8)、UTF-16 サロゲート ペア、および Unicode 置換文字に関する定数を定義します。

Table: 文字符号定数の一覧

| 用途 | 定数群 | 値の範囲・例 |
|---|---|---|
| ASCII 制御文字と印字可能範囲の境界 | `CPLAT_ASCII_ETX` / `CPLAT_ASCII_BS` / `CPLAT_ASCII_ESC` / `CPLAT_ASCII_PRINTABLE_MIN` / `CPLAT_ASCII_DEL` / `CPLAT_ASCII_BOUND_U8` | `0x03U`〜`0x80U` |
| UTF-8 の符号長・バイト種別判定・先頭バイト有効範囲・符号化/復号 | `CPLAT_UTF8_MAX_SIZE` / `CPLAT_UTF8_MAX_CONT_SIZE` / `CPLAT_UTF8_CONT_MASK` / `CPLAT_UTF8_CONT_VALUE` / `CPLAT_UTF8_LEAD2_MASK` 等 | `4U`、`3U`、`0xC0U`、`0x80U` 他 |
| UTF-16 サロゲート ペア範囲と Unicode 定数 | `CPLAT_UTF16_HIGH_SURROGATE_MIN` / `_MAX`、`CPLAT_UTF16_LOW_SURROGATE_MIN` / `_MAX`、`CPLAT_UTF16_SURROGATE_BASE` / `_SHIFT`、`CPLAT_UNICODE_CODE_POINT_MAX`、`CPLAT_UNICODE_REPLACEMENT_CHAR` | `0xD800U`〜`0xDFFFU`、`0x10000U`、`10U`、`0x10FFFFU`、`0xFFFDU` |

## 公開関数名の補助索引

前節までの表や説明でまとめて扱った公開関数を、完全な関数名から検索できるように補足します。  
シグネチャを確認する場合は、関数名に対応する [`prod/include/`](../prod/include/) 配下のヘッダーを参照してください。

- 引数解析: `cplat_argparser_register_option_int`、`cplat_argparser_register_option_string`、`cplat_argparser_register_option_int_array`、`cplat_argparser_register_option_string_array`、`cplat_argparser_register_positional_int`、`cplat_argparser_register_positional_int_array`、`cplat_argparser_register_positional_string_array`、`cplat_argparser_get_program_name`、`cplat_argparser_get_error_target`、`cplat_argparser_get_error_index`、`cplat_argparser_get_error_message`、`cplat_argparser_set_validation_error`、`cplat_argparser_print_error_messages`、`cplat_argparser_get_register_error_count`、`cplat_argparser_get_register_error_target`、`cplat_argparser_get_register_error_message`、`cplat_argparser_print_register_error_messages`
- 時間幅: `cplat_timespan_zero`、`cplat_timespan_infinity`、`cplat_timespan_is_zero`、`cplat_timespan_is_infinity`、`cplat_timespan_from_parts`、`cplat_timespan_normalize`、`cplat_timespan_from_nanoseconds`、`cplat_timespan_to_nanoseconds`、`cplat_timespan_from_microseconds`、`cplat_timespan_to_microseconds`、`cplat_timespan_from_milliseconds`、`cplat_timespan_to_milliseconds`、`cplat_timespan_from_seconds`、`cplat_timespan_to_seconds`、`cplat_timespan_add`、`cplat_timespan_subtract`、`cplat_timespan_negate`、`cplat_timespan_compare`、`cplat_timespan_equals`
- 単調時刻: `cplat_monotonic_time_from_parts`、`cplat_monotonic_time_normalize`、`cplat_monotonic_time_now`、`cplat_monotonic_time_add_timespan`、`cplat_monotonic_time_subtract_timespan`、`cplat_monotonic_time_difference`、`cplat_monotonic_time_compare`、`cplat_monotonic_time_equals`
- 待機の期限: `cplat_timespan_is_valid_timeout`、`cplat_timespan_to_wait_milliseconds`、`cplat_deadline_from_timespan`、`cplat_deadline_remaining`、`cplat_deadline_remaining_wait_milliseconds`
- UTC 時刻: `cplat_utc_time_from_parts`、`cplat_utc_time_normalize`、`cplat_utc_time_now`、`cplat_utc_time_add_timespan`、`cplat_utc_time_subtract_timespan`、`cplat_utc_time_difference`、`cplat_utc_time_compare`、`cplat_utc_time_equals`、`cplat_utc_time_format_rfc3339`
- ローカル日時と暦: `cplat_local_time_from_civil`、`cplat_local_time_from_civil_with_ambiguous`、`cplat_local_time_from_utc`、`cplat_local_time_now`、`cplat_local_time_get_year`、`cplat_local_time_get_month`、`cplat_local_time_get_day`、`cplat_local_time_get_hour`、`cplat_local_time_get_minute`、`cplat_local_time_get_second`、`cplat_local_time_get_nanosecond`、`cplat_local_time_get_offset_seconds`、`cplat_local_time_get_is_dst`、`cplat_local_time_get_ambiguous`、`cplat_local_time_get_weekday`、`cplat_local_time_get_day_of_year`、`cplat_local_time_get_utc`、`cplat_local_time_get_civil`、`cplat_local_time_complete`、`cplat_local_time_set_ambiguous`、`cplat_local_time_add_timespan`、`cplat_local_time_subtract_timespan`、`cplat_local_time_add_days`、`cplat_local_time_add_months`、`cplat_local_time_add_years`、`cplat_local_time_difference`、`cplat_local_time_compare`、`cplat_local_time_equals`、`cplat_local_time_format_rfc3339`、`cplat_calendar_days_in_month`、`cplat_calendar_is_leap_year`
- ファイル: `cplat_file_init`、`cplat_file_open`、`cplat_file_write`、`cplat_file_read`、`cplat_file_get_size`、`cplat_file_set_size`、`cplat_file_get_id`、`cplat_file_get_path_id`、`cplat_file_id_equals`、`cplat_file_get_modified_timestamp`、`cplat_file_set_modified_timestamp`、`cplat_file_get_path_modified_timestamp`、`cplat_file_set_path_modified_timestamp`、`cplat_file_flush`、`cplat_file_copy_security`、`cplat_file_close`
- パス: `cplat_path_normalize_sep`、`cplat_path_get_full`、`cplat_path_equal`、`cplat_path_is_same_file`、`cplat_path_get_disk_space`、`cplat_path_get_temp_dir`、`cplat_path_concat`、`cplat_path_concat_n`、`cplat_vpath_concat_n`、`cplat_path_basename`、`cplat_path_dirname`、`cplat_path_extension`、`cplat_path_strip_extension`、`cplat_path_join`、`cplat_path_join_n`、`cplat_vpath_join_n`
- 文字列: `cplat_strcasecmp`、`cplat_strncasecmp`
- 文字列カタログ: `cplat_string_catalog_set_language`、`cplat_string_catalog_get_language`、`cplat_string_catalog_language_from_tag`、`cplat_string_catalog_format`、`cplat_string_catalog_vformat`、`cplat_string_catalog_verify`、`cplat_string_catalog_get_entry`、`cplat_string_catalog_get_category`、`cplat_string_catalog_get_key`、`cplat_string_catalog_get_note`
- 書式入力: `cplat_vsscanf`
- 暗号: `cplat_passphrase_to_key`、`cplat_hkdf_sha256`
- エラー: `cplat_error_clear`、`cplat_error_capture_errno`、`cplat_error_capture_current_errno`、`cplat_error_get_last`、`cplat_error_set_last`、`cplat_error_clear_last`、`cplat_error_is_set`、`cplat_error_get_domain`、`cplat_error_get_errno`、`cplat_error_to_result`、`cplat_error_get_cause`、`cplat_error_is`、`cplat_result_to_string`
- メモリ マップド ファイル: `cplat_mmap_get_address`、`cplat_mmap_get_size`
- 正規表現: `cplat_regex_get_group_count`、`cplat_regex_iter_create`、`cplat_regex_iter_next`、`cplat_regex_iter_dispose`
- ホスト: `cplat_host_get_name`
- 表示言語: `cplat_ui_language_get_tag`
- モジュール: `cplat_module_get_basename`
- アカウント: `cplat_account_get_current`、`cplat_account_lookup_name`、`cplat_account_get_name`、`cplat_account_id_to_string`、`cplat_account_id_from_string`、`cplat_account_id_equals`、`cplat_account_token_from_id`、`cplat_account_token_get_id`、`cplat_account_token_dispose`、`cplat_account_token_windows_logon` (Windows 専用)
- ローカル接続: `cplat_socket_linux_get_peer_account` (Linux 専用)、`cplat_named_pipe_create` (Windows 専用)、`cplat_named_pipe_get_peer_account` (Windows 専用)
- ログイン セッション: `cplat_session_id_from_string`、`cplat_session_id_equals`、`cplat_session_enumerate`、`cplat_session_get_active_console`、`cplat_session_token_open_user`、`cplat_session_process_start`、`cplat_session_windows_token_logon` (Windows 専用)、`cplat_session_windows_token_from_id` (Windows 専用)、`cplat_session_windows_token_open_elevated` (Windows 専用)
- プロセス起動 (Windows 専用): `cplat_process_windows_start_with_logon`
- サービス: `cplat_service_prepare_run`、`cplat_service_install`、`cplat_service_uninstall`、`cplat_service_run`、`cplat_service_run_console`、`cplat_service_wait_for_stop`、`cplat_service_stop_requested`、`cplat_service_request_stop`、`cplat_service_set_status_text`
- プロセス間通信: `cplat_ipc_call`、`cplat_ipc_client_open`、`cplat_ipc_client_call`、`cplat_ipc_client_close`、`cplat_ipc_server_create`、`cplat_ipc_server_register_handler`、`cplat_ipc_server_start`、`cplat_ipc_server_stop`、`cplat_ipc_server_dispose`
- プロセス間ロック: `cplat_interprocess_lock_export_descriptor`、`cplat_interprocess_lock_import_descriptor`、`cplat_interprocess_rwlock_export_descriptor`、`cplat_interprocess_rwlock_import_descriptor`、`cplat_interprocess_rwlock_lock_shared`、`cplat_interprocess_rwlock_lock_exclusive`、`cplat_interprocess_rwlock_unlock`、`cplat_interprocess_rwlock_dispose`
- トレース: `cplat_tracer_get_name`、`cplat_tracer_get_identifier`、`cplat_tracer_set_file_name`、`cplat_tracer_get_file_name`、`cplat_tracer_get_file_identifier`、`cplat_tracer_get_os_level`、`cplat_tracer_set_os_level`、`cplat_tracer_get_etw_level`、`cplat_tracer_set_etw_level`、`cplat_tracer_get_file_level`、`cplat_tracer_set_file_level`、`cplat_tracer_get_stderr_level`
- Windows 文字列変換: `cplat_utf8_to_wpath`、`cplat_utf8_to_wstr`、`cplat_wpath_to_utf8`、`cplat_wstr_to_utf8`、`cplat_utf8_to_wstr_alloc`、`cplat_wstr_to_utf8_alloc`
- Windows エラー: `cplat_error_capture_windows_error`、`cplat_error_capture_current_windows_error`、`cplat_error_get_windows_error`

## 検証

対象関数の残存を確認する場合は、`coding-guideline.md` の「[検証](coding-guideline.md#検証)」節にある grep コマンドを使用します。  
危険な標準関数のコマンドはそのまま使用でき、プラットフォーム抽象ラッパー分を追加確認する場合は次のように対象関数を拡張します。

```bash
# プラットフォーム抽象ラッパー対象関数の直接使用確認 (例)
grep -rnE '\b(fopen|freopen|fclose|fflush|fread|fwrite|remove|rename|fprintf|vfprintf|fseek|ftell|open|lseek|close|dup|dup2|read|write|access|isatty|stat|mkdir|rmdir|getenv|setenv|unsetenv|gmtime|localtime|ctime)[[:space:]]*\(' \
  app --include=*.c --include=*.h \
  | grep -vE 'app/(lua|sqlite|cjson)/|/obj/|doxybook2_' \
  | grep -vE 'cplat_(fopen|freopen|fclose|fflush|fread|fwrite|remove|rename|fprintf|vfprintf|fseek|ftell|open|lseek|close|dup|dup2|read|write|access|isatty|stat|mkdir|rmdir|getenv|setenv|unsetenv|gmtime|localtime|ctime)' \
  | grep -vE ':[[:space:]]*\*'
```

cplat 自身のラッパー実装 (`prod/libsrc/cplat/crt/`) は、元関数へ委譲するため検出されます。  
[coding-guideline.md の「ラッパーがある関数の使用」](coding-guideline.md#ラッパーがある関数の使用) の例外に当たるため、対象外として扱います。

## 現在時刻の取得とソース位置付き出力

`cplat_monotonic_time_now()`、`cplat_utc_time_now()`、`cplat_local_time_now()` は、成否を `int` の共通結果コードで返します。  
出力先は必須で、失敗時は出力先を変更しません。  
利用側は取得成功を確認してから値を使います。

`cplat_ipv4_addr_loopback()` は、127.0.0.1 のネットワーク バイト オーダー値を返します。  
`cplat_tracer_write_hex_with_source()` は、ファイル名と行番号を指定して 16 進ダンプを出力します。  
通常は `cplat_tracer_write_hex()` を使い、メッセージ引数は 1 回だけ評価されます。

Linux 用の `cplat_syslog_test_fd_write()` は、`SYSLOG_TEST_FD` が設定されていればその FD へ出力して 1、未設定なら 0 を返します。  
`shared_lib_lifecycle.h` がこの通常関数を利用します。

Windows の EventLog は任意です。  
共通バックエンドで EventLog を生成できない場合はその出力だけを省略し、ほかの出力先を継続します。
