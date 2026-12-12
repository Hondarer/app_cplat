<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-12 11:04:20 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261212-cplat-defect-suspects-overview.md` (全体管理文書)、`261212-cplat-defect-suspects-discussion.md` (検討用 Markdown)、`261212-cplat-defect-suspects-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261212 cplat の欠陥の疑いと小さな修正 最終仕様

## 目的と範囲

cplat と process-orchestration-sample に残る 6 件の欠陥の疑いと小さな不整合を直します。

Table: 対象と変更の概要

| 項目 | 対象 | 変更の概要 |
| --- | --- | --- |
| 1 | Windows の子プロセスのコマンド ラインの組み立て | 引数の引用の規則を Windows の標準の手順に合わせる |
| 2 | Linux の終了のシグナル ハンドラー | ハンドラーの処理を async-signal-safe な操作に限り、コールバックを専用のスレッドで呼ぶ |
| 3 | `win32.h` | 関数の宣言を `extern "C"` で囲む |
| 4 | cplat の IPC の値が常に決まる条件 | 削除、`static_assert` への置き換え、理由のコメントのいずれかにする |
| 5 | process-orchestration-sample の `ws2_32` | 使っていないリンクの指定を除く |
| 6 | cplat の IPC の実機検証手順 | 個別の app への参照を除く |

> [!NOTE]
> 第一者管理のヘッダー全体の `extern "C"` の統一 (規範の追加、87 本の整理、36 本へのガードの追加) は、別の案件で行います。この案件は `win32.h` だけを直します。

## 変更の内容

### Windows の引数の引用

対象: `app/cplat/prod/libsrc/cplat/runtime/process.c` の `append_windows_quoted_arg`。

- 関数の全体を、Microsoft が公開している `ArgvQuote` と同じ形に書き直します。空の引数と、空白、タブ、改行、二重引用符を含む引数を二重引用符で囲みます。二重引用符の直前の n 個のバックスラッシュは 2n 個にして `\"` を続け、引数の末尾の n 個のバックスラッシュは閉じの二重引用符の前で 2n 個にします。それ以外の位置のバックスラッシュはそのまま書きます。
- 根拠の URL を、`see: <URL>` の形でソースに書きます (`ArgvQuote` の記事と、`CommandLineToArgvW` の解析の規則)。
- `processTest` に、Windows で `CreateProcessW` の mock が受け取るコマンド ラインを確かめるテストを加えます。境界の値として、二重引用符の直前のバックスラッシュ 1 個と 2 個、末尾のバックスラッシュ、空の引数、空白を含む引数を含めます。

### Linux の終了のシグナル ハンドラー

対象: `app/cplat/prod/libsrc/cplat/runtime/shutdown.c`、`app/cplat/prod/include/cplat/runtime/shutdown.h`、`app/cplat/docs/prerequisites.md`。

- シグナル ハンドラーは、`errno` の保存と復元、中継の通知、シグナル番号の記録、eventfd への書き込みだけを行います。
- 終了の要求のコールバック、通常の終了のコールバック、シグナルの再送出は、事前に作る専用のスレッドで、eventfd の通知を受けて行います。
- コールバックは、シグナルの受信の後に、シグナルを受けたスレッドとは別のスレッドで非同期に呼ばれます。この契約を `shutdown.h` の宣言と `prerequisites.md` に書きます。
- `fork()` した子では、`pthread_atfork` の子のハンドラーで「専用スレッドがない」印を立て、子の eventfd を閉じるだけにします (どちらも async-signal-safe な操作です)。`fork()` から `exec` までの区間に、メモリの確保やスレッドの生成を入れません。
- 専用スレッドがない状態でシグナルを受けた場合、ハンドラーはシグナルの動作を既定に戻して再送出します (コールバックは呼びません)。子でコールバックを登録し直した時点、または中継の対象の同期の実行を呼び出した時点で、eventfd と専用スレッドを作り直します。この契約も `shutdown.h` と `prerequisites.md` に書きます。
- テストでは、専用スレッドをテストのプロセスで 1 回だけ作って残します。`shutdown.inject.c` に、専用スレッドが受け取った通知をすべて処理し終えるまで待つテスト用の関数を加え、既存のテストはハンドラーを呼んだ後にこの関数で待ちます。`fork()` した子の振る舞い (既定の動作での終了と、登録し直した後の作り直し) のテストも加えます。製品のソースに、テストのための処理は加えません。
- 根拠の URL (signal-safety(7)) を、`see: <URL>` の形でソースに書きます。

> [!IMPORTANT]
> コールバックの実行の時期と実行のスレッドが変わります。利用者は、コールバックからシグナルの文脈に依存する処理を行わない前提になります。

