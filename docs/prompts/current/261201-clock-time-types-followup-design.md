<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-01 19:46:24 JST
最終更新エージェント: claude code (Fable 5.2。主セッション session_01KJc53SJRB158pcoMsVAZVz から起動したサブエージェント)
稼働 OS: Linux (WSL)
上流文書: `261201-clock-time-types-followup-overview.md` (全体管理文書)、`261201-clock-time-types-followup-discussion.md` (検討用 Markdown)、`261201-clock-time-types-followup-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
検討 ID: CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201
前提の合意版: 3
最終仕様の版: 1
承認状態: 承認済み (2026-12-02、対話で第 2 ゲートを通過)。承認の後、Q-017 の回答 (2026-12-02 07:43) を「porter の内部状態」の 2 つの表に、Q-016 の回答 (2026-12-02 12:11) を「サービス登録設定」の「テスト」の表と「作業対象」の表に反映
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261201 時計・時刻型の継続 最終仕様

## 概要

時刻と時間幅の型の移行で残った不一致を解消します。対象は次の 7 件です。

Table: 対象の一覧

| 対象 | app | 内容 |
| --- | --- | --- |
| 共通の型 | cplat | 設定の時間項目を「既定値」「時間幅」「無効」で区別する公開の型を追加します |
| サービス登録設定 | cplat | `cplat_service_install_options` の 4 つの時間項目を共通の型へ移します |
| IPC サーバー設定 | process-orchestration-sample | `pos_ipc_server_options` の `idle_timeout` と `io_timeout` を共通の型へ移します |
| 内部状態の単調時刻 | porter | ゼロ値で「未設定」を表している項目を、有効状態付きの型へ移します |
| 内部列挙子 | porter | 設定項目の列挙子 18 種類から `_MS` を除きます |
| 説明の修正 | porter、cplat | `porter_const.h` の既定値定数と `bench_timer.c` の説明を、現在の型と API に合わせます |
| 性能測定 | porter | 送出可能キャッシュと seqlock の単調時刻を 3 つの版で測り、記録します |

システム休止を伴う待機の実機確認は対象外です。

この文書の行番号は、2026-12-01 の `main` (ワークスペースのルート `d9201f97`、`app/cplat` `8a6caad2`、`app/porter` `672da04`) のものです。実装の時点で行がずれている場合は、関数名、型名、項目名で位置を特定してください。

## 共通の方針

### 振る舞いを変える範囲

- 公開の構造体 2 つ (`cplat_service_install_options`、`pos_ipc_server_options`) は破壊的に変更します。旧い項目名と「0 は既定値」の解釈は残しません。
- ゼロ初期化した構造体と `NULL` は、変更の前と同じく、すべての項目に既定値を適用します。既定値で登録した場合の出力 (systemd のユニット ファイル、Windows のサービス構成) は、変更の前と同じです。
- porter の変更は、振る舞いを変えません。例外は、値が秒 0・ナノ秒 0 の単調時刻を「設定済み」として扱えるようになる点だけです。

### テストの注意

- `mock_cplat` をリンクするテストでは、`cplat_timespan_from_milliseconds` などの cplat の関数も mock になります。gmock のマッチャー (`Truly` など) の判定の中から cplat の関数を呼ぶと、gmock が保持している排他を取り直そうとして止まります。時間幅は `EXPECT_CALL` の前に変数へ作り、マッチャーの中では構造体のメンバーを直接比べます。テストの入力の時間幅は、波かっこの初期化 (`cplat_timespan span = {1, 500000000};`) で作ります。
- テストのディレクトリにある製品ソースと同名のファイル (`serviceLinuxTest/service_linux.c` など) は、ビルドが取り込んだ複製です。編集せず、`prod/` の正本を変更します。
- `test/**/results/` と `docs/doxybook2*/` は生成物です。手作業で変更しません。
- テストは、既存のテストと同じ書き方 (Arrange、Pre-Assert、Act、Assert と、手順・確認のコメント) で書きます。[テスト方法](../../../../../framework/testfw/docs/how-to-test.md) に従います。

### ビルドの順序

- 同時に実行する `make` は 1 本だけです。`make clean` は実行しません。
- cplat の公開ヘッダーを変更した後は、`make -C app/cplat` を先に実行して `libcplat` と `mock_cplat` を作り直してから、利用側 (porter、process-orchestration-sample、service-sample) をビルドします。古いライブラリとリンクすると、定義の不一致で異常な動作になります。

### 共通の確認

各作業の単位の受入条件にある「共通の確認」は、次のすべてを指します。コマンドはワークスペースのルートで実行します。`<変更した C のファイル>` には、その単位で変更した `prod/` の `.c` と `.h` を並べます。

```bash
git clang-format --diff -- <変更した C と C++ のファイル>
python3 app/general/bin/check_c_topdown.py <変更した C のファイル>
python3 app/general/bin/check_c_doxygen_marker.py <変更した C のファイル>
python3 app/general/bin/check_c_blank_lines.py <変更した C のファイル>
find app/cplat app/porter app/process-orchestration-sample -name '*.warn' -size +0 -newer <単位の開始時に作った空ファイル> -print || true
```

- `git clang-format --diff` の出力が「変更なし」であること。差分が出た場合は `git clang-format -- <ファイル>` で整形します (作業ツリーだけを書き換え、インデックスは変更しません)。
- 3 つの検査の指摘が、その単位の開始時より増えていないこと。
- 内容のある `.warn` が新しくできていないこと。
- Markdown を変更した場合は、ファイルごとに `python3 framework/docsfw/bin/text_style_jp.py --dry-run <ファイル>` を実行し、問題がなければ `--in-place` を実行すること。
- Git の書き込み操作 (`add`、`commit`、`stash`、`rm`、`mv`) を行わないこと。

### Windows での検証

Windows の実機が必要な検証は、Windows 側の Claude Code のセッション (Remote Control) へ依頼します。依頼には、この文書のパスと対象の単位を示し、テストの結果の要約、内容のある `.warn` の有無、`git status` を報告するよう求めます。検証はテストのディレクトリを指定した `make test` にし、`app/cplat` の全体のテスト (約 2 時間) は依頼しません。

## 共通の型

### 宣言

`app/cplat/prod/include/cplat/clock/timespan.h` の `cplat_timespan` の定義 (44 行目から 48 行目) の直後に、次の 2 つの型を追加します。公開関数は追加しません。

```c
    /**
     *  @brief          設定の時間項目が、何を指定しているかを表します。
     *
     *  ゼロ初期化した値は @ref CPLAT_TIMESPAN_CONTROL_DEFAULT になります。
     *  どの値を受理するかは、この型を使う設定項目ごとに定めます。
     */
    typedef enum cplat_timespan_control
    {
        CPLAT_TIMESPAN_CONTROL_DEFAULT = 0, /**< 利用先が定める既定値を使用します。 */
        CPLAT_TIMESPAN_CONTROL_VALUE = 1,   /**< `cplat_timespan_setting.value` の時間幅を使用します。 */
        CPLAT_TIMESPAN_CONTROL_DISABLED = 2 /**< 対応する機能を無効にします。無効の意味を持つ設定項目だけが受理します。 */
    } cplat_timespan_control;

    /**
     *  @brief          設定の時間項目を、制御種別と時間幅の組で表します。
     *
     *  `control` が @ref CPLAT_TIMESPAN_CONTROL_VALUE の場合だけ `value` を使用します。
     *  ほかの制御種別では `value` を参照しません。
     *  ゼロ初期化した値は「既定値を使用」を表し、時間幅 0 の指定とは区別します。
     */
    typedef struct cplat_timespan_setting
    {
        cplat_timespan value;           /**< 時間幅です。`control` が VALUE の場合だけ使用します。 */
        cplat_timespan_control control; /**< 制御種別です。 */
        uint32_t _pad;                  /**< 8 [byte] アラインメント用の明示パディングです。値は参照しません。 */
    } cplat_timespan_setting;
```

サイズは 24 バイト、アラインメントは 8、`control` の開始位置は 16 です (Linux/GCC と Windows/MSVC の x86-64)。

> [!NOTE]
> porter の `potr_time_setting` は、継承と OS 既定値を持ち、ゼロ初期化が「時間幅を使用」になる別の型です。共通の型へは移しません。

### 受理の共通規則

この型を使う設定項目は、次の規則で検査します。違反は `CPLAT_ERR_INVALID_ARGUMENT` です。

- `control` が 0、1、2 以外の値は受理しません。
- 「無効」は、その意味を持つと定めた項目だけが受理します。
- 「値」の時間幅は、正規形の有限値 (`tv_nsec` が 0 から 999,999,999) だけを受理します。負値、無期限、非正規形は受理しません。時間幅 0 を受理するかは項目ごとに定めます。
- 「既定値」と「無効」では、`value` の内容を検査しません。

## サービス登録設定

### 構造体

`app/cplat/prod/include/cplat/service/service.h` の `cplat_service_install_options` (223 行目から 234 行目) を次の形にします。`service.h` に `#include <cplat/clock/timespan.h>` がなければ追加します。

```c
    /**
     *  @brief          サービス登録オプション。
     *
     *  cplat_service_install() へ NULL またはゼロ初期化 (`{0}`) を渡した場合、
     *  すべての項目に安全な既定値を適用します。\n
     *  時間の項目は、制御種別が @ref CPLAT_TIMESPAN_CONTROL_VALUE の場合に、
     *  正規形の有限の時間幅を指定します。負値と無期限は指定できません。
     *  OS が表せない正の端数は、OS の単位 (Linux はマイクロ秒、Windows はミリ秒) へ切り上げます。
     */
    typedef struct cplat_service_install_options
    {
        const char *run_args; /**< 起動引数 (NULL 時は "run"、"" 時は引数なし)。改行不可。 */
        cplat_timespan_setting restart_delay; /**< 自動再起動遅延 (既定 5 [s])。時間幅 0 は待機なしの再起動。無効は指定不可。 */
        cplat_timespan_setting start_limit_interval; /**< Linux: 起動回数集計期間 (既定 60 [s])。時間幅 0 と無効は指定不可。 */
        unsigned int start_limit_burst; /**< Linux: 期間内最大起動回数 (0 時は既定 5 回)。 */
        cplat_timespan_setting watchdog_timeout; /**< Linux: 生存通知の期限 (既定 30 [s])。無効は WatchdogSec= なし。時間幅 0 は指定不可。 */
        cplat_timespan_setting preshutdown_timeout; /**< Windows: PRESHUTDOWN 猶予 (既定 30 [s])。時間幅 0 と無効は指定不可。 */
        int disable_auto_restart;   /**< 0: 自動再起動あり (既定) / 非 0: 自動再起動なし。 */
        int disable_oom_protection; /**< Linux: 0: OOM 保護あり (既定) / 非 0: OOM 保護なし。 */
    } cplat_service_install_options;
```

