# cplat コーディング規範 (特化事項)

## 概要

本書は、上位の [共通コーディング規範](../../general/docs/coding-guideline.md) の一般則に対して、cplat を利用するコードおよび cplat 自身に適用する特化事項をまとめます。  
章立ては上位文書の章に対応させ、cplat 固有の追記・上書き事項のみを記載します。

cplat 固有の規則、制限、遵守事項は、今後もすべて本書に集約します。

規範本文と、その判断の背景の書き分けは、上位文書の「本書の記述形式」に従います。  
平文が規範本文、`> [!NOTE]` が背景と根拠、`> [!IMPORTANT]` が見落とすと規範違反になる要点、`> [!WARNING]` が誤った書き方の招く具体的な障害です。

### 前提とする実行環境 (64 ビット専用)

cplat は 64 ビット環境専用です。  
ポインターの幅および主要データ型のサイズは 64 ビット環境を前提とし、32 ビット環境向けの条件分岐、互換処理、回避策は一切追加しません。

### 機能検査マクロ

機能検査マクロ (`_GNU_SOURCE` など) は、`app/cplat/makepart.mk` の `DEFINES` で与え、ソースとヘッダーの中では定義しません。  
glibc は最初に取り込んだ標準ヘッダーの時点で機能検査マクロを確定するため、ヘッダーやソースの中での定義は、先に標準ヘッダーを取り込んだ翻訳単位で効きません。  
see: https://man7.org/linux/man-pages/man7/feature_test_macros.7.html

### 関連ドキュメント

- [`api-cheatsheet.md`](api-cheatsheet.md) - cplat API チート シート (公開 API 全体の一覧、入り口)
- [`platform-abstraction-guideline.md`](platform-abstraction-guideline.md) - `platform.h` / `compiler.h` の共通マクロ利用規則

## エラー処理と戻り値規約

cplat の公開 API が戻り値として使用する共通結果コードの運用を示します。

### 定義ヘッダー

共通結果コードは `prod/include/cplat/base/result.h` に定義します。

> [!IMPORTANT]
> `result.h` が正であり、本節のコード一覧は参照用の写しです。  
> 両者が食い違う場合は `result.h` に従い、本節を更新してください。

定義は課題別の値の範囲に分けて並べ、各範囲に将来の追加用の余白を設けています。

Table: cplat 結果コードの分類・数値・意味一覧

| 分類 (値の範囲) | コード | 値 | 意味 |
|---|---|---|---|
| 分類不能 | `CPLAT_OK` | 0 | 成功 |
| 省略 | `CPLAT_SKIPPED` | 1 | 適用対象外による省略 (エラーではない) |
| 分類不能 | `CPLAT_ERR_UNKNOWN` | -1 | -2 以下の分類済みコードに該当しないその他のエラー |
| 引数・状態・権限<br> (-2 〜 -9) | `CPLAT_ERR_INVALID_ARGUMENT` | -2 | 不正な API 引数 (NULL ポインター、負値など) |
| | `CPLAT_ERR_UNSUPPORTED` | -3 | 現在のプラットフォームまたは状態での非サポート操作 |
| | `CPLAT_ERR_PERMISSION_DENIED` | -4 | 権限不足 |
| | `CPLAT_ERR_DUPLICATE_DEFINITION` | -5 | 同名定義の登録済み |
| | `CPLAT_ERR_NOT_FOUND` | -6 | 対象の不在 (ファイル、ディレクトリ、ホスト名など) |
| | `CPLAT_ERR_DUPLICATE_KEY` | -7 | 同一キーの既存 |
| | `CPLAT_ERR_IDENTITY_MISMATCH` | -8 | 期待する対象の識別値との不一致 (定義から求める識別値を含む) |
| | `CPLAT_ERR_VERSION_MISMATCH` | -9 | 対応形式のバージョン不一致 |
| リソース・バッファー<br> (-10 〜 -19) | `CPLAT_ERR_OUT_OF_MEMORY` | -10 | メモリ確保失敗 |
| | `CPLAT_ERR_BUSY` | -11 | リソースのビジー状態 |
| | `CPLAT_ERR_TIMEOUT` | -12 | タイムアウト |
| | `CPLAT_ERR_LIMIT_EXCEEDED` | -13 | リソースの上限超過 |
| | `CPLAT_ERR_BUFFER_TOO_SMALL` | -14 | 出力バッファー不足 |
| | `CPLAT_ERR_CORRUPT_DESCRIPTOR` | -15 | ディスクリプター破損 |
| | `CPLAT_ERR_STORAGE_FULL` | -16 | 固定容量ストレージの連続空き領域不足 |
| 入力解析<br> (-20 〜 -39) | `CPLAT_ERR_UNKNOWN_OPTION` | -20 | 未定義オプションの指定 |
| | `CPLAT_ERR_MISSING_VALUE` | -21 | 必須の値の指定漏れ |
| | `CPLAT_ERR_UNEXPECTED_VALUE` | -22 | 値を取らない項目への値指定 |
| | `CPLAT_ERR_INVALID_INTEGER` | -23 | 整数値への変換不能 |
| | `CPLAT_ERR_OUT_OF_RANGE` | -24 | 型の表現可能範囲の超過 |
| | `CPLAT_ERR_MISSING_REQUIRED` | -25 | 必須項目の指定漏れ |
| | `CPLAT_ERR_DUPLICATE_OPTION` | -26 | 単数指定項目の重複指定 |
| | `CPLAT_ERR_TOO_MANY_ARGUMENTS` | -27 | 引数または項目の受入数の超過 |
| | `CPLAT_ERR_TOO_MANY_OCCURRENCES` | -28 | 同一項目の出現回数超過 |
| | `CPLAT_ERR_INVALID_PATTERN` | -29 | 正規表現パターンの構文不正 |
| | `CPLAT_ERR_INVALID_ENCODING` | -30 | 不正な UTF-8 エンコーディング |
| | `CPLAT_ERR_MALFORMED_DEFINITION` | -31 | 与えられた定義の内容が構文または整合の点で不正 |
| | `CPLAT_ERR_MULTIPLE_LINES` | -32 | 入力が複数の行を含む |
| 制御<br> (-40 〜 -49) | `CPLAT_ERR_EOF` | -40 | 入力の EOF 到達 |
| | `CPLAT_ERR_CANCELED` | -41 | ユーザー操作 (Ctrl+C など) または待機の解除の通知による中断 |
| | `CPLAT_ERR_IN_PROGRESS` | -42 | 非同期処理が開始済みで完了待ちが必要 |
| | `CPLAT_ERR_WOULD_BLOCK` | -43 | ソケットの非ブロッキング操作が待たずに完了できない状態 |
| データの検証<br> (-50 〜) | `CPLAT_ERR_AUTHENTICATION_FAILED` | -50 | 認証タグの検証に失敗 |
| | `CPLAT_ERR_CORRUPT_DATA` | -51 | データが破損しているか、宣言された形式と不一致 |

`ret <= -20` のような範囲比較で種別を判定せず、個々のコード名との比較を使用します。

結果コードの割り当ては、バイナリ互換性 (ABI) の変更影響を考慮しますが、全コードの再コンパイルで解消するのであれば、分類の整理や可読性を優先した変更を行うことが第一選択です。  
通常のコード追加は該当する値の範囲の余白への追記とし、分類や体系の改善が必要になった場合は影響範囲を考慮しつつ積極的に見直します。

> [!WARNING]
> 値の範囲による分類は定義の整理と追加位置を示すためのものであり、**範囲判定による分類は API の契約に含めません**。  
> 範囲比較で種別を判定すると、余白へコードを追加した時点で判定結果が変わります。

> [!NOTE]
> 既存の値は意図しない変更を防止するため、`test/src/libcplatTest/base/resultTest/` の `static_assert` で検証しています。  
> 見直しにより意図して値を変更した場合は、テスト側の期待値も併せて更新します。

### 判定慣用句

呼び出し側の成否判定は、コード名との比較を正とします。

```c
int ret;

ret = cplat_mmap_attach(path, access, create_size, &map_out, NULL);
if (ret != CPLAT_OK)
{
    return ret;
}
```

結果コードを受ける変数名と宣言位置は、上位規範に従います。  
特定のエラーを区別する場合は、`ret == CPLAT_ERR_TIMEOUT` のようにコード名で比較します。  
`-1` などの数値リテラルとの比較は行いません。

> [!NOTE]
> 全エラーが負値のため `ret < 0` も等価ですが、名前比較を推奨します。  
> 数値リテラルとの比較は、コードの追加や値の範囲の見直しに対して意図が追随しません。

### 戻り値とエラー詳細の役割分担

戻り値は「分類済みの結果コード」を伝達し、OS 由来の詳細はドメイン付きの `cplat_error` で伝達します。

Table: 戻り値とエラー詳細における情報伝達の役割分担

| 伝達手段 | 内容 |
|---|---|
| 戻り値 (`int`) | `CPLAT_OK`、正値の省略 (`CPLAT_SKIPPED`)、または負値の分類済みエラー コード |
| `cplat_error *detail_out` 出力引数 | OS エラーのドメイン、共通結果コード、生の詳細値 |
| スレッド ローカルの直前値 | `cplat_error_get_last()` で取得する、直前の対応 API と同じ詳細 |

分類済みコードでは失われる詳細 (ともに `CPLAT_ERR_UNKNOWN` へ写像される `ENOSPC` と `EIO` の区別など) が必要な API は、`detail_out` を提供します (`cplat_fopen`、`crt/path.h` の各関数など)。  
対応 API は失敗時に出力引数とスレッド ローカルの直前値へ同じ詳細を記録し、成功時は両方をクリアします。  
`errno`、`GetLastError()`、`HRESULT` などの OS エラー値を、共通結果コードとして直接返しません。

> [!NOTE]
> 伝達手段を 3 つに分けているのは、詳細を必要とする呼び出し元と、分類済みコードだけで足りる呼び出し元の双方を、同じ API で扱えるようにするためです。  
> 詳細が不要な呼び出し元は `detail_out` に `NULL` を渡し、戻り値だけで判定できます。

### 命名

エラー コードの名称は `CPLAT_ERR_*` に統一します。  
`ERROR` という略記は使用しません。

### 詳細分類の扱い

操作結果として呼び出し元の制御フローを分岐させる分類は、`result.h` の `CPLAT_ERR_*` へ追加します。  
`CPLAT_ERR_*` は関数の戻り値として使用できます。

OS エラーの原因をプラットフォーム共通で調べる場合は、`error.h` の `CPLAT_CAUSE_*` を使用します。  
要因コードは `cplat_error_get_cause()` または `cplat_error_is()` による詳細エラーの解釈専用であり、関数の戻り値には使用しません。  
新しい要因を追加する場合は、errno と Win32 エラー コードの両方の対応表を確認します。

`result.h` は、粗い分類 (`CPLAT_ERR_INVALID_ARGUMENT` など) と細かい操作結果 (`CPLAT_ERR_UNKNOWN_OPTION` など) の両方を含みます。  
モジュール固有の戻り値コード体系は別に設けません。  
argparser の `cplat_argparser_parse()` は解析エラーの種別に対応するコードを直接返し、`cplat_argparser_get_error()` はその種別を後から再取得する用途で提供しています。

識別値の不一致は `CPLAT_ERR_IDENTITY_MISMATCH`、署名が一致した同じ種類の形式で、形式版だけが異なる場合は `CPLAT_ERR_VERSION_MISMATCH` で通知します。  
識別値を定義の内容から求める場合 (文字列カタログの識別値など) は、定義の変更も識別値の不一致として `CPLAT_ERR_IDENTITY_MISMATCH` になります。  
署名 (マジック値) は形式を見分けるための値であり、ここでいう識別値には含めません。  
長さ、範囲、内部整合性の不正は、従来どおり `CPLAT_ERR_CORRUPT_DESCRIPTOR` で通知します。  
マジック値だけでは別形式と破損を区別できないため、その不一致は `CPLAT_ERR_CORRUPT_DESCRIPTOR` とします。

### OS エラー詳細の抽象化

OS 由来の詳細は、`cplat_error` にドメイン、対応する共通結果コード、生のエラー値をまとめて保持します。  
公開 API の引数や戻り値で、生の `errno` または `GetLastError()` の値だけを受け渡してはなりません。  
自前の OS 呼び出しで得た値は `cplat_error_capture_errno()` または `cplat_error_capture_windows_error()` で取り込みます。

`detail_out` を持つ API は、失敗時に出力引数と現在のスレッドの直前値へ同じ詳細を記録し、成功時に両方をクリアします。  
`detail_out` へ `NULL` を指定した場合、本引数へはエラー詳細を設定せず、返却しませんが、スレッドの直前値は更新されます。  
OS API の失敗後に後処理を行うアダプターは、先に詳細を保存し、後処理で直前値が変化した場合に `cplat_error_set_last()` で保存値を復元します。  
`cplat_error_set_last()` には有効な保存値だけを指定し、NULL を指定した場合は現在のスレッドの直前値をクリアします。

失敗の原因が OS 呼び出しに由来しない場合 (引数の検証エラー、パターンの構文エラーなど) は、`cplat_error` に格納すべき詳細が存在しません。  
この場合は `detail_out` と直前値の双方をクリアし、原因は共通結果コードだけで表します。

> [!WARNING]
> `cplat_error_get_last()` の値は、次に対応 API を呼び出すと更新されます。  
> 保持が必要な場合は直ちにコピーするか、`detail_out` を使用してください。

> [!WARNING]
> `cplat_error_is_set()` が偽であることは「OS 由来の詳細がない」ことを意味し、**成功したことを意味しません**。  
> 引数の検証エラーなど、OS 呼び出しに由来しない失敗でも偽になります。  
> 呼び出し側は必ず戻り値で成否を判定してください。

`cplat_error_get_cause()` は OS ごとの差を吸収した原因判定に使用し、`cplat_error_to_result()` は詳細を共通結果コードへ変換する場合に使用します。  
人間可読の文字列は `cplat_error_message()` で取得し、公開 API から生の OS エラー値を直接文字列化しません。

### プロセス終了と shutdown コールバックの関係