### win32.h の extern "C"

対象: `app/cplat/prod/include/cplat/win32/win32.h`、`serviceApiTest.cc`、`fileApiTest.cc`。

- `windows_sdk.h` の取り込みと型の定義の後から、関数の宣言だけを `#ifdef __cplusplus` の `extern "C"` で囲みます。
- 2 つのテストの取り込みを囲む回避 (3 から 9 行) を除きます。
- DLL の輸出名は変わりません。

### IPC の値が常に決まる条件

対象: `app/cplat/prod/libsrc/cplat_ipc/ipc_server.c`、`app/cplat/prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c`。

| 箇所 | 扱い |
| --- | --- |
| `ipc_server.c` の 701 行、`ipc_transport_unix_linux.c` の 883 行 | 事前の条件で値が決まる条件を削除し、式を簡約します。 |
| `ipc_transport_unix_linux.c` の `EWOULDBLOCK` との比較 4 か所 | ファイルに `static_assert(EAGAIN == EWOULDBLOCK, ...)` を 1 か所置き、比較から `EWOULDBLOCK` を除きます。 |
| `ipc_server.c` の 746、984、1112、1122 行 | 条件を残し、直前に到達できない理由の短いコメントを置きます。 |

- 実行時の条件の表明には `assert` を使いません (コーディング規範が禁止しています)。表明は `static_assert` に限ります。
- 行番号は 2026-12-12 時点のものです。作業の際は内容で箇所を特定します。

### process-orchestration-sample の ws2_32

対象: `app/process-orchestration-sample` の次のファイル。

- `prod/libsrc/process_orchestration/makepart.mk` と `prod/src/cmd/makepart.mk` の `LIBS += ws2_32` (と、それを囲む Windows の条件) を除きます。
- `test/makepart.mk` は、`ws2_32` の指定と説明だけのファイルのため、ファイルごと削除します (`rm` で削除し、ステージはコミットの際に行います)。
- `test/src/integration/orchestrationE2ETest/makepart.mk` と `test/src/libprocess_orchestrationTest/orchestratorClientTest/makepart.mk` のコメントから、`ws2_32` の順の記述を除きます。
- Windows でリンクが失敗した場合は、未解決の名前を記録し、そのファイルの変更だけを戻して報告します。

### IPC の実機検証手順の参照

対象: `app/cplat/docs/ipc-manual-verification.md`。

- 個別の app の計測コマンドへのリンクを外し、計測の条件 (バックエンド、モード、ペイロード、並列数、反復回数) の記述だけにします。
- cplat の文書は、依存関係の上で他の app を参照しません。

## 作業の分担

Table: 作業の分担

| 作業 | 担当 |
| --- | --- |
| 実装とテストの追加 (引数の引用、シグナル ハンドラー、IPC の条件、win32.h) | kiro-cli (`claude-opus-5.5`) |
| makepart.mk と文書の変更 | kiro-cli |
| Windows での確認 | c-mod-sub-win |
| 記録の更新、委譲の指示と結果の確認、Git の操作 | まとめ役 (WSL の Claude Code) |

委譲の指示には、推進計画の 10 項目の制約を必ず含めます。

## 確認の方法

1. 変更を含む最も狭いディレクトリで `make` と `make test` を実行し、すべて成功することを確かめます (cplat は `prod/libsrc/cplat/runtime`、`prod/libsrc/cplat_ipc`、該当のテストのディレクトリ)。
2. `win32.h` と process-orchestration-sample の変更は、Windows (c-mod-sub-win) で `win32` の 2 つのテスト、`exportTest`、`mock_cplat`、process-orchestration-sample の `make` と `make test` を実行して確かめます。引数の引用のテストも Windows で実行します。
3. 対象の範囲の `.warn` に内容がないことを確かめます。
4. 変更したソースに `clang-format --dry-run --Werror` を実行し、差分がないことを確かめます。
5. 変更した Markdown に `text_style_jp.py --dry-run` を実行し、問題がないことを確かめます。

## 正本文書への反映

- 終了のコールバックの実行の時期とスレッド: `shutdown.h` の宣言と `app/cplat/docs/prerequisites.md`。
- 引数の引用の規則と、シグナル ハンドラーで行う処理の制約: それぞれのソースのコメント (根拠の URL を含む)。

## 受入条件

- 6 件の変更が、「変更の内容」のとおりに反映されていること。
- 加えたテストを含め、確認の方法の 1 から 5 がすべて成功していること。
- 対策元の残課題一覧の 6 件の状態と対処の記録が更新されていること。
