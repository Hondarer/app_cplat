<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-06 21:42:39 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261204-managed-system-overview.md` (全体管理文書)、`261204-managed-system-discussion.md` (検討用 Markdown)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認します。存在しない場合は、この文書を単体の決定事項の記録として扱います。この文書は正式な ADR ではありません。正式な ADR への転記はユーザーが必要時に行うため、エージェントは依頼なしに転記や正式な ADR の作成・更新を行わないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261204 管理された system 関数 簡易 ADR

この文書は、検討で得られた事実、ユーザーの選択とコメント、およびそれらに基づく決定事項を、決定 1 件ごとにまとめた簡易 ADR (Architecture Decision Record: 設計判断の記録) です。正式な ADR ではなく、対案の比較や決定の影響の評価は記載していません。  
各決定の「決定」は、方針が変わるたびに書き換え、常に最新の決定だけを示します。変更の推移は「経緯」に時系列で記録します。

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-windows-の未確認事項の実機確認) | Windows の未確認事項の実機確認 | 2026-12-04 | [Q-019](261204-managed-system-discussion.md#q-019-実機での事前確認)、[Q-020](261204-managed-system-discussion.md#q-020-起動ユーザー指定の経路の追加確認) |
| [LADR-002](#ladr-002-想定する呼び出し元) | 想定する呼び出し元 | 2026-12-05 | [Q-001](261204-managed-system-discussion.md#q-001-想定する呼び出し元) |
| [LADR-003](#ladr-003-コマンドの受け取り方と実行経路) | コマンドの受け取り方と実行経路 | 2026-12-05 | [Q-002](261204-managed-system-discussion.md#q-002-コマンドの受け取り方)、[Q-003](261204-managed-system-discussion.md#q-003-文字列で受け取った場合の実行経路)、[Q-004](261204-managed-system-discussion.md#q-004-シェルへ回す対象)、[Q-018](261204-managed-system-discussion.md#q-018-windows-での拡張子のないコマンド名の解決)、[Q-029](261204-managed-system-discussion.md#q-029-argv-の入口とシェルへの回送の適用範囲) |
| [LADR-004](#ladr-004-windows-のシェルとバッチ-ファイルの扱い) | Windows のシェルとバッチ ファイルの扱い | 2026-12-06 | [Q-009](261204-managed-system-discussion.md#q-009-バッチ-ファイルへ渡す引数の扱い)、[Q-013](261204-managed-system-discussion.md#q-013-windows-で使うシェルの決め方)、[Q-016](261204-managed-system-discussion.md#q-016-既存の起動関数でのバッチ-ファイルの扱い)、[Q-036](261204-managed-system-discussion.md#q-036-ゼロ初期化の指定で-windows-のバッチ-ファイルを指定した場合の扱い) |
| [LADR-005](#ladr-005-終了させる範囲と-os-ごとの手段) | 終了させる範囲と OS ごとの手段 | 2026-12-05 | [Q-005](261204-managed-system-discussion.md#q-005-終了させる範囲)、[Q-012](261204-managed-system-discussion.md#q-012-グループを抜けた子孫の扱い)、[Q-017](261204-managed-system-discussion.md#q-017-windows-でジョブへ入れる方法)、[Q-023](261204-managed-system-discussion.md#q-023-強制終了の後の回収を待つ範囲) |
| [LADR-006](#ladr-006-終了の依頼と猶予時間) | 終了の依頼と猶予時間 | 2026-12-05 | [Q-006](261204-managed-system-discussion.md#q-006-安全に終了できるの意味)、[Q-022](261204-managed-system-discussion.md#q-022-終了の依頼から強制終了までの猶予時間の決め方) |
| [LADR-007](#ladr-007-終了要求の中継) | 終了要求の中継 | 2026-12-06 | [Q-007](261204-managed-system-discussion.md#q-007-端末の-ctrl-c-の扱い)、[Q-026](261204-managed-system-discussion.md#q-026-終了要求の中継の方式)、[Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認)、[Q-032](261204-managed-system-discussion.md#q-032-終了要求の中継のためのシグナル-ハンドラーの設置)、[Q-034](261204-managed-system-discussion.md#q-034-中継の対象の実行中に終了要求コールバックを登録していない親が終了要求を受けた場合の扱い)、[Q-038](261204-managed-system-discussion.md#q-038-終了を保留している間に始まった中継の対象の同期の実行の扱い) |
| [LADR-008](#ladr-008-起動ユーザー指定との組み合わせ) | 起動ユーザー指定との組み合わせ | 2026-12-05 | [Q-008](261204-managed-system-discussion.md#q-008-起動ユーザー指定との組み合わせ)、[Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認) |
| [LADR-009](#ladr-009-新しい指定の持たせ方) | 新しい指定の持たせ方 | 2026-12-05 | [Q-010](261204-managed-system-discussion.md#q-010-既存の起動オプションとの関係) |
| [LADR-010](#ladr-010-標準出力の取り込み) | 標準出力の取り込み | 2026-12-05 | [Q-011](261204-managed-system-discussion.md#q-011-標準出力の取り込み)、[Q-027](261204-managed-system-discussion.md#q-027-標準出力の取り込みの受け渡し方)、[Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認) |
| [LADR-011](#ladr-011-シグナルの設定と終了の理由の伝え方) | シグナルの設定と終了の理由の伝え方 | 2026-12-05 | [Q-015](261204-managed-system-discussion.md#q-015-system-関数のシグナル処理の再現)、[Q-025](261204-managed-system-discussion.md#q-025-終了の理由の伝え方) |
| [LADR-012](#ladr-012-テストの手段) | テストの手段 | 2026-12-06 | [Q-014](261204-managed-system-discussion.md#q-014-実プロセスを起動するテスト)、[Q-021](261204-managed-system-discussion.md#q-021-新しく呼ぶ-os-の関数の-mock-の用意)、[Q-037](261204-managed-system-discussion.md#q-037-windows-の時間の上限があるコンソール制御イベントでの終了の保留) |
| [LADR-013](#ladr-013-既存の外部コマンドの実行の置き換え) | 既存の外部コマンドの実行の置き換え | 2026-12-06 | [Q-024](261204-managed-system-discussion.md#q-024-cplat-の中の既存の外部コマンドの実行の置き換え)、[Q-030](261204-managed-system-discussion.md#q-030-service_linuxc-の外部コマンドの実行の期限)、[Q-033](261204-managed-system-discussion.md#q-033-systemctl-の実行の期限と猶予時間の値) |
| [LADR-014](#ladr-014-前提とする環境の記載先) | 前提とする環境の記載先 | 2026-12-06 | [Q-017](261204-managed-system-discussion.md#q-017-windows-でジョブへ入れる方法)、[Q-028](261204-managed-system-discussion.md#q-028-cplat-の前提とする環境の記載先)、[Q-035](261204-managed-system-discussion.md#q-035-cplat-の前提の文書の名前と範囲) |
| [LADR-015](#ladr-015-シグナル-ハンドラーの制約の記載先) | シグナル ハンドラーの制約の記載先 | 2026-12-06 | [Q-032](261204-managed-system-discussion.md#q-032-終了要求の中継のためのシグナル-ハンドラーの設置)、[Q-035](261204-managed-system-discussion.md#q-035-cplat-の前提の文書の名前と範囲) |
| [LADR-016](#ladr-016-windows-の時間の上限があるコンソール制御イベントでの終了の保留) | Windows の時間の上限があるコンソール制御イベントでの終了の保留 | 2026-12-06 | [Q-037](261204-managed-system-discussion.md#q-037-windows-の時間の上限があるコンソール制御イベントでの終了の保留) |
| [LADR-017](#ladr-017-実装で確定した細部の扱い) | 実装で確定した細部の扱い | 2026-12-06 | [Q-041](261204-managed-system-discussion.md#q-041-猶予時間に負の値や無期限を指定した場合の扱い)、[Q-042](261204-managed-system-discussion.md#q-042-終了要求の中継の後に子を回収できなかった場合の結果)、[Q-043](261204-managed-system-discussion.md#q-043-直接の子が終了した後の子孫の終了の依頼)、[Q-044](261204-managed-system-discussion.md#q-044-パイプや-pidfd-を使えない場合の確認の間隔)、[Q-045](261204-managed-system-discussion.md#q-045-終了要求とほぼ同時に始まった実行の扱い)、[Q-046](261204-managed-system-discussion.md#q-046-scm-への接続の記録をディスパッチャーが戻った後も保つか) |

## LADR-001 Windows の未確認事項の実機確認

決定者: Tetsuo Honda  
最終更新日: 2026-12-04

### 背景と課題

管理された system 関数の実現性を調査する中で、OS の文書に記載がなく、実際に動かさないと判断できない Windows の動作が 4 件残りました。最終仕様を作成する前に、試作プログラムで確認するかどうかを決める必要がありました。

### 得られた事実

- 作業環境は Windows 11 で、MSVC を使えます (2026-12-04 にコマンドで確認)。
- エージェントの実行環境は管理者権限を持ちません (同上)。
- `CreateProcessWithLogonW` の確認には、別のユーザーの名前とパスワードが必要です ([CreateProcessWithLogonW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw))。

### 決定

エージェントが、セッション用の一時ディレクトリに置く試作プログラムで、Windows 上で試作できる範囲を確認します。リポジトリのファイルは変更しません。試作できない項目は、確認できていない事項として報告します。

管理者権限が必要な `CreateProcessWithTokenW` の確認は、ユーザーが自分のターミナルで同じ試作プログラムを実行し、出力をエージェントへ渡します。`CreateProcessWithLogonW` は確認の対象にしていません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-04 08:21 | 対話での指示 ([Q-019](261204-managed-system-discussion.md#q-019-実機での事前確認) の回答として転記) | A: 確認してよい。エージェントが実施できる範囲を確認し、実施できない項目は報告する | 「この環境は Windows なので、試作できる範囲で試作検証して」 | 新規に決定 |
| 2026-12-04 08:40 | 対話での出力の受領 ([Q-020](261204-managed-system-discussion.md#q-020-起動ユーザー指定の経路の追加確認) の回答として転記) | A: `CreateProcessWithTokenW` だけを確認する。ユーザーが管理者権限のターミナルで試作プログラムを実行し、出力をエージェントへ渡す | なし (試作プログラムの出力だけを受領) | 決定を補足 (ユーザーによる実行と、`CreateProcessWithLogonW` を対象にしないことを追記) |

## LADR-002 想定する呼び出し元

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

追加する関数を主に使う呼び出し元を決める必要がありました。呼び出し元によって、1 本のコマンド文字列を渡せることの重要さと、端末の Ctrl-C の扱いの要否が変わります。

### 得られた事実

- このリポジトリで管理するソースに `system()` の呼び出しはありません。呼んでいるのは外部由来の `app/lua` と `app/sqlite` だけです (全体管理文書の「リポジトリ内の利用状況」)。
- 外部コマンドを実行している箇所は、`service_linux.c` の `cplat_process_run_sync()` と `popen()`、`bench-tracer.c` と `process-orchestration-sample` の `cplat_process_start()` です (同上)。

### 決定

想定する呼び出し元は、レガシ コードにある既存の `system()` 呼び出しの置き換えと、サービスやデーモンなど端末を持たないプログラムからの外部コマンドの実行です。端末で対話的に使うコマンドからの実行は、主な想定に含めません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-001](261204-managed-system-discussion.md#q-001-想定する呼び出し元) | A と B (複数選択): レガシ コードの `system()` の置き換えと、端末を持たないプログラムからの外部コマンドの実行 | なし | 新規に決定 |

## LADR-003 コマンドの受け取り方と実行経路

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

実行するコマンドを引数の配列 (argv) と 1 本の文字列のどちらで受け取るか、文字列を解析して直接実行へ切り替えるか、argv のうちどこまでを「実行体でない」としてシェルへ回すかを決める必要がありました。Windows で拡張子のないコマンド名にバッチ ファイルを含めて探すかも、あわせて決める必要がありました。

### 得られた事実

- 既存の `exec_with_path()` は、`execve()` が `ENOEXEC` で失敗した場合に `/bin/sh` で再実行せず、`ENOEXEC` を報告します (`prod/libsrc/cplat/runtime/process.c`。`process.h` の `cplat_process_start()` の説明にも同じ記載があります)。
- `CreateProcessW` は、拡張子のない名前に `.exe` だけを補います ([CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw))。
- `build.bat` だけがあるディレクトリで `build` を `CreateProcessW` へ渡すと、エラー 2 で失敗しました (2026-12-04 の実機確認 T6c)。

### 決定

- argv を受け取る関数と、文字列を受け取る関数の両方を用意します。argv の入口は、既存の `cplat_process_start()` と `cplat_process_run_sync()` です。新しい公開関数は、文字列の入口だけです。
- argv のシェルへの回送は、`cplat_process_options` の新しい項目で有効にした場合だけ行います。既定 (ゼロ初期化) の動作と、`process.h` の「`ENOEXEC` の場合に `/bin/sh` で実行し直さない」という API 仕様は変えません。
- 文字列で受け取ったコマンドは、解析して直接実行へ切り替えず、常にシェルへ渡します。
- argv で受け取ったコマンドは、ファイルは見つかるが OS が直接実行できないものだけをシェルへ回します。見つからないコマンドはエラーにします。
- Windows で拡張子のない名前には `.exe` だけを補い、バッチ ファイルを探索の対象にしません。バッチ ファイルは、拡張子を明示した場合だけ実行します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-002](261204-managed-system-discussion.md#q-002-コマンドの受け取り方) | A: argv を受け取る関数と、文字列を受け取る関数の両方を用意する | なし | 新規に決定 |
| 2026-12-05 11:54 | [Q-003](261204-managed-system-discussion.md#q-003-文字列で受け取った場合の実行経路) | A: 切り替えない。文字列は常にシェルへ渡す | なし | 決定を補足 (文字列の実行経路) |
| 2026-12-05 11:54 | [Q-004](261204-managed-system-discussion.md#q-004-シェルへ回す対象) | A: ファイルは見つかるが OS が直接実行できないものだけをシェルへ回す。見つからないコマンドはエラーにする | なし | 決定を補足 (シェルへ回す対象) |
| 2026-12-05 11:54 | [Q-018](261204-managed-system-discussion.md#q-018-windows-での拡張子のないコマンド名の解決) | A: 対象にしない。拡張子がない名前には `.exe` だけを補う。バッチ ファイルは拡張子を明示した場合だけ実行する | なし | 決定を補足 (Windows の拡張子の補完) |
| 2026-12-05 16:23 | [Q-029](261204-managed-system-discussion.md#q-029-argv-の入口とシェルへの回送の適用範囲) | A: 既存の関数を argv の入口とし、シェルへの回送はオプションで有効にした場合だけ行う | なし | 決定を補足 (argv の入口を既存の関数に確定し、回送を項目で有効にした場合に限定) |

## LADR-004 Windows のシェルとバッチ ファイルの扱い

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

Windows でシェル経由の実行に使う `cmd.exe` の決め方、バッチ ファイルへ渡す引数のうち `cmd.exe` が特別に解釈する文字を含むものの扱い、既存の `cplat_process_start()` にバッチ ファイルを渡した場合の扱いを見直すかを決める必要がありました。

### 得られた事実

- Windows の `system()` は、環境変数 `COMSPEC` と `PATH` でコマンド インタープリターを探します ([system, _wsystem](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/system-wsystem))。
- `cmd.exe` は独自の規則で引数を分割するため、通常の引用では引数がコマンドとして実行される場合があります ([CVE-2024-24576 に関する Rust の告知](https://blog.rust-lang.org/2024/04/09/cve-2024-24576/))。
- 既存の実装と同じ渡し方 (`lpApplicationName` を `NULL` にし、`append_windows_quoted_arg()` と同じ規則で引用) でバッチ ファイルへ引数 `a" & echo INJECTED & rem` を渡すと、`echo INJECTED` が別のコマンドとして実行されました (2026-12-04 の実機確認 T6b)。`cplat_process_start()` を通した再現は行っていません。
- リポジトリの中で、ゼロ初期化のままバッチ ファイルを起動している箇所は見つかっていません (2026-12-05 の最終仕様の案の作成の時点。検討用 Markdown の Q-036 の Context)。