上位規範の「異常状態の検出とプロセス終了」に従い、標準の `assert` は使用しません。  
プロセスの継続が危険な状態では、`abort()` を直接呼ばず、`cplat/runtime/abort.h` の `CPLAT_ASSERT` または `CPLAT_ABORT` を使用します。  
`CPLAT_ASSERT` は `NDEBUG` の定義有無に関わらず常に条件を評価し、偽の場合は失敗位置を標準エラー出力へ書き出してから `abort()` します。  
条件式で表せる場合は `CPLAT_ASSERT` を使用します。  
条件式で表せない到達不能な分岐や内部同期の失敗などには `CPLAT_ABORT` を使用し、`CPLAT_ASSERT(0)` とは書きません。  
`CPLAT_ABORT` の理由は文字列リテラルに限ります。異常終了中に文字列を組み立てたり確保したりせず、コールバックの終了後も有効な文字列を渡すためです。  
使用してよい条件は、上位規範が `abort()` に定める条件と同じです。引数の不正など、呼び出し元が回復できる失敗には使用しません。  
上位規範の [失敗の扱いの分類](../../general/docs/coding-guideline.md#失敗の扱いの分類) の「異常終了」に当たる機構は、cplat では `CPLAT_ABORT` (条件式で表せる場合は `CPLAT_ASSERT`) です。  
失敗しうる呼び出しを異常終了とするかどうかは、同じ小節の判定の手順で決めます。

```c
/* 望ましい */
CPLAT_ASSERT(writer->magic == SAMPLE_WRITER_MAGIC);

/* 望ましくない: 失敗位置が残らず、abort コールバックも呼び出されない */
if (writer->magic != SAMPLE_WRITER_MAGIC)
{
    abort();
}
```

```c
/* 望ましい: 状態遷移で到達しない分岐の理由を残す */
switch (state)
{
case SAMPLE_STATE_OPEN:
    return sample_close(handle);
default:
    CPLAT_ABORT("sample handle の状態が不正です");
}

/* 望ましくない: 異常終了の理由が条件式から読み取れない */
CPLAT_ASSERT(0);
```

cplat には通常終了の後始末を行う shutdown コールバックと、異常終了時に呼び出す abort コールバックがあります。  
終了の経路ごとに、実行されるコールバックが異なります。

Table: プロセス終了経路ごとのコールバック実行と終了コード伝達

| 終了の経路 | shutdown コールバック | abort コールバック | 終了コードの伝達 |
|---|---|---|---|
| `cplat_exit(code)` | 実行される | 実行されない | `CPLAT_SHUTDOWN_CODE_KIND_EXIT_CODE` として伝わる |
| `exit()` の直接呼び出し、`main()` からの復帰 | 実行される | 実行されない | 終了コードは取得できません。 |
| `CPLAT_ASSERT` の条件が偽 | **実行されない** | 実行される | 伝達しません。 |
| `CPLAT_ABORT` の呼び出し | **実行されない** | 実行される | 伝達しません。 |
| `abort()` の直接呼び出し | **実行されない** | **実行されない** | 伝達しません。 |

通常終了で終了コードを確実に渡したい場合は `cplat_exit()` を使用します。  
終了コードの値と意味は、上位規範の [プロセスの終了コード](../../general/docs/coding-guideline.md#プロセスの終了コード) に従います。  
`cplat_exit()` は 0 から 124 の範囲外の値を `CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE` (125) へ置き換えるため、cplat を使うコマンドが独自に定義する非 0 コードは 1 から 124 とします。  
このうち 3 は、Windows で `CPLAT_ASSERT` または `CPLAT_ABORT` が呼び出す `abort()` が使う値のため、独自の値に使用しません。  
異常終了時のロギングなどは、`cplat_abort_register()` で abort コールバックとして登録します。

> [!IMPORTANT]
> 異常終了が shutdown コールバックをバイパスするのは、**意図した挙動** です。  
> 異常終了は内部状態が壊れている場面であり、その状態で通常の後始末を実行すると、壊れたデータの書き出しや二次障害を招きます。  
> 通常の後始末を実行する場合は `cplat_exit()` を使用してください。  
> abort コールバックは、壊れた状態を前提にした最小限の記録だけを行う経路として、shutdown コールバックと分けています。

### スレッド ローカル記憶域

cplat 内部のスレッド ローカル変数には `attribute.h` の `CPLAT_THREAD_LOCAL` を使用します。  
TLS 変数はソース ファイル内のファイル スコープ `static` に限定し、ヘッダーで `extern` 宣言しません。  
`-ftls-model=initial-exec` や `-ftls-model=local-exec` を指定しません。

> [!WARNING]
> 同一プロセスで cplat の静的ライブラリ版と動的ライブラリ版を混在させると、直前値が複数に分かれます。  
> `cplat_error_get_last()` が想定と異なる値を返すため、混在させてはなりません。

> [!NOTE]
> TLS モデルを指定しないのは、Linux の共有ライブラリおよび `dlopen()` による読み込みへ対応するためです。  
> `initial-exec` や `local-exec` を指定すると、`dlopen()` で読み込んだ場合に TLS の割り当てに失敗します。

### 適用対象外

次の API 群は元 API の戻り値規約を保存し、共通結果コードの適用対象外とします。

> [!NOTE]
> 対象外を設けるのは、cplat が Linux / Windows のインターフェイス差異を抽象化する層でもあるためです。  
> 元 API の戻り値規約を保存することで、標準 C / POSIX / Win32 の感覚のまま差し替えて使えます。

Table: 共通戻り値規約の適用対象外 API 群と適用除外理由

| 対象外の API 群 | 現行規約 | 理由 |
|---|---|---|
| CRT ラッパー (`cplat_fopen`、`cplat_fclose`、`cplat_fread`、`cplat_open`、`cplat_read`、`cplat_fseek`、`cplat_ftell` など) | `FILE *`/NULL、0/EOF、要素数、fd/-1 など元 API と同一 | 標準 C / POSIX の感覚で使えることが設計意図 |
| `cplat_strcpy` 系、`cplat_getenv` | 成功 0 / バッファー不足 `ERANGE` | CRT の `strcpy_s` 系規約に準拠 |
| `cplat_sscanf`、`cplat_utf8_to_wpath` など | 変換項目数 / 変換文字数 | 元 API の意味を保存 |
| `win32/win32.h` の UTF-8 ラッパー (`CreateFileU` など) | `HANDLE`、`BOOL` など Windows ネイティブ規約 | 元 API の差し替えとして使えることが設計意図。引数の規則は「Win32 UTF-8 ラッパーの引数と構造体」を参照 |
| `cplat_strtok_r` | トークンへのポインター / 終了時 NULL | 元 API (`strtok_r` / `strtok_s`) の差し替えとして使えることが設計意図 |
| ハンドル生成系 (`*_create` など) | 成功時ポインター / 失敗時 NULL | ポインター返却 API の慣用 |
| 値をそのまま返す関数 (getter、`cplat_timespan_is_zero`、`cplat_strcasecmp`、`cplat_strncasecmp`、`cplat_line_is_blank` など) | 値そのもの | 結果コードの概念が適用されない |
| 戻り値を持たない関数 (`*_destroy` など) | `void` | 同上 |

対象外の API 群を新設する場合は、元 API との対応と戻り値規約をヘッダーの Doxygen コメントに明記します。

比較や演算で NULL を正当入力とし、定義済みの値を返す API は、`@param` に「NULL を指定できます」と戻りを記載します。  
`@warning` には置きません。単体テストの確認タグは `[確認_正常系]` です。  
詳細は上位規範の [NULL を正当入力とする API](../../general/docs/coding-guideline.md#null-を正当入力とする-api) に従います。

> [!IMPORTANT]
> [危険な標準関数とマクロの代替](#危険な標準関数とマクロの代替) が定める代替 API のうち、`cplat_snprintf`、`cplat_vsnprintf`、`cplat_line_buffer_read`、`cplat_fgets`、`cplat_parse_*` は共通結果コードを返し、**上表の対象外には含まれません**。  
> これらは元 API の戻り値規約を保存せず、検査を内包した結果コードへ正規化することが設計意図です。

> [!IMPORTANT]
> `cplat_getenv` は上表の「成功 0 / バッファー不足 `ERANGE`」に加えて「未設定 -1」を返す三値規約です。  
> 本規約への適合は [解消済みの逸脱](#解消済みの逸脱) に整理しています。

### 検証

```bash
# 数値リテラル比較や三値規約の残存確認
grep -nE '(==|!=)[[:space:]]*-1\b' prod/libsrc/cplat/**/*.c

# 局所テスト
make -C app/cplat test
```

## ラッパーの設計方針

### Win32 UTF-8 ラッパーの引数と構造体

`win32/win32.h` の UTF-8 ラッパーは、引数名と文字列以外の型の表記を、対応する W 版の API と同じにします。  
共通コーディング規範の「出力引数」と snake_case の命名規則は、これらの引数名には適用しません。  
文字列の引数には、UTF-8 の `const char *` と `char *` を使用します。

W 版が文字列を含む構造体を受け取る場合は、U 版の契約で文字列の扱いを定めます。  
`ChangeServiceConfig2U` は `LPVOID lpInfo` で `SERVICE_DESCRIPTIONA` を受け取り、`lpDescription` を UTF-8 として扱います。  
`StartServiceCtrlDispatcherU` は、専用の構造体 `SERVICE_TABLE_ENTRYU` を使用します。  
その `lpServiceName` は UTF-8 とし、`lpServiceProc` は `LPSERVICE_MAIN_FUNCTIONW` のままにします。  
`CreateProcessU` の `lpCommandLine` は `const char *`、`lpStartupInfo` は `LPSTARTUPINFOW` のままとし、構造体内の文字列は UTF-16 とします。

> [!NOTE]
> W 版と U 版の違いを文字列の型だけにし、元の API の差し替えとして使えるようにするためです。
> 文字数とバイト数、対応する情報レベルなど、U 版に固有の差異は公開ヘッダーの Doxygen に記載します。

### ラッパーを作る条件

CRT / POSIX / Win32 関数のラッパーを cplat へ追加してよいのは、次のいずれかを満たす場合に限ります。

Table: cplat ラッパー API の追加許容条件と具体例

| 条件 | 例 |
|---|---|
| プラットフォーム間での呼び分け | `cplat_fseek` (`fseeko` と `_fseeki64`)、`cplat_gmtime` (`gmtime_r` と `gmtime_s`)、`cplat_socket_*` (BSD ソケットと Winsock)、`cplat_host_get_name` (`gethostname` と `GetComputerNameExW`)、`cplat_strcasecmp` (`strcasecmp` と `_stricmp` の名前差と locale 差) |
| Windows における UTF-8 / UTF-16 相互変換 | `cplat_fopen`、`cplat_access`、`CreateFileU` |
| 戻り値およびエラー伝達規約の正規化 | `cplat_dup2` (POSIX は newfd、Windows は 0 を返すため 0 へ統一)、`cplat_strcpy` (`ERANGE` を返す) |
| MSVC セキュア版との有意な挙動差の吸収 | `cplat_vfprintf` (`vfprintf_s` は不正な書式を拒否する) |
| 境界検査または失敗通知の追加による安全化 | `cplat_snprintf` (切り詰めを検出する)、`cplat_parse_int64` (完全消費と範囲を検査する)、`cplat_line_buffer_read` (上限超過を通知する)、`cplat_fgets` (容量不足を通知する) |
| cplat 固有型の取り扱い | `cplat_timespan_*`、`cplat_monotonic_time_*`、`cplat_utc_time_*`、`cplat_local_time_*`、`cplat_file_*` |
| cplat 他機能との統合 | `cplat_exit` (登録済みシャットダウン コールバックを実行する) |

通信 API の公開面の方針は [net カテゴリの公開面の方針](#net-カテゴリの公開面の方針) に定めます。

境界検査または失敗通知を欠く標準関数の正規化は、[危険な標準関数とマクロの代替](#危険な標準関数とマクロの代替) が定める代替先を cplat 側に用意するための条件です。  
戻り値やエラー伝達の規約を正規化する条件の延長であり、元 API が呼び出し側に委ねている検査を、ラッパーが必ず実施する形へ移します。

> [!NOTE]
> 元 API との差は名前や引数ではなく「検査を省略できないこと」にあります。  
> `snprintf` は切り詰めを検出できる情報を返しますが、呼び出し側が戻り値を捨てれば検査は消えます。  
> ラッパーが検査を内包し、結果コードでしか成否を判定できない形にすると、検査の省略がコンパイル時または明示的な戻り値の破棄としてのみ起こりえます。

### プラットフォーム差異の共通契約

Linux と Windows でラッパー先の API の制約や既定動作が異なる場合、cplat は両プラットフォームで同じ公開契約になるように差異を吸収します。

Table: プラットフォーム差異吸収における共通契約方針と具体例

| 差異 | 共通契約 | 例 |
|---|---|---|
| 引数の限界値 | より厳しい限界値の採用 | `RAND_bytes` と `BCryptGenRandom` の要求サイズを `INT_MAX` に統一 |
| オープン時の共有モード | 共有オープンを既定動作とする統一 (他プロセスの読み書き許容) | `cplat_fopen` と `cplat_open` の Windows 実装で `_SH_DENYNO` を指定 |
| シグナルによる待機の中断 | 非中断動作への統一 (シグナル割り込みを吸収) | Linux 実装が `EINTR` を吸収 (詳細は [シグナル割り込み (EINTR) の扱い](#シグナル割り込み-eintr-の扱い) を参照) |
| 切断済みソケットへの送信 | SIGPIPE 抑制と送信エラー通知への統一 | Linux 実装が `MSG_NOSIGNAL` で SIGPIPE を抑制 |
| locale 依存の大文字小文字比較 | ASCII のみの畳み込み (ロケール非依存) | `cplat_strcasecmp` / `cplat_strncasecmp` |

製品実装は、プラットフォーム固有の API を呼び出す前に共通契約を検査または設定します。  
より緩い限界値を持つプラットフォームの追加差分は、共通 API では公開しません。

共有可能なオープンは排他制御を意味しません。  
プロセス間のアクセスを直列化する場合は、`cplat_interprocess_lock` または `cplat_interprocess_rwlock` を使用します。

### net カテゴリの公開面の方針

`net` カテゴリは、BSD ソケットと Winsock の差異を公開面へ出さないことを設計の前提とします。  
要件と、その解決策としての機能は [ネットワーク (net) 機能仕様](functional-spec/net.md) を参照してください。

`net` の公開ヘッダーは、`winsock2.h`、`ws2tcpip.h`、`netinet/in.h`、`sys/socket.h`、`arpa/inet.h`、`netdb.h` のいずれも include しません。  
`PLATFORM_*` による分岐も置きません。  
利用側のライブラリがシステムのソケット ヘッダーに依存しなくなるため、モックだけで通信経路を差し替えた単体テストが成立します。

片方の OS だけで働く API は、共通のヘッダーに分岐を置かず、`socket_linux.h` と `named_pipe_windows.h` のように、OS の接尾辞を付けた専用のヘッダーに置きます。  
専用のヘッダーは、宣言の全体を `#if defined(PLATFORM_LINUX)` または `#if defined(PLATFORM_WINDOWS)` で囲い、共通のヘッダーとアンブレラ ヘッダーからは include しません。

`struct sockaddr_in` を API 境界へ出しません。  
アドレスとポートの受け渡しには `cplat_ipv4_endpoint` を使用し、`struct sockaddr_in` への変換は `net` の実装ファイル内部でのみ行います。

ソケット オプションは、用途ごとの名前付き API で提供します。  
`level` と `optname` を引数に取る汎用の `setsockopt` 相当 API は公開しません。  
`SOL_SOCKET`、`SO_REUSEADDR`、`SO_BROADCAST`、`IPPROTO_IP`、`IP_MULTICAST_IF`、`IP_ADD_MEMBERSHIP`、`IP_DROP_MEMBERSHIP` などのシステム ヘッダーが定義する定数は、`net` の実装ファイル内部でのみ使用します。

Winsock の初期化は公開 API にしません。  
`net` の内部で初回利用時に初期化し、プロセスの終了時に OS が回収します。  
`WSAStartup` と `WSACleanup` は補助の DLL のロードとアンロードを伴うため、ローダー ロックの中で呼ぶとデッドロックのおそれがあります。

バイト オーダー変換は `cplat/net/byteorder.h` の `static inline` 関数として実装し、`htons` などの OS API を呼び出しません。  
OS API への依存が消えるため、変換の検証にモックが不要になります。

### 接続済みソケット送信時の SIGPIPE

Linux の `cplat_socket_send()` と `cplat_socket_send_all()` は、送信ごとに `MSG_NOSIGNAL` を指定します。  
プロセス全体のシグナル ハンドラーやシグナル マスクを変更せず、切断済みの接続への送信による SIGPIPE だけを抑制します。

`MSG_NOSIGNAL` を指定した送信も `EPIPE` を返すため、送信エラーは従来どおり結果コードと `cplat_error` で通知します。  
利用者へ SIGPIPE の無視やハンドラー登録を要求しません。

根拠は [send (2) の MSG_NOSIGNAL](https://man7.org/linux/man-pages/man2/send.2.html) を参照してください。

### シグナル割り込み (EINTR) の扱い

#### 基本原則

cplat の公開 API は、シグナルによる中断を利用者へ観測させません。

Linux では、ユーザー コードの中断を意図しないシグナルが配信されただけでも、ブロッキング中のシステム コールが `EINTR` で復帰します。  
Windows には対応する機構がなく、非アラータブル待機が同じ理由で中断されることはありません。  
この差異は Linux 実装が吸収し、両プラットフォームで同じ契約を提供します。

`SA_RESTART` には依存しません。  
ライブラリは利用者が設置するシグナル ハンドラーのフラグを制御できず、`SA_RESTART` を指定しても再開されない呼び出しが存在するためです。

> [!NOTE]
> `man 7 signal` は、`epoll_wait(2)`、`poll(2)`、`select(2)`、`nanosleep(2)` について「`SA_RESTART` を使っているかどうかに関わらず、再スタートすることは決してない」と規定しています。
> また Linux では、一時停止シグナルによってプロセスが停止し `SIGCONT` で再開された後、シグナル ハンドラーが設定されていなくても `EINTR` で失敗する場合があります。
> 出典は [参照](#参照-シグナル割り込み) にまとめます。

#### API 分類ごとの規範

Table: シグナル割り込み時における API 分類別の処理規範

| 分類 | 対象 | 規範 |
|---|---|---|
| 期限付き待機 | `poll` 系、`nanosleep` | 単調時刻で期限を管理し、`EINTR` では残り時間を再計算して待機継続 (期限前の早期復帰を防止) |
| 無期限ブロッキング I/O | `accept`、`send`、`recv`、`sendto`、`recvfrom`、`read`、`write`、`open` | `EINTR` では同一引数で再試行。部分転送済みの復帰は成功として転送量を返却 (再試行なし) |
| 接続確立 | `connect` | 再呼び出し禁止。書き込み可能待ちおよび `SO_ERROR` の確認によって完了を判定 |
| 記述子の解放 | `close` | 再試行禁止 (復帰時点で解放済みのため) |
| stdio | `fopen`、`fread`、`fwrite`、`fgets`、`fclose` | 再試行禁止 (適用対象を中断の起きない通常ファイルに限定) |
| pthread 同期 | mutex、condvar、`pthread_join` | `EINTR` は発生しないため分岐不要 |
| Windows 実装 | 全般 | `EINTR` は発生しないため分岐不要。アラータブル待機は禁止 |

`close` を再試行しないのは、Linux では `EINTR` で復帰した時点で記述子が解放済みであり、再呼び出しが別スレッドの再利用した記述子を対象にしうるためです。

`connect` を呼び直さないのは、中断された接続確立が非同期に継続するためです。  
同じソケットに対する 2 回目の `connect` は `EALREADY` または `EISCONN` を返します。

stdio を再試行しないのは、`FILE *` の内部状態と読み書き位置が中断時点で確定しないためです。  
その代わり、stdio ラッパーの適用対象を通常ファイルに限定します。端末、パイプ、ソケットを `FILE *` として扱う場合は、stdio ラッパーではなく記述子を扱う API を使用します。

> [!NOTE]
> Linux では通常ファイルに対する入出力はシグナルで中断されません。
> `man 7 signal` は、中断されうる「低速デバイス」を端末、パイプ、ソケットと定義し、ローカル ディスクはこれに当たらないと規定しています。
> 適用対象を通常ファイルに限定することで、stdio 分類でも実際にはプラットフォーム間の動作差が生じません。

Windows でアラータブル待機を使用しないのは、`WaitForSingleObjectEx` や `SleepEx` が APC の実行によって `WAIT_IO_COMPLETION` で復帰し、Linux と同種の中断を持ち込むためです。

#### cplat 内部での EINTR の利用

cplat の内部実装が `EINTR` を検出手段として利用することは認めます。  
ただし公開契約には出さず、抽象化した通知へ変換します。

コンソール入力の実装は、`SIGWINCH` によって `read` が中断されたことを端末サイズの変更として扱います。  
利用者が受け取るのは `EINTR` ではなく、サイズ変更を表す抽象化された結果です。

#### 意図的な中断の代替手段

シグナルによってブロッキング呼び出しを打ち切る設計は採用しません。  
Windows へ移植できず、プラットフォームで動作が変わるためです。

停止要求には次の形を使用します。

- ソケットは `cplat_socket_set_nonblocking()` で非ブロッキングに設定し、有限の `cplat_timespan` を渡した `cplat_socket_wait_readable()` などを使うループの中で停止フラグを判定します。
- スレッド間の停止通知は `cplat_condvar` で行います。

#### CPLAT_CAUSE_INTERRUPTED の位置付け

`CPLAT_CAUSE_INTERRUPTED` は、実行中の操作が中断されたことを表します。  
次の 2 つの経路でこの要因が設定されます。

Table: CPLAT_CAUSE_INTERRUPTED の発生経路と設定元

| 経路 | 設定元 | 内容 |
|---|---|---|
| Windows の I/O キャンセル | `ERROR_OPERATION_ABORTED` | `CancelIo` などによる中断であり、シグナルとは無関係に発生します。 |
| 利用者が持ち込んだ errno | `cplat_error_capture_errno()` | 利用者が自前で呼び出した OS API の `EINTR` を分類します。 |

cplat がシグナルによる中断を理由にこの要因を返すことはありません。  
利用者のコードに、シグナル中断への対処として `CPLAT_CAUSE_INTERRUPTED` の判定と再試行を求めません。

#### 受信タイムアウトと送信タイムアウト

受信タイムアウト (`SO_RCVTIMEO`) と送信タイムアウト (`SO_SNDTIMEO`) を設定する API は公開しません。  
これらを設定したソケットの送受信は `SA_RESTART` の有無にかかわらず中断され、再試行によって指定した時間を超過するためです。  
待機時間を制限する場合は、有限の `cplat_timespan` を指定して `cplat_socket_wait_readable()` などを使用します。

#### 検証 (シグナル割り込み)

```bash
# EINTR を参照している箇所が、本節の分類に沿っているかを確認する
grep -rn "EINTR" app/cplat/prod/libsrc/ --include=*.c

# アラータブル待機を使用していないことを確認する
grep -rn "WaitForSingleObjectEx\|SleepEx\|WAIT_IO_COMPLETION" app/cplat/prod/libsrc/
```

#### 参照 (シグナル割り込み)

- [signal(7) - Interruption of system calls and library functions by signal handlers](https://man7.org/linux/man-pages/man7/signal.7.html)
- [close(2) - NOTES](https://man7.org/linux/man-pages/man2/close.2.html)
- [connect(2) - EINTR](https://man7.org/linux/man-pages/man2/connect.2.html)
- [WaitForSingleObjectEx function](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobjectex)

### ラッパーを作らないもの

上記のいずれにも当たらず、両プラットフォームで同じ関数を素通しするだけのラッパーは作りません。  
すでに存在する場合は撤去します。

`memcpy`、`memmove`、`memset`、`strcmp` / `strncmp` / `memcmp`、`malloc` 系、標準出力への `printf` が該当します。  
これらはプラットフォーム差異がなく、MSVC のセキュア版にも意味のある挙動差がなく、境界検査と失敗通知の欠落もありません。

`strcasecmp` / `strncasecmp` は対象外です。  
Linux と Windows で名前とヘッダーが異なり、locale 依存の畳み込み結果も処理系で分かれるため、`cplat_strcasecmp` / `cplat_strncasecmp` を提供します。

テストでモックしたいという理由も、cplat 側にラッパーを作る根拠にはなりません。  
libc 関数のモックは `framework/testfw/libsrc/mock_libc/` が提供する仕組みで受けます。

> [!IMPORTANT]
> **利用件数の多さは抽象価値の根拠になりません。**  
> 上記の関数はリポジトリ内で最も多く使われていますが、ラッパーを作る条件のいずれにも該当しないため対象外です。

### パスを受け取る領域の規則

パスを受け取る領域の大きさは、扱うパスの長さに応じて次のマクロを使い分けます。

Table: パスを受け取る領域のマクロの使い分け

| 用途 | 使用するマクロ | 確保先 |
|---|---|---|
| 短いパスで足りる (Linux の `PATH_MAX` で足りる、または Windows の従来の短いパスで足りる) | `PLATFORM_PATH_SIZE` (`char` の [byte])、`PLATFORM_PATH_WCHAR_COUNT` (`wchar_t` の要素数)、`PLATFORM_PATH_UTF8_SIZE` (UTF-8 の [byte]) | スタックでもヒープでもよい |
| 長いパスを扱う (Windows の拡張パスの上限まで) | `PLATFORM_LONG_PATH_WCHAR_COUNT` (`wchar_t` の要素数)、`PLATFORM_LONG_PATH_UTF8_SIZE` (UTF-8 の [byte]) | ヒープ。スタックには置かない |

- 公開 API はパスを UTF-8 で受け渡すため、利用側が領域の大きさに使うのは `PLATFORM_LONG_PATH_UTF8_SIZE` または `PLATFORM_PATH_UTF8_SIZE` です。
- Windows のパス (UTF-8) を OS の API または CRT のワイド文字の関数へ渡す場合は、固定長のワイド文字配列へ変換せず、内部ヘッダー `cplat/crt/native_path.h` の共通の変換 (`cplat_internal_native_path_from_utf8()`) を使います。変換の規則としきい値の根拠は同ヘッダーを参照してください。
- OS から受け取った Windows のパスを利用側へ返す場合は、`cplat_internal_native_path_to_utf8()` で、接頭辞のない `/` 区切りの形へ戻します。
- OS の仕様で長さが `MAX_PATH` に限られる値 (ボリュームの名前、ファイル システムの名前、システム ディレクトリ) を受ける領域は、この規則の対象外です。

### 配列の要素数

配列の要素数は、`CPLAT_COUNTOF(array)` で求めます。`sizeof(a) / sizeof(a[0])` を直接書きません。  
`CPLAT_COUNTOF` は `cplat/base/macro.h` に定義します。結果は `size_t` の整数定数式で、ポインターを渡すとコンパイル エラーになる処理系 (GCC、Clang、C++) があります。MSVC の C ではポインターを検出しないため、レビューで確かめます。  
要素が 1 [byte] の `char` の配列の容量には、`CPLAT_COUNTOF` ではなく `sizeof(配列)` を使います。仕様は [`macro.md`](../prod/include/cplat/base/macro.md) を参照してください。

### ラッパーがある関数の使用

ラッパーが存在することだけを理由に、`app/` 配下のすべての呼び出しをラッパーへ置き換えることは要求しません。  
安全性向上を目的とするラッパーは、`app/` 配下のすべてのコードで必ず使用します。  
安全性向上には、境界検査、失敗通知の追加、未定義動作またはメモリ破壊の防止を含みます。  
プラットフォーム差異の吸収や単純な委譲だけを目的とするラッパーは、直接呼び出しを一律に禁止しません。

安全性向上を目的とするラッパーは、cplat 自身の実装 (`prod/libsrc/`) にも適用します。  
例外は、そのラッパー自身の実装だけです。  
ラッパーが元の関数またはマクロへ委譲する箇所は、元の関数またはマクロを直接呼び出します。

> [!NOTE]
> 安全性向上を目的とするラッパーを cplat 自身の実装でも使用するのは、実装内部の呼び出しでも安全性の契約を維持するためです。  
> `mock_cplat` による差し替えが必要な場合も、ラッパーを経由していれば実装内部の呼び出しをモックの対象にできます。  
> モック未設定時は実関数へ委譲されます。

### 危険な標準関数とマクロの代替

境界検査を持たない、または終端の保証がない標準関数とマクロは、`app/` 配下の管理対象コードで直接使用しません。  
代替は cplat がすべて提供します。標準関数を代替として指定することはありません。  
外部 OSS 由来のコード (`app/lua`、`app/sqlite`、`app/cjson`、`app/zlib`、`app/openssl`) は本規則の対象外です。

Table: 使用を禁止する標準関数・マクロと cplat 代替一覧

| 使用しない関数・マクロ | 問題 | 代替 |
|---|---|---|
| `strcpy` | コピー先の容量引数を取らず境界未検査 | `cplat_strcpy(dest, dest_size, src)` |
| `strncpy` | コピー元が `count` 以上のとき null 終端されない (count は宛先容量ではなく最大コピー文字数) | 文字列全体のコピーは `cplat_strcpy`、意図的な切り詰めは `cplat_strncpy` |
| `strcat` | 連結先の容量引数を取らず境界未検査 | `cplat_strcat(dest, dest_size, src)` |
| `strncat` | 連結先の容量引数を取らない (count は連結元から読む最大文字数であり終端の 1 バイトも別途必要) | `cplat_strncat(dest, dest_size, src, count)` |
| `wcscpy` | `strcpy` と同様に境界未検査 | `cplat_wcscpy(dest, dest_size, src)` |
| `strdup` / `_strdup` | MSVC で `strdup` が非推奨 (C4996) であり関数名が不一致 | `cplat_strdup(src)` |
| `strtok` | 解析状態をライブラリ内静的変数に保持し再入不能 | `cplat_strtok_r(str, delim, saveptr)`。空白区切りの場合は `cplat_line_split_fields` / `cplat_line_next_field` ([空白区切りの項目分割](#空白区切りの項目分割) を参照) |
| `strtok_r` / `strtok_s` | プラットフォーム間で関数名が不一致 (呼び出し側に OS 分岐が必要) | 同上 |
| `gets` | 宛先容量の指定不能 (C11 で標準から削除) | `cplat_line_buffer_read` (既定)、`cplat_fgets` ([行入力](#行入力) を参照) |
| `fgets` | 切り詰めと EOF を戻り値で区別不能 (改行有無の判定が必要) | `cplat_line_buffer_read` (既定)、`cplat_fgets` ([行入力](#行入力) を参照) |
| `sprintf` / `vsprintf` | 出力先の容量引数を取らず境界未検査 | `cplat_snprintf(dest, dest_size, format, ...)` / `cplat_vsnprintf` |
| `snprintf` / `vsnprintf` | 切り詰めの検出が呼び出し側の戻り値検査に委ねられている | `cplat_snprintf` / `cplat_vsnprintf` ([書式化](#書式化) を参照) |
| `atoi` / `atol` / `atoll` / `atof` | 変換失敗を通知せず、範囲外入力が未定義動作となる | `cplat_parse_int` / `cplat_parse_int64` / `cplat_parse_double` ([数値変換](#数値変換) を参照) |
| `strtol` / `strtoll` / `strtoul` / `strtoull` / `strtod` | 完全消費と `errno` の検査が呼び出し側に委ねられ、省略時に失敗が潜在化する | 同上 |
| `_strtoi64` / `_strtoui64` / `_atoi64` | MSVC 固有の関数で、`strtoll` / `strtoull` / `atoll` と同じ問題を持つ | 同上 |
| `scanf` / `fscanf` と各 `v*` 版 | 幅無指定の `%s` による境界外書き込み、幅のない数値の桁あふれ、項目の切れ目の見落とし。書式と入力が合わないと、行の途中まで読んだ状態で戻る | `cplat_line_buffer_read` で 1 行を読んでから解析する ([scanf 系ラッパー](#scanf-系ラッパー) を参照) |
| `sscanf` / `vsscanf` | 幅無指定の `%s` による境界外書き込み、幅のない数値の桁あふれ、項目の切れ目の見落とし | `cplat_sscanf` / `cplat_vsscanf`。用途は固定幅の数値と区切り文字の照合に限る ([scanf 系ラッパー](#scanf-系ラッパー) を参照) |
| `strerror` | 戻り値の生存期間が処理系依存で非スレッド セーフ (再入可能版は `strerror_r` と `strerror_s` でシグネチャ不一致) | `cplat_error_message(buf, buf_size, error)` ([エラー文字列化](#エラー文字列化) を参照) |
| `malloc` / `calloc` | 長さ 0 の戻り値が処理系定義 (`malloc(count * size)` の乗算オーバーフロー未検出) | `cplat_malloc` / `cplat_malloc_zerofill` / `cplat_calloc` ([メモリ確保の代替](#メモリ確保の代替) を参照) |
| `realloc` | 長さ 0 や失敗時の領域管理が呼び出し側に委ねられている | `cplat_realloc` / `cplat_realloc_zerofill` (同上) |
| `free` | 共有ライブラリ境界を越えた際に C ランタイムのヒープ不整合を起こすおそれがある | `cplat_free(ptr)` (同上) |
| `FD_SET` | 集合容量の境界検査を欠き、領域外書き込み (Linux) や無通知破棄 (Windows) を起こす | `CPLAT_FD_SET(fd, &set)` ([ファイル記述子集合への追加](#ファイル記述子集合への追加) を参照) |

`cplat_strcpy`、`cplat_strcat`、`cplat_strncat` は、バッファー不足を `CPLAT_ERR_BUFFER_TOO_SMALL` で通知します。  
戻り値を破棄せず、`CPLAT_OK` との比較で判定してください。

```c
/* 望ましい */
int ret;

ret = cplat_strcpy(path, sizeof(path), input);
if (ret != CPLAT_OK)
{
    return ret;
}
```

意図的に文字列を切り詰める場合は `cplat_strncpy` を使用し、切り詰める条件を呼び出し側の仕様として明記します。

> [!WARNING]
> `strncpy` は、コピー元の長さが `count` 以上のときコピー先を null 終端しません。  
> 終端を確認せずに文字列として扱うと、バッファーの外まで読み進めます。  
> `count` がコピー先の容量ではなく最大コピー文字数である点も、容量を渡す API と誤認しやすい原因です。

#### 書式化

バッファーへの書式化は `cplat_snprintf` と `cplat_vsnprintf` を使用します。  
出力が宛先に収まらない場合は `CPLAT_ERR_BUFFER_TOO_SMALL` を返し、宛先を空文字列にします。  
書き込んだ文字数が必要な場合は、成功後に宛先へ `strlen` を適用します。

```c
/* 望ましい */
int ret;

ret = cplat_snprintf(buf, sizeof(buf), "%s/%s", dir, name);
if (ret != CPLAT_OK)
{
    return ret;
}
```

> [!WARNING]
> `snprintf` の戻り値は「書き込んだ文字数」ではなく「終端を除いて必要だった文字数」です。  
> **戻り値が宛先の容量以上なら切り詰めが起きています。**  
> 戻り値を書き込み済みバイト数として次の書き込み位置へ加算すると、バッファーの外を指します。

> [!NOTE]
> 切り詰め時に宛先を空文字列にするのは、`cplat_strcpy` と `cplat_strcat` の既存の振る舞いに合わせるためです。  
> 中途半端に切り詰められた文字列がパスやコマンドとして使われる事故を、戻り値の検査漏れがあっても防げます。

#### 行入力

ストリームから 1 行を読み取る場合は、原則として `cplat_line_buffer_read` を使用します。  
ヒープを使えない経路や固定長で足りる用途には `cplat_fgets` を使用します。  
Windows のテキスト モードによる改行の変換を避けるため、行を読むファイルはバイナリ モード (`"rb"`) で開きます。

どちらの関数も LF と CRLF を取り除き、単独の CR は本文に残します。  
1 行を取得すると `CPLAT_OK`、読み取る行がないときは `CPLAT_ERR_EOF` を返します。  
安全上限を超えた場合は `cplat_line_buffer_read` が `CPLAT_ERR_LIMIT_EXCEEDED` を、宛先に収まらない場合は `cplat_fgets` が `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。  
どちらの場合も行末まで読み捨てるため、次の呼び出しでは次の行の先頭から読み取ります。

> [!WARNING]
> `fgets` は、行が宛先に収まらない場合も EOF に達した場合と同じく「途中まで格納して成功を返す」か「NULL を返す」かでしか区別できません。  
> 切り詰めを検出するには、格納結果の末尾に改行があるかと `feof` の状態を呼び出し側で組み合わせる必要があります。

#### 数値変換

文字列から数値への変換は、結果の型に対応する `cplat_parse_int8` / `cplat_parse_int16` / `cplat_parse_int32` / `cplat_parse_int64`、`cplat_parse_uint8` / `cplat_parse_uint16` / `cplat_parse_uint32` / `cplat_parse_uint64`、または `cplat_parse_int` / `cplat_parse_double` を使用します。  
これらは文字列全体が数値として解釈されたことと、値が目的の型の範囲に収まることを関数側で検査します。  
解釈できない場合は `CPLAT_ERR_INVALID_INTEGER`、範囲外の場合は `CPLAT_ERR_OUT_OF_RANGE` を返します。  
基本整数型には `cplat_parse_char` / `cplat_parse_schar` / `cplat_parse_uchar`、`cplat_parse_short` / `cplat_parse_ushort`、`cplat_parse_int` / `cplat_parse_uint`、`cplat_parse_longlong` / `cplat_parse_ulonglong` を使用します。  
基本型の API は対応する固定幅整数の API へ委譲し、最終的な解析は符号付き・符号なしの 64 bit で行います。  
char 系は 8 bit、short 系は 16 bit、int 系は 32 bit、long long 系は 64 bit とし、char は符号付きです。  
対象環境は x86_64 の Linux/GCC と Windows/MSVC です。  
基本整数型への変換は、失敗時に出力先を変更しません。

一般の整数演算と型変換の規則、および本 API が担う範囲の位置づけは [整数演算の安全性](#整数演算の安全性) を参照してください。

```c
/* 望ましい */
int ret;
int64_t size;

ret = cplat_parse_int64(&size, argv[1], 10);
if (ret != CPLAT_OK)
{
    return ret;
}
```

値に用途上の下限と上限がある場合は、範囲付きの関数 `cplat_parse_<型>_range` を使用します。  
整数の変換関数のそれぞれに、名前の末尾へ `_range` を付けた関数があります (`cplat_parse_uint16_range`、`cplat_parse_int_range` など)。`cplat_parse_double` にはありません。  
範囲付きの関数は、下限と上限 (どちらもその値を含みます) を引数に取り、値が範囲の外にある場合は `CPLAT_ERR_OUT_OF_RANGE` を返します。  
下限が上限より大きい場合は `CPLAT_ERR_INVALID_ARGUMENT` を返します。  
範囲付きの関数は、すべての型で、失敗時に出力先を変更しません。  
`cplat_parse_*` で変換した後に、利用側で範囲を検査する書き方は使用しません。

```c
/* 望ましくない。変換の後に、利用側で範囲を検査している */
ret = cplat_parse_uint32(&child_id, text, 10);
if (ret == CPLAT_OK && (child_id < 1U || child_id > 3U))
{
    ret = CPLAT_ERR_OUT_OF_RANGE;
}

/* 望ましい。1 から 3 の番号だけを受け付ける。"0"、"4"、"-1"、"2x"、"" は失敗する */
ret = cplat_parse_uint32_range(&child_id, text, 10, 1U, 3U);
```

外部文字列を `size_t` やファイル位置へ変換する場合も、範囲付きの関数 (`cplat_parse_int64_range`、`cplat_parse_uint64_range` など) に用途上の下限と上限を渡します。  
[コーディング規範](../../general/docs/coding-guideline.md) の「文字列入力から意味付き型への変換」が求める検査 (文字列全体の解釈、変換元の型の範囲、用途上の下限と上限) を、関数の中で行います。

幅が処理系に依存する `long` を返す変換 API は提供しません。

> [!WARNING]
> `strtol` 系は、変換できなかった場合も 0 を返します。  
> 成否は戻り値だけでは判定できません。  
> `atoi` 系に至っては失敗を通知する手段がなく、範囲外の入力が未定義動作になります。  
> `strtol` と `strtoul` が返す `long` と `unsigned long` は、Linux で 64 bit、Windows で 32 bit のため、同じ入力でも結果が変わります。  
> `strtoul` と `strtoull` は、符号 `'-'` で始まる入力を、符号なしの折り返した値として受け付けます。

> [!IMPORTANT]
> `cplat_parse_uint8` / `cplat_parse_uint16` / `cplat_parse_uint32` / `cplat_parse_uint64` は、先頭空白の後の符号 `'-'` を `CPLAT_ERR_OUT_OF_RANGE` として拒否します。  
> `"-0"` も負号付き入力として拒否します。
> 8 / 16 / 32 bit の変換は、失敗時に出力先を変更しません。
> `strtoull` は負値を符号なしの折り返し値として受け付けるため、素の呼び出しでは `"-1"` が `UINT64_MAX` になります。

#### エラー文字列化

OS エラーの文字列化は `cplat_error_message` を使用します。  
生の `errno` を持っている場合は、`cplat_error_capture_errno` で `cplat_error` へ取り込んでから渡します。  
`detail_out` を提供する API から受け取った詳細は、そのまま渡せます。

```c
/* 望ましい */
cplat_error err;
char message[256];

cplat_error_capture_errno(&err, errno_value);
(void)cplat_error_message(message, sizeof(message), &err);
```

> [!WARNING]
> `strerror` の戻り値は、次の呼び出しで上書きされる場合があります。  
> 保持したまま別のエラーを文字列化すると、先に取得した文字列の内容が変わります。

> [!NOTE]
> 再入可能版の名前と引数はプラットフォームで異なります。  
> GNU 版 `strerror_r` はバッファーではなくポインターを返すことがあり、XSI 版と戻り値の意味も違います。  
> `cplat_error_message` は、この差と Win32 の `FormatMessageW` をドメインに基づいて吸収します。

#### メモリ確保の代替

動的メモリの一般的な扱いは上位規範の「動的メモリの確保と解放」が定めます。  
cplat は、そこで呼び出し側の責務としている検査を関数側へ内包した確保 API を提供します。  
要素数とサイズの乗算オーバーフローを関数側で担うことと、一般の加減乗算との分担は [整数演算の安全性](#整数演算の安全性) を参照してください。

Table: cplat メモリ確保関数の用途とゼロ初期化仕様

| 関数 | 用途 | ゼロ初期化 |
|---|---|---|
| `cplat_malloc(size)` | 単一オブジェクト、バイト バッファー | 行わない |
| `cplat_malloc_zerofill(size)` | 同上 | 全体 |
| `cplat_calloc(count, size)` | 要素数を伴う配列 | 全体 |
| `cplat_realloc(ptr, count, size)` | 配列の伸長・縮小 | 行わない |
| `cplat_realloc_zerofill(ptr, old_count, count, size)` | 配列の伸長・縮小 | 拡張領域のみ |
| `cplat_free(ptr)` | 上記すべての解放 | - |

いずれも失敗を NULL で表し、共通結果コードを返しません。  
関数側で検査する条件は次のとおりで、該当する場合は確保を行わずに NULL を返します。

- 要求サイズが 0 である (`size == 0`、`count == 0`)
- `count` と `size` の乗算が `size_t` を回り込む

`cplat_free` は NULL を受け取っても何もしません。

```c
/* 望ましい。伸長は別変数で受け、成功時にのみ元のポインターへ代入する */
sample_entry *new_entries;

new_entries = (sample_entry *)cplat_realloc(entries, new_count, sizeof(*new_entries));
if (new_entries == NULL)
{
    return CPLAT_ERR_OUT_OF_MEMORY;
}
entries = new_entries;
```

> [!IMPORTANT]
> `cplat_realloc` と `cplat_realloc_zerofill` は、標準の `realloc` と引数構成が異なります。  
> 要素数とサイズを分けて受け取る 3 引数 (`_zerofill` 版は 4 引数) であり、行を機械的に置換すると引数の位置に不整合が生じます。

> [!IMPORTANT]
> `cplat_realloc(ptr, 0, size)` は、**元の領域を解放せずに NULL を返します**。  
> 標準の `realloc(ptr, 0)` とは異なる扱いです。呼び出し側が `cplat_free` で明示的に解放してください。  
> NULL を「解放済み」と解釈すると領域が漏れます。

> [!NOTE]
> 長さ 0 と乗算オーバーフローの両方で NULL を返すため、NULL は「確保しなかった」ことだけを表します。  
> 上位規範は長さ 0 の確保を呼び出し前の分岐で避けることを求めており、本 API の検査はその二重の防御です。

> [!NOTE]
> `cplat_malloc_zerofill` と `cplat_calloc` は、どちらもゼロ初期化した領域を返します。  
> 単一オブジェクトとバイト バッファーには `cplat_malloc_zerofill`、要素数を伴う配列には `cplat_calloc` を使います。  
> 要素数を伴う確保を `cplat_malloc_zerofill` で記述すると、呼び出し側に乗算の責務が戻るためです。

> [!NOTE]
> `free` に対して `cplat_free` を設けるのは、素通しのラッパーを増やすためではありません。  
> cplat を共有ライブラリとして配布した場合、利用者側と cplat 側で C ランタイムが異なると、`free` に渡したポインターが解放側のヒープに属さない状態になりえます。  
> 確保と解放を同じライブラリ内で完結させることが目的です。

#### ファイル記述子集合への追加

`fd_set` への FD の追加は `CPLAT_FD_SET(fd, &set)` を使用します。  
`<cplat/crt/select.h>` をインクルードしてください。  
`CPLAT_FD_SET()` は FD を集合へ追加できることを検査し、追加できない場合は `CPLAT_ASSERT` でプロセスを異常終了させます。  
これは、集合が意図どおりに更新されないまま処理を継続させないための cplat 固有の契約です。

検査する上限は、`fd_set` の構造がプラットフォームで異なるため一致しません。  
Linux は FD を集合のインデックスとして扱うため、FD の値が `0` 以上 `FD_SETSIZE` 未満であることを検査します。  
Windows の `fd_set` は SOCKET の配列と格納数であり、`FD_SETSIZE` は格納できる SOCKET の数の上限です。  
このため Windows では、SOCKET の値ではなく集合の格納数が上限に達していないことを検査します。

生の `FD_SET()` を直接使用できる箇所は、`CPLAT_FD_SET()` がネイティブのマクロへ委譲する定義箇所だけです。

> [!WARNING]
> Linux の `FD_SET()` は、FD が `FD_SETSIZE` 以上かどうかを検査しません。  
> 範囲外の FD を渡すと `fd_set` の領域外へ書き込み、隣接する領域を破壊します。  
> 根拠は [FD_SET(3)](https://man7.org/linux/man-pages/man3/FD_SET.3.html) を参照してください。

> [!WARNING]
> Windows の `FD_SET()` は領域外へ書き込みませんが、集合が満杯の場合は追加せず、失敗も通知しません。  
> 監視されない FD を監視しているつもりで `select` を呼び出す状態になります。  
> 根拠は [fd_set](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-fd_set) を参照してください。

#### 検証

```bash
# 使用しない関数の残存確認
# cplat ラッパー呼び出しと、Doxygen コメント行 (行頭が * のもの) を除外する
grep -rnE '\b(strcpy|strncpy|strcat|strncat|wcscpy|strtok|strtok_r|strtok_s|gets|fgets|sprintf|vsprintf|snprintf|vsnprintf|atoi|atol|atoll|atof|strtol|strtoll|strtoul|strtoull|strtod|_strtoi64|_strtoui64|_atoi64|scanf|fscanf|sscanf|vscanf|vfscanf|vsscanf|strerror)[[:space:]]*\(' \
  app --include=*.c --include=*.h \
  | grep -vE 'app/(lua|sqlite|cjson)/|/obj/|doxybook2_' \
  | grep -vE 'cplat_(strcpy|strncpy|strcat|strncat|wcscpy|strtok_r|fgets|snprintf|vsnprintf|parse_|sscanf|vsscanf)' \
  | grep -vE ':[[:space:]]*\*'
```

`cplat_sscanf` と `cplat_vsscanf` の呼び出しに、[呼び出し箇所の注記](#呼び出し箇所の注記) があることを確認します。  
出力が 0 行であれば、すべての呼び出しに注記があります。

```bash
# 注記のない cplat_sscanf / cplat_vsscanf の呼び出しの確認 (ワークスペース ルートで実行)
# cplat の宣言、実装、mock_cplat は対象外
grep -rlE '(^|[^A-Za-z0-9_])cplat_v?sscanf[[:space:]]*\(' app --include=*.c --include=*.h --include=*.cc \
  | grep -vE 'app/(lua|sqlite|cjson)/|/obj/|doxybook2_' \
  | grep -vE 'app/cplat/(prod/include/cplat/crt/string\.h|prod/libsrc/cplat/crt/string\.c|test/libsrc/mock_cplat/)' \
  | xargs awk 'FNR == 1 { noted = 0 }
      /安全な scanf 書式:/ { noted = FNR }
      { code = $0; sub(/\/\/.*$/, "", code) }
      code ~ /(^|[^A-Za-z0-9_])cplat_v?sscanf[[:space:]]*\(/ && code !~ /^[[:space:]]*\*/ \
        && (noted == 0 || FNR - noted > 3) { print FILENAME ":" FNR ": " $0 }'
```

確保系についても同様に確認します。

```bash
# 確保・解放関数の直接使用 (cplat ラッパーの実体を除く)
grep -rnE '(^|[^A-Za-z0-9_])(malloc|calloc|realloc|free)[[:space:]]*\(' \
  app --include=*.c --include=*.h \
  | grep -vE 'app/(lua|sqlite|cjson)/|/obj/|doxybook2_' \
  | grep -vE 'cplat_(malloc|calloc|realloc|free)' \
  | grep -vE ':[[:space:]]*\*'
```

FD 集合への追加についても同様に確認します。

```bash
# 生の FD_SET() の直接使用 (CPLAT_FD_SET() の定義を除く)
grep -rnE '(^|[^A-Za-z0-9_])FD_SET[[:space:]]*\(' \
  app --include=*.c --include=*.h --include=*.cc \
  | grep -vE 'app/(lua|sqlite|cjson)/|/obj/|doxybook2_' \
  | grep -vE ':[[:space:]]*\*'
```

cplat 自身のラッパー実装 (`prod/libsrc/cplat/crt/`、`prod/libsrc/cplat/base/error_message.c`、`prod/include/cplat/crt/select.h`) は、元の関数またはマクロへ委譲するため検出されます。  
[ラッパーがある関数の使用](#ラッパーがある関数の使用) の例外に当たるため、対象外として扱います。

### scanf 系ラッパー

文字列から項目を取り出す処理は、「項目に分け、項目ごとに複製または数値へ変換する」方式を基本とします。  
項目全体が格納先に収まる場合だけ受理し、項目の途中で切って次の項目へ回す読み方は使用しません。  
書式による入力 (scanf 系) は、格納先の容量を受け取らず、項目の切れ目と数値の範囲を検査しないためです。

`sscanf` と `vsscanf` は、cplat の `cplat_sscanf` と `cplat_vsscanf` を使用します。  
用途は、固定幅の数値と区切り文字の照合に限ります。  
これらの API は、実行時に拒否する変換指定を除いて、Linux の scanf 書式と可変長引数の契約を正とし、Windows でも `_s` 版へ切り替えません。

標準入力とストリームから書式で直接読み取るラッパー (`scanf`、`fscanf` と各 `v*` 版に対応するもの) は提供しません。  
標準入力やファイルは、[行入力](#行入力) の規則に従って `cplat_line_buffer_read` で 1 行を読み取ってから解析します。

```c
/* 書き換え前 (レガシ コード) */
if (fscanf(fp, "%4d-%2d-%2d", &year, &month, &day) != 3)

/* 書き換え後 */
if (cplat_line_buffer_read(&line, fp, 0U, NULL) != CPLAT_OK)
{
    /* EOF またはエラーの処理 */
}
/* 安全な scanf 書式: すべての変換に幅があり、4 桁以下の 10 進数は int に収まる。 */
if (cplat_sscanf(line.data, "%4d-%2d-%2d", &year, &month, &day) != 3)
```

> [!NOTE]
> 入力を読み進めながら解析する scanf は、書式と入力が合わなかったときに、行の途中まで読んだ状態で戻ります。  
> 書式の中の空白は改行も読み飛ばすため、行の境界も分からなくなります。  
> 1 行を読んでから解析すれば、どちらも起きません。

#### 入力の形と手段の使い分け

入力の形から、使う手段が 1 つに決まります。

Table: 入力の形と使う手段

| 入力の形 | 例 | 使う手段 |
| --- | --- | --- |
| 項目の間に必ず 1 文字以上の空白があり、項目自身は空白を含まない | `server01 192.168.1.10 8080` | `cplat_line_split_fields` または `cplat_line_next_field` で分けた後、`cplat_strcpy` と `cplat_parse_*` ([空白区切りの項目分割](#空白区切りの項目分割) を参照) |
| 区切りなしで隣り合う固定幅の数値や、決まった位置の区切り文字 | `12345678-1234-1234-1234-123456789abc`、`20261215` | `cplat_sscanf` と、幅付きの数値の変換指定 |
| 空白以外の文字で区切られた項目 | `key=value`、`a,b,c` | `cplat_strtok_r` で分けた後、`cplat_strcpy` と `cplat_parse_*` |

#### scanf 系の危険

scanf 系には、次の危険があります。使ってよい変換指定は、これらが起きないものに限ります。

Table: scanf 系の危険

| 危険 | 起きる書き方 |
| --- | --- |
| 境界外への書き込み | 幅のない `%s`、`%[`、`%S` は、格納先の容量に関わらず入力の長さだけ書き込みます。幅が格納先の要素数以上の場合も、終端文字の分だけ超過します |
| 幅と容量の二重管理 | 幅付きの `%s` は、配列の大きさと書式の中の幅を 2 か所で管理することになります |
| 項目の切れ目の見落とし | 幅付きの `%s` は、幅を超える項目を途中で切り、残りを次の変換指定へ回して成功を返します |
| 数値の桁あふれ | 幅のない整数は、値が型の範囲を超えたときの動作が、C の規格で未定義です |
| 末尾の余りの見落とし | 書式の最後の変換指定の後に入力が残っていても、成功を返します |

#### 使ってよい変換指定

`cplat_sscanf` と `cplat_vsscanf` で使ってよい変換指定は、次のものに限ります。

Table: 使ってよい変換指定

| 変換指定 | 条件 |
| --- | --- |
| 10 進の整数 (`%d`、`%u`) | 下の表の上限以下の幅を付けます |
| 16 進の整数 (`%x`、`%X`) | 同上 |
| `%c` | 幅を省略します (1 文字を `char` 1 個に格納します) |
| `%n` | 読んだ文字数を `int` に格納します。末尾の余りの検出に使います |
| `%%` | `%` の 1 文字と照合します |
| `*` を付けた読み飛ばし | 格納しないため、どの変換指定でも使えます |
| 変換指定ではない文字 | 区切り文字 (`-`、`:` など) との照合に使えます |

Table: 整数の変換指定の幅の上限

| 格納先の大きさ | 長さ修飾子 | 16 進 (`%x`、`%X`) | 10 進 (`%d`、`%u`) |
| --- | --- | --- | --- |
| 8 bit | `hh` | 2 | 2 |
| 16 bit | `h` | 4 | 4 |
| 32 bit | なし | 8 | 9 |
| 64 bit | `ll` | 16 | 18 |

次の変換指定は使用しません。

Table: 使わない変換指定と代わりの手段

| 使わない変換指定 | 理由 | 代わりの手段 |
| --- | --- | --- |
| `%s`、`%[`、`%S` (幅の有無によらない) | 幅がないと境界外へ書き込みます。幅があっても、配列の大きさと幅を 2 か所で管理することになり、項目の途中で切れた入力を成功として扱います | 項目分割と `cplat_strcpy` |
| 幅のない整数 (`%d`、`%hu` など) | 値が型の範囲を超えたときの動作が、C の規格で未定義です | `cplat_parse_*` |
| 浮動小数 (`%f`、`%lf`、`%e`、`%g`、`%a`) | 範囲の超過と末尾の余りを検出できません | `cplat_parse_double` |
| `long` を格納する変換指定 (`%ld`、`%lu`、`%lx`) | `long` は Linux で 64 bit、Windows で 32 bit のため、結果が変わります | `ll` 付きの変換指定、または `cplat_parse_*` |
| 上の表に上限のない整数の変換指定 (`%i`、`%o`) と長さ修飾子 (`j`、`z`、`t`) | 桁あふれを起こさない幅を定めていません | `cplat_parse_*` |
| 幅を付けた `%c` | 終端の NUL を書かない固定長の読み取りで、配列の大きさと幅を 2 か所で管理することになります | 文字列の一部を直接参照します |

> [!NOTE]
> 幅付きの整数は、どんな入力でも境界外へ書き込まず、桁あふれも起こしません。  
> `%2x` は最大 2 文字を読み、2 桁の 16 進数の最大値は 0xFF です。  
> 一方、`%x` は数字の前の空白、符号、`0x` も受け付け、末尾の余りも見ません。  
> GUID のように決まった形式だけを受け付ける必要がある場合は、長さと文字の種類を先に検査してから `cplat_sscanf` で読みます。

#### 実行時に拒否する変換指定

`cplat_sscanf` と `cplat_vsscanf` は、標準の関数を呼ぶ前に書式を先頭から調べます。  
拒否する変換指定が 1 つでもあれば、入力を読まず、どの格納先も変更せずに `EOF` を返します。  
戻り値は、必ず期待する変換数と比べてください。

Table: 実行時に拒否する変換指定

| 拒否する変換指定 | 例 | 理由 |
| --- | --- | --- |
| 幅のない `%s` | `%s`、`%ls` | 入力の長さだけ書き込み、格納先の境界を越えます |
| 幅のない `%[` | `%[^,]`、`%l[a-z]` | 同上 |
| 幅のない `%S` | `%S` | 同上 (ワイド文字列を格納する変換指定) |
| 割り当て修飾子 `m` を含む変換指定 | `%ms`、`%m[a-z]`、`%mc` | MSVC にない POSIX の拡張で、Linux と Windows の結果が変わります |

- 代入を抑止する `*` が付いた変換指定 (`%*s`、`%*[^,]`) は、格納しないため拒否しません。
- `%%` は変換指定として数えません。
- 拒否しない書式の動作と戻り値は、標準の `sscanf` と同じです。
- 判定は cplat の中で行うため、Linux と Windows で同じ結果になります。

> [!IMPORTANT]
> 実行時の拒否は、境界外への書き込みに直結する書き方だけを止める最後の手段です。  
> 使わないと定める変換指定のすべてを止めるものではありません。  
> 幅のない数値や幅付きの `%s` は、拒否されずに標準どおり動作します。  
> これらは、本節の規則と [呼び出し箇所の注記](#呼び出し箇所の注記) の検証で防ぎます。

#### 呼び出し箇所の注記

`cplat_sscanf` または `cplat_vsscanf` を呼び出す文の直前に、`安全な scanf 書式:` で始まるコメントを書き、書式が安全である理由を記載します。  
コメントは 3 行以内とし、接頭辞は最初の行に書きます。

```c
/* 安全な scanf 書式: すべての変換に幅があり、8 桁以下の 16 進数は unsigned int に収まる。文字列は格納しない。 */
n = cplat_sscanf(str, "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x", &d[0], &d[1], /* 省略 */ &d[10]);
```

- テスト コードの呼び出しにも書きます。実行時の拒否を確かめるテストでは、理由に「実行時に拒否される書式の確認」と記載します。
- 書式を引数で受け取って `cplat_vsscanf` へ渡す関数では、理由に「書式は呼び出し元が指定する」と記載し、その関数の呼び出し元にも注記を書きます。

注記のない呼び出しは、[危険な標準関数とマクロの代替](#危険な標準関数とマクロの代替) の「検証」に記載したコマンドで探します。

### 空白区切りの項目分割

空白で区切られた 1 行を項目に分ける場合は、`cplat_line_split_fields` または `cplat_line_next_field` を使用します。  
対象は、読み込み済みの 1 行 (NUL で終わる、書き換えてよい文字列) です。標準入力やファイルは、`cplat_line_buffer_read` で 1 行を読んでから分割します。

#### 項目と空白の定義

項目は、空白を含まない 1 バイト以上の並びです。  
項目を区切る空白は、次の 5 文字に固定します。

Table: 項目を区切る空白

| 文字 | 値 |
| --- | --- |
| 半角空白 | 0x20 |
| タブ (`\t`) | 0x09 |
| 垂直タブ (`\v`) | 0x0B |
| 改ページ (`\f`) | 0x0C |
| 復帰 (`\r`) | 0x0D |

- 判定はロケールの設定に依存しません。
- 0x80 以上のバイトは空白として扱いません。UTF-8 の文字の途中で分割することはありません。全角空白 (U+3000) は項目の一部です。
- 連続する空白は 1 つの区切りです。行頭と行末の空白は無視します。空の項目はありません。
- 引用符とエスケープは解釈しません。
- 改行 (LF、0x0A) を含む文字列は 1 行ではないものとして扱い、`CPLAT_ERR_MULTIPLE_LINES` で失敗させます。

> [!NOTE]
> `cplat_line_buffer_read` で読んだ行には LF が含まれないため、通常の使い方では LF による失敗は起きません。  
> 単独の CR は行末に残ることがあるため、区切りとして扱います。  
> LF を区切りに含めないのは、複数の行にまたがる文字列が渡されたときに、項目の数がたまたま合って成功する経路を閉じるためです。

#### 関数の使い分け

Table: 項目分割の関数の使い分け

| 関数 | 使う形式 | 動作 |
| --- | --- | --- |
| `cplat_line_split_fields` | 項目の個数に上限がある形式 (固定の個数、または末尾の項目を省略できる形式) | 行の全体を分け、各項目の先頭を配列に格納します。失敗時は行を書き換えません |
| `cplat_line_next_field` | 「コマンド名と残り全部」の形の入力と、末尾に任意の個数の項目が続く形式 | 項目を先頭から 1 個ずつ取り出します。取り出した後の現在位置は、残りの文字列の先頭です |

どちらの関数も、項目の直後の空白 1 文字を NUL に書き換えます。  
各項目は NUL で終わる通常の文字列になり、`cplat_strcpy`、`cplat_parse_*`、`strcmp` へそのまま渡せます。

Table: 項目分割の結果コード

| 結果コード | 意味 |
| --- | --- |
| `CPLAT_OK` | `cplat_line_split_fields` は、項目が 0 個以上、容量以下でした。`cplat_line_next_field` は、項目を 1 個取り出しました |
| `CPLAT_ERR_EOF` | `cplat_line_next_field` が、現在位置から行末までに項目を見つけませんでした。行末に達した後に続けて呼び出しても、同じ結果になります |
| `CPLAT_ERR_MULTIPLE_LINES` | 入力が LF を含みます。行と出力は変更しません |
| `CPLAT_ERR_TOO_MANY_ARGUMENTS` | `cplat_line_split_fields` で、項目が配列の容量を超えました。行と出力は変更しません |
| `CPLAT_ERR_INVALID_ARGUMENT` | 引数が NULL、または容量が 0 です |

- 項目の不足は、`cplat_line_split_fields` では判定しません。利用側が、得られた個数を期待する個数と比べます。
- `cplat_line_next_field` の項目の有無は、戻り値で判定します。必須の項目がない場合の `CPLAT_ERR_EOF` は、利用側が定めるエラーへ置き換えます。
- `CPLAT_ERR_EOF` は、行を読む `cplat_line_buffer_read` が「読む行がない」ことを表すのと同じ結果コードです。行を読むループと、行の中の項目を取り出すループを、同じ形で書けます。

#### 一時領域へ読み込んでから反映する

行の一部だけが出力へ反映された状態を作らないため、項目は一時領域へ読み込み、すべて成功した場合だけ出力へ代入します。

```c
/* 個数の決まった定義行 "server01 192.168.1.10 8080" を、名前、アドレス、ポート番号に読み込む */
typedef struct
{
    char name[32];
    char address[64];
    uint16_t port;
} sample_server;

static int parse_server_line(char *line, sample_server *server_out)
{
    char *fields[3];
    size_t field_count = 0U;
    sample_server server;

    int rc = cplat_line_split_fields(line, fields, 3U, &field_count); /* 4 個以上あれば失敗 */
    if (rc == CPLAT_OK && field_count != 3U)
    {
        rc = SAMPLE_ERR_FIELD_COUNT; /* 項目の不足。利用側が定めるエラー */
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(server.name, sizeof server.name, fields[0]); /* 収まらなければ失敗 */
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(server.address, sizeof server.address, fields[1]);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint16_range(&server.port, fields[2], 10, 1U, 65535U); /* 8080x、0、70000、-1 は失敗 */
    }
    if (rc == CPLAT_OK)
    {
        *server_out = server; /* すべて成功した場合だけ反映 */
    }
    return rc;
}
```

Table: 4 バイトの配列 2 個に 2 項目を読む場合の結果

| 入力 | 結果 |
| --- | --- |
| `abc def` | 成功 (`abc`、`def`) |
| `abcdef` | 項目が 1 個のため、利用側が項目の不足として失敗させます |
| `abcd ef` | `abcd` が 4 バイトに収まらないため、`cplat_strcpy` が `CPLAT_ERR_BUFFER_TOO_SMALL` を返します |
| `abc def ghi` | 項目が 3 個のため、`cplat_line_split_fields` が `CPLAT_ERR_TOO_MANY_ARGUMENTS` を返します |

#### 項目がなくなるまで取り出すループ

項目がなくなるまで取り出す処理は、`while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)` の形で書きます。  
ループを抜けた後の `rc` が `CPLAT_ERR_EOF` であれば行末まで読めたことを、それ以外であれば失敗を表します。

次の定義ファイルは、番号、名前、値の 3 項目の後に、1 個以上の定義名が続きます。

```text
1 entry_no_1 100 define_1
2 entry_no_2 200 define_2-1 define2-2
```

決まった 3 項目を 1 個ずつ取り出し、残りを項目がなくなるまで取り出します。

```c
#define SAMPLE_NAME_SIZE 32U /* 名前の容量 [byte] (終端 NUL を含む) */
#define SAMPLE_DEFINE_SIZE 32U /* 定義名 1 個の容量 [byte] (終端 NUL を含む) */
#define SAMPLE_DEFINE_MAX_COUNT 8U /* 定義名の個数の上限 */

typedef struct
{
    uint32_t number;
    char name[SAMPLE_NAME_SIZE];
    uint32_t value;
    char defines[SAMPLE_DEFINE_MAX_COUNT][SAMPLE_DEFINE_SIZE];
    size_t define_count;
} sample_entry;

/* 必須の項目を 1 個取り出します。項目がなければ、利用側のエラーを返します。 */
static int next_required_field(char **cursor, char **field_out)
{
    int rc = cplat_line_next_field(cursor, field_out);
    if (rc == CPLAT_ERR_EOF)
    {
        rc = SAMPLE_ERR_FIELD_COUNT; /* 必須の項目がない。利用側が定めるエラー */
    }
    return rc;
}

static int parse_entry_line(char *line, sample_entry *entry_out)
{
    char *cursor = line;
    char *field = NULL;
    sample_entry entry;

    entry.define_count = 0U;

    int rc = next_required_field(&cursor, &field);
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint32(&entry.number, field, 10);
    }
    if (rc == CPLAT_OK)
    {
        rc = next_required_field(&cursor, &field);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(entry.name, sizeof entry.name, field);
    }
    if (rc == CPLAT_OK)
    {
        rc = next_required_field(&cursor, &field);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint32(&entry.value, field, 10);
    }

    /* 残りの項目を、なくなるまで取り出します。 */
    if (rc == CPLAT_OK)
    {
        while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
        {
            if (entry.define_count >= SAMPLE_DEFINE_MAX_COUNT)
            {
                rc = SAMPLE_ERR_FIELD_COUNT; /* 定義名が多すぎる */
                break;
            }
            rc = cplat_strcpy(entry.defines[entry.define_count], sizeof entry.defines[0], field);
            if (rc != CPLAT_OK)
            {
                break;
            }
            entry.define_count++;
        }
        if (rc == CPLAT_ERR_EOF)
        {
            rc = CPLAT_OK; /* 行末まで読めた */
        }
    }
    if (rc == CPLAT_OK && entry.define_count == 0U)
    {
        rc = SAMPLE_ERR_FIELD_COUNT; /* 定義名が 1 個もない */
    }
    if (rc == CPLAT_OK)
    {
        *entry_out = entry;
    }
    return rc;
}
```

#### コマンド名と残りの文字列

項目を取り出した後の現在位置は、残りの文字列の先頭です。  
残りを 1 つの文字列として使う場合は、現在位置をそのまま使います。残りの末尾の空白は取り除かれません。

```c
/* 対話コマンド "insert 12 a == b" を、コマンド名、行番号、残りの式に分ける */
char *cursor = line.data;
char *command = NULL;
char *number_token = NULL;
uint32_t line_number = 0U;

int rc = cplat_line_next_field(&cursor, &command);      /* "insert"。空の行では CPLAT_ERR_EOF */
if (rc == CPLAT_OK)
{
    rc = cplat_line_next_field(&cursor, &number_token); /* "12"。行番号がなければ CPLAT_ERR_EOF */
}
if (rc == CPLAT_OK)
{
    rc = cplat_parse_uint32(&line_number, number_token, 10);
}
const char *expression = cursor;                        /* 残りの "a == b" */
```

### 行のコメントと空行の読み飛ばし

定義ファイルのように、コメントと空行を書ける入力を読む場合は、`cplat_line_strip_comment` でコメントを取り除き、`cplat_line_is_blank` で空行を読み飛ばします。  
コメントの開始の判定と空行の判定を、利用側で手書きしません。

#### コメントの規則

- コメントの開始文字は `#` に固定です。
- 行頭にある `#` と、空白の直後にある `#` だけが、コメントの開始です。空白は、項目分割と同じ 5 文字です。
- 項目の途中にある `#` は、コメントの開始ではありません。項目の一部です。
- 引用符とエスケープは解釈しません。引用符の中にあっても、空白の直後の `#` はコメントの開始です。

Table: コメントを取り除いた結果

| 入力の行 | 取り除いた後 | 説明 |
| --- | --- | --- |
| `# 定義ファイルの例` | 長さ 0 の行 | 行コメントです |
| (空白 2 個の後に) `# 説明` | 空白 2 個だけの行 | 行頭の空白の後の行コメントです。空行になります |
| `1 entry_no_1 100 # 説明` | `1 entry_no_1 100` と空白 1 個 | 行末コメントです。`#` の前の空白は残ります |
| `2 color#2 200` | 変更なし | 項目の途中の `#` は、項目の一部です |
| `3 entry_no_3 300# 説明` | 変更なし | `300#` の `#` は項目の途中にあるため、コメントの開始ではありません。`300#` と `説明` が項目として残り、数値変換が失敗します |
| `name "a # b" 100` | `name "a` と空白 1 個 | 引用符を解釈しないため、空白の直後の `#` から後ろを取り除きます |

> [!NOTE]
> 項目の途中の `#` をコメントとして扱わないのは、データの一部を、誤りとして検出せずに捨てる経路を作らないためです。  
> `300# 説明` のように空白を書き忘れた行は、後続の数値変換の失敗として検出されます。POSIX のシェルと同じ規則です。

> [!IMPORTANT]
> 引用符で囲んだ文字列を持つ形式 (条件式の一覧など) には、`cplat_line_strip_comment` による行末コメントの除去を使いません。  
> 引用符の中の `#` をコメントの開始として取り除いてしまうためです。

#### 呼び出しの順

1 行を読んだ後、項目に分ける前に、次の順で呼び出します。

1. `cplat_line_buffer_read` で 1 行を読みます。
2. `cplat_line_strip_comment` でコメントを取り除きます。コメントを始める `#` の 1 文字を NUL に書き換えます。`#` の前の空白は残ります。
3. `cplat_line_is_blank` が 0 以外を返す行を読み飛ばします。空行、行コメント、空白とコメントだけの行が該当します。
4. `cplat_line_split_fields` または `cplat_line_next_field` で項目に分けます。

- `cplat_line_is_blank` はコメントを判定しません。行コメントを空行として扱うには、先に `cplat_line_strip_comment` を呼び出します。
- `cplat_line_is_blank` の戻り値は、共通結果コードではなく、判定の結果 (空行であれば 1、そうでなければ 0) です。
- LF を含む行は、`cplat_line_strip_comment` が `CPLAT_ERR_MULTIPLE_LINES` で失敗させます。`cplat_line_is_blank` は、LF を含む行と NULL を空行ではないと判定するため、読み飛ばされずに後続の項目分割へ渡り、そこで失敗として検出されます。
- `cplat_line_strip_comment` は `cplat_line_buffer` の `len` を更新しません。取り除いた後の長さが必要な場合は、`strlen` で求めます。

#### 定義ファイルを読むループ

```c
cplat_line_buffer line;
int rc;

cplat_line_buffer_init(&line);
while ((rc = cplat_line_buffer_read(&line, fp, 0U, NULL)) == CPLAT_OK)
{
    sample_entry entry;

    rc = cplat_line_strip_comment(line.data);
    if (rc != CPLAT_OK)
    {
        break;
    }
    if (cplat_line_is_blank(line.data) != 0)
    {
        continue; /* 空行、行コメント、空白とコメントだけの行 */
    }
    rc = parse_entry_line(line.data, &entry); /* 項目分割と変換 */
    if (rc != CPLAT_OK)
    {
        break;
    }
    /* entry を使う処理 */
}
cplat_line_buffer_dispose(&line);
/* ループの後の rc が CPLAT_ERR_EOF であれば、ファイルの終わりまで読めています。 */
```

誤りのある行の番号は、`line.lines_read` で分かります。空行とコメントの行も数に含まれるため、ファイルの行番号と一致します。

### 引数解析の整数の値と指定の有無

コマンド ライン引数の整数の値は、`cplat/argparser/argparser.h` の登録関数に、型と用途上の範囲を書いて受け取ります。

#### 整数の値の範囲

- 整数の値に用途上の下限と上限がある場合は、範囲付きの登録関数 (`cplat_argparser_register_option_int_range` など、名前の末尾が `_range` の関数) を使用します。解析の後に、利用側で範囲を検査しません。
- `int` に収まらない値は、`int64_t` または `uint64_t` の登録関数 (`cplat_argparser_register_option_int64`、`cplat_argparser_register_positional_uint64_range` など) を使用します。文字列で受け取って、利用側で変換しません。
- 範囲の外の値は、解析の誤り `CPLAT_ERR_OUT_OF_RANGE` として通知されます。既定の説明には、登録した範囲が入ります (例: `value of '--port' must be between 1 and 65535`)。
- 範囲は、コマンド ラインに現れた値だけを検査します。解析の前に格納先へ設定した既定値は検査しません。配列の登録では、値ごとに検査します。
- 下限が上限より大きい登録は、登録の誤り `CPLAT_ERR_INVALID_ARGUMENT` になります。
- ほかのオプションの指定に応じて変わる条件のように、範囲では表せない検査は、利用側で検査し、`cplat_argparser_set_validation_error` で記録します。

```c
/* 望ましくない: 解析の後に、利用側が範囲を検査する */
(void)cplat_argparser_register_option_int(NULL, "--port", "port", "待ち受けポート番号。", 0, &port);
/* ... 解析 ... */
if (port < PORT_MIN || port > PORT_MAX)
{
    (void)fprintf(stderr, "エラー: --port には %d から %d を指定してください。\n\n", PORT_MIN, PORT_MAX);
    (void)cplat_argparser_print_usage(stderr);
    return EXIT_FAILURE;
}

/* 望ましい: 登録に範囲を書く。範囲の外の値は、解析の誤りとして通知される */
(void)cplat_argparser_register_option_int_range(NULL, "--port", "port", "待ち受けポート番号。", 0, &port, PORT_MIN,
                                                PORT_MAX);
(void)cplat_argparser_register_option_int_range(NULL, "--workers", "count", "ワーカー数。", 0, &workers, 1, INT_MAX);
```

#### 省略できる項目の指定の有無

省略できる項目がコマンド ラインで指定されたかどうかは、`cplat_argparser_is_specified` (ハンドルを渡す版は `cplat_argparser_handle_is_specified`) で判定します。  
格納先の既定値との比較では判定しません。整数の格納先には「未指定」を表す値がなく、利用者が既定値と同じ値を指定した場合と区別できないためです。

- 名前は、登録のときに渡した文字列と完全に一致するものを渡します。オプションは、短い名前 (`-c`) と長い名前 (`--count`) のどちらでも問い合わせできます。位置引数は、登録した名前を渡します。
- 登録されていない名前は `CPLAT_ERR_NOT_FOUND` で、コーディングの誤りとして扱います。
- 整数に限らず、フラグ、文字列、配列を含むすべての種類の項目に使用できます。

```c
/* 省略できる 64 bit の位置引数と、指定の有無の判定 */
int64_t service_id = 0;
int service_id_specified = 0;

(void)cplat_argparser_register_positional_int64("service_id", "サービス ID。", 0, &service_id);
/* ... 登録の誤りの確認、解析、解析の誤りの処理 ... */

if (cplat_argparser_is_specified("service_id", &service_id_specified) != CPLAT_OK)
{
    /* 名前の誤り。コーディングの誤りとして扱う */
}
if (service_id_specified != 0)
{
    /* service_id を使う処理 */
}
```

### Win32 API の UTF-8 ラッパーの適用範囲

`CreateFileU` などの `*U` ラッパーは、UTF-8 文字列と Win32 の UTF-16 API の境界を吸収するためのものです。  
したがって、`*U` を使うのは **その呼び出し箇所に UTF-8 との境界が実際に存在する場合** に限ります。

`*W` を直接呼び出してよいのは次の場合です。

- 引数が `L"CONOUT$"` のようなワイド文字列リテラルであり、UTF-8 の文字列が関与しません。
- 呼び出し前後の処理がワイド文字列のまま完結しており、`*U` を経由すると UTF-8 への往復変換が新たに発生します。
- 構造体引数に文字列メンバーが含まれない (`SERVICE_PRESHUTDOWN_INFO` など)

いずれの場合も、`*U` を使わない理由を該当箇所へコメントとして残します。

`*A` 版は使用しません。  
`*A` を使っている箇所は `*U` へ置き換えます。

> [!IMPORTANT]
> `*U` を使わない理由のコメントがないと、将来の点検で「`*U` への置換漏れ」と誤認され、不適切に変更されるおそれがあります。

> [!WARNING]
> `*A` 版はコンソールのコード ページ (日本語環境では cp932) で文字列を解釈します。  
> 非 ASCII 文字を含むパスや文字列で壊れます。

### 新設 API 群の規約

新設する cplat API は、以下の設計原則に従います。

- **セキュア消去**: `volatile` 経由で書き込みを行い、コンパイラによる最適化除去を防止します。非 `volatile` のループや素の `memset` は使用しません。
- **乱数生成**: 暗号論的乱数源のみを使用し、取得失敗時は結果コードで通知します。呼び出し側が失敗を無視して処理を続行できない設計とします。
- **エラー文字列化**: `cplat_error_message()` がドメインに基づいて処理を振り分けます。生の `errno` と Win32 エラー コードを同一の整数引数で受け取る公開 API は作成しません。
- **数値変換**: 文字列の完全消費と値の範囲検査を関数側に内包します。`endptr` に相当する引数を公開 API に露出させません。
- **書式化と行入力**: バッファー不足による切り詰めを結果コードで通知します。中途半端に切り詰められた文字列を宛先に残しません。
- **メモリ確保**: 要求サイズ 0 および乗算オーバーフローを関数側で検査し、いずれの場合も NULL を返します。呼び出し側に乗算を記述させる形式の確保 API は作成しません。

## アトミック操作

上位規範の「restrict、volatile、inline、register の利用」に対する特化事項です。  
上位規範が「別途設計します」とする atomic API は、cplat を利用するコードでは `cplat/sync/atomic.h` とします。

### volatile を同期に使わない

ロックを取らずにスレッド間、または共有メモリを介してプロセス間で読み書きする値は、`cplat/sync/atomic.h` の専用型に格納し、同ヘッダーの関数だけで読み書きします。  
`volatile` による修飾、GCC の `__atomic` / `__sync` 組み込み関数、Windows の `Interlocked` 関数を、cplat の外で直接使用しません。

Table: cplat アトミック専用型と対応する整数型および可能操作

| 専用型 | 格納する整数型 | 読み書き、交換、比較交換 | 加算、減算 |
|---|---|---|---|
| `cplat_atomic_u8` | `uint8_t` | 可 | 不可 |
| `cplat_atomic_i32`、`cplat_atomic_u32` | `int32_t`、`uint32_t` | 可 | 可 |
| `cplat_atomic_i64`、`cplat_atomic_u64` | `int64_t`、`uint64_t` | 可 | 可 |
| `cplat_atomic_ptr` | `void *` | 可 | 不可 |

専用型のメンバーを直接読み書きしません。  
初期化は `CPLAT_ATOMIC_INIT()`、`{0}`、または他のスレッドへ公開する前のゼロ初期化 (`memset` など) で行います。

ロックの下だけで読み書きする値は、専用型にも `volatile` にもせず、通常の型のままとします。  
ロックの外から 1 か所でも読み書きする値は、専用型とします。

> [!NOTE]
> 専用型を単一メンバーの構造体として定義している理由は、通常の代入や算術演算による直接アクセスをコンパイル エラーとして検出するためです。  
> `volatile` や素の整数型では、アトミックでない読み書きが混ざっても検出できません。

> [!WARNING]
> 専用型のメンバーを直接読み書きすると、データ競合となり動作は未定義です。  
> x64 では多くの場合に偶然動作するため、テストで検出できません。

### メモリ順序の選択

各関数はメモリ順序 (`cplat_memory_order`) を受け取ります。  
順序は、その値でほかのデータの受け渡しを表すかどうかで選びます。

Table: 用途別のアトミック操作メモリ順序の指定基準

| 用途 | 書き込み側 | 読み取り側 |
|---|---|---|
| 計数だけが目的のカウンター、統計、時刻の記録 | `RELAXED` | `RELAXED` |
| ロックの下での読み書き、またはロックを取る前の緩いチェック | `RELAXED` | `RELAXED` |
| 停止要求や準備完了などのフラグ。フラグの前に書いたデータを、フラグを見た側が読む | `RELEASE` | `ACQUIRE` |
| 確認と更新を 1 回で行う操作 (交換、比較交換、加算) で、前後のデータの受け渡しも担う | `ACQ_REL` | `ACQ_REL` |
| 複数の変数にまたがる全順序が必要な場合 | `SEQ_CST` | `SEQ_CST` |

迷った場合は `SEQ_CST` を指定し、根拠を確認できた箇所だけを弱い順序へ緩めます。  
`RELAXED` を指定する箇所では、順序が不要な理由をコメントに記載します。

読み取りに `RELEASE` と `ACQ_REL`、書き込みに `ACQUIRE` と `ACQ_REL` を指定した場合は、`SEQ_CST` として扱います。  
比較交換の失敗時の順序は、成功時の順序から C11 と同じ規則で導きます。

> [!NOTE]
> `RELAXED` は、値そのものの不可分性 (分割アクセスされないこと) と、最適化で読み書きが省略されないことだけを保証します。  
> x64 では、`RELAXED`、`ACQUIRE`、`RELEASE` の読み書きは通常の読み書き命令になり、違いはコンパイラの並べ替えの制限だけです。  
> `SEQ_CST` の書き込みと、交換、比較交換、加算は、ロック付きの命令になります。

### 公開ヘッダーの static inline の例外

`cplat/sync/atomic.h` の関数は、公開ヘッダーの `static inline` 関数として実装します。  
これは上位規範の「`prod/include/` の公開ヘッダーへ新しい `static inline` 関数を追加しません」を、本ヘッダーに限って解除するものです。  
`cplat/net/byteorder.h` と同じ扱いです。

> [!NOTE]
> 解除の理由は次のとおりです。
>
> - アトミック操作の本体は 1 〜 数命令程度であり、通常の関数呼び出しによるオーバーヘッドが目的に対して大きいため。
> - 実装はコンパイラの組み込み関数だけで完結し、OS API を呼ばない。モックによる差し替えが不要なため、エクスポート関数にする利点がないため。
> - 関数が ABI に現れないため、順序の引数の追加や実装の変更が、共有ライブラリの互換性に影響しないため。

### 対応プラットフォーム

GCC は `__atomic` 組み込み関数で実装します。  
MSVC は `<intrin.h>` の intrinsic で実装し、対象を x64 に限定します。  
MSVC の対象アーキテクチャーは `platform.h` で検査し、x64 以外ではコンパイル時にエラーとします。

専用型は、どの型もロック不要 (lock-free) の命令で実装します。  
専用型の大きさと配置は格納する整数型と同じであり、共有メモリ上に置いて複数のプロセスから操作できます。

### 検証 (アトミック操作)

```bash
# 同期目的の volatile の残存確認 (volatile sig_atomic_t と、cplat の実装を除く)
rg -n '\bvolatile\b' app --glob '*.{c,h,cc}' --glob '!**/results/**' \
  | grep -v 'sig_atomic_t' | grep -v 'app/cplat/prod/include/cplat/sync/atomic.h'

# 組み込み関数の直接使用の確認 (cplat/sync/atomic.h を除く)
rg -n '__atomic_|__sync_|\bInterlocked[A-Za-z0-9]*\(' app --glob '*.{c,h,cc}' --glob '!**/results/**' \
  | grep -v 'app/cplat/prod/include/cplat/sync/atomic.h'
```

残存した `volatile` は、上位規範の許容用途の表に照らして分類します。  
外部由来の配布物 (`app/lua`、`app/zlib`、`app/sqlite` など) と、テストのビルドが prod から複製したソースは対象外です。

## API 命名規約

cplat の公開 API 名およびライブラリ内共有 API 名に適用する規則を示します。  
上位規範の「命名規則」がライブラリ接頭辞と記法までを定めるのに対し、本章はカテゴリ名詞と動詞の並び順など cplat 固有の構成規則を定めます。

本規約は既存 API と新設 API の両方に適用します。  
公開関数・型とライブラリ内共有の関数・型・外部リンケージ変数を改名する場合は、宣言、実装、利用側、テスト、文書を同時に更新し、旧名を残しません。

### 基本形

公開 API は `cplat_<カテゴリ名詞>_<動詞または属性>` の順序を正とします。

```c
cplat_file_get_size(...)     /* file カテゴリの getter */
cplat_tracer_set_name(...)   /* tracer カテゴリの setter */
cplat_path_dirname(...)      /* path カテゴリの変換 */
```

ライブラリ内共有 (`include_internal/`) の関数と型は、上位規範に従い `cplat_internal_` を前置きします。  
外部リンケージ変数は `g_cplat_internal_` を前置きします。  
カテゴリ名詞と動詞の並びは公開 API と同じ規則を適用し、接頭辞だけを差し替えます。

```c
/* 公開 */
cplat_tracer_set_name(...)

/* ライブラリ内共有 (関数) */
cplat_internal_trace_resolve_timestamp(...)

/* ライブラリ内共有 (変数) */
extern int g_cplat_internal_sink_count;
```

カテゴリ名詞を持たない横断的な API (`cplat_sleep`、`cplat_parse_int64` など) に限り、動詞先行を許容します。  
元 API 名を保存する CRT ラッパー (`cplat_strcpy`、`cplat_snprintf` など) も、カテゴリ名詞と動詞の並びの対象外です。

### 生成と破棄の動詞対

ハンドルを生成・破棄する API は、`*_create` / `*_dispose` の対を正とします。  
「ハンドルを完全に破棄し二度と使えなくする」という意味の破棄動詞は `*_dispose` に統一します (例: sync カテゴリの破棄関数)。  
`*_detach`・`*_close`・`*_stop`・`*_release` は `*_destroy`/`*_dispose` と意味が異なる (実体は別途終了する、POSIX/CRT の open/close 慣用を模す、再開可能な状態停止、ロック スコープの解除) ため、統一の対象外とし現状の動詞を維持します。

破棄の関数は `void` とし、失敗を戻り値で通知しません。  
ハンドルを二重ポインターで受け取る破棄の関数は、解放を完了したときだけ `*handle` を `NULL` にし、失敗した場合は `*handle` を変更しません。  
呼び出し側は、戻った後に `*handle` が `NULL` かどうかで解放の完了を判定できます。  
呼び出し側に再試行や失敗の処理は求めず、解放できなかった資源はリークとして許容します。

プロセス ライフサイクルで常に有効な既定インスタンスを明示的に初期化する API は `*_init` とし、破棄 API を対にしません。  
`cplat_argparser_init` が該当します。

> [!NOTE]
> 既定パーサーはライブラリが所有し、初期化後はプロセス終了まで常に有効であるため、利用側による破棄を必要としない設計です。  
> `cplat_console_init` の `_dispose` は終了時の状態復元であり、インスタンス破棄ではありません。

### アンダースコア前置きの廃止

`_cplat_` 前置きのシンボルは使用しません。  
用途に応じて、上位規範の「予約識別子の回避」が定める 3 規則に従います。

> [!NOTE]
> 使用しないのは、C 標準がアンダースコアで始まる識別子をファイル スコープで予約しているためです。  
> 以前は、マクロの実体とテスト専用フックの 2 用途に限り `_cplat_` 前置きを許容していましたが、この扱いは撤回しました。

Table: アンダースコア前置き廃止後の代替命名形式と具体例

| 用途 | cplat での形式 | 例 |
|---|---|---|
| 呼び出し元情報 (`__FILE__` / `__LINE__`) を補うマクロの実体 | `_at` サフィックス | `cplat_tracer_write_at` |
| 暗黙パーサー版と明示ハンドル版の対 | 暗黙パーサー版は無修飾、明示ハンドル版は `_handle_` を挟む | `cplat_argparser_parse` と `cplat_argparser_handle_parse` |
| テスト専用フック | `_for_test` サフィックスのみ | `cplat_shutdown_invoke_for_test` |

テスト専用フックは公開ヘッダーに宣言しますが、Doxygen の公開グループには含めず `@internal` を付けます。

> [!NOTE]
> 直接の呼び出しを想定しないことは、名前ではなくドキュメント側で表現します。  
> 名前で表現しようとすると、予約識別子の形式へ寄っていくためです。

### 暗黙パーサー版 API の命名

プロセス共有のパーサーを暗黙に使う API は、`cplat_argparser_` の無修飾名とします。  
明示ハンドルを受け取る API は、`cplat_argparser_handle_` の修飾名とします。

```c
/* 暗黙パーサー版 (一般利用者向け) */
int cplat_argparser_parse(void);

/* 明示ハンドル版 (テスト・複数インスタンス向け) */
int cplat_argparser_handle_parse(cplat_argparser *parser);
```

> [!NOTE]
> 一般利用者はプロセス共有のパーサーを使うため、通常の API 名には実装上の共有方法を含めません。  
> テストや複数インスタンスの利用者は、名前の `_handle_` 修飾によって明示ハンドル版を選択します。

暗黙パーサーの初期化は `cplat_argparser_init` とします。  
明示ハンドルの生成と解放は `cplat_argparser_handle_create` / `cplat_argparser_handle_dispose` とします。

### typedef の規則 (上位規範への追記)

型名の規則は上位規範の「型の命名規則」に完全に従います。  
struct、enum、union、関数ポインターのいずれにも `_t` サフィックスを付けません。

`_t` を維持する例外は、OS / SDK が定義する型の alias に限ります。

> [!NOTE]
> 以前は enum と関数ポインターの `_t` を現状追認として許容していましたが、この扱いは撤回しました。

Table: _t サフィックスの付与を例外として認める型と理由

| 型 | 定義 | 例外とする理由 |
|---|---|---|
| `cplat_file_stat_t` | `include/cplat/crt/sys/stat.h` | POSIX の `struct stat` および MSVC の `struct _stat64` の別名 (元の型名を保持) |
| `cplat_etw_provider_ref_t` | `include/cplat/trace/etw.h` | Windows TraceLogging SDK の内部型参照の別名 (SDK 定義に準拠) |

## 引数順序規約

cplat の公開 API の引数順序は、API の性格に応じて次の 3 規則に従います。

### 変換・整形系 (CPLAT_OK 系)

入力を出力バッファーへ変換・整形する API は、CRT の `strcpy_s` 系に合わせて出力バッファーを先頭に置きます。

```c
戻り値 関数名(dest[, dest_size][, detail_out], 入力...);
```

```c
cplat_strcpy(dest, dest_size, src);
cplat_snprintf(dest, dest_size, format, ...);
cplat_parse_int64(value_out, text, base);
cplat_path_dirname(path_out, path_size, detail_out, path);
cplat_gmtime(utc_tm, timep);
cplat_stat(stat_out, detail_out, path);
```

`detail_out` を提供する場合は、出力引数と、その出力サイズがある場合は出力サイズの直後に置き、後続の入力引数より前に置きます。

> [!IMPORTANT]
> `cplat_stat` は POSIX の `stat(path, buf)` と引数順が逆です。  
> 本規約 (出力先頭) によるものであり、誤りではありません。

### ハンドル・操作系 (CPLAT_OK 系)

ハンドルまたは操作対象を先頭に置き、`*_out` の出力引数は末尾に置きます。

```c
cplat_file_get_size(file, size_out, detail_out);
cplat_path_equal(lhs, rhs, equal_out, detail_out);
cplat_elevated_process_run_with_result(arguments, exit_code_out, handled_out, result_message, result_message_size);
```

### 適用対象外 API と _fmt 系

「エラー処理と戻り値規約」の適用対象外 API は、元 API の引数順を保存し、追加の出力引数 (`detail_out` など) は末尾に付加します。

```c
cplat_fopen(path, modes, detail_out);        /* fopen(path, modes) + detail_out */
cplat_fopen_temp(prefix, modes, path_out, path_size, detail_out);
```

`_fmt` 系はパス引数を書式で組み立てる派生 API であり、基底 API からパス引数を除いた残りの引数順を維持し、末尾に `format` と可変長引数を置きます。  
`v*_fmt` は可変長引数を `va_list args` に置き換えます。

```c
cplat_open(path, flags, mode, detail_out);
cplat_open_fmt(flags, mode, detail_out, format, ...);
cplat_vopen_fmt(flags, mode, detail_out, format, args);
```

## 解消済みの逸脱

本規約および上位規範に対する既存公開 API の逸脱として整理していた項目は、すべて解消済みです。

Table: 過去の規約逸脱 API とその解消内容一覧

| API | 逸脱内容 | 解消結果 |
|---|---|---|
| `cplat_getenv` | 0 / -1 (未設定) / `ERANGE` の三値。上位規範の三値禁止に抵触 | 設定有無を `int *exists_out` へ分離し、戻り値を 0 / `EINVAL` / `ERANGE` の二値系へ変更 |
| argparser の暗黙パーサー版ラッパー (`cplat_argparser_register_*` など) | `void` 戻りで登録エラーを破棄 (明示ハンドル版と成否の可視性が相違) | 15 関数を `int` 戻りへ変更し、明示ハンドル版の結果コードを転送 |
| `cplat_pinned_prompt_write` | 引数不正時に 0 を返し、正常な 0 バイト書き込みと区別不能 | 結果コード戻り + `size_t *written_out` へ変更 |
| `cplat_etw_session_start` | ハンドル戻りと出力引数を併用し、他の生成系 (NULL 返却) と失敗通知方式が不一致 | 結果コード戻り + `cplat_etw_session **session_out` へ変更 |
| `cplat_process_options_t` | typedef struct への `_t` 別名で、上位規範の `_t` 禁止に抵触 | `cplat_process_options` へ統一。同種の `cplat_process_stdio_t` も `cplat_process_stdio` へ統一 |
| enum と関数ポインターの `_t` サフィックス (公開 18 型) | POSIX 予約名前空間への抵触および struct 命名規則との不整合 | `_t` を除去。関数ポインターはサフィックスを `_fn` へ統一。OS / SDK 由来の alias 2 型のみ例外として維持 |
| `_cplat_` 前置きの公開シンボル (34 件) | C 標準がファイル スコープで予約する識別子形式 | マクロの実体を `_at` サフィックスへ、明示ハンドル版を `_handle_` 付きへ、テスト フックを前置きなしへ変更 |
| 内部共有関数のライブラリ接頭辞漏れ (12 件) | `include_internal/` の宣言に `cplat_` がなく、リンク時に利用側と衝突しうる | 一度 `cplat_` を付与し、その後の全面改名で `cplat_internal_` に統一 |
| `static` 関数へのライブラリ接頭辞 (11 件) | 外部リンケージを持つかのように読め、公開シンボルの点検で偽陽性を生む | 接頭辞を除去 |

> [!NOTE]
> `cplat_argparser_init` は、既定インスタンスを初期化する `*_init` として本規約に適合するため、逸脱には該当しません。

### 汎用ヘルパー マクロの名前

処理環境を表す次の公開マクロは、上位規範の汎用ヘルパーの例外に従い、現行名を維持します。  
新設する同種のマクロには `CPLAT_` を前置きします。

Table: 接頭辞 CPLAT_ を付けない汎用ヘルパー マクロ

| ヘッダー | マクロ |
|---|---|
| `include/cplat/base/platform.h` と `include/cplat/crt/path.h` | `PLATFORM_WINDOWS`、`PLATFORM_LINUX`、`PLATFORM_UNKNOWN`、`PLATFORM_NAME`、`ARCH_NAME`、`PLATFORM_PATH_SIZE`、`PLATFORM_PATH_WCHAR_COUNT`、`PLATFORM_PATH_UTF8_SIZE`、`PLATFORM_LONG_PATH_WCHAR_COUNT`、`PLATFORM_LONG_PATH_UTF8_SIZE`、`PLATFORM_PATH_SEP`、`PLATFORM_PATH_SEP_CHR`、`PLATFORM_NULL_DEVICE_PATH` |
| `include/cplat/base/compiler.h` | `COMPILER_GCC`、`COMPILER_MSVC`、`COMPILER_UNKNOWN`、`COMPILER_NAME`、`COMPILER_VERSION` |

文字符号の規格が定める値 (UTF-8 のマスク、サロゲートの範囲、置換文字など) の名前付き定数は、公開ヘッダー `cplat/base/char_code.h` に定義します。  
`app/cplat` の製品コードと、`app/cplat` を利用する app は、文字符号の値を直値で書かず、この定数を使用します。

### 属性と便利マクロの使用

cplat と cplat に依存する app は、処理系ごとに書き方が変わる属性と、標準の C で書ける便利マクロに、`cplat/base/` のマクロを使います。  
ヘッダーの分担と各マクロの仕様は、[`attribute.md`](../prod/include/cplat/base/attribute.md)、[`macro.md`](../prod/include/cplat/base/macro.md)、[`compiler.md`](../prod/include/cplat/base/compiler.md) を参照してください。

- printf 形式または scanf 形式の書式を受け取る関数の宣言には、`CPLAT_PRINTF_FORMAT` または `CPLAT_SCANF_FORMAT` を付けます。書式の引数には、`CPLAT_PRINTF_FORMAT_STRING` または `CPLAT_SCANF_FORMAT_STRING` を付けます。
- 書式の引数の注釈 (`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`、testfw の `TESTFW_PRINTF_FORMAT_STRING`) は、宣言と定義の両方に付けます。MSVC の `/analyze` は、宣言と定義で注釈がそろわないと C28251 を出します。
    - 宣言に注釈がある関数を mock や stub のライブラリが定義する場合 (`MOCK_WEAK_IMPL(...)` の引数の並びや、stub の関数の定義) も、その定義に同じ注釈を付けます。
    - 書式の検査の属性 (`CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`) は、宣言だけに付けます。定義には付けません。
    - mock のクラスのメソッドの宣言 (`MOCK_METHOD` など) と、`delegate_real_*` のような委譲の関数には、注釈も属性も付けません。
- 書式の検査の属性を使う app は、cplat の Doxygen の設定の断片を取り込みます。取り込まないと、Doxygen は宣言の末尾の属性を引数の並びの一部として読み、宣言と定義を別の関数として扱います。書き方は [Doxygen の設定の断片](#doxygen-の設定の断片) に従います。
- `switch` の意図した fallthrough には `CPLAT_FALLTHROUGH;` を書きます。コメントだけで示しません。
- 処理系の属性 (`__attribute__((format(...)))`、`__attribute__((fallthrough))`、`__attribute__((noinline))` など) を直接書きません。
- 配列の要素数、トークンの文字列化と連結、メンバーの大きさには、`macro.h` のマクロを使います。
- マクロを使うファイルは、`attribute.h` または `macro.h` を直接取り込みます。`compiler.h` は、これらを取り込みません。

#### 検証

属性の直書きと fallthrough のコメントの残りを、C と C++ のソースとヘッダーから次のコマンドで探します。属性の対応を説明する文書と、検査スクリプトのテストの入力は対象にしません。結果が 0 件であることを確かめます。

```bash
git grep --recurse-submodules -nE '__attribute__\(\((format|fallthrough|noinline|always_inline|noreturn)' -- 'app/*.c' 'app/*.h' 'app/*.cc' 'app/*.cpp' 'app/*.hpp' ':!app/cplat/prod/include/cplat/base/attribute.h' ':!app/cjson' ':!app/lua' ':!app/openssl' ':!app/sqlite' ':!app/zlib'
git grep --recurse-submodules -nE '/\* *fall ?through' -- 'app/*.c' 'app/*.h' 'app/*.cc' 'app/*.cpp' 'app/*.hpp' ':!app/cjson' ':!app/lua' ':!app/openssl' ':!app/sqlite' ':!app/zlib'
```

書式の引数の注釈の付け漏れは、次のコマンドで探します。書式の引数を受け取る定義 (`delegate_real_*` の関数、`static` の関数、mock の補助関数を除く) のうち、注釈のない行を出力します。結果が 0 件であることを確かめます。

```bash
find app/cplat/prod/libsrc app/cplat/test/libsrc app/porter/prod/libsrc app/porter/test/libsrc app/struct-meta/prod/libsrc app/override-sample/prod/libsrc framework/testfw/libsrc/mock_libc framework/testfw/libsrc/test_com \( -name '*.c' -o -name '*.cc' \) -print0 | xargs -0 awk '/delegate_real_/{d=1} /^\{/{d=0} d==0 && /const char \*(format|fmt), *(\.\.\.|va_list)/ && !/FORMAT_STRING|static |expand_format/ {print FILENAME ":" FNR ": " $0}'
```

このコマンドは、書式の引数の名前が `format` または `fmt` で、直後が `...` または `va_list` の定義を対象にします。別の名前や並びの定義を追加した場合は、宣言の注釈と定義を目視でも照合します。

## 整数演算の安全性

符号混在比較、明示キャストの範囲検査または理由コメント、オーバーフローの事前検査など、整数演算の一般則は上位の [コーディング規範](../../general/docs/coding-guideline.md) の「整数演算の安全性」に従います。

cplat が **関数側で検査を内包する** 範囲は次のとおりです。

Table: 関数側で整数検査を内包する API と検査内容

| 領域 | API | 関数側の検査 |
|---|---|---|
| 外部文字列から整数への変換 | `cplat_parse_int` / `cplat_parse_int64` / `cplat_parse_uint64` / `cplat_parse_double` | 文字列の完全消費、目的型の範囲、符号なし系での先頭負号の拒否 |
| 要素数とサイズの乗算を伴う確保 | `cplat_calloc` / `cplat_realloc` / `cplat_realloc_zerofill` | 長さ 0、`count * size` の乗算オーバーフロー |
| 時間幅・時刻点の計算 | `cplat_timespan_*` / `cplat_monotonic_time_*` / `cplat_utc_time_*` / `cplat_local_time_*` | ナノ秒の正規化、桁上がり・借り、単位変換、および演算結果の表現可能範囲の超過 |

一般の加減乗算を検査する API は提供しません。  
呼び出し側は上位規範の事前検査の慣用句に従います。  
検査付きの共通 API が必要になった時点で、本節へ追加を検討します。

詳細は [数値変換](#数値変換)、[メモリ確保の代替](#メモリ確保の代替)、および [時間幅・時刻点型](#時間幅時刻点型) を参照してください。

> [!NOTE]
> 一般則を上位規範へ置き、関数を伴う部分だけを本書へ置くのは、cplat が optional であることと整合するためです。  
> 危険な標準関数の代替 (C3) とメモリ確保の代替 (C4) と同じ分担です。

## 時間幅・時刻点型

### 基本ルール

時間を扱う C/C++ コードでは、値の意味に応じて `cplat_timespan`、`cplat_monotonic_time`、`cplat_utc_time`、`cplat_local_time` を選びます。`cplat_timespan` は時間幅、`cplat_monotonic_time` は同じ OS 起動内の単調時刻、`cplat_utc_time` は Unix/POSIX epoch からの時刻点、`cplat_local_time` は UTC と年月日時分秒を保持するローカル日時です。

Table: cplat 時間型の使い分け

| 項目 | 内容 |
|---|---|
| `cplat_timespan` | 有限値、ゼロ、無期限を表します。ナノ秒を 0〜999999999 に正規化します。無期限は待機指定に限って使い、数値演算、順序比較、単位変換、時刻点への加算には使いません |
| `cplat_timespan_setting` | 設定の時間項目で、既定値の選択、時間幅、無効を区別します。時間幅 0 や特別な数値を既定値や無効の意味に使いません |
| `cplat_monotonic_time` | タイムアウトと経過時間に使用します。同じ OS 起動内の値だけを比較し、UTC や別起動の値へ置き換えません |
| `cplat_utc_time` | 外部時刻との照合や記録に使用します。負の秒値を許容し、POSIX 尺度として扱います |
| `cplat_local_time` | UTC と年月日時分秒の両表現を保持します。未計算属性は必要時に補完し、共有アクセスで補完や更新が発生する場合は呼び出し側で排他します |
| OS・CRT 境界 | `struct timespec`、`time_t`、`struct tm`、FILETIME などへは、該当する OS API の型と単位に値で変換します。異なる構造体ポインターをキャストしません |
| レイアウト | 時間幅・単調時刻・UTC 時刻は 16 バイト、ローカル日時は 40 バイトです。Linux x86-64 の native `timespec` と互換な配置は該当する型の Doxygen 契約に従います |

詳細は `prod/include/cplat/clock/timespan.h`、`monotonic_time.h`、`utc_time.h`、`local_time.h` の Doxygen コメントを参照してください。

> [!WARNING]
Windows の native 時刻型を Linux と同じメモリ配置だと仮定してはなりません。共有メモリ、ダンプ、プロセス間の保存形式には OS 固有型を使わず、仕様で定めた固定幅の形式へ各数値を明示的に変換します。

## 関数引数の const 付与と Doxygen 方向タグ

### 既存の模範例

上位「コーディング規範」の「関数引数の const 付与と Doxygen 方向タグ」にすでに沿っているヘッダー (新規実装時の参考) を示します。

- `prod/include/cplat/compress/compress.h` - データ系 `[in]` が const
- `prod/include/cplat/crypto/crypto.h` - データ系 `[in]` が const
- `prod/include/cplat/runtime/module.h` - `func_addr` が `const void *`
- `prod/include/cplat/runtime/shutdown.h` - `event` が `const cplat_shutdown_event *`
- `prod/include/cplat/sync/sync.h` の `cplat_interprocess_lock_export_descriptor` - `lock` が `const cplat_interprocess_lock *`

### 内部 lock 取得検査 (grep パターンの拡張)

上位「コーディング規範」の const 付与判定にある「内部 lock 取得検査」の grep パターンには、cplat の同期プリミティブ API を追加してください。

```bash
grep -nE '(pthread_mutex_lock|EnterCriticalSection|cplat_local_(mutex|rwlock|condvar)_)' <dir>/*.c
```

> [!IMPORTANT]
> cplat の同期プリミティブを取得対象として受け取る引数には、論理的に read-only であっても `const` を付けません。  
> `-Wcast-qual` と整合させるためです。判定の詳細は上位規範の「ポインター引数の const 付与判定」を参照してください。

## Doxygen の設定の断片

cplat のヘッダーを使う app は、`prod/Doxyfile.part.public` と `prod/Doxyfile.part.internal` (分けない場合は `prod/Doxyfile.part`) の末尾で、cplat の Doxygen の設定の断片 `Doxyfile.cplat` を取り込みます。

```text
INCLUDE_PATH           = include include_internal
@INCLUDE               = ../../cplat/prod/Doxyfile.cplat
```

断片は、次の 2 つを設定します。

- `INCLUDE_PATH` に cplat の公開ヘッダーの場所を加え、`cplat/base/platform.h` の OS のマクロを Doxygen に読ませます。取り込まないと、OS の条件で全体を囲んだソースの中身が文書に出ません。
- 書式の検査の属性を空として展開し、Doxygen が宣言と定義を同じ関数として扱えるようにします。

`INCLUDE_PATH` の書き方は、[OS の条件で分かれたソースの文書化](../../../framework/doxyfw/docs/os-conditional-sources.md) を参照してください。

## 宣言と定義の関係

### 定義を OS ごとに分ける関数の宣言

同じ関数の定義を `PLATFORM_LINUX` と `PLATFORM_WINDOWS` の条件で分ける場合は、宣言と Doxygen コメントを条件の外の 1 か所に書きます。  
説明は、どちらの OS にも当てはまる内容にします。OS によって動作が異なる場合は、同じコメントの中に OS ごとの動作を書きます。

```c
/* 望ましい */
/**
 *  @brief          サンプルの資源を開きます。
 *  @return         成功時は CPLAT_OK、それ以外はエラー結果を返します。
 */
static int open_sample(void);

#if defined(PLATFORM_LINUX)
static int open_linux_handle(void);
#elif defined(PLATFORM_WINDOWS)
static int open_windows_handle(void);
#endif /* PLATFORM_ */
```

```c
/* 望ましくない: 先に書いた Linux 用の説明だけが文書に出る */
#if defined(PLATFORM_LINUX)
/** @brief Linux でサンプルの資源を開きます。 */
static int open_sample(void);
#elif defined(PLATFORM_WINDOWS)
/** @brief Windows でサンプルの資源を開きます。 */
static int open_sample(void);
#endif /* PLATFORM_ */
```

引数の型が OS ごとに異なる関数は、宣言が別になるため、条件の中でそれぞれ宣言します。

> [!NOTE]
> 文書の生成では、2 つの OS の中身が両方とも Doxygen に渡ります。  
> 同じ宣言が 2 回現れると、Doxygen は 1 つの関数にまとめ、先に読んだ説明を採用します。
