<!--
生成元: agree-before-implement スキルを参考に作成
文書種別: アドバイザリ (advisory)
最終更新日時: 2026-12-14 19:30:28 JST
最終更新エージェント: agy / セッション ID: 19cfb050-966c-456b-98e3-b31d864d1c54
稼働 OS: Linux (WSL)
上流文書: 対話での行バッファー サイズ定数管理に関する調査依頼
下流文書: 261214-cplat-line-buffer-backlog.md (未作成・削除の場合あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を探索して読み込み (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)、261214-cplat-line-buffer-backlog.md の BL-001 を起点に新規案件として検討してください。対策元の残課題一覧を保持し、継続作業の進捗を記録してください。
-->

# 261214 cplat の行バッファー管理 アドバイザリ

## ユーザーから提示された課題

ユーザーは、一般的な C プログラムにおいて CLI の入力行バッファーや、テキストの定義ファイルを読み込む行バッファーのサイズをどのような形で定数管理すべきか、複数箇所で個別に定義するのは非効率ではないかと問題提起しました。

本課題について、リポジトリの現状調査結果とともに、共通定数で一元管理する案と、動的拡張による行読み込み API で固定長の上限を廃止する案の 2 つを整理します。どちらを採用するか (あるいは併用するか) の最終決定は、案件開始時にユーザーと合意して行います。

## 本文書の位置付けと合意状態

**最終仕様はユーザーと未合意です**。

本文書には、ユーザーの問題提起に対する AI の現状調査結果、一般的な C プログラムでの設計パターン、2 つの解決案 (共通定数による一元管理案、動的拡張による行読み込み案) の比較評価を記録しています。方式の採否、定数名や API シグネチャ、適用範囲 (cplat 公開 API のみか既存コマンド・サンプルの改修まで含むか)、安全上限値、エラー時の契約は、案件開始時にユーザーと合意してください。

## 現状の調査結果

2026-12-14 に `app/cplat` の公開ヘッダー、内部ヘッダー、実装、文書、およびワークスペース内の第一者管理アプリ (`app/cplat`、`app/string-catalog-sample`、`app/struct-meta`、`app/porter` 等) を調査しました。

### cplat の既存 API と定数の現状

cplat にはパス長を受け取る領域の共通定数 (`PLATFORM_PATH_MAX`、`PLATFORM_PATH_UTF8_MAX`、`PLATFORM_LONG_PATH_MAX`、`PLATFORM_LONG_PATH_UTF8_MAX`) が [path.h](../../../prod/include/cplat/crt/path.h) に整備されていますが、テキスト行や CLI 入力行の汎用的な共通定数および動的拡張による行読み込み API は存在しません。

Table: 行入力・バッファー管理に関係する既存の cplat 公開 API と内部実装

| 領域 | 参照先 | 現状 |
| --- | --- | --- |
| ストリーム行入力 | [stdio.h](../../../prod/include/cplat/crt/stdio.h)、[stdio.c](../../../prod/libsrc/cplat/crt/stdio.c) | 固定長バッファー前提の `cplat_fgets(dest, dest_size, stream, detail_out)` のみを提供。収まらない行は `dest[0] = '\0'` として `CPLAT_ERR_BUFFER_TOO_SMALL` を返し、行の残りはストリームに留まる。`getline` 相当の動的拡張 API はない |
| 対話プロンプト | [prompt.h](../../../prod/include/cplat/prompt/prompt.h)、[pinned_prompt.h](../../../prod/include/cplat/prompt/pinned_prompt.h)、[prompt_edit.h](../../../prod/include_internal/cplat/prompt/prompt_edit.h) | 公開定数 `CPLAT_PROMPT_INPUT_BYTES_DEFAULT` (`4096U`) を定義。内部編集バッファーは初期容量 `256U` (`CPLAT_INTERNAL_PROMPT_INPUT_INITIAL_DEFAULT`) から最大容量まで `cplat_internal_prompt_edit_ensure_capacity()` で動的拡張するが、公開の `cplat_prompt_readline` / `cplat_pinned_prompt_readline` の受け取り口は固定長 `(char *buf, size_t buf_size)` |
| 動的メモリ確保と解放 | [stdlib.h](../../../prod/include/cplat/crt/stdlib.h) | `cplat_malloc`、`cplat_calloc`、`cplat_realloc`、`cplat_free` を公開済み。DLL 境界をまたいで cplat 確保領域を呼び出し側が `cplat_free()` で解放する契約 (`cplat_strdup`、`cplat_utf8_to_wpath` 等) が確立している |
| 共通結果コード | [result.h](../../../prod/include/cplat/base/result.h) | `CPLAT_OK`、`CPLAT_ERR_EOF`、`CPLAT_ERR_BUFFER_TOO_SMALL`、`CPLAT_ERR_LIMIT_EXCEEDED`、`CPLAT_ERR_OUT_OF_MEMORY`、`CPLAT_ERR_INVALID_ARGUMENT` を定義済み |
| パス長定数の先例 | [path.h](../../../prod/include/cplat/crt/path.h)、[coding-guideline.md](../../coding-guideline.md) | `#define` (符号なし整数リテラル `U` 付き) で共通定数を公開し、スタック配置可 (短いパス) とヒープ配置必須 (長いパス) の使い分けを規範化している |

### 第一者管理コードにおける行バッファー定数の分散実態

ワークスペース内の第一者コード (`app/openssl`、`app/sqlite` 等の外部 OSS を除く) を調べた結果、CLI 入力行やテキスト読み込み用の行バッファー サイズ定数が、コマンドやモジュールごとに別名・別値で個別定義されていました。

Table: 第一者管理コードにおける行バッファー サイズ定数と行読み込みの現状

| 対象ファイル | 定数名 | 値 | 用途と読み込み方法 |
| --- | --- | --- | --- |
| [trace-cli.c](../../../prod/src/cmd/trace-cli/trace-cli.c) | `TRACE_CLI_LINE_MAX` | `4096` | CLI 入力行 (`cplat_prompt_readline_fmt`) |
| [pinned-prompt.c](../../../prod/src/cmd/pinned-prompt/pinned-prompt.c) | `PINNED_PROMPT_CLI_LINE_MAX` | `1024U` | CLI 入力行 (`cplat_pinned_prompt_readline*`) |
| [string-catalog-filter-sample.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/string-catalog-filter-sample.c) | `FILTER_SAMPLE_LINE_BUFFER_SIZE` | `512U` | CLI 入力行 (`cplat_pinned_prompt_readline*`) |
| [struct_meta_sample.c](../../../../struct-meta/prod/src/cmd/struct-meta-sample/struct_meta_sample.c) | `SAMPLE_CMD_LINE_BYTES` | `256U` | CLI 入力行 (`cplat_prompt_readline*`) |
| [patch.c](../../../../struct-meta/prod/libsrc/struct_meta/patch/patch.c) | `STRUCT_META_PATCH_LINE_BYTES` | `256` | 対話パッチ入力行 (`cplat_prompt_readline_fmt`) |
| [porter-test.c](../../../../porter/prod/src/cmd/porter-test/porter-test.c) | `INPUT_BUF_SIZE` | `POTR_MAX_MESSAGE_SIZE + 2U` | CLI 入力行 (通信プロトコルの上限に連動) |
| [sample_filter_file.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_file.c) | `CPLAT_STRING_CATALOG_FILTER_LINE_WIDTH_MAX` + `READ_ROW_EXTRA_BYTES`、`READ_ROW_DISCARD_SIZE` | `1024U` + 6、`64U` | フィルター定義ファイルの行読み込み (`cplat_fgets` と超過行の読み捨てループを独自実装) |
| [bench_report.c](../../../prod/src/cmd/bench-io/bench_report.c) | `BENCH_CPUINFO_LINE_SIZE` | `256U` | `/proc/cpuinfo` の読み込み (生の `fgets` を直接呼び出し、切り詰め未検出) |
| [potr_auth.c](../../../../porter/prod/libsrc/porter/security/potr_auth.c) | `POTR_AUTH_PEM_LINE_CAP` | `128U` | PEM テキスト行の読み込み (ドメイン固有フォーマット) |
| [service_linux.c](../../../prod/libsrc/cplat/service/service_linux.c) | `SYSTEMCTL_VERSION_LINE_SIZE` | `128U` | コマンド出力 1 行目の取得 |
| [console.c](../../../prod/libsrc/cplat/console/console.c) | `CONSOLE_DIAG_LINE_BYTES` | `1024U` | 診断出力 1 行分の組み立て |

現状から、次の 3 つの課題が読み取れます。

1. **汎用的な CLI 行バッファー定数の分散**: 同じ対話 CLI の入力行であっても `256` / `512` / `1024` / `4096` とファイルごとに個別の定数が乱立しており、既存の公開定数 `CPLAT_PROMPT_INPUT_BYTES_DEFAULT` (`4096U`) も各コマンド側で再利用されていません。
2. **定義ファイル読み込みにおける超過行処理の重複と漏れ**: [sample_filter_file.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_file.c) では、`cplat_fgets` の容量不足 (`CPLAT_ERR_BUFFER_TOO_SMALL`) を受けて行末まで読み捨てるループを独自に実装しています。一方で [bench_report.c](../../../prod/src/cmd/bench-io/bench_report.c) のように生の `fgets` を直接呼び出して切り詰めを検出していない箇所もあります。
3. **仕様上の上限と作業バッファー上限の混在**: `CPLAT_STRING_CATALOG_FILTER_LINE_WIDTH_MAX` (16 bit オフセット制約に基づく仕様上限) や `POTR_MAX_MESSAGE_SIZE` (通信プロトコル制約) のようなドメイン固有上限と、単なる CLI・テキスト読み込み用の作業バッファー サイズを区別して整理する必要があります。

### 一般的な C プログラムにおける慣例と標準定数の制約

世の中の C プログラムでは、標準マクロをそのまま行バッファー上限に流用せず、用途と移植性を踏まえて次のとおり扱います。

- **POSIX `LINE_MAX` (`<limits.h>`)**: POSIX では最低 2048 とされますが、Windows/MSVC には存在しないため、Linux/GCC と Windows/MSVC の双方を対象とする cplat では標準定数として前提にできません。
- **`BUFSIZ` (`<stdio.h>`)**: ストリーム I/O の内部バッファー単位であり、処理系によって 512 や 8192 など差が大きく、行の最大長という仕様契約には適しません。
- **`PATH_MAX`**: パス長専用であり、テキスト行バッファーへの流用は意味が混ざるため避けます。
- **定数定義の書き方**: C17 以前および MSVC では `static const size_t` が整数定数式にならず固定長配列の要素数 (`char line[N];`) に使えません。そのため、C のヘッダーでは `#define NAME 4096U` (cplat の既存慣例) または `enum { NAME = 4096 };` (`int` 範囲内で整数定数式・デバッガ視認性あり) が広く用いられます。
- **大規模 C プロジェクトの動向**: Git (`strbuf_getline`)、GNU coreutils (`getline` / `readlinebuffer`)、OpenSSH (`sshbuf`)、curl、Redis などでは、呼び出し側に固定長行バッファーを持たせず、動的拡張する共通の行読み込み関数へサイズ管理 (初期容量と DoS/OOM 防止の安全上限) を閉じ込める方式が主流です。

## 2 つの解決案の比較

以下では、**案 1 (共通定数による一元管理)** と **案 2 (動的拡張による共通行読み込み API)** の双方を整理します。最終決定 (いずれかの採用、または用途別の併用) は案件開始時にユーザーと合意します。

### 案 1 共通定数による一元管理 (固定長バッファー前提)

呼び出し側がスタック上 (または固定領域) に `char line[...]` を確保する現行のスタイルを維持しつつ、バラバラに定義されているサイズ定数を cplat の共通ヘッダーへ集約する案です。

#### 設計イメージ

- **定数の集約先候補**:
    - ストリーム行入力向けの定数は [stdio.h](../../../prod/include/cplat/crt/stdio.h) (または専用の共通定数ヘッダー) に定義します。
    - 対話 CLI の入力行については、既存の `CPLAT_PROMPT_INPUT_BYTES_DEFAULT` (`4096U`、[prompt.h](../../../prod/include/cplat/prompt/prompt.h)) を共通基準として利用側に案内するか、テキスト行共通定数と値をそろえて整理します。
- **用途別の定数構成 (案)**:
    - 単一共通定数とする案: 例 `CPLAT_TEXT_LINE_MAX` (または `CPLAT_LINE_BUF_SIZE`) を 1 つ定義 (例: `4096U`)。
    - 用途別に並べる案: 仕様上の前提が異なる場合は、同じヘッダー内に `CPLAT_CLI_LINE_MAX` と `CPLAT_TEXT_LINE_MAX` のように役割を明示して定義します。
- **超過行の読み捨て補助 (オプション)**:
    - `cplat_fgets` は `CPLAT_ERR_BUFFER_TOO_SMALL` を返した際に行の残りをストリームに残す仕様です。固定長運用を徹底する場合、超過した行の残りを安全に読み捨てる補助関数 (例: `cplat_fgets_discard_line()` 相当、または超過時に行末まで読み捨てるフラグ/別関数) を併設すると、[sample_filter_file.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_file.c) のような読み捨てループの重複も解消できます。

```c
/* 案 1 の利用イメージ (仮名) */
#include <cplat/crt/stdio.h>

char line[CPLAT_TEXT_LINE_MAX];
cplat_error err;
int rc;

while ((rc = cplat_fgets(line, sizeof(line), fp, &err)) == CPLAT_OK)
{
    /* 1 行を解析する */
}
if (rc == CPLAT_ERR_BUFFER_TOO_SMALL)
{
    /* 長すぎる行としてエラー報告 (必要に応じて行末まで読み捨て) */
}
```

#### 利点と制約

- **利点**:
    - ヒープ確保や解放処理が不要で、既存の `cplat_fgets`、`cplat_prompt_readline`、`cplat_pinned_prompt_readline` のインターフェイスとそのまま組み合わせられます。
    - cplat 本体への追加実装が最小限で済み、`PLATFORM_PATH_UTF8_MAX` 等の既存慣例とも一貫します。
- **制約**:
    - 定数を超える長い定義行やコマンド行は受け入れられずエラーとなります。
    - 1 つの定数へ一律に統合すると、256 バイトで十分な場面でスタック消費が増えたり、逆に長い設定行 (長いパスや複数パラメーターを含む定義行) で不足したりするトレードオフが残ります。
    - `CPLAT_STRING_CATALOG_FILTER_LINE_WIDTH_MAX` や `POTR_MAX_MESSAGE_SIZE` のように仕様・プロトコル固有の理由がある定数は、汎用定数へ無理に統合せずドメイン側に残す線引きが必要です。

### 案 2 動的拡張による行読み込み API の共通化

固定長の行バッファーを各所に置くこと自体をやめ、cplat 側に行を動的拡張しながら読み込む共通 API を提供する案です。行バッファーのサイズ定数 (初期容量・拡張単位・安全上限) は cplat 内部および既定値定数 1 箇所へ閉じ込めます。

#### 設計イメージ

- **サイズ管理の閉じ込め**:
    - **初期容量 / 拡張単位** (例: `256U` または `1024U`): 実装内部の定数とし、呼び出し側は意識しません (`prompt_edit.h` の `CPLAT_INTERNAL_PROMPT_INPUT_INITIAL_DEFAULT` と同じ設計思想)。
    - **安全上限 (ガードレール)** (例: 既定 `64 KiB` または `1 MiB` 等): 改行のない巨大ファイル等によるメモリ枯渇 (OOM / DoS) を防ぐ上限を設けます。呼び出し側が `max_bytes` 引数で用途別の上限を指定でき、`0` のときは既定上限を適用する設計が考えられます。
- **API 形態の 2 バリエーション**:
    - **再利用型 (POSIX `getline` 相当または `cplat_line_buffer` 構造体)**: ループ内で 1 つの動的バッファーを使い回し、最後に 1 回だけ `cplat_free()` (または `cplat_line_buffer_dispose()`) で解放します。行ごとの `malloc`/`free` を避けられます。
    - **単発返却型 (`cplat_read_line(stream, max_bytes, &line_out, &len_out, &detail_out)`)**: 1 行ごとに確保した NUL 終端文字列を返し、呼び出し側が `cplat_free(line_out)` で解放します。
- **cplat 規約との整合**:
    - 確保・再確保は `cplat_realloc()`、解放は `cplat_free()` とすることで、Windows の DLL / CRT 境界をまたいでも安全に解放できます。
    - 戻り値は共通結果コード (`CPLAT_OK`、EOF 時は `CPLAT_ERR_EOF`、安全上限超過時は `CPLAT_ERR_LIMIT_EXCEEDED`、メモリ不足時は `CPLAT_ERR_OUT_OF_MEMORY`) とし、OS 詳細は `cplat_error *detail_out` で伝達します。
    - 末尾改行 (LF / CR / CRLF) の除去方針は `cplat_fgets` とそろえるか、長さ `len_out` の返却と合わせて行中 NUL バイトの検出を可能にするかを設計時に決めます。

```c
/* 案 2 の利用イメージ (再利用型の仮案) */
#include <cplat/crt/stdio.h>
#include <cplat/crt/stdlib.h>

char *line = NULL;
size_t cap = 0U;
size_t len = 0U;
cplat_error err;
int rc;

while ((rc = cplat_getline(&line, &cap, &len, fp, CPLAT_LINE_MAX_DEFAULT, &err)) == CPLAT_OK)
{
    /* 任意の長さの 1 行 (安全上限まで) を解析する。呼び出し側にサイズ定数は不要 */
}
cplat_free(line);
```

#### 利点と制約

- **利点**:
    - 呼び出し側のファイルから行バッファーのサイズ定数そのものが不要になり、複数箇所での定義重複が構造的に消滅します。
    - 長い設定行・長いパスを含む定義行でも切り詰めや断片の誤読が起きず、[261214-cplat-scan-fields-advisory.md](261214-cplat-scan-fields-advisory.md) で課題となっている「分割された長い行」の問題も上流から根本解消できます。
    - 長さ (`len_out`) を返せる設計にすれば、行途中の NUL バイト検出も容易になります。
- **制約**:
    - ヒープ確保を伴うため、エラー経路を含めた `cplat_free()` の解放責務が増えます (組み込み・シグナル ハンドラー・ヒープ確保禁止の経路には不向き)。
    - 現行の `cplat_prompt_readline` / `cplat_pinned_prompt_readline` は固定長 `(char *buf, size_t buf_size)` を取る API であるため、対話 CLI 側まで動的拡張へ統一する場合はプロンプト API の拡張またはラッパー検討が別途必要になります。
    - 案 1 に比べ、新規公開 API の仕様策定、機能仕様・`api-cheatsheet.md`・`mock_cplat`・エクスポート テスト・単体テストの追加コストが大きくなります。

### 両案の比較評価と併用の選択肢

Table: 案 1 (共通定数一元管理) と案 2 (動的拡張 API) の相対評価

| 評価項目 | 案 1 共通定数一元管理 | 案 2 動的拡張 API | 併用 (テキストは案 2、固定長用途は案 1) |
| --- | --- | --- | --- |
| 複数箇所での定数重複の解消 | ○ (共通定数 1 箇所へ集約) | ◎ (呼び出し側から定数自体を排除) | ◎ (用途ごとに重複なく集約) |
| 長大行への耐性 | △ (上限超過はエラー) | ◎ (安全上限まで自動拡張) | ○ (定義ファイルは任意長対応) |
| 切り詰め・断片誤読の防止 | △ (超過行の読み捨て処理が必要) | ◎ (API 内で完結) | ○ (用途別に安全化) |
| ヒープ確保不要性・スタック完結 | ◎ (不要) | × (動的確保・解放が必要) | ○ (固定長用途は不要) |
| 既存 `cplat_fgets` / `prompt` との親和性 | ◎ (そのまま併用可能) | △ (`prompt` 固定長口とは要調整) | ◎ (既存 API を活かせる) |
| 実装・文書・テストのコスト | ◎ (小) | △ (中〜大: 公開 API 追加に伴う同期が必要) | △ (中〜大) |

※ ◎ は特に適する、○ は対応しやすい、△ は制約や追加対策がある、× は方式単体では満たせないことを表します。

なお、**案 1 と案 2 は排他ではなく併用も可能** です。たとえば、テキスト定義ファイルや汎用ストリーム読み込みには案 2 の動的拡張 API を提供し、対話 CLI やヒープ確保を避けたい軽量用途には案 1 の共通定数 (`CPLAT_PROMPT_INPUT_BYTES_DEFAULT` 等の整理を含む) を使う構成も選択肢になります。どの方式を選ぶかは案件開始時に決定します。

## 関連する既存課題とのつながり

同日に整理された [261214-cplat-scan-fields-advisory.md](261214-cplat-scan-fields-advisory.md) および [261214-cplat-scan-fields-backlog.md](261214-cplat-scan-fields-backlog.md) は、空白区切りの定義行から各変数へ安全に項目を解析する課題を扱っています。同アドバイザリでも、前段の行読み取りで `cplat_fgets` が容量不足を返した場合の断片誤読防止や行中 NUL 検出が論点として挙げられており、本課題はその上流 (行バッファーの管理と 1 行の安全な取得) を担う位置付けです。

## 案件開始時に決める事項と検証観点

本課題を正式な案件として `agree-before-implement` スキルで開始する際、次の事項を Q&A で合意します。

1. **方式の選択**: 案 1 (共通定数一元管理)、案 2 (動的拡張 API)、または両案の併用のいずれを採用するか。
2. **対象範囲**: cplat の公開ヘッダー・API 整備までとするか、既存の第一者コマンド・サンプル (`trace-cli`、`pinned-prompt`、`bench-io`、`string-catalog-filter-sample`、`struct-meta` 等) の定数統一・生 `fgets` 置き換えまで一括実施するか。
3. **定数・上限の設計 (案 1 / 併用時)**: 定数の配置ヘッダー、定数名、定義形式 (`#define` か `enum` か)、CLI 入力行と定義ファイル行で定数を分けるか統一するか、既存の `CPLAT_PROMPT_INPUT_BYTES_DEFAULT` (`4096U`) との関係、およびドメイン固有上限との棲み分け基準。
4. **動的拡張 API の契約 (案 2 / 併用時)**: API 形態 (再利用型か単発返却型か)、関数名、既定の安全上限値と `max_bytes == 0` の意味、安全上限超過時にストリーム位置をどう扱うか (行末まで読み捨てるか途中停止とするか)、末尾改行 (LF / CR / CRLF) の除去有無、行中 NUL バイトの扱い (長さ返却かエラー拒否か)、および対話プロンプト API への展開要否。
5. **cplat 固有の同期対象**: 公開 API・定数の追加や変更を行う場合、[app/cplat/AGENTS.md](../../../AGENTS.md) に従い、[機能仕様](../../functional-spec/README.md)、[api-cheatsheet.md](../../api-cheatsheet.md)、`mock_cplat`、`exportTest.cc`、および単体テストを同一変更で更新する範囲。

### 検証観点の例

- 境界値: バッファー容量ちょうど・容量 - 1・容量 + 1 の行、空行、改行なしの最終行 (EOF)、LF / CRLF / 単独 CR。
- 異常系: 安全上限超過または固定長超過時の戻り値とストリーム位置 (残渣を次行として誤読しないこと)、ストリーム エラー時の `detail_out` 設定、動的拡張時のメモリ確保失敗 (`CPLAT_ERR_OUT_OF_MEMORY`) でリーク・破壊が起きないこと。
- クロスプラットフォーム: Linux/GCC と Windows/MSVC の双方で C と C++ からのインクルード・配列宣言・DLL 境界をまたぐ `cplat_free()` を検証すること。