### 決定

- Windows のシェルは、システム ディレクトリの `cmd.exe` に固定します。環境変数 `COMSPEC` には従いません。
- バッチ ファイルをシェル経由で実行するときに、`cmd.exe` が特別に解釈する文字を含む引数は、実行せずにエラーを返します。エラーにする文字の集合は、最終仕様で定めます。
- 既存の起動関数でも、バッチ ファイルの扱いを新しい関数と同じ規則にそろえます。
- `cplat_process_options` をゼロ初期化したまま (シェルへの回送を有効にせずに) バッチ ファイルを指定した場合は、起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。バッチ ファイルを実行する呼び出し側は、シェルへの回送を有効にします。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-009](261204-managed-system-discussion.md#q-009-バッチ-ファイルへ渡す引数の扱い) | A: 特別に解釈される文字を含む引数は、実行せずにエラーを返す | なし | 新規に決定 |
| 2026-12-05 11:54 | [Q-013](261204-managed-system-discussion.md#q-013-windows-で使うシェルの決め方) | A: システム ディレクトリの `cmd.exe` に固定する | なし | 決定を補足 (シェルの決め方) |
| 2026-12-05 11:54 | [Q-016](261204-managed-system-discussion.md#q-016-既存の起動関数でのバッチ-ファイルの扱い) | A: 見直す。既存の関数でも、バッチ ファイルの扱いを新しい関数と同じ規則にそろえる | なし | 決定を補足 (既存の起動関数への適用) |
| 2026-12-06 11:15 | [Q-036](261204-managed-system-discussion.md#q-036-ゼロ初期化の指定で-windows-のバッチ-ファイルを指定した場合の扱い) | A: ゼロ初期化でバッチ ファイルを指定した場合は、起動せずに `CPLAT_ERR_UNSUPPORTED` を返す | なし | 決定を補足 (ゼロ初期化の指定での扱い) |

## LADR-005 終了させる範囲と OS ごとの手段

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

期限切れのときに、起動したプロセスの子孫まで終了させるかを決める必要がありました。終了させる場合は、Linux でグループを抜けた子孫の扱い、Windows でジョブ オブジェクトへ入れる方法、強制終了の後に回収を待つ範囲も決める必要がありました。

### 得られた事実

- 既存の `cplat_process_terminate()` は、直接の子だけを強制終了し、終了の完了を待ちません (`process.h` の説明)。ジョブを使わずに子へ `TerminateProcess` を呼ぶと、孫は動き続けました (2026-12-04 の実機確認 T3)。
- 属性リストの `PROC_THREAD_ATTRIBUTE_JOB_LIST` は、Windows 10 と Windows Server 2016 以降で使えます ([UpdateProcThreadAttribute](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute))。継承するハンドルの一覧と同じ属性リストに併せて指定でき、子と孫の両方がジョブに入りました (実機確認 T2)。
- `TerminateJobObject` は、終了の完了を待たずに戻ります (実機確認 T2、T4)。
- Linux では、`setsid()` または `setpgid()` を呼んだ子孫はプロセス グループを抜けられます ([setsid(2)](https://man7.org/linux/man-pages/man2/setsid.2.html)、[setpgid(2)](https://man7.org/linux/man-pages/man2/setpgid.2.html))。
- 既存の `cplat_process_run_sync()` は、強制終了の後に `CPLAT_PROCESS_TERMINATE_WAIT_MS` (3000[ms]) を上限として直接の子の回収を試みます (`process.h`)。

### 決定

- 期限切れのときは、起動したプロセスの子孫まで終了させます。Linux はプロセス グループ、Windows はジョブ オブジェクトを使います。
- Windows では、起動時に属性リストでジョブを指定します。Windows 10 と Windows Server 2016 以降を前提にします。
- Linux で、自分でプロセス グループを抜けた子孫を終了させられないことは、制約として容認し、文書に記載します。
- 強制終了の後は、直接の子の回収だけを、既存と同じ上限で待ちます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-005](261204-managed-system-discussion.md#q-005-終了させる範囲) | A: 子孫まで終了させる | なし | 新規に決定 |
| 2026-12-05 11:54 | [Q-012](261204-managed-system-discussion.md#q-012-グループを抜けた子孫の扱い) | A: 容認する。制約として文書に記載する | なし | 決定を補足 (グループを抜けた子孫) |
| 2026-12-05 11:54 | [Q-017](261204-managed-system-discussion.md#q-017-windows-でジョブへ入れる方法) | A: 起動時に属性リストで指定する。Windows 10 と Windows Server 2016 以降を前提にする | cplat のドキュメントには、cplat 全体としての前提を 1 つのドキュメントに明記すべきと考えます。 | 決定を補足 (ジョブへ入れる方法)。補足の記載先は LADR-014 に記録 |
| 2026-12-05 11:54 | [Q-023](261204-managed-system-discussion.md#q-023-強制終了の後の回収を待つ範囲) | A: 直接の子の回収だけを、既存と同じ上限で待つ | なし | 決定を補足 (回収を待つ範囲) |

## LADR-006 終了の依頼と猶予時間

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

依頼にある「安全に終了できる」が、起動したプロセスに後始末の機会を与えることを含むかを決める必要がありました。含む場合は、終了を依頼してから強制終了するまでの猶予時間の決め方も決める必要がありました。

### 得られた事実

- 既存の `cplat_process_run_sync()` は、期限切れの時点で子プロセスを強制終了します。終了の依頼の段階はありません (`process.h`)。
- Windows の `GenerateConsoleCtrlEvent` は、呼び出し元とコンソールを共有するプロセスへだけ通知します。`CTRL_C_EVENT` は特定のグループに限定して送れません ([GenerateConsoleCtrlEvent](https://learn.microsoft.com/en-us/windows/console/generateconsolectrlevent))。
- `CREATE_NEW_PROCESS_GROUP` で起動した子とその孫へ、`CTRL_BREAK_EVENT` が届きました。標準入出力を NUL デバイスへ接続しても届きました (2026-12-04 の実機確認 T5a、T5b、T5c)。

### 決定

- 「安全に終了できる」は、起動したプロセスに後始末の機会を与えることを含みます。終了を依頼し、猶予の後に強制終了します。終了の依頼は、Linux では `SIGTERM`、Windows では `CTRL_BREAK_EVENT` です。
- 猶予時間は、呼び出し側が時間幅 (`cplat_timespan`) で指定します。0 を指定すると、依頼せずに強制終了します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-006](261204-managed-system-discussion.md#q-006-安全に終了できるの意味) | A: 含む。終了を依頼し、猶予の後に強制終了する | なし | 新規に決定 |
| 2026-12-05 11:54 | [Q-022](261204-managed-system-discussion.md#q-022-終了の依頼から強制終了までの猶予時間の決め方) | A: 呼び出し側が時間幅で指定する。0 は依頼せずに強制終了する | なし | 決定を補足 (猶予時間の決め方) |

## LADR-007 終了要求の中継

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

子を別のプロセス グループに入れると、端末の Ctrl-C が子へ届かなくなります。親が受けた終了要求を起動したプロセスへ中継するか、中継する場合はどの方式で実現するかを決める必要がありました。

### 得られた事実

- 端末が生成したシグナルは、フォアグラウンドのプロセス グループへ送られます ([setpgid(2)](https://man7.org/linux/man-pages/man2/setpgid.2.html))。`CREATE_NEW_PROCESS_GROUP` を指定すると、新しいグループ内の全プロセスで Ctrl-C が無効になります ([Process Creation Flags](https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags))。
- `cplat_shutdown_request_register()` は、終了要求で、登録したコールバックを LIFO の順に 1 回だけ実行します。登録を解除する関数はありません (`prod/include/cplat/runtime/shutdown.h`)。
- 終了処理のハンドラーは、`cplat_shutdown_register()` と `cplat_shutdown_request_register()` が呼ぶ `prepare_shutdown()` の中で、`signal()` (Linux の `SIGINT` と `SIGTERM`) と `SetConsoleCtrlHandler()` (Windows) により設置されます (`prod/libsrc/cplat/runtime/shutdown.c` の 520 行目から 530 行目。2026-12-05 に cplat `309b218b` で確認)。
- 終了要求コールバックが登録されていない場合、Linux のハンドラーは終了コールバックを実行した後、シグナルの扱いを既定に戻して同じシグナルを再送出し、Windows のハンドラーは終了コールバックを実行した後に `FALSE` を返して OS の既定の処理 (`ExitProcess`) に委ねます。登録されている場合は、コールバックを呼んで戻り、親は動き続けます。2 回目以降の終了要求では何もしません (`shutdown.c` の `shutdown_signal_handler()`、`shutdown_console_ctrl_handler()`、`invoke_shutdown_request_callbacks_once()`。2026-12-06 に cplat `538eab3b` で確認)。
- Windows のコンソール制御ハンドラーは、OS が作る新しいスレッドで実行されます。`CTRL_C_EVENT` と `CTRL_BREAK_EVENT` には戻るまでの時間の上限がなく、`CTRL_CLOSE_EVENT`、`CTRL_LOGOFF_EVENT`、`CTRL_SHUTDOWN_EVENT` には上限 (既定は 5000[ms]、サービスのプロセスの `CTRL_SHUTDOWN_EVENT` は 20000[ms]) があります ([HandlerRoutine](https://learn.microsoft.com/en-us/windows/console/handlerroutine))。

### 決定

- 親が受けた終了要求を、起動したプロセスへ中継する機能を含めます。
- 中継は、同期の実行 (`cplat_process_run_sync()` と、`system()` の置き換えの関数) の待機中だけ自動で行います。非同期の起動 (`cplat_process_start()`) では中継せず、呼び出し側が自分の終了要求コールバックから終了させます。
- 同期の実行のうち中継するのは、子孫の管理を有効にした実行と、文字列の入口の実行だけです。子孫の管理を有効にしない同期の実行では、子は親と同じプロセス グループにいて、端末の Ctrl-C が直接届くため、中継しません。
- 中継の対象の同期の実行を初めて呼んだ時点で、終了処理のシグナル ハンドラー (Linux の `SIGINT` と `SIGTERM`、Windows のコンソール制御ハンドラー) が未設置であれば設置します。アプリケーションが独自に設置していたハンドラーが置き換わる旨を、API 仕様に記載します。
- 中継で子へ送るのは終了の依頼で、猶予の後の強制終了は、呼び出し側が指定した猶予時間に従います (LADR-006)。
- 終了要求コールバックを登録していない親が、中継の対象の同期の実行の待機中に終了要求を受けた場合は、親の終了を保留し、子の終了 (終了の依頼、猶予、強制終了、回収) を見届けてから、既存の手順 (終了コールバックの実行の後、Linux は同じシグナルで終了、Windows は OS の既定の処理で終了) で親が終了します。終了要求コールバックを登録している親の動作は変えません。

- 終了要求コールバックを登録していない親が終了要求を受けてから終了するまでの間に、ほかのスレッドが中継の対象の同期の実行を新しく呼んだ場合は、起動せずに `CPLAT_ERR_CANCELED` を返します。保留は延びません。中継の対象でない同期の実行と `cplat_process_start()` は、既存の動作のままです。

Windows の `CTRL_CLOSE_EVENT`、`CTRL_LOGOFF_EVENT`、`CTRL_SHUTDOWN_EVENT` (戻るまでの時間に OS の上限があるイベント) での子の終了のさせ方は、LADR-016 に記録します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-007](261204-managed-system-discussion.md#q-007-端末の-ctrl-c-の扱い) | A: 親が受けた終了要求を、起動したプロセスへ中継する機能を含める | なし | 新規に決定 |
| 2026-12-05 12:29 | [Q-026](261204-managed-system-discussion.md#q-026-終了要求の中継の方式) | A: 同期の実行の待機中だけ自動で中継し、非同期の起動では中継しない | なし | 決定を補足 (中継の方式) |
| 2026-12-05 16:23 | [Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認) | A: 3 点とも、この解釈でよい (解釈 1: 中継は、子孫の管理を有効にした同期の実行と、文字列の入口だけで行う) | なし | 決定を補足 (中継の対象を限定) |
| 2026-12-05 17:04 | [Q-032](261204-managed-system-discussion.md#q-032-終了要求の中継のためのシグナル-ハンドラーの設置) | A: 初めて呼んだ時点で、未設置であれば設置する (独自のハンドラーは置き換わる旨を API 仕様に記載する) | シグナル ハンドラーに関する制約を、cplat 内の 1 つのドキュメントに集約して記載しておきたい。(Windows バージョンの前提でも、1 つのファイルに環境制約を記載した。cplat の前提というドキュメントがあってもよい) | 決定を補足 (ハンドラーの設置を確定)。補足の文書への集約は LADR-015 に記録 |
| 2026-12-06 11:15 | [Q-034](261204-managed-system-discussion.md#q-034-中継の対象の実行中に終了要求コールバックを登録していない親が終了要求を受けた場合の扱い) | C: 登録していない親も、中継の対象の実行中は終了を保留し、子の終了を見届けてから既存の手順で終了する | なし | 決定を補足 (登録していない親の終了の保留) |
| 2026-12-06 13:05 | [Q-038](261204-managed-system-discussion.md#q-038-終了を保留している間に始まった中継の対象の同期の実行の扱い) | B: 起動せずに `CPLAT_ERR_CANCELED` を返す | なし | 決定を補足 (終了を保留している間に新しく呼ばれた実行の扱い) |

## LADR-008 起動ユーザー指定との組み合わせ

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

起動するユーザーを指定した起動 (`identity`) と、子孫まで終了させる機能を組み合わせた場合の扱いを決める必要がありました。Windows では、起動経路によってジョブへの入れ方が変わります。

### 得られた事実

- 既存の実装は、`CreateProcessW` と `CreateProcessAsUserW` に属性リストを渡しています。`CreateProcessWithTokenW` と `CreateProcessWithLogonW` には渡していません (`process.c`)。
- `CreateProcessWithTokenW` は、属性リストによるジョブの指定をエラー 87 で受け付けませんでした (2026-12-04 の実機確認 T7b)。`CREATE_SUSPENDED` は実際に効き、一時停止の間にジョブへ割り当ててから再開し、`TerminateJobObject` で終了させられました (T7c)。孫を起動させての確認は行っていません。
- `CreateProcessWithLogonW` の動作は確認していません (LADR-001)。
- Q の Context は、選択肢 A の「起動と同時にジョブへ入れられる経路」を、一時停止の間に割り当てられる経路を含むものとして読むよう記載しています。

### 決定

起動と同時にジョブへ入れられる経路 (一時停止の間に割り当てられる経路を含みます) だけを対象にします。それ以外の経路との組み合わせは、起動せずにエラーを返します。Windows の `CreateProcessWithLogonW` の経路 (名前とパスワードによる指定) と子孫の管理の組み合わせは、起動せずにエラーを返します。`CreateProcessWithTokenW` の経路は、一時停止した状態で起動し、ジョブへ割り当ててから再開する方法で、対象に含めます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-008](261204-managed-system-discussion.md#q-008-起動ユーザー指定との組み合わせ) | A: 起動と同時にジョブへ入れられる経路だけを対象にする。それ以外の経路との組み合わせは、起動せずにエラーを返す | なし | 新規に決定 |
| 2026-12-05 16:23 | [Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認) | A: 3 点とも、この解釈でよい (解釈 3: `CreateProcessWithLogonW` の経路との組み合わせはエラーにし、`CreateProcessWithTokenW` の経路は一時停止の間の割り当てで対象に含める) | なし | 決定を補足 (経路ごとの扱いを確定) |

## LADR-009 新しい指定の持たせ方

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

子孫の管理や終了の依頼といった新しい指定を、既存の `cplat_process_options` に持たせるか、新しい関数の引数として渡すかを決める必要がありました。

### 得られた事実

- `cplat_process_options` は、呼び出し側が確保する構造体で、サイズを示す項目と予約フィールドを持ちません (`prod/include/cplat/runtime/process.h`)。
- 共通コーディング規範は、再コンパイルで解消する構造体について、必要なメンバーを直接追加することを第一選択とし、予約フィールドを置かないと定めています (`app/general/docs/coding-guideline.md` の「予約フィールド」)。

### 決定

既存の `cplat_process_options` に項目を追加します。ゼロ初期化は現在の動作のままとします。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-010](261204-managed-system-discussion.md#q-010-既存の起動オプションとの関係) | A: 既存の `cplat_process_options` に項目を追加する。ゼロ初期化は現在の動作のままとする | なし | 新規に決定 |

## LADR-010 標準出力の取り込み

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

起動したコマンドの標準出力を受け取る機能を今回の範囲に含めるか、含める場合は取り込んだ出力をどう呼び出し側へ渡すかを決める必要がありました。

### 得られた事実

- 機能仕様 (`docs/functional-spec/runtime.md`) は、「標準入出力のリダイレクトと子プロセスとの対話」を適用範囲外としています。
- `cplat_process_stdio_mode` は、継承、null デバイス、OS のハンドルの指定の 3 種類です (`process.h`)。
- `cplat_elevated_process_run_piped()` は、標準出力と標準エラー出力を、コールバック (`cplat_elevated_process_output_fn`) へ実行中に順次渡します。コールバックは、呼び出したスレッドから呼ばれます (`prod/include/cplat/runtime/elevated_process.h`)。

### 決定

- 標準出力の取り込みを今回の範囲に含めます。機能仕様の適用範囲外の記載を改めます。
- 標準出力と標準エラー出力を、呼び出し側が指定したコールバックへ、実行中に順次渡します。cplat は出力をため込みません。
- 取り込みは、同期の実行だけで使えます。`cplat_process_start()` (非同期の起動) で取り込みを指定した場合は、引数の誤りとしてエラーを返します。非同期の起動で出力を受け取る場合は、既存の OS のハンドルの指定 (`CPLAT_PROCESS_STDIO_NATIVE_HANDLE`) を使います。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-011](261204-managed-system-discussion.md#q-011-標準出力の取り込み) | B: 含める (推奨は A: 含めない) | なし | 新規に決定 |
| 2026-12-05 12:18 | [Q-027](261204-managed-system-discussion.md#q-027-標準出力の取り込みの受け渡し方) | A: 標準出力と標準エラー出力を、指定したコールバックへ実行中に順次渡す | なし | 決定を補足 (受け渡し方) |
| 2026-12-05 16:23 | [Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認) | A: 3 点とも、この解釈でよい (解釈 2: 取り込みは同期の実行だけで使え、非同期の起動で指定した場合は引数の誤りとする) | なし | 決定を補足 (取り込みの対象を限定) |

## LADR-011 シグナルの設定と終了の理由の伝え方

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

Linux の `system()` が待機中に行うシグナルの設定変更を、追加する関数でも行うかを決める必要がありました。期限切れ、シグナルによる終了、通常の終了を、呼び出し側へどう区別して伝えるかも決める必要がありました。

### 得られた事実

- Linux の `system()` は、コマンドの終了を待つ間、呼び出し元で `SIGINT` と `SIGQUIT` を無視し、`SIGCHLD` をブロックします ([system(3)](https://man7.org/linux/man-pages/man3/system.3.html))。
- 既存の `cplat_process_run_sync()` は、通常の終了では終了コードを格納して `CPLAT_OK` を返し、期限切れでは `CPLAT_ERR_TIMEOUT` を返します (`process.h`)。Linux でシグナルにより終了した子は、終了コードを -1 として記録します (`process.c` の `reap_child_nowait()`)。

### 決定

- `system()` と同じシグナルの設定変更は行いません。呼び出し元のシグナルの設定は変更しません。このことを API 仕様 (公開ヘッダーの Doxygen コメント) で言及します。
- 終了の理由の伝え方は、既存の `cplat_process_run_sync()` と同じにします。終了の理由やシグナルの番号を返す出力は追加しません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-015](261204-managed-system-discussion.md#q-015-system-関数のシグナル処理の再現) | A: 行わない。呼び出し元のシグナルの設定は変更しない | API 仕様で言及しておくこと。 | 新規に決定 (補足に従い、API 仕様での言及を決定に含めた) |
| 2026-12-05 11:54 | [Q-025](261204-managed-system-discussion.md#q-025-終了の理由の伝え方) | A: 既存の `cplat_process_run_sync()` と同じにする | なし | 決定を補足 (終了の理由の伝え方) |

## LADR-012 テストの手段

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

「期限切れの後に子孫が残らないこと」を、実際にプロセスを起動する単体テストで確認するかを決める必要がありました。新しく呼ぶ OS の関数の失敗の経路を、どの手段でテストするかも決める必要がありました。

### 得られた事実

- `processTest.cc` には、Linux で `/bin/sh` を、Windows で `cmd.exe` を実際に起動するテストの前例があります (全体管理文書の「既存の規範と機能仕様との関係」)。
- `framework/testfw/include` と `framework/testfw/libsrc` に、`CreateJobObjectW`、`AssignProcessToJobObject`、`TerminateJobObject`、`setpgid` の mock はありません。`GenerateConsoleCtrlEvent` は `processController.h` と `processController_windows.cc` が使うだけです (2026-12-05 に検索して確認)。

### 決定

- 「期限切れの後に子孫が残らないこと」を、実際にプロセスを起動する単体テストで、Linux と Windows の双方で確認します。受入条件に含めます。
- 新しく呼ぶ OS の関数の失敗の経路は、testfw に mock を加えて単体テストで確かめます。
- Windows の時間の上限があるコンソール制御イベントでの判定 (LADR-016) のために、testfw に `SystemParametersInfoW` の mock を加え、上限に収まる経路と収まらない経路の両方を単体テストで確かめます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-014](261204-managed-system-discussion.md#q-014-実プロセスを起動するテスト) | A: 含める。Linux と Windows の双方で確認する | なし | 新規に決定 |
| 2026-12-05 11:54 | [Q-021](261204-managed-system-discussion.md#q-021-新しく呼ぶ-os-の関数の-mock-の用意) | A: testfw に mock を加え、失敗の経路を単体テストで確かめる | なし | 決定を補足 (失敗の経路のテストの手段) |
| 2026-12-06 13:05 | [Q-037](261204-managed-system-discussion.md#q-037-windows-の時間の上限があるコンソール制御イベントでの終了の保留) | B: 実行時に OS の上限を取得し、猶予と回収の上限が収まる場合は保留して見届け、収まらない場合は直ちに強制終了する | なし | 決定を補足 (検討用 Markdown の Assessment のとおり、`SystemParametersInfoW` の mock を用意し、両方の経路を単体テストで確かめる) |
| 2026-12-06 13:25 | [Q-039](261204-managed-system-discussion.md#q-039-時間の上限に収まるかの判定で差し引く余裕)、[Q-040](261204-managed-system-discussion.md#q-040-ctrl_shutdown_event-で取得する上限) | A: 固定の 1000[ms] を差し引く。A: SCM へ接続したプロセスはサービスの上限、それ以外は通常の上限 | なし | LADR-016 に補足 |

## LADR-013 既存の外部コマンドの実行の置き換え

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

cplat の中にある既存の外部コマンドの実行を、今回の範囲で新しい関数へ置き換えるかを決める必要がありました。

### 得られた事実

- `prod/libsrc/cplat/service/service_linux.c` の `run_command()` (772 行目) は、`cplat_process_run_sync()` を無期限の待機で呼びます。`run_command()` の呼び出しは 5 か所です (2026-12-05 に cplat `55a19892` で確認)。
- 同じファイルの `get_systemd_major_version()` (826 行目) は、`popen("systemctl --version", "r")` で出力の 1 行目を読み取ります (同上)。
- `run_command()` の呼び出しで実行するのは、`daemon-reload` (2 か所)、`enable`、`stop`、`disable` です (同上)。
- `systemctl stop` は、`--no-block` を付けない限り、停止のジョブの完了まで待ちます ([systemctl(1)](https://www.freedesktop.org/software/systemd/man/latest/systemctl.html))。cplat が生成する unit は `TimeoutStopSec=` を指定しないため、停止の上限は systemd の既定の `DefaultTimeoutStopSec=` (90 秒。`service_linux_events.c` の `SVC_SYSTEMD_DEFAULT_TIMEOUT_STOP_MS`) に従います。上限を過ぎると systemd は `SIGKILL` を送ってさらに待ちます ([systemd.kill(5)](https://www.freedesktop.org/software/systemd/man/latest/systemd.kill.html))。最悪の場合の待ち時間は、実機で確かめていません。

### 決定

`service_linux.c` の 2 か所の外部コマンドの実行を、今回の範囲で新しい関数へ置き換えます。`popen()` の置き換えは、標準出力の取り込み (LADR-010) で受け取ります。置き換えた外部コマンドの実行には、有限の期限を設けます。期限は、`systemctl stop` が 200 秒、ほかのコマンド (`daemon-reload`、`enable`、`disable`、`--version`) が 30 秒です。期限切れの後、終了を依頼してから強制終了するまでの猶予時間は 5 秒です。値は `service_linux.c` の名前つきの定数にします。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-024](261204-managed-system-discussion.md#q-024-cplat-の中の既存の外部コマンドの実行の置き換え) | A: 今回の範囲で置き換える (推奨は B: 置き換えず、残課題一覧に記録する) | なし | 新規に決定 |
| 2026-12-05 16:23 | [Q-030](261204-managed-system-discussion.md#q-030-service_linuxc-の外部コマンドの実行の期限) | B: 有限の期限を設ける (値と扱いは最終仕様の案で示す) | なし | 決定を補足 (有限の期限を設ける。値は最終仕様の承認で確定) |
| 2026-12-06 11:15 | [Q-033](261204-managed-system-discussion.md#q-033-systemctl-の実行の期限と猶予時間の値) | A: `stop` は 200 秒、ほかは 30 秒、猶予は 5 秒 | なし | 決定を補足 (期限と猶予時間の値を確定) |

## LADR-014 前提とする環境の記載先

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

ジョブの指定が Windows 10 と Windows Server 2016 以降を前提にすることに関連して、ユーザーから、cplat 全体としての前提を 1 つの文書に明記すべきとの補足がありました。その記載先を決める必要がありました。

### 得られた事実

- cplat 全体の前提とする環境をまとめた文書はありません。`app/cplat/docs/platform-requirements.md` は存在しません (2026-12-05 に確認)。
- 前提の記載は、`docs/api-cheatsheet.md` の 461 行目と 479 行目 (glibc 2.28)、`docs/account-session-manual-verification.md` の 36 行目 (Windows 10 または 11) に散らばっています (同上)。

### 決定

新しい文書 `app/cplat/docs/prerequisites.md` (題名は「cplat の前提」) を設け、その「前提とする環境」の節に、対応する OS と最小の版、C ランタイムやライブラリの前提を 1 か所にまとめます。`README.md` と機能仕様から参照します。既存の散らばった記載は、この文書への参照に置き換えます。Windows 10 と Windows Server 2016 以降という前提も、この文書に記載します。`app/cplat/docs/platform-requirements.md` は作りません。

同じ文書の「アプリケーションへの制約」の節には、シグナル ハンドラーの制約を記載します (LADR-015)。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:54 | [Q-017](261204-managed-system-discussion.md#q-017-windows-でジョブへ入れる方法) | A: 起動時に属性リストで指定する。Windows 10 と Windows Server 2016 以降を前提にする | cplat のドキュメントには、cplat 全体としての前提を 1 つのドキュメントに明記すべきと考えます。 | 新規に決定 (1 つの文書に明記する。記載先は未定) |
| 2026-12-05 12:18 | [Q-028](261204-managed-system-discussion.md#q-028-cplat-の前提とする環境の記載先) | A: 新しい文書 `platform-requirements.md` を設け、既存の記載をここへの参照にする | なし | 決定を補足 (記載先を確定) |
| 2026-12-06 11:15 | [Q-035](261204-managed-system-discussion.md#q-035-cplat-の前提の文書の名前と範囲) | A: `docs/prerequisites.md` (題名「cplat の前提」) の 1 つにまとめ、`platform-requirements.md` は作らない | なし | 決定を変更 (記載先を `platform-requirements.md` から `prerequisites.md` に変えた。[Q-032](261204-managed-system-discussion.md#q-032-終了要求の中継のためのシグナル-ハンドラーの設置) の補足でシグナル ハンドラーの制約も同じ文書へ集約することになり、環境の前提だけを表す名前と内容が合わなくなったため。既存の記載を参照へ置き換えることは変えない) |

## LADR-015 シグナル ハンドラーの制約の記載先

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

終了要求の中継のために cplat がシグナル ハンドラーを設置すると、アプリケーションが独自に設置していたハンドラーが置き換わります。この制約をどこに記載するかについて、ユーザーから補足がありました。

### 得られた事実

- cplat の前提とする環境の記載先は、LADR-014 で決めています。`app/cplat/docs/` に、cplat の前提をまとめた文書はありません (2026-12-05 に確認)。
- Windows の版の前提の既存の記載は、`prod/libsrc/cplat/console/README.md` の 155 行目 (「Windows 10 1903 未満はサポート対象外です。」) にもあります (2026-12-05 に確認)。
- cplat がシグナルを扱う箇所は、終了処理 (`shutdown.c`) のほかに、対話的プロンプトの `SIGWINCH` (`prompt_linux.c` の 105 行目) と、サービスの `pthread_sigmask()` (`service_linux.c` の 181 行目) があります (同上。`prod/libsrc` の検索による)。

### 決定

シグナル ハンドラーに関する制約 (cplat がハンドラーを設置する条件、アプリケーションの独自のハンドラーとの関係) は、cplat の中の 1 つの文書に集約して記載します。公開ヘッダーの Doxygen コメントからは、その文書を参照します。

記載先は、前提とする環境と同じ文書 `app/cplat/docs/prerequisites.md` (題名は「cplat の前提」。LADR-014) の「アプリケーションへの制約」の節です。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 17:04 | [Q-032](261204-managed-system-discussion.md#q-032-終了要求の中継のためのシグナル-ハンドラーの設置) | A: 初めて呼んだ時点で、未設置であれば設置する (独自のハンドラーは置き換わる旨を API 仕様に記載する) | シグナル ハンドラーに関する制約を、cplat 内の 1 つのドキュメントに集約して記載しておきたい。(Windows バージョンの前提でも、1 つのファイルに環境制約を記載した。cplat の前提というドキュメントがあってもよい) | 新規に決定 (1 つの文書に集約する。文書の名前と範囲は最終仕様の承認で確定) |
| 2026-12-06 11:15 | [Q-035](261204-managed-system-discussion.md#q-035-cplat-の前提の文書の名前と範囲) | A: `docs/prerequisites.md` (題名「cplat の前提」) の 1 つにまとめ、`platform-requirements.md` は作らない | なし | 決定を補足 (文書の名前と範囲を確定) |

## LADR-016 Windows の時間の上限があるコンソール制御イベントでの終了の保留

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

LADR-007 で、終了要求コールバックを登録していない親は、中継の対象の同期の実行の待機中に終了要求を受けると、終了を保留して子の終了を見届けてから終了すると決めました。Windows の `CTRL_CLOSE_EVENT`、`CTRL_LOGOFF_EVENT`、`CTRL_SHUTDOWN_EVENT` は、ハンドラーから戻るまでの時間に OS の上限があり、上限を過ぎると OS が親を終了させます。これらのイベントで子をどう終了させるかを決める必要がありました。

### 得られた事実

- 上限は、`CTRL_CLOSE_EVENT` が `SPI_GETHUNGAPPTIMEOUT` (既定 5000[ms])、`CTRL_LOGOFF_EVENT` が `SPI_GETWAITTOKILLTIMEOUT` (既定 5000[ms])、`CTRL_SHUTDOWN_EVENT` がサービスのプロセスでは `SPI_GETWAITTOKILLSERVICETIMEOUT` (既定 20000[ms])、それ以外では `SPI_GETWAITTOKILLTIMEOUT` (既定 5000[ms]) です。`CTRL_C_EVENT` と `CTRL_BREAK_EVENT` には上限がありません ([HandlerRoutine](https://learn.microsoft.com/en-us/windows/console/handlerroutine) の Timeouts。2026-12-06 に確認)。
- 3 つのパラメーターは `SystemParametersInfoW` (`User32.dll`) で取得でき、値はミリ秒の整数です。失敗した場合は 0 を返します ([SystemParametersInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow)。同日に確認)。
- `gdi32.dll` または `user32.dll` を読み込んだコンソール アプリケーションのハンドラーは、`CTRL_LOGOFF_EVENT` と `CTRL_SHUTDOWN_EVENT` で呼ばれません (Windows 7 から Windows 10。[SetConsoleCtrlHandler](https://learn.microsoft.com/en-us/windows/console/setconsolectrlhandler)。同日に確認)。cplat は `Shell32.lib` をリンクしています (`prod/libsrc/cplat/runtime/elevated_process.c` の 77 行目。同日に確認)。
- 保留して見届ける場合の最長の時間は、猶予時間と、強制終了の後の回収の上限 (`CPLAT_PROCESS_TERMINATE_WAIT_MS`、3000[ms]) の和です (検討用 Markdown の Q-037 の Context)。
- testfw に `SystemParametersInfoW` の mock はありません (同日に `framework/testfw/include` と `framework/testfw/libsrc` を検索して確認)。

### 決定

- 3 つのイベントのいずれかを受けた場合、ハンドラーの中で、イベントに対応するシステムのパラメーターを `SystemParametersInfoW` で取得します。
- 猶予時間と回収の上限の和が、取得した上限から余裕を差し引いた値に収まる場合は、保留して子の終了 (終了の依頼、猶予、強制終了、回収) を見届けてから、既存の手順へ進みます。収まらない場合は、終了の依頼と猶予なしでジョブを直ちに強制終了 (`TerminateJobObject`) してから、既存の手順へ進みます。
- 上限の取得に失敗した場合は、収まらない場合と同じく直ちに強制終了します。
- testfw に `SystemParametersInfoW` の mock を加え、上限に収まる経路と収まらない経路の両方を単体テストで確かめます (LADR-012)。

判定では、取得した上限から固定の 1000[ms] を差し引き、値は名前つきの定数にします (Q-039 A)。`CTRL_SHUTDOWN_EVENT` では、同じプロセスで `cplat_service_run()` が SCM のディスパッチャーへの接続に成功している場合は `SPI_GETWAITTOKILLSERVICETIMEOUT`、それ以外は `SPI_GETWAITTOKILLTIMEOUT` を取得します (Q-040 A)。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-06 13:05 | [Q-037](261204-managed-system-discussion.md#q-037-windows-の時間の上限があるコンソール制御イベントでの終了の保留) | B: 実行時に OS の上限を取得し、猶予と回収の上限が収まる場合は保留して見届け、収まらない場合は直ちに強制終了する (推奨は A: 保留せず直ちに強制終了する) | なし | 新規に決定 (検討用 Markdown の Assessment のとおり、上限の取得の API に testfw の mock を用意する。余裕の値と `CTRL_SHUTDOWN_EVENT` で取得するパラメーターは [Q-039](261204-managed-system-discussion.md#q-039-時間の上限に収まるかの判定で差し引く余裕) と [Q-040](261204-managed-system-discussion.md#q-040-ctrl_shutdown_event-で取得する上限) で決める) |

## LADR-017 実装で確定した細部の扱い

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

作業 4.4 から 4.8 の実装で、最終仕様から一意に決まらない扱いが 6 点見つかりました。実装の担当が仮に決めた扱いを確定させず、Q として回答を得ました。

### 得られた事実

- 最終仕様は、猶予時間の既定値と、0 より大きい値を指定できる条件だけを定め、負の値と無期限の扱いを定めていませんでした。
- 期限切れの手順の結果は `CPLAT_ERR_TIMEOUT` と定めていましたが、終了要求の中継の後に回収の上限を超えた場合の結果は定めていませんでした。
- `cplat_process_terminate()` は、子孫を管理するプロセスではグループまたはジョブの全体を終了させると定めていましたが、直接の子が終了済みの場合は定めていませんでした。
- 仮の実装には、Linux で終了要求とほぼ同時に新しい実行が待機中の一覧へ登録を始めると、`CPLAT_ERR_CANCELED` を返さずに親が終了する狭い競合がありました。
- SCM への接続の記録は、`service_main` の先頭で行い、ディスパッチャーが戻った後も消していませんでした。

### 決定

- 猶予時間に負の値や無期限を指定した場合は、`CPLAT_ERR_INVALID_ARGUMENT` を返し、子を起動しません (Q-041 A)。
- 終了要求の中継の後、回収の上限 (3000[ms]) の間に直接の子を回収できなかった場合は、`CPLAT_ERR_TIMEOUT` を返します (Q-042 A)。
- 子孫を管理するプロセスへの `cplat_process_terminate()` は、直接の子が終了済みでも、グループまたはジョブの全体を終了させます。Linux で該当するプロセスがない場合 (`ESRCH`) は成功とします (Q-043 A)。
- パイプや pidfd を使えない場合に子の終了を確かめる間隔は、10[ms] の名前つきの定数にします (Q-044 A)。
- 待機中の一覧への登録と、終了要求を受けたかの判定を不可分に行い (登録する側は排他ロックの中で、ロックを取れない Linux のシグナル ハンドラーとの間は 1 語の比較交換で順序を定める)、終了要求とほぼ同時に始まった中継の対象の同期の実行も、必ず子を起動せずに `CPLAT_ERR_CANCELED` を返します (Q-045 B)。
- SCM への接続の記録は、ディスパッチャーが戻った後も保ち、一度接続したプロセスは `CTRL_SHUTDOWN_EVENT` でサービスの上限を使い続けます (Q-046 A)。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-06 21:12 | [Q-041](261204-managed-system-discussion.md#q-041-猶予時間に負の値や無期限を指定した場合の扱い)、[Q-042](261204-managed-system-discussion.md#q-042-終了要求の中継の後に子を回収できなかった場合の結果)、[Q-043](261204-managed-system-discussion.md#q-043-直接の子が終了した後の子孫の終了の依頼)、[Q-044](261204-managed-system-discussion.md#q-044-パイプや-pidfd-を使えない場合の確認の間隔)、[Q-045](261204-managed-system-discussion.md#q-045-終了要求とほぼ同時に始まった実行の扱い)、[Q-046](261204-managed-system-discussion.md#q-046-scm-への接続の記録をディスパッチャーが戻った後も保つか) | Q-041 A、Q-042 A、Q-043 A、Q-044 A、Q-045 B、Q-046 A (いずれも推奨) | なし | 新規に決定 (Q-045 B は実装の修正を伴う) |