`disable_watchdog` は削除します。メンバーの後置コメントの折り返しは `clang-format` の結果に従います。構造体にパディングの警告が出る場合は、既存の公開構造体と同じ形の明示パディングのメンバーを加えます。

### 項目ごとの規則

Table: 時間項目の受理と反映

| 項目 | 既定値 | 「値」の時間幅 0 | 「無効」 | Linux への反映 | Windows への反映 |
| --- | --- | --- | --- | --- | --- |
| `restart_delay` | 5 秒 | 受理 (待機なしで再起動) | 拒否 | `RestartSec=` | `SC_ACTION.Delay` [ms] |
| `start_limit_interval` | 60 秒 | 拒否 | 拒否 | `StartLimitIntervalSec=` | 反映しない |
| `watchdog_timeout` | 30 秒 | 拒否 | 受理 (`WatchdogSec=` 行を出力しない) | `WatchdogSec=` | 反映しない |
| `preshutdown_timeout` | 30 秒 | 拒否 | 拒否 | 反映しない | `dwPreshutdownTimeout` [ms] |

- 表の拒否と [受理の共通規則](#受理の共通規則) の検査は、その項目を反映しない OS でも行います。同じ入力は、両方の OS で同じように受理または拒否します (OS の単位の範囲の検査を除きます)。
- OS の単位の範囲の検査は、その項目を反映する OS だけで行います。Linux はマイクロ秒の符号なし 64 ビット、Windows はミリ秒の `DWORD` (4,294,967,295 以下) に収まらない場合に `CPLAT_ERR_INVALID_ARGUMENT` を返します。`disable_auto_restart` が非 0 の場合、`restart_delay` と `start_limit_interval` の範囲の検査と反映は行いません。「無効」の `watchdog_timeout` も同じです。
- Linux で `disable_auto_restart` が 0 の場合、`((start_limit_burst - 1) * restart_delay) < start_limit_interval` を、OS の単位へ変換する前の時間幅で検査します。成り立たない場合と、乗算の結果が符号付き 64 ビットの秒で表せない場合は `CPLAT_ERR_INVALID_ARGUMENT` です。
- 検査は、権限の確認より前に行います (現在の順序と同じです)。

> [!NOTE]
> Windows の `SC_ACTION.Delay` の説明は「実行までの待機時間 [ms]」だけで、0 に特別な意味や下限の記載はありません。再起動遅延 0 は、待機 0 ミリ秒として渡します。実機での振る舞いは、単体テストでは確認できません。  
> see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-sc_action

### 共通層の解決関数

`app/cplat/prod/include_internal/cplat/service/service_internal.h` に、解決後の設定の型と内部関数を追加します。実装は `app/cplat/prod/libsrc/cplat/service/service.c` に置きます。既定値の定数 (30 行目から 42 行目) は、名前と値を変えません。

```c
/** 既定値を解決し、検査を終えたサービス登録設定。 */
typedef struct cplat_internal_service_install_settings
{
    const char *run_args;                /**< 起動引数。NULL にはなりません。 */
    cplat_timespan restart_delay;        /**< 自動再起動遅延。0 以上の有限値。 */
    cplat_timespan start_limit_interval; /**< 起動回数集計期間。正の有限値。 */
    cplat_timespan watchdog_timeout;     /**< 生存通知の期限。watchdog_enabled が 1 の場合だけ有効な正の有限値。 */
    cplat_timespan preshutdown_timeout;  /**< PRESHUTDOWN 猶予。正の有限値。 */
    unsigned int start_limit_burst;      /**< 期間内最大起動回数。1 以上。 */
    int watchdog_enabled;                /**< 1: watchdog あり / 0: なし。 */
    int disable_auto_restart;            /**< 0: 自動再起動あり / 非 0: なし。 */
    int disable_oom_protection;          /**< 0: OOM 保護あり / 非 0: なし。 */
} cplat_internal_service_install_settings;

/**
 *  @brief          サービス登録オプションの既定値を解決し、時間項目を検査します。
 *  @param[in]      options       登録オプション。NULL 可 (すべて既定値)。
 *  @param[out]     settings_out  解決後の設定。NULL 不可。失敗時は変更しません。
 *  @return         成功時は @ref CPLAT_OK 、制御種別または時間幅が受理できない場合は
 *                  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
 *
 *  OS の単位の範囲の検査と、起動回数の制限の到達可能性の検査は行いません。
 */
int cplat_internal_service_resolve_install_options(const cplat_service_install_options *options,
                                                   cplat_internal_service_install_settings *settings_out);
```

既定値の時間幅は、`CPLAT_SERVICE_DEFAULT_*_SEC` と `CPLAT_SERVICE_DEFAULT_PRESHUTDOWN_TIMEOUT_MS` から、波かっこの初期化 (秒とナノ秒) で作ります。一時変数で結果を作り、すべての検査が通ってから `*settings_out` へ代入します。

### Linux の実装

`app/cplat/prod/libsrc/cplat/service/service_linux.c` の `cplat_internal_service_os_install` (300 行目から) を変更します。

1. 局所変数 `restart_delay_sec`、`start_limit_interval_sec`、`start_limit_burst`、`watchdog_sec`、`disable_auto_restart`、`disable_watchdog`、`disable_oom_protection`、`run_args` (315 行目から 321 行目と 313 行目) を、`cplat_internal_service_install_settings settings;` に置き換えます。
2. 値の解決 (329 行目から 341 行目) を、`cplat_internal_service_resolve_install_options(options, &settings)` の呼び出しに置き換えます。失敗時は、その結果コードを返します。
3. `validate_start_limit` (宣言は 77 行目、定義は 608 行目) の引数を `(unsigned int burst, cplat_timespan delay, cplat_timespan interval)` に変えます。`restarts = burst - 1` と `delay` の積を、秒部 (`restarts * delay.tv_sec`。`INT64_MAX` を超える場合は失敗) とナノ秒部 (`restarts * delay.tv_nsec` を符号なし 64 ビットで計算し、1,000,000,000 で割った商を秒部へ繰り上げる。繰り上げで `INT64_MAX` を超える場合は失敗) に分けて求め、秒部、ナノ秒部の順に `interval` と比べます。積が `interval` 以上の場合は `CPLAT_ERR_INVALID_ARGUMENT` です。Doxygen コメントも引数に合わせます。
4. 既定値どうしの `static_assert` (66 行目から 68 行目) は変更しません。
5. ファイル内の補助関数を 1 つ追加します。前方宣言と Doxygen コメントは `validate_start_limit` の前方宣言の直後に、定義は `validate_start_limit` の定義の直後に置きます。

    ```c
    /**
     *  @brief          時間幅を systemd の時間指定の文字列にします。
     *  @param[in]      span         0 以上の正規形の有限時間幅。
     *  @param[out]     buffer_out   出力先。NULL 不可。
     *  @param[in]      buffer_size  出力先の大きさ [byte]。
     *  @return         成功時は @ref CPLAT_OK 、マイクロ秒の符号なし 64 ビットで表せない場合は
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、出力先が足りない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  マイクロ秒未満の正の端数は切り上げます。秒の整数は単位なし、ミリ秒の整数は `ms`、それ以外は `us` を付けます。
     */
    static int format_systemd_timespan(cplat_timespan span, char *buffer_out, size_t buffer_size);
    ```

    - マイクロ秒の合計は `tv_sec * 1000000 + (tv_nsec + 999) / 1000` です。乗算と加算が `UINT64_MAX` を超える場合は失敗にします。
    - 合計が 1,000,000 の倍数なら `"%" PRIu64` で秒を、1,000 の倍数なら秒でなければミリ秒に `ms` を、それ以外はマイクロ秒に `us` を付けて出力します。例: 60 秒は `60`、1.5 秒は `1500ms`、1.0000005 秒は `1000001us`、0 は `0`。
    - 単位付きの書式の根拠を `see: https://www.freedesktop.org/software/systemd/man/latest/systemd.time.html` の形でコメントに残します。
6. ユニット ファイルの行 (400 行目から 410 行目) は、`format_systemd_timespan` の結果を `%s` で埋め込みます。`StartLimitIntervalSec=` と `RestartSec=` は `settings.disable_auto_restart == 0` の場合、`WatchdogSec=` は `settings.watchdog_enabled != 0` の場合だけ整形し、出力します。整形の失敗は、ファイルを書く前に結果コードを返します。この整形は、権限の確認より前 (`validate_start_limit` の呼び出しの直後) に行います。
7. `service_linux_events.c` は変更しません。

### Windows の実装

`app/cplat/prod/libsrc/cplat/service/service_windows.c` の `cplat_internal_service_os_install` (231 行目から) を変更します。

1. 局所変数 `restart_delay_sec`、`preshutdown_timeout_ms`、`disable_auto_restart`、`run_args` を、`cplat_internal_service_install_settings settings;`、`DWORD restart_delay_ms = 0;`、`DWORD preshutdown_timeout_ms = 0;` に置き換えます。
2. `display_name` の検査の後、値の解決 (249 行目から 255 行目) を `cplat_internal_service_resolve_install_options` の呼び出しに置き換えます。
3. 範囲の検査 (258 行目から 261 行目) を、ファイル内の補助関数による変換に置き換えます。前方宣言と Doxygen コメントは既存の static 関数の前方宣言の並びの末尾に、定義は呼び出し元より後ろに置きます。

    ```c
    /**
     *  @brief          時間幅を、ミリ秒の DWORD へ切り上げて変換します。
     *  @param[in]      span              0 以上の正規形の有限時間幅。
     *  @param[out]     milliseconds_out  変換結果。NULL 不可。失敗時は変更しません。
     *  @return         成功時は @ref CPLAT_OK 、DWORD で表せない場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     */
    static int timespan_to_dword_milliseconds(cplat_timespan span, DWORD *milliseconds_out);
    ```

    - ミリ秒の合計は `tv_sec * 1000 + (tv_nsec + 999999) / 1000000` を符号なし 64 ビットで計算し、`UINT32_MAX` を超える場合は失敗にします。`tv_sec` が `UINT32_MAX / 1000` を超える場合は、乗算の前に失敗にします。
    - `preshutdown_timeout` は常に変換します。`restart_delay` は `settings.disable_auto_restart == 0` の場合だけ変換します。どちらも権限の確認より前に行います。
4. 353 行目は `preshutdown_info.dwPreshutdownTimeout = preshutdown_timeout_ms;`、367 行目は `restart_action.Delay = restart_delay_ms;` にします。

### Doxygen と文書

- `service.h` の `cplat_service_install` の説明 (271 行目から 275 行目) を、次の内容に改めます。
    - 時間項目の制御種別または時間幅が受理できない場合 (未定義の制御種別、意味を持たない項目への無効、負値、無期限、非正規形、受理しない時間幅 0) は `CPLAT_ERR_INVALID_ARGUMENT`。この検査は OS によらず行う。
    - Linux で `disable_auto_restart == 0` の場合、実効の `start_limit_burst`、`restart_delay`、`start_limit_interval` に対して `((burst - 1) * restart_delay) >= start_limit_interval` が成り立つとき、または乗算の結果を表せないときは `CPLAT_ERR_INVALID_ARGUMENT`。
    - 反映する時間幅が OS の単位 (Linux はマイクロ秒の符号なし 64 ビット、Windows はミリ秒の `DWORD`) で表せない場合は `CPLAT_ERR_INVALID_ARGUMENT`。
- `app/cplat/docs/service-events.md` の 63、71、81、82 行目を、新しい項目名と規則に合わせます。63 行目は `preshutdown_timeout`、71 行目は `restart_delay` と `start_limit_interval` (時間幅のまま検査)、81 行目の Windows の列は「遅延をミリ秒へ切り上げ」にします。watchdog の無効化の記載がある場合は、`watchdog_timeout` の制御種別の「無効」に改めます (`grep -n "disable_watchdog\|watchdog_sec" app/cplat/docs/*.md` で確認します)。
- `app/cplat/docs/api-cheatsheet.md` の clock の表 (306 行目の「時間幅の生成・判定」の行の後) に、「設定の時間項目」の行 (`cplat_timespan_control` / `cplat_timespan_setting`。既定値、時間幅、無効を区別し、ゼロ初期化は既定値) を加えます。1019 行目の型の一覧は変更不要です。
- `app/cplat/docs/coding-guideline.md` の「cplat 時間型の使い分け」の表 (1209 行目の `cplat_timespan` の行の後) に、`cplat_timespan_setting` の行を加えます。内容は「設定の時間項目で、既定値の選択、時間幅、無効を区別します。時間幅 0 や特別な数値を既定値や無効の意味に使いません」です。
- `app/cplat/docs/functional-spec/service.md` の「サービスの登録と解除」の 37 行目の後に、次の 1 文を加えます。要件 ID と UUID は変更しません。「時間を指定する項目は、既定値の選択、時間幅の指定、および生存監視の無効を区別して受け付け、時間幅 0 を既定値の選択として扱いません。」
- `app/cplat/docs/functional-spec/clock.md` は変更しません (設定の表し方は clock の機能要件ではないためです)。

### テスト

Table: cplat のテストの変更

| テスト | 変更 |
| --- | --- |
| `test/src/libcplatTest/clock/timespanTest` | 既存の配置の `static_assert` (21 行目から) の並びに、`sizeof(cplat_timespan_setting) == 24U`、`alignof == 8U`、`offsetof(value) == 0U`、`offsetof(control) == 16U`、`CPLAT_TIMESPAN_CONTROL_DEFAULT == 0` を加えます。ゼロ初期化した値の `control` が `DEFAULT` であることを確認するテストを 1 つ加えます |
| `serviceLinuxTest.cc` の `install_rejects_unreachable_start_limit` (544 行目) | 549 行目から 556 行目を新しい項目で書き直します。到達不能は遅延 5 秒・上限 5 回・期間 20 秒、オーバーフローは遅延 `{INT64_MAX, 0}`・上限 `0xFFFFFFFFU`・期間 100 秒です |
| `serviceLinuxTest.cc` の `install_honors_disable_options_and_empty_run_args` (672 行目) | 680 行目を `opts.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED;` にし、書き出したユニットに `WatchdogSec=`、`Restart=`、`StartLimitIntervalSec=` が含まれないことの確認を加えます |
| `serviceLinuxTest.cc` (追加) `install_writes_time_settings_in_systemd_units` | 遅延 1.5 秒、期間 90 秒、watchdog 1.0000005 秒で登録し、`RestartSec=1500ms`、`StartLimitIntervalSec=90`、`WatchdogSec=1000001us` を確認します。mock の準備は `install_writes_start_limit_in_unit_section` (781 行目) と同じです |
| `serviceLinuxTest.cc` (追加) `install_accepts_zero_restart_delay` | 遅延を「値」の 0 にして登録し、`RestartSec=0` を確認します |
| `serviceLinuxTest.cc` (追加) `install_rejects_invalid_time_settings` | 次の各入力が `CPLAT_ERR_INVALID_ARGUMENT` になることを確認します。期間・watchdog・PRESHUTDOWN 猶予の「値」の 0、遅延・期間・PRESHUTDOWN 猶予の「無効」、遅延の負値 `{-1, 0}`、無期限 `{0, -1}`、非正規形 `{0, 1000000000}`、制御種別 `(cplat_timespan_control)3`。mock は不要です (検査は権限の確認より前です) |
| `serviceLinuxTest.cc` の既定値のテスト | `StartLimitIntervalSec=60` などの既存の期待値が変わらず合格することを確認します。テストは変更しません |
| `serviceWindowsTest.cc` の `install_validates_display_name_and_delay_overflow` (186 行目) | 192 行目を、遅延の「値」`{(UINT32_MAX / 1000) + 1, 0}` にします。コメントの `restart_delay_sec` を `restart_delay` にします |
| `serviceWindowsTest.cc` (追加) `install_rounds_up_time_settings_to_milliseconds` | 遅延 1.0005 秒、PRESHUTDOWN 猶予 2.0000001 秒で登録し、`ChangeServiceConfig2W` へ渡した `Delay` が 1001、`dwPreshutdownTimeout` が 2001 であることを確認します。mock の準備は、同じファイルの `install_continues_when_description_setting_fails` にならいます。`ChangeServiceConfig2W` は testfw の `mock_windows` に加える mock で受け、値の取り出しは `Invoke` の中で行い、マッチャーの中で cplat の関数を呼びません ([Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方)) |
| `serviceWindowsTest.cc` (追加) `timespan_to_dword_milliseconds_rounds_up` | 変換関数を注入用ファイル (`service_windows.inject.c`) 経由で呼び、切り上げと `UINT32_MAX` [ms] の境界、超過の拒否を確かめます |
| `serviceWindowsTest.cc` (追加) `install_rejects_invalid_time_settings` | Linux の同名のテストと同じ入力を確認します (両方の OS で同じ結果になることの確認です) |
| `serviceCommonTest.cc` | 変更不要です (時間項目を使っていません)。ビルドとテストが通ることを確認します |

`mock_cplat` (`test/include/mock_cplat.h` の 1496 行目と 2420 行目) と `exportTest.cc` (805 行目) は、関数のシグネチャが変わらないため変更しません。公開関数を追加しないため、mock とエクスポート表への追加もありません。

## IPC サーバー設定

### 構造体と規則

`app/process-orchestration-sample/prod/include/process_orchestration/ipc.h` の `pos_ipc_server_options` (159 行目から 176 行目) の 2 項目を `cplat_timespan_setting` にします。

```c
        cplat_timespan_setting idle_timeout; /**< 持続接続アイドル切断期限 (既定 30 [s])。 */
        cplat_timespan_setting io_timeout;   /**< 1 要求の送受信タイムアウト (既定 5 [s])。 */
```

構造体の説明の最後の 2 行 (164 行目と 165 行目) を、次の内容に改めます。「idle_timeout と io_timeout は、制御種別が `CPLAT_TIMESPAN_CONTROL_VALUE` の場合に、正規形の正の有限時間を指定します。時間幅 0、負値、無期限、および制御種別の `CPLAT_TIMESPAN_CONTROL_DISABLED` は指定できません。ゼロ初期化した項目には既定値を適用します。」先頭の「0 指定の各フィールドには既定値が適用されます。」は、「整数の項目は 0 の場合に、時間の項目はゼロ初期化の場合に、既定値を適用します。」にします。cplat の型と定数は、このヘッダーの既存の書き方に合わせてコード書式で記載します。

Table: IPC の時間項目の受理

| 入力 | 結果 |
| --- | --- |
| 「既定値」 (ゼロ初期化、`options` が `NULL`) | アイドル 30 秒、入出力 5 秒 |
| 「値」で正規形の正の有限時間 | その時間幅 |
| 「値」で時間幅 0、負値、無期限、非正規形 | `CPLAT_ERR_INVALID_ARGUMENT` |
| 「無効」、未定義の制御種別 | `CPLAT_ERR_INVALID_ARGUMENT` |

### 実装

`app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_server.c` を変更します。

1. `pos_ipc_server` の構造体に、解決後の値 `cplat_timespan idle_timeout;` と `cplat_timespan io_timeout;` を加えます (`options` のメンバーの直後)。
2. ファイル内の補助関数を追加します。前方宣言と Doxygen コメントは既存の static 関数の前方宣言の並びの末尾に、定義はトップ ダウンの順 (呼び出し元の `pos_ipc_server_create` より後ろ) に置きます。

    ```c
    /**
     *  @brief          時間の設定項目を解決し、検査します。
     *  @param[in]      setting          設定項目。NULL 不可。
     *  @param[in]      default_seconds  既定値 [s]。
     *  @param[out]     timeout_out      解決後の時間幅。NULL 不可。失敗時は変更しません。
     *  @return         成功時は CPLAT_OK、受理できない制御種別または時間幅の場合は CPLAT_ERR_INVALID_ARGUMENT を返します。
     */
    static int resolve_timeout_setting(const cplat_timespan_setting *setting, int64_t default_seconds,
                                       cplat_timespan *timeout_out);
    ```

    「既定値」は `cplat_timespan_from_seconds(default_seconds, ...)` の結果を返します。「値」は、現在の検査 (`pos_ipc_timespan_is_valid_timeout` が 0、無期限、ゼロのいずれかなら失敗) を通った時間幅を返します。それ以外の制御種別は失敗です。
3. `pos_ipc_server_create` の既定値の解決と検査 (306 行目から 334 行目) を、2 項目それぞれの `resolve_timeout_setting` の呼び出し (結果は `server->idle_timeout` と `server->io_timeout`) に置き換えます。失敗時は、現在と同じく `free(server)` の後に結果コードを返します。
4. 項目を使う 3 か所 (970、1074、1078 行目) を、`server->io_timeout` と `server->idle_timeout` にします。196 行目の説明は変更不要です。

### テストと文書

- `test/src/libprocess_orchestrationTest/ipcUnitTest/ipcUnitTest.cc` の 292、336、639 行目は、`opts.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;` と `opts.idle_timeout.value = span_ms(...);` の 2 行にします。
- `RejectsInvalidTimeoutSpans` (480 行目) の 496 行目から 505 行目は、制御種別を「値」にしたうえで、無期限のアイドル、負値の入出力を確認する形にします。続けて、「値」の時間幅 0 (アイドルと入出力のそれぞれ)、「無効」、制御種別 `(cplat_timespan_control)3` が `CPLAT_ERR_INVALID_ARGUMENT` で、`server` が `nullptr` のままであることを加えます。505 行目の `options.io_timeout = cplat_timespan_zero();` は削除します。
- ゼロ初期化の `pos_ipc_server_options` でサーバーを作れることは、既存の `pos_ipc_server_create(&ep, nullptr, ...)` と、ほかの項目だけを設定する既存のテストで確認できます。
- `docs/functional-spec/ipc.md` は、アイドル切断期限と既定値の記載が項目の型に触れていないことを確認し、触れていなければ変更しません。
- この app にほかの単体テスト (`ipcServerTest` など) が増えている場合は、`grep -rn "idle_timeout\|io_timeout" app/process-orchestration-sample --include=*.c --include=*.h --include=*.cc` で、すべての利用箇所を同じ形に直します。

## porter の内部状態

### 型と補助関数

`app/porter/prod/include_internal/porter/infra/time.h` に、次の型と static inline 関数を追加します (`#include <stdbool.h>` を加えます)。各関数には、既存のヘッダーと同じ形の Doxygen コメントを付けます。

```c
/** 設定済みかどうかを値と一緒に保持する単調時刻です。ゼロ初期化した値は未設定です。 */
typedef struct potr_internal_optional_monotonic_time
{
    cplat_monotonic_time value; /**< 単調時刻。is_set が true の場合だけ有効です。 */
    bool is_set;                /**< 設定済みか。 */
    uint8_t _pad[7];            /**< 8 [byte] アラインメント用の明示パディングです。 */
} potr_internal_optional_monotonic_time;

static inline potr_internal_optional_monotonic_time potr_internal_optional_monotonic_time_none(void);
static inline potr_internal_optional_monotonic_time potr_internal_optional_monotonic_time_some(cplat_monotonic_time value);
static inline bool potr_internal_optional_monotonic_time_is_set(const potr_internal_optional_monotonic_time *time);
static inline void potr_internal_optional_monotonic_time_set(potr_internal_optional_monotonic_time *time, cplat_monotonic_time value);
static inline void potr_internal_optional_monotonic_time_clear(potr_internal_optional_monotonic_time *time);
static inline bool potr_internal_optional_monotonic_time_get(const potr_internal_optional_monotonic_time *time, cplat_monotonic_time *value_out);
```

- `none` は、`value` が秒 0・ナノ秒 0、`is_set` が `false`、`_pad` が 0 の値を返します。`clear` は対象を `none` の値にします。
- `get` は `is_set` を返し、`true` の場合だけ `*value_out` へ値を書きます。
- `value` を直接読むのは、`is_set` が `true` であることを確かめた分岐の中だけです。
- 失敗のない操作のため、共通結果コードは使いません。

### seqlock の単調時刻

`app/porter/prod/include_internal/porter/potr_context.h` の `potr_internal_atomic_monotonic_time` (324 行目から 392 行目) の直後に、有効状態を同じ世代に持つ型を追加します。

```c
/** 設定済みかどうかを、単調増加時刻と同じ世代で保持する seqlock です。 */
typedef struct potr_internal_atomic_optional_monotonic_time
{
    cplat_atomic_u64 sequence;    /**< 奇数は書込み中、偶数は安定した値を示します。 */
    cplat_atomic_u64 seconds;     /**< tv_sec の非負 signed 64-bit 値をそのまま保持します。 */
    cplat_atomic_u64 nanoseconds; /**< tv_nsec を保持します。 */
    cplat_atomic_u64 is_set;      /**< 1: 設定済み / 0: 未設定。sequence の同じ偶数世代で値と一緒に検証します。 */
} potr_internal_atomic_optional_monotonic_time;

static inline int potr_internal_atomic_optional_monotonic_time_store(potr_internal_atomic_optional_monotonic_time *target,
                                                                     potr_internal_optional_monotonic_time value);
static inline int potr_internal_atomic_optional_monotonic_time_load(const potr_internal_atomic_optional_monotonic_time *source,
                                                                    potr_internal_optional_monotonic_time *value_out);
```

- 実装は、既存の `potr_internal_monotonic_atomic_time_store` と `potr_internal_monotonic_atomic_time_load` (332 行目から 392 行目) と同じ手順と同じメモリ順序 (`CPLAT_MEMORY_ORDER_SEQ_CST`) にし、`seconds`、`nanoseconds` と同じ位置で `is_set` を読み書きします。
- 未設定を書く場合は、`seconds` と `nanoseconds` に 0、`is_set` に 0 を書きます。設定済みの値の範囲の検査 (負の秒、正規範囲外のナノ秒は `CPLAT_ERR_OUT_OF_RANGE`) は既存と同じです。
- 読み取りで `is_set` が 0 と 1 以外の場合は、既存の不正値と同じく `CPLAT_ERR_UNKNOWN` を返します。
- 既存の `potr_internal_atomic_monotonic_time` は、`flow_limit_received_at` と `flow_last_packet_at` が引き続き使います。

### 送出可能キャッシュ

`potr_context.h` の送出可能キャッシュ (311 行目から 316 行目、794 行目から 866 行目) は、記録なしをゼロ値の期限ではなく無効の印で表します。

- 定数 `POTR_FLOW_PEER_READY_NANOSECONDS_NONE` (`UINT32_MAX`) を `potr_flow_control.h` の `POTR_FLOW_PEER_READY_CACHE_SIZE` (261 行目) の近くに追加します。
- `potr_internal_flow_peer_ready_cache_invalidate(potr_context *ctx, potr_peer_id peer_id)` を追加します。`potr_internal_flow_peer_ready_cache_store` と同じ手順で、`deadline_seconds` に 0、`deadline_peer_nanoseconds` にピア ID と `POTR_FLOW_PEER_READY_NANOSECONDS_NONE` の組を書きます。`potr_internal_flow_peer_ready_cache_load` は、ナノ秒部が正規範囲外のエントリをすでに不一致として扱うため、変更しません。
- `store` の中で正規範囲外のナノ秒を `UINT32_MAX` にしている箇所は、この定数を使います。
- `potr_internal_flow_control_peer_sync` (902 行目) は、`cache_ready` が真なら `store`、偽なら `invalidate` を呼びます。`potr_internal_flow_control_peer_untrack` (929 行目) は `invalidate` を呼びます。局所変数 `zero` (888、928 行目) は削除します。

### 移行する項目

次の項目の型を `potr_internal_optional_monotonic_time` (seqlock の 2 項目は `potr_internal_atomic_optional_monotonic_time`) にし、「ゼロ値は…」の注記を「未設定は…」に改めます。

Table: 型を変える項目

| 定義 | 項目 | 未設定の意味 |
| --- | --- | --- |
| `potr_context.h` `potr_internal_nack_dedup_entry` (202 行目) | `processed_at` | 未使用の要素 |
| `potr_context.h` `potr_internal_peer_context` (253 行目から 307 行目) | `last_recv_at`、`path_last_recv_at[]` | 未受信 |
| 同上 | `flow_request_expire_at` | 要求なし |
| 同上 | `flow_first_limit_at` | 未受理 |
| 同上 | `flow_limit_stalled_at` | 送信可能 |
| 同上 | `flow_query_next_at` | 予定なし |
| 同上 | `flow_last_data_send_at` | 未送出 |
| 同上 | `flow_stall_last_at` | 未記録 |
| 同上 | `flow_deferred_since_at` | 保留なし |
| `potr_context.h` `potr_context` (444 行目から 614 行目) | `flow_request_expire_at` (seqlock) | 要求なし |
| 同上 | `flow_first_limit_at` (seqlock) | 未受理 |
| 同上 | `flow_limit_stalled_at`、`flow_query_next_at`、`flow_last_data_send_at` | ピアの同名の項目と同じ |
| 同上 | `flow_queue_full_at` | 満杯の記録なし |
| 同上 | `next_report_at` | 予定なし |
| 同上 | `flow_monitor_periodic_next_at`、`flow_monitor_retry_next_at`、`flow_monitor_next_at` | 未設定 |
| 同上 | `flow_slow_next_check_at` | 予定なし |
| 同上 | `last_recv_at`、`path_last_recv_at[]` | 未受信 |
| 同上 | `tcp_last_ping_recv_at[]` | 接続前 (未受信)。接続の確立時と PING の受信時に設定します ([Q-017](261201-clock-time-types-followup-discussion.md#q-017-tcp-の-ping-最終受信時刻のゼロ値の判定)) |
| `protocol/receiver_report.h` `potr_internal_receiver` (27、34 行目) | `flow_request_expires_at`、`flow_limit_stalled_at` | 要求なし、停止なし |
| `potr_flow_control.c` の内部の構造体 (65 行目から 68 行目) | `next_request_at`、`last_data_at`、`last_limit_advance_at`、`last_active_at` | 予定なし (すぐ再送)、未受理、未記録、未受理 |
| `thread/thread_recv_slot.h` (59、60 行目) | `last_recv_at`、`path_last_recv_at` のポインター | 指す先の型に合わせます |

次の項目は、有効状態を別の項目で持っているため、型を変えません。値を消すためのゼロの代入が残っても、状態の判定には使いません。

Table: 型を変えない項目

| 項目 | 有効状態を持つ項目 |
| --- | --- |
| `potr_internal_receiver.retired_at` | `active` |
| `potr_internal_receiver.flow_unexclude_since_at`、`flow_unmonitored_at` | `flow_unexclude_pending`、`flow_ever_monitored` |
| `potr_internal_health_send_state` の 2 項目 | `has_last_ping_send`、`has_last_valid_data_send` |
| `flow_judge_last_at`、`tcp_close_deadline_at` | `flow_judge_has_last`、`tcp_close_deadline_active` |
| `potr_internal_tx_session.start_monotonic_time` | `start_mono_valid` |
| `flow_limit_received_at`、`flow_last_packet_at` (ピア、コンテキスト、受信者) | `flow_send_limit` の状態 (ゼロ値の判定がありません) |
| `reorder_deadline`、`started_at`、`candidate_since`、期限を表す局所変数 | ゼロ値の判定がありません |

表にない項目、引数、局所変数は、次の規則で判定します。

- 対象にするもの: 単調時刻のゼロ値を代入または返して「ない」ことを表しているもの、秒とナノ秒が両方 0 かを調べているもの、それらへ値を渡すか、それらから値を受け取る引数、戻り値、局所変数。
- 対象にしないもの: 常に実際の時刻が入るもの、別の項目が有効状態を持つもの。
- どちらか判定できない場合は、その箇所の変更を止めて、箇所と理由を報告します。推測で決めません。

### 関数の変更

Table: 引数と戻り値の型を変える関数

| 関数 | 変更 |
| --- | --- |
| `flow_send_limit_judge` (`potr_flow_control.h` の 96 行目) | `stalled_at` を `potr_internal_optional_monotonic_time *` にします。「ゼロへ戻す」は `clear`、「now を設定」は `set` です |
| `potr_internal_flow_control_note_queue_full` (`potr_flow_control.h` の 1169 行目、`potr_flow_control.c` の 1798 行目) | `now` を `potr_internal_optional_monotonic_time` にします。未設定は何もせずに戻ります |
| `potr_internal_flow_control_collect_slow_peers_locked` (`potr_flow_control.h` の 1194 行目、`potr_flow_control.c` の 1816 行目) | `next_check` を `potr_internal_optional_monotonic_time *` にします。該当がない場合は未設定を格納します |
| `thread_recv_health_check_slow_peers` (`thread/thread_recv_health.h` の 42 行目、`thread_recv_health.c` の 169 行目) | 戻り値を `potr_internal_optional_monotonic_time` にします。該当がない場合は未設定を返します |
| `potr_internal_receiver_flow_suppressed` (`protocol/receiver_report.h` の 229 行目) | `until_out` がゼロ値で「期限なし」を返している場合は `potr_internal_optional_monotonic_time *` にします。実装 (`receiver_report.c` の 522 行目から) を読んで判定します |
| `peer_is_suppressed` (`api/potr_service_send.c` の 54、237 行目) | `now_out` を `potr_internal_optional_monotonic_time *` にします。時刻を取得できない場合は未設定を格納します |
| `potr_flow_control.c` と `receiver_report.c` の static 関数 (`next_request_time`、`earlier_monotonic_time`、`later_monotonic_time`、`query_timer_due_typed`、`advance_query_timer`、`start_request`、`monotonic_keep_earliest` など) | ゼロ値を受け取るか返すものを、上の規則で判定して変えます |

- `receiver_report.c` の `monotonic_is_zero` (24、715 行目) と `thread_recv_health.c` の `monotonic_time_unset` (49、449 行目) は削除し、呼び出しを `is_set` に置き換えます。
- 宣言を変える関数は、宣言側の Doxygen コメントの「ゼロ値」の説明を「未設定」に改めます。

### 書き換えの規則

Table: 書き換えの対応

| 現在の書き方 | 移行後 |
| --- | --- |
| `x = (cplat_monotonic_time){0, 0};`、`x = zero_at;` | `potr_internal_optional_monotonic_time_clear(&x);` |
| `x = now;` (実際の時刻の代入) | `potr_internal_optional_monotonic_time_set(&x, now);` |
| `x.tv_sec != 0 \|\| x.tv_nsec != 0` | `potr_internal_optional_monotonic_time_is_set(&x)` |
| `x.tv_sec == 0 && x.tv_nsec == 0` | `!potr_internal_optional_monotonic_time_is_set(&x)` |
| `monotonic_is_zero(x)`、`monotonic_time_unset(x)` | 同上 |
| ゼロ値の判定の後で `x` を時刻として使う式 | `is_set` が真の分岐の中で `x.value` を使います |
| `potr_internal_monotonic_atomic_time_store(&ctx->flow_request_expire_at, zero)` など | `potr_internal_atomic_optional_monotonic_time_store(..., potr_internal_optional_monotonic_time_none())` |
| 同じ項目への実際の時刻の格納 | `..._store(..., potr_internal_optional_monotonic_time_some(t))` |
| 同じ項目の読み取り | `potr_internal_atomic_optional_monotonic_time_load` で局所の `potr_internal_optional_monotonic_time` へ読みます |
| `return (cplat_monotonic_time){0};` (該当なし) | `return potr_internal_optional_monotonic_time_none();` |
| 状態を表すためだけの局所変数 `zero`、`zero_at` | 削除します |

- 振る舞いは変えません。現在の式がゼロ値を数値として比べている箇所 (ゼロ値の判定をせず、ゼロ値が「どの時刻よりも前」として働いている箇所) は、未設定の場合に現在と同じ分岐へ進むよう、`is_set` の判定を明示して書きます。
- 時刻の取得に失敗したときにゼロ値を代わりに使う 3 か所 (`potr_flow_control.c` の 434 行目から 451 行目、3112 行目から 3120 行目、および `next_request_time` の 3080 行目) は、未設定で表します。`cplat_monotonic_time_now` が失敗した場合は未設定を渡し、`next_request_at` を未設定にします。周期処理は、未設定の `next_request_at` を「再送の時刻に達している」として扱います (現在の「次の周期処理で再送する」と同じ結果です)。コメントの「ゼロを使い」「ゼロのままで」は「未設定にし」に改めます。
- 構造体の全体を `memset` や `calloc` で 0 にしている箇所は、そのままで未設定になります。変更しません。
- 型を変えた構造体は、既存の明示パディングのメンバー (`_pad*`) を見直し、パディングの警告が出ないようにします。`potr_internal_optional_monotonic_time` は 24 バイト、アラインメント 8 です。

### mock とテスト

- `test/include/mock_porter.h` の 386、387、399、447 行目の `MOCK_METHOD` と、`test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_note_queue_full.cc`、`mock_potr_internal_flow_control_collect_slow_peers_locked.cc`、`mock_thread_recv_health_check_slow_peers.cc`、`test/libsrc/mock_porter/mock_potr_internal_receiver_flow_suppressed.cc`、`mock_porter.cc` を、変更後のシグネチャに合わせます (`create-mock` スキルを使います)。mock の既定の戻り値が単調時刻のゼロ値の場合は、未設定にします。
- 型を変えた項目と関数を使うテストを、補助関数を使う形に直します。対象は `test/src/libporter/` の `receiverReportTest`、`potrFlowControlTest` (3 ファイル)、`threadRecvHealthTest`、`threadRecvReportTest`、`threadRecvWindowTest` (`threadRecvWindowRejectTest.cc`)、`potrSendThreadTest`、`potrConnectThreadTest`、`potrRecvThreadTest`、`packetEmissionTest`、`potr_service_send_test` と、ビルドが通らなくなるほかのテストです。テストが時刻 0 を「未設定」の意味で代入している箇所は `clear` または未設定の初期値にし、実際の時刻として 0 ミリ秒を使っている箇所は `set` にします。期待値は変えません。
- `potrFlowControlTest.cc` に、次のテストを加えます。
    - `optional_monotonic_time_distinguishes_unset_from_zero_time`: `none` は未設定、`some({0, 0})` は設定済みで値が秒 0・ナノ秒 0、`set` と `clear` と `get` が説明どおりに働くこと。
    - `atomic_optional_monotonic_time_keeps_state_with_value`: 未設定を格納して読むと未設定、`some({0, 0})` を格納して読むと設定済み、`some({5, 7})` の後に未設定を格納して読むと未設定であること。範囲外の値の格納が `CPLAT_ERR_OUT_OF_RANGE` で、格納済みの値を変えないこと。
    - `flow_peer_ready_cache_invalidate_makes_entry_miss`: 期限を格納したエントリが `contains` で 1、`invalidate` の後は 0 であること。別のピアのエントリは変わらないこと。
- `threadRecvHealthTest.cc` に、`last_recv_at` が設定済みで値が秒 0・ナノ秒 0 の場合に、未受信としてではなく、その時刻からの経過でタイムアウトを判定するテストを 1 つ加えます。
- `docs/` の内部の説明に「ゼロ値は未受信」などの記載がある場合は改めます (`grep -rn "ゼロ値" app/porter/docs --include=*.md | grep -v "doxybook\|prompts"` で確認します)。機能仕様 (`docs/functional-spec/`) は、利用側から見た振る舞いが変わらないため変更しません。

## porter の内部列挙子

`app/porter/prod/include_internal/porter/protocol/config_schema.h` の次の 18 種類の列挙子から、末尾の `_MS` を除きます。参照している `config_schema.c` (36 行) と `config_check.c` (11 行) も同じ名前にします。改名後の名前と重なる識別子は、現在のソースにありません。

Table: 改名する列挙子

| 行 | 現在の名前 |
| --- | --- |
| 67 から 72 | `POTR_CONFIG_GFIELD_UDP_HEALTH_INTERVAL_MS`、`POTR_CONFIG_GFIELD_UDP_HEALTH_TIMEOUT_MS`、`POTR_CONFIG_GFIELD_TCP_HEALTH_INTERVAL_MS`、`POTR_CONFIG_GFIELD_TCP_HEALTH_TIMEOUT_MS`、`POTR_CONFIG_GFIELD_TCP_CLOSE_TIMEOUT_MS`、`POTR_CONFIG_GFIELD_REORDER_TIMEOUT_MS` |
| 76、77、80 | `POTR_CONFIG_GFIELD_FC_REQUEST_INTERVAL_MS`、`POTR_CONFIG_GFIELD_FC_REQUEST_LIFETIME_MS`、`POTR_CONFIG_GFIELD_FC_GRACE_MS` |
| 97、99 から 103 | `POTR_CONFIG_SFIELD_PACK_WAIT_MS`、`POTR_CONFIG_SFIELD_HEALTH_INTERVAL_MS`、`POTR_CONFIG_SFIELD_HEALTH_TIMEOUT_MS`、`POTR_CONFIG_SFIELD_RECONNECT_INTERVAL_MS`、`POTR_CONFIG_SFIELD_CONNECT_TIMEOUT_MS`、`POTR_CONFIG_SFIELD_GROUP_FAILBACK_MS` |
| 115、116、119 | `POTR_CONFIG_SFIELD_FC_REQUEST_INTERVAL_MS`、`POTR_CONFIG_SFIELD_FC_REQUEST_LIFETIME_MS`、`POTR_CONFIG_SFIELD_FC_GRACE_MS` |

列挙子の値と並びは変えません。テストのソースからの参照はありません。

## 説明の修正

### porter の既定値定数

`app/porter/prod/include/porter/porter_const.h` の 123 行目から 137 行目は、定数の名前と値を変えず、説明だけを次の内容にします。

Table: 既定値定数の説明

| 定数 | 説明 |
| --- | --- |
| `POTR_DEFAULT_PACK_WAIT_MS` | デフォルト パッキング待ち時間 [ms]。時間幅 0 は即時送信。 |
| `POTR_DEFAULT_RECONNECT_INTERVAL_MS` | 変更しません |
| `POTR_DEFAULT_CONNECT_TIMEOUT_MS` | SENDER TCP 接続タイムアウトのデフォルト [ms]。OS の既定動作は POTR_TIME_CONTROL_OS_DEFAULT で指定します。TCP 通信種別のみ有効。 |
| `POTR_DEFAULT_UDP_HEALTH_INTERVAL_MS`、`POTR_DEFAULT_UDP_HEALTH_TIMEOUT_MS`、`POTR_DEFAULT_TCP_HEALTH_INTERVAL_MS`、`POTR_DEFAULT_TCP_HEALTH_TIMEOUT_MS` | 末尾の「0 = 無効。」を「無効は POTR_TIME_CONTROL_DISABLED で指定します。」にします |
| `POTR_DEFAULT_TCP_CLOSE_TIMEOUT_MS` | TCP 通信種別に適用する close 完了待機タイムアウト [ms]。時間幅 0 は各待機を即座に打ち切ります。 |

### bench-io の経過時間の補助関数

`app/cplat/prod/src/cmd/bench-io/bench_timer.c` の `elapsed_ns()` の前方宣言の説明の最後の段落 (34 行目と 35 行目) を、「ナノ秒の分解能を保つため、単調時刻差の秒部とナノ秒部から算出します。」の 1 行にします。

## 性能測定

### 対象と版

porter の N:1 の送出可能キャッシュ (1024 slot) と、seqlock で保持する単調時刻を、3 つの版で測ります。

Table: 測定する版

| 版 | 取得の方法 | 測る時期 |
| --- | --- | --- |
| 旧版 (時刻型の移行の前) | porter は `cd5a172^`、cplat は `4fba2fb8^` を、`git archive <コミット> | tar -x -C <一時ディレクトリ>` で取り出します。作業ツリーは切り替えません | 内部状態の移行の実装の前 |
| 現在の版 | 作業の開始時点の作業ツリー (porter `672da04`、cplat は共通の型の追加の後でも可) | 同上 |
| 移行の後の版 | 内部状態の移行の検証を終えた作業ツリー | 内部状態の移行の検証の後 |

### 測定プログラム

- 置き場所はセッションの一時ディレクトリです。リポジトリには加えません。旧版の取り出し先と測定プログラムのディレクトリは分けます。
- 1 つの C のソースを、版ごとのインクルード パスでコンパイルします (`gcc -O2 -pthread`)。版による関数名と引数の違いは、版を表すマクロ (`-DBENCH_VERSION_OLD` など) で切り替える薄い関数に閉じ込め、測定のループは共通にします。
- 製品のヘッダー (`potr_context.h`) を取り込み、製品の static inline 関数をそのまま呼びます。測定用に関数を写したり、書き直したりしません。旧版の対象は、旧版の `potr_context.h` にある同じ役割の関数 (64 ビットの原子変数 1 個のキャッシュの格納と判定) です。
- リンクが必要な場合は、その版のビルド済みのライブラリを使います。旧版でライブラリが必要な場合は、取り出し先で `make` を実行します (作業ツリーの `make` と同時に実行しません)。

### 条件と評価項目

Table: 測定の条件

| 条件 | 内容 | 版 |
| --- | --- | --- |
| C1 キャッシュの一致 | 1024 slot のすべてに有効な期限を格納し、1 スレッドが全 slot の判定 (`potr_internal_flow_peer_ready_cache_contains`) を繰り返します | 3 つ |
| C2 キャッシュの格納 | 1 スレッドが全 slot の格納を繰り返します | 3 つ |
| C3 writer の競合 | 1 スレッドが格納を繰り返す間に、別の 1 スレッドが同じ slot の範囲の判定を繰り返します。読み手の 1 回あたりの時間と、不一致 (読み取り途中の更新) の割合を記録します | 3 つ |
| C4 fallback | キャッシュが不一致になる入力 (記録なしの slot、別のピア ID が入った slot) で、ロックを取る判定 (`potr_internal_flow_control_peer_state`) を 1 スレッドで繰り返します。コンテキストの準備は `potrFlowControlTest.cc` の同じ関数のテストにならいます | 3 つ |
| C5 seqlock の単調時刻の読み取り | 1 スレッドが読み取りを繰り返します。旧版はミリ秒の原子変数の読み取りです | 3 つ |
| C6 seqlock の単調時刻の競合 | 1 スレッドが格納を繰り返す間に、別の 1 スレッドが読み取りを繰り返します | 現在の版と移行の後の版 |

- 各条件は、1 回の計測で 1,000 万回の操作 (C4 は 100 万回) を行い、これを 7 回繰り返して、1 操作あたりの時間 [ns] の中央値、最小値、最大値を記録します。経過時間は `clock_gettime(CLOCK_MONOTONIC)` で測ります。最適化で操作が消えないよう、結果を積算して最後に出力します。
- 合否のしきい値は設けません。記録するのは、版ごと・条件ごとの中央値・最小値・最大値、旧版に対する比、測定環境 (CPU の型番、論理コア数、OS とカーネル、コンパイラの版とオプション、WSL であること)、各版のコミットです。
- 移行の後の版または現在の版の中央値が、旧版の 2 倍を超える条件があった場合は、この案件の残課題一覧に条件と数値を追記して報告します。合否の判定ではなく、気付きの記録です。
- 上限は、測定プログラムの作成から 3 つの版の測定の完了までで、作業時間の合計 3 時間です。C4 の旧版が、旧版のライブラリをビルドできないなどの理由で上限内に測れない場合は、その条件を「未測定」として理由を記録し、ほかの条件の結果を記録します。
- 結果は、全体管理文書の「反映と検証の記録」に表で記録します。対策元の残課題一覧の該当する課題の経緯へも、同じ内容の要約を記録します。

## 作業の単位

### 一覧と依存

Table: 作業の単位

| 単位 | 内容 | 主な対象 | 規模 | 検証する OS | 依存 |
| --- | --- | --- | --- | --- | --- |
| U1 | 共通の型の追加 | cplat の `timespan.h`、`timespanTest`、`api-cheatsheet.md`、`coding-guideline.md` | 小 | Linux と Windows | なし |
| U2 | サービス登録設定の移行 | cplat の `service.h`、`service_internal.h`、`service.c`、`service_linux.c`、`service_windows.c`、service の 3 つのテスト、`service-events.md`、`functional-spec/service.md` | 中 | Linux と Windows | U1 |
| U3 | `bench_timer.c` の説明 | cplat の `bench_timer.c` | 小 | Linux | なし |
| U4 | 性能測定 (旧版と現在の版) | セッションの一時ディレクトリ | 中 | Linux | なし (U5 より前) |
| U5 | porter の型、補助関数、seqlock、キャッシュ | porter の `infra/time.h`、`potr_context.h`、`potr_flow_control.h`、`potrFlowControlTest.cc` | 中 | Linux | U4 |
| U6 | porter の内部状態と関数の移行 | porter の内部ヘッダー、`potr_flow_control.c`、`protocol/receiver_report.c`、`thread/`、`api/potr_service_send.c`、`potr_peer_table.c`、`mock_porter`、単体テスト | 大 | Linux と Windows | U5 |
| U7 | 内部列挙子の改名 | porter の `config_schema.h`、`config_schema.c`、`config_check.c` | 小 | Linux | U6 (同じ app の `make` を重ねないため) |
| U8 | 既定値定数の説明 | porter の `porter_const.h` | 小 | Linux | U7 |
| U9 | 性能測定 (移行の後の版) と記録 | セッションの一時ディレクトリ、全体管理文書 | 小 | Linux | U6 |
| U10 | IPC サーバー設定の移行 | process-orchestration-sample の `ipc.h`、`ipc_server.c`、`ipcUnitTest.cc` | 小 | Linux と Windows | U1、並行案件の該当する単位の完了 |
| U11 | 全体の確認 | 3 つの app | 小 | Linux と Windows | すべて |

cplat の単位 (U1、U2、U3) と porter の単位 (U4 から U9) は、別のエージェントが並行して進められます。ただし、同時に実行する `make` は 1 本にします。U1 の後で porter をビルドする場合は、先に `make -C app/cplat` を済ませます。  
U6 は規模が大きく、項目ごとの判定を伴うため、難易度の高い実装を担当するエージェントへ割り当てます。

### 各単位の手順と受入条件

#### U1 共通の型の追加

- 対象ファイル: `app/cplat/prod/include/cplat/clock/timespan.h`、`app/cplat/test/src/libcplatTest/clock/timespanTest/` のテストのソース、`app/cplat/docs/api-cheatsheet.md`、`app/cplat/docs/coding-guideline.md`
- 手順:
    1. [宣言](#宣言) のとおり、2 つの型を `timespan.h` に追加します。
    2. [テスト](#テスト) の表の `timespanTest` の行を実装します。
    3. [Doxygen と文書](#doxygen-と文書) の `api-cheatsheet.md` と `coding-guideline.md` の項を反映します。
    4. `make -C app/cplat` を実行し、`libcplat` と `mock_cplat` を作り直します。
- 受入条件: `timespanTest` が Linux と Windows で合格すること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/clock/timespanTest test
    ```

#### U2 サービス登録設定の移行

- 対象ファイル: [サービス登録設定](#サービス登録設定) に記載したファイル
- 手順:
    1. `service.h` の構造体と `cplat_service_install` の説明を改めます。
    2. `service_internal.h` に型と内部関数の宣言を、`service.c` に実装を追加します。検査は [項目ごとの規則](#項目ごとの規則) と [受理の共通規則](#受理の共通規則) に従います。
    3. [Linux の実装](#linux-の実装) と [Windows の実装](#windows-の実装) を反映します。
    4. [テスト](#テスト) の表の service の行を実装します。Windows のテストは Linux でも作成し、実行は Windows 側へ依頼します。
    5. `service-events.md` と `functional-spec/service.md` を改めます。
    6. `grep -rn "restart_delay_sec\|start_limit_interval_sec\|watchdog_sec\|preshutdown_timeout_ms\|disable_watchdog" app --include=*.c --include=*.h --include=*.cc --include=*.md` を実行し、生成物 (`results/`、`doxybook2`、`obj/`、テストのディレクトリの製品ソースの複製) と `docs/prompts/` を除いて、該当が `service_linux.c` の局所変数にも残っていないことを確認します。
    7. `make -C app/cplat` の後、service-sample をビルドしてテストします (`NULL` を渡す利用側が変わらず動くことの確認です)。
- 受入条件: Linux で `serviceLinuxTest`、`serviceCommonTest`、`exportTest`、service-sample のテストが合格すること。Windows で `serviceWindowsTest`、`serviceCommonTest`、`exportTest` が合格すること。既定値のユニット ファイルの期待値を変えていないこと。`python3 app/general/bin/check_functional_spec.py` が指摘を出さないこと。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/service/serviceLinuxTest test
    make -C app/cplat/test/src/libcplatTest/service/serviceCommonTest test
    make -C app/cplat/test/src/libcplatTest/exportTest test
    make -C app/service-sample
    make -C app/service-sample test
    python3 app/general/bin/check_functional_spec.py
    ```

    Windows 側では、`serviceWindowsTest`、`serviceCommonTest`、`exportTest`、`timespanTest` のディレクトリを指定して `make test` を実行します。

#### U3 bench_timer.c の説明

- 対象ファイル: `app/cplat/prod/src/cmd/bench-io/bench_timer.c`
- 手順: [bench-io の経過時間の補助関数](#bench-io-の経過時間の補助関数) のとおり、説明を改めます。
- 受入条件: `grep -n "cplat_timespec" app/cplat/prod/src/cmd/bench-io/bench_timer.c` の該当がないこと。共通の確認を満たすこと。U1 または U2 の `make -C app/cplat` で、このファイルがコンパイルできること (単独の `make` は不要です)。

#### U4 性能測定 (旧版と現在の版)

- 対象: セッションの一時ディレクトリだけ。リポジトリは変更しません。
- 手順:
    1. [測定する版](#対象と版) の表のとおり、旧版を取り出します。
    2. [測定プログラム](#測定プログラム) を作り、現在の版で C1 から C6 を、旧版で C1 から C5 を測ります。
    3. 結果と測定環境を、全体管理文書の「反映と検証の記録」に記録します。測定プログラムのソースは、U9 で使うため、一時ディレクトリに残し、パスを全体管理文書に記録します。
- 受入条件: [測定の条件](#条件と評価項目) の表の各条件について、2 つの版の中央値・最小値・最大値、または「未測定」と理由が記録されていること。`git status --short` に、測定による変更がないこと。

#### U5 porter の型、補助関数、seqlock、キャッシュ

- 対象ファイル: `app/porter/prod/include_internal/porter/infra/time.h`、`potr_context.h`、`potr_flow_control.h`、`app/porter/test/src/libporter/potrFlowControlTest/potrFlowControlTest.cc`
- 手順:
    1. [型と補助関数](#型と補助関数) を `infra/time.h` に追加します。
    2. [seqlock の単調時刻](#seqlock-の単調時刻) の型と 2 つの関数を `potr_context.h` に追加します (この単位では、項目の型はまだ変えません)。
    3. [送出可能キャッシュ](#送出可能キャッシュ) の定数、`invalidate`、呼び出しの置き換えを反映します。
    4. [mock とテスト](#mock-とテスト) の `potrFlowControlTest.cc` の 3 つのテストを加えます。
- 受入条件: `potrFlowControlTest` が合格すること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/porter
    make -C app/porter/test/src/libporter/potrFlowControlTest test
    ```

#### U6 porter の内部状態と関数の移行

- 対象ファイル: [移行する項目](#移行する項目) と [関数の変更](#関数の変更) に記載したファイル、それらを使う `app/porter/prod/libsrc/porter/` の `.c`、`test/include/mock_porter.h`、`test/libsrc/mock_porter/`、`test/src/libporter/` の該当するテスト
- 手順:
    1. 作業の前に、次の 2 つの一覧を取り、件数を控えます。

        ```bash
        grep -rnE "tv_sec\s*[!=]=\s*0|tv_nsec\s*[!=]=\s*0|monotonic_is_zero|monotonic_time_unset" app/porter/prod/libsrc app/porter/prod/include_internal
        grep -rnE "\(cplat_monotonic_time\)\s*\{0|cplat_monotonic_time zero(_at)? =|ゼロ値" app/porter/prod/libsrc app/porter/prod/include_internal
        ```

    2. [移行する項目](#移行する項目) の「型を変える項目」の表の順に、1 つの構造体ずつ型を変え、コンパイル エラーになった箇所を [書き換えの規則](#書き換えの規則) で直します。構造体ごとに `make -C app/porter` を通します。
    3. [関数の変更](#関数の変更) の表の関数と、規則で対象と判定した static 関数を変えます。
    4. `mock_porter` とテストを [mock とテスト](#mock-とテスト) のとおりに直し、`threadRecvHealthTest.cc` のテストを 1 つ加えます。
    5. 手順 1 の一覧を取り直します。
- 受入条件:
    - 手順 1 の 1 つ目の一覧に残るのは、単調時刻でない値の判定だけであること。残ってよいのは `protocol/packet.c` の `tx_tv_sec` の判定 (476 行目)、`protocol/config_check.c` の時間幅の判定 (567、1397 行目) です。
    - 2 つ目の一覧に残るのは、「型を変えない項目」の表の項目の値を消す代入と、期限や現在時刻を表す局所変数の初期値だけであること。「ゼロ値」の注記が残っていないこと。
    - `monotonic_is_zero` と `monotonic_time_unset` が残っていないこと。
    - Linux で `make -C app/porter test` が合格すること。Windows で、[mock とテスト](#mock-とテスト) に挙げたテストのディレクトリの `make test` が合格すること。
    - 既存のテストの期待値を変えていないこと (変えたのは、項目の設定と取り出しの書き方だけであること)。
    - 判定できずに止めた箇所がある場合は、箇所と理由が報告されていること。
    - 共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/porter
    make -C app/porter test
    ```

    `make -C app/porter test` は porter の全体のテストです。ほかの app の `make` と同時に実行しません。

#### U7 内部列挙子の改名

- 対象ファイル: `app/porter/prod/include_internal/porter/protocol/config_schema.h`、`app/porter/prod/libsrc/porter/protocol/config_schema.c`、`config_check.c`
- 手順: [porter の内部列挙子](#porter-の内部列挙子) の 18 種類を、3 つのファイルで改名します。
- 受入条件: `grep -rnE "POTR_CONFIG_[GS]FIELD_[A-Z_]*_MS\b" app/porter/prod app/porter/test --include=*.c --include=*.h --include=*.cc` の該当がないこと (テストのディレクトリの製品ソースの複製は、再ビルドで更新されます)。`configSchemaTest`、`configCheckTest`、`configDecodeTest` が合格すること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/porter
    make -C app/porter/test/src/libporter/configSchemaTest test
    make -C app/porter/test/src/libporter/configCheckTest test
    make -C app/porter/test/src/libporter/configDecodeTest test
    ```

#### U8 既定値定数の説明

- 対象ファイル: `app/porter/prod/include/porter/porter_const.h`
- 手順: [porter の既定値定数](#porter-の既定値定数) の表のとおり、説明を改めます。
- 受入条件: `grep -n "0 = " app/porter/prod/include/porter/porter_const.h` の結果に、123 行目から 137 行目の定数が含まれないこと。`make -C app/porter` が通ること。共通の確認を満たすこと。

#### U9 性能測定 (移行の後の版) と記録

- 手順: U4 の測定プログラムを、U6 の後の作業ツリーでコンパイルし、C1 から C6 を測ります。3 つの版の結果を 1 つの表にまとめ、[条件と評価項目](#条件と評価項目) のとおりに記録します。
- 受入条件: 3 つの版の結果、旧版に対する比、測定環境が全体管理文書に記録されていること。旧版の 2 倍を超える条件がある場合は、残課題一覧に追記されていること。

#### U10 IPC サーバー設定の移行

- 対象ファイル: [IPC サーバー設定](#ipc-サーバー設定) に記載したファイル
- 着手の条件: [process-orchestration-sample の並行案件](#process-orchestration-sample-の並行案件) の条件を満たしていること。
- 手順:
    1. 着手の時点のソースを読み、[実装](#実装) と [テストと文書](#テストと文書) の対象を、関数名と項目名で特定します。
    2. `ipc.h`、`ipc_server.c`、テストを変更します。
    3. `grep -rn "idle_timeout\|io_timeout" app/process-orchestration-sample --include=*.c --include=*.h --include=*.cc` で、直し残しがないことを確認します。
- 受入条件: Linux と Windows で、`ipc_server.c` を取り込むテスト (`ipcUnitTest` と、着手の時点で存在する `ipcServerTest`) と `orchestrationE2ETest` が合格すること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/cplat
    make -C app/process-orchestration-sample
    make -C app/process-orchestration-sample test
    ```

#### U11 全体の確認

- 手順: 3 つの app で `make` と `make test` を 1 つずつ順に実行し、内容のある `.warn` を確認します。cplat の全体のテストは時間がかかるため、実行の前に、範囲と所要時間をユーザーに説明して確認を得ます。確認が得られない場合は、各単位の受入条件のテストの結果をもって代えます。
- 受入条件: [受入条件](#受入条件) をすべて満たすこと。

## 並行案件との順序

### process-orchestration-sample の並行案件

案件 `261130-process-orchestration-sample-remaining-backlog` は、`ipc.h`、`ipc_server.c`、`ipcUnitTest.cc` の別の箇所を変更します。

- U10 は、並行案件の作業の単位のうち U0 (空行の挿入)、U3a (サーバーの停止の手順)、U5 (確保の失敗のテスト)、U10 (既定のトランスポートの反映)、U11 (過去の課題 ID の参照の整理) が完了し、その変更がコミットされた後に着手します。
- U1 から U9 は、並行案件を待たずに進めます。
- この案件の成果物の承認は、U10 の完了の後に求めます。並行案件の U10 は Windows の計測の後のため、この案件の完了は並行案件の進行に依存します。
- 並行案件が新設するテスト (`ipcServerTest` など) が 2 つの項目を使っている場合は、U10 で同じ形に直します。

### cplat の並行案件

案件 `261130-cplat-account-session` は、`service.h` (セッションのイベントの型)、`service_windows.c`、`service_linux_events.c`、`mock_cplat`、`exportTest.cc`、`api-cheatsheet.md` を変更します。この案件の U1 と U2 とは、同じファイルの別の箇所です。どちらの案件も、相手の変更に依存しません。

- 2 つの案件は、同じファイルを同時に編集しません。一方の案件の該当する作業 (この案件では U1 と U2) が、検証とコミットまで終わってから、他方が同じファイルの作業に着手します。
- 先に着手した側を先に終えます。どちらを先にしても、成果物は変わりません。
- 後から着手する側は、着手の時点のソースを読み、行番号ではなく、関数名、型名、項目名で位置を特定します。
- この案件は `service_linux_events.c`、`mock_cplat` のソース、`exportTest.cc` を変更しません。重なるファイルは `service.h`、`service_windows.c`、`api-cheatsheet.md` の 3 つです。

## 作業対象 (更新予定の成果物)

Table: 更新する成果物

| 区分 | ファイル |
| --- | --- |
| cplat の公開ヘッダー | `prod/include/cplat/clock/timespan.h`、`prod/include/cplat/service/service.h` |
| cplat の内部と実装 | `prod/include_internal/cplat/service/service_internal.h`、`prod/libsrc/cplat/service/service.c`、`service_linux.c`、`service_windows.c`、`prod/src/cmd/bench-io/bench_timer.c` |
| cplat のテスト | `test/src/libcplatTest/clock/timespanTest`、`service/serviceLinuxTest`、`service/serviceWindowsTest` |
| testfw の mock | `framework/testfw/include/mock_windows.h`、`framework/testfw/libsrc/mock_libc/mock_windows.cc`、`framework/testfw/libsrc/mock_libc/mock_ChangeServiceConfig2W.cc` ([Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方)) |
| cplat の文書 | `docs/api-cheatsheet.md`、`docs/coding-guideline.md`、`docs/service-events.md`、`docs/functional-spec/service.md` |
| porter の内部ヘッダー | `prod/include_internal/porter/infra/time.h`、`potr_context.h`、`potr_flow_control.h`、`protocol/receiver_report.h`、`protocol/config_schema.h`、`prod/libsrc/porter/thread/thread_recv_health.h`、`thread_recv_slot.h` |
| porter の公開ヘッダー | `prod/include/porter/porter_const.h` (説明だけ) |
| porter の実装 | `prod/libsrc/porter/potr_flow_control.c`、`potr_peer_table.c`、`protocol/receiver_report.c`、`protocol/config_schema.c`、`protocol/config_check.c`、`api/potr_service_send.c`、`thread/` の該当するファイル |
| porter のテスト | `test/include/mock_porter.h`、`test/libsrc/mock_porter/` の 5 ファイル、`test/src/libporter/` の該当するテスト |
| process-orchestration-sample | `prod/include/process_orchestration/ipc.h`、`prod/libsrc/process_orchestration/ipc/ipc_server.c`、`test/src/libprocess_orchestrationTest/ipcUnitTest/ipcUnitTest.cc` |
| 検討文書 | 全体管理文書 (測定の記録)、残課題一覧 |

porter の公開関数と公開の型は変更しないため、`exportTest` と `docs/api.md` は変更しません。

## 知見の反映計画

Table: 知見と反映先

| 知見 | 反映先 |
| --- | --- |
| 設定の時間項目は、既定値、時間幅、無効を制御種別で区別し、時間幅 0 や特別な数値に別の意味を持たせない | `timespan.h` の 2 つの型の Doxygen コメント、cplat の `docs/coding-guideline.md` の時間型の表、`docs/api-cheatsheet.md` |
| 「無効」は、その意味を持つ項目だけが受理する | `cplat_timespan_control` の Doxygen コメント、各構造体のメンバーの説明 |
| サービス登録の時間項目の受理、OS の単位への切り上げ、範囲の検査 | `service.h` の構造体と `cplat_service_install` の Doxygen コメント、`docs/service-events.md`、`docs/functional-spec/service.md` |
| systemd の時間指定の書式と、`SC_ACTION.Delay` の単位 | `service_linux.c` と `service_windows.c` の `see:` 付きのコメント |
| 内部状態の「未設定」は、単調時刻の数値ではなく有効状態で表す | porter の `infra/time.h` の型の Doxygen コメント、各項目の後置コメント |
| seqlock では、有効状態を値と同じ世代で読み書きする | `potr_context.h` の型のコメント |

測定結果、作業の経緯、並行案件との調整は、正本文書へ反映しません。

## 受入条件

- [作業の単位](#作業の単位) の各単位の受入条件を満たしていること。
- ゼロ初期化の `cplat_service_install_options` と `pos_ipc_server_options`、および `NULL` が、変更の前と同じ結果になること (既存のテストの期待値を変えずに合格すること)。
- 時間幅 0、「無効」、負値、無期限、非正規形、未定義の制御種別の受理と拒否が、[項目ごとの規則](#項目ごとの規則) と [構造体と規則](#構造体と規則) の表のとおりで、Linux と Windows で同じであること。
- porter の製品コードに、単調時刻のゼロ値で状態を判定する式と、判定用の静的関数が残っていないこと。
- Linux と Windows の両方で、各単位に挙げたテストが合格していること。
- 内容のある `.warn` が新しくできていないこと。`clang-format`、トップ ダウンの順、Doxygen の誘導マーカー、空行の規則の指摘が増えていないこと。
- 性能測定の結果と測定環境が記録されていること。
- 対策元の残課題一覧に、各課題の最終状態と対処が記録されていること。対象外の課題 (システム休止を伴う待機の実機確認) が、この案件の残課題一覧に残っていること。

## 対象外

- システム休止を伴う待機の実機確認。
- porter の `potr_time_setting` と設定キーの変更、公開 API の変更、既定値定数の名前と値の変更。
- `pos_ipc_server_options` の整数の項目 (`worker_count`、`max_connections`、`max_payload_size`) の「0 は既定値」の扱い。時間幅ではないため、この案件では変更しません。
- `cplat_service_install_options` の `start_limit_burst` (回数) の「0 は既定値」の扱い。
- 測定プログラムのリポジトリへの追加。
