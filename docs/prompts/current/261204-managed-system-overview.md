<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-09 06:26:23 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53QX58Mr98Ysb42caFt
稼働 OS: Linux (WSL)
下流文書: `261204-managed-system-discussion.md` (検討用 Markdown)、`261204-managed-system-lightadr.md` (簡易 ADR)、`261204-managed-system-design.md` (最終仕様)、`261204-managed-system-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS の `← **CURRENT**` の項目から再開します。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。`← **CURRENT**` の項目は処理が中止された項目である場合があり、どこまで進んでいたかは文書だけでは分かりません。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。`← **CURRENT**` がなく、作業 WBS がすべて完了 (✅) であれば、この案件の合意フローは完了しています。
-->

# 261204 管理された system 関数 全体管理

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261204-managed-system-discussion.md`) に、決定事項は簡易 ADR (`261204-managed-system-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: 261204-managed-system

検討用 Markdown の版: 14

状態: 完了 (第 3 ゲートで成果物を承認。今回対策しなかった項目は残課題一覧に記載)

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

項目 4 の作業対象は、最終仕様の案の「実装の段階分け」に合わせて、2026-12-05 に見直しました。最終仕様の承認の後に確定します。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 既存の子プロセス API (`prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c`) と機能仕様 (`docs/functional-spec/runtime.md`) の調査
    - ✅ 1.2. 論点の抽出と確認項目 (Q-001 から Q-015) の作成
    - ✅ 1.3. ユーザー回答の受付と記録 (2026-12-05 16:33 に追加の Q の回答を記録。全 Q が解決済み)
    - ✅ 1.4. 回答の検証、簡易 ADR (`261204-managed-system-lightadr.md`) への決定事項の反映、WBS の見直し (Q-001 から Q-038 の決定事項を LADR-001 から LADR-016 へ反映済み)
    - ✅ 1.5. 調査結果で引用した OS 仕様の出典 URL を開き、記載内容と一致することを確認
    - ✅ 1.6. 前提の詳細調査 (`process.c` の未読部分、終了処理、機能仕様、規範、既存の `system()` 利用箇所、テスト構成) と、調査結果の文書への反映 (Q-016 から Q-019 を追加)
    - ✅ 1.7. 出典で確認できなかった事項の Windows での実機確認 (2026-12-04 にユーザーが対話で実施を指示。[Q-019](261204-managed-system-discussion.md#q-019-実機での事前確認))。`CreateProcessWithLogonW` の動作は、[Q-020](261204-managed-system-discussion.md#q-020-起動ユーザー指定の経路の追加確認) の回答により確認の対象外としました。
    - ✅ 1.8. WSL 側での検討文書といまの cplat (`797d22a3`) の照合と、不足していた論点の確認項目 ([Q-021](261204-managed-system-discussion.md#q-021-新しく呼ぶ-os-の関数の-mock-の用意) から [Q-025](261204-managed-system-discussion.md#q-025-終了の理由の伝え方)) の追加 (2026-12-05)
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認
    - ✅ 2.2. 方針・前提条件の合意確定
- ✅ 3. 最終仕様の作成と承認の受付
    - ✅ 3.1. `261204-managed-system-design.md` の作成
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート) (2026-12-06 14:33 にユーザーが承認)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. testfw の mock の追加 (`framework/testfw/include/mock_windows.h`、`include/mock_unistd.h`、`libsrc/mock_libc/` の新しい mock)
    - ✅ 4.2. cplat の前提の文書の新設 (`docs/prerequisites.md`。題名は「cplat の前提」。`docs/platform-requirements.md` は作らない) と、既存の記載 (`prod/libsrc/cplat/console/README.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md`、`docs/README.md`) の参照への置き換え
    - ✅ 4.3. 機能仕様 (`docs/functional-spec/runtime.md`) の更新 (機能要件の行の追加、「プロセスと権限昇格」の節、「適用範囲外」、「前提と制約」)
    - ✅ 4.4. 子孫の管理と段階的な終了 (`prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c`、`test/src/libcplatTest/runtime/processTest/`、`docs/api-cheatsheet.md`)
    - ✅ 4.5. シェルへの回送、バッチ ファイルの規則、文字列の入口 (`process.h`、`process.c`、`mock_cplat`、`test/src/libcplatTest/exportTest/exportTest.cc`、`processTest`、`docs/api-cheatsheet.md`)
    - ✅ 4.6. 出力の取り込み (`process.h`、`process.c`、`processTest`、`docs/api-cheatsheet.md`)
    - ✅ 4.7. 終了要求の中継 (`process.c`、`prod/libsrc/cplat/runtime/shutdown.c`、`processTest`、`shutdownTest`)
    - ✅ 4.8. `prod/libsrc/cplat/service/service_linux.c` の置き換えと、`test/src/libcplatTest/service/serviceLinuxTest/serviceLinuxTest.cc` の更新
    - ✅ 4.9. ルートのサブモジュールの参照の更新と、`app/process-orchestration-sample` の再ビルドの確認
    - ✅ 4.10. 実装で確定した細部 (Q-041 から Q-046) の反映と、Q-045 B の競合の修正 (`prod/libsrc/cplat/runtime/shutdown.c`、`process.c`、`shutdownTest`。AC-34)
    - ✅ 4.11. 局所テストおよび機械的検証 (`text_style_jp.py` など) の実施。Linux の局所テストは WSL 側で実施します。Windows/MSVC でしか確かめられない検証 (ジョブ オブジェクト、`cmd.exe` 経由の実行、バッチ ファイルの引数、終了の依頼、エクスポート テストの Windows の表) は、4.8 の後に Windows 側のセッションへ 1 回依頼します (修正を CI run 47706330277 で確認中) (11:0x CI run 47706330277 は全ジョブ成功。Windows の processTest は 62 件合格、スキップ 0 件 (コンソール制御イベントのテストも実行)。docs-warns の cplat の doxy_internal.warn 2 件 (console/README.md の前提の文書へのリンク) は cplat 010746bb で GitHub の URL へ直し、手元の make doxy で 0 件を確認)
    - ✅ 4.12. 受入条件 (AC-01 から AC-34) への適合確認 (11:1x AC-25 以外は合格。AC-25 は CI (ルート a9aa57cd) で docs-warns が空になることを確認する) (16:10 CI 47733193496 (ルート a9aa57cd) が全ジョブ成功し、警告のアーティファクトなし、注釈なし (AC-25 合格))
    - ✅ 4.13. 簡易 ADR の最終確認 (11:2x LADR-001 から LADR-017 が案件終了時点の決定であることを確認 (LADR-017 は Q-045 B の修正に合わせて「不可分に」へ更新済み))
    - ✅ 4.14. 残課題一覧 (`261204-managed-system-backlog.md`) の再構築と整理 (11:18 BL-001 と BL-002 を起票できる詳細度に整理 (優先度を中に評価)。整理状態を整理済みへ)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (16:10 全案件の作業の完了時に、ほかの案件とまとめて提示する (ユーザーの指示)) (06:26 一括提示を実施)
    - ✅ 5.2. 対話セッションにおける成果物の承認の受付 (06:26 ユーザーが対話で「承認」と回答)

## 対象と参照資料

対象成果物: 最終仕様 (`261204-managed-system-design.md`) の「書き込み先のファイル」のとおりです (「対象成果物と合意版」に要約)

今回の対象範囲: `app/cplat` に、次の 2 つを Linux と Windows の双方で実現するラッパーを追加することです。ユーザーの依頼 (2026-12-04) の文面をそのまま要件として扱います。

- タイムアウトつきの system 関数 (安全に終了できる、管理された system 関数)
- 実行体なら直接、そうでない場合はシェル経由での実行

書き込み可能な検討文書: この文書、検討用 Markdown (`261204-managed-system-discussion.md`)、簡易 ADR (`261204-managed-system-lightadr.md`)

進行の指揮: 2026-12-05 から、WSL 側のセッションが指揮します (ユーザーの指示)。検討文書は Windows 側のセッションが作成しました。Windows でしか確かめられない検証は、Windows 側のセッションへ依頼します。

参照資料と版: Git コミット `90b12dec` (ルート。この時点の cplat は `2c2fd359`) 時点の次の資料です。2026-12-05 に cplat `797d22a3` と照合し、Q-001 から Q-018 の **Context** が内容の面で整合することを確かめました。空行の移行 (cplat `797d22a3`) により、この文書の `process.c` と `service_linux.c` の行番号は数行ずれています (例: `service_linux.c` の 765 行目は 772 行目、818 行目は 826 行目)。内容の変更はありません。

- [process.h](../../../prod/include/cplat/runtime/process.h) (全体)
- [process.c](../../../prod/libsrc/cplat/runtime/process.c) (1 行目から 1588 行目、1692 行目から 1809 行目、1922 行目から 1950 行目、2023 行目から 2179 行目、2560 行目から 3419 行目)
- [process_internal.h](../../../prod/include_internal/cplat/runtime/process_internal.h) (全体)
- [shutdown.h](../../../prod/include/cplat/runtime/shutdown.h) (40 行目から 144 行目)
- [実行時支援の機能仕様](../../functional-spec/runtime.md) (全体)
- [共通コーディング規範](../../../../general/docs/coding-guideline.md) (予約フィールドの節と、バイナリ互換性に言及する箇所)
- [processTest.cc](../../../test/src/libcplatTest/runtime/processTest/processTest.cc) (テスト名の一覧と、3203 行目から 3237 行目)
- [cplat の AGENTS.md](../../../AGENTS.md)

`process.c` のうち、Linux の環境変数と標準入出力の設定 (1589 行目から 1691 行目、1811 行目から 1921 行目)、Windows の文字列バッファーの操作と環境変数ブロックの組み立て (1951 行目から 2022 行目、2180 行目から 2559 行目) は読んでいません。

### 実現性の調査結果

結論として、実現できます。ただし「安全に終了できる」をどこまで保証するかで、必要な実装と残る制約が変わります。Windows で起動ユーザーを指定する一部の経路は、出典だけでは実現性を判断できず、実機での確認が必要です。

以降の表の「確認」列は、記載の根拠を示します。「コード」はこのリポジトリのソースを読んで確認したこと、「出典」は末尾の出典の本文で確認したこと、「未確認」はエージェントの知識だけに基づくことを表します。

#### 既存の子プロセス API の動作

Table: 既存の子プロセス API の動作

| 項目 | 現在の動作 | 確認 |
| --- | --- | --- |
| 起動 (Linux) | `fork()` の後、子で ID の切り替え、`chdir()`、標準入出力の設定、`execve()` の順に行います。プロセス グループは変更しません。 | コード (`run_child_process()`) |
| コマンドの探索 (Linux) | `argv[0]` に `/` がなければ、子の環境の `PATH` を探索します。`ENOEXEC` の場合に `/bin/sh` で再実行しません。 | コード (`exec_with_path()`) |
| 起動 (Windows) | argv を `CommandLineToArgvW` の規則で引用して 1 本のコマンド ラインにし、`lpApplicationName` を `NULL` にして `CreateProcessW` を呼びます。 | コード (`build_command_line()`、`create_launch_process()`) |
| 作成フラグ (Windows) | `EXTENDED_STARTUPINFO_PRESENT` と `CREATE_UNICODE_ENVIRONMENT` だけです。プロセス グループ、ジョブ、一時停止の指定はありません。 | コード (`create_launch_process()`) |
| 属性リスト (Windows) | 属性を 1 個だけ確保し、継承するハンドルの一覧 (`PROC_THREAD_ATTRIBUTE_HANDLE_LIST`) に使っています。 | コード (`start_windows_process()`) |
| 起動ユーザーの指定 (Windows) | トークン指定は `CreateProcessAsUserW`、特権不足の場合だけ `CreateProcessWithTokenW`、資格情報の指定は `CreateProcessWithLogonW` を使います。後の 2 つは属性リストを渡していません。 | コード |
| 待機 | Linux は `pidfd_open` と `poll()`、使えない場合は 1[ms] 間隔の `waitpid(WNOHANG)` です。Windows は `WaitForSingleObject` です。 | コード (`process_wait_internal()`) |
| 強制終了 | Linux は直接の子へ `SIGKILL` を送ります。Windows は `TerminateProcess` を終了コード 1 で呼びます。どちらも終了の完了を待ちません。 | コード (`cplat_process_terminate()`) |
| 終了コード | Linux でシグナルにより終了した場合は -1 です。Windows で `INT_MAX` を超える終了コードは 1 に丸めます。 | コード (`reap_child_nowait()`、`wait_and_read_windows_exit_code()`) |
| 期限つきの実行 | `cplat_process_run_sync()` は、期限切れで強制終了し、3000[ms] を上限に回収を待ち、`CPLAT_ERR_TIMEOUT` を返します。終了コードの格納先は 1 のままです。 | コード |
| 終了要求の捕捉 | `cplat_shutdown_request_register()` で、`SIGINT`、`SIGTERM`、`CTRL_C_EVENT` などの終了要求を受けるコールバックを登録できます。 | コード (`shutdown.h`) |

#### リポジトリ内の利用状況

Table: 外部コマンドを実行している箇所

| 箇所 | 内容 | 確認 |
| --- | --- | --- |
| `cplat_process_start()` の利用 | `bench-tracer.c`、`process-orchestration-sample` の `orchestrator-parent/main.c` | コード |
| `cplat_process_run_sync()` の利用 | `service_linux.c` の 765 行目 (無期限の待機) | コード |
| `popen()` の利用 | `service_linux.c` の 818 行目 (`systemctl --version` の出力を読み取り) | コード |
| `system()` の利用 | 外部由来の `app/lua` と `app/sqlite` だけです。このリポジトリで管理するソースには、`system()` の呼び出しはありません。 | コード (`*.c`、`*.cc`、`*.cpp`、`*.h` を検索) |

#### 不足している機能と実現手段

Table: 不足している機能と OS ごとの実現手段

| 不足 | Linux の手段 | Windows の手段 | 確認 |
| --- | --- | --- | --- |
| 孫プロセスまで終了させる | 子を新しいプロセス グループに入れ、`kill()` に負の PID を渡してグループ全体へシグナルを送ります。 | ジョブ オブジェクトに入れ、`TerminateJobObject` でジョブ内の全プロセスを終了させます。子が `CreateProcess` で作るプロセスは、既定で同じジョブに入ります。 | 出典 (kill (2)、Job Objects、TerminateJobObject) |
| 強制終了の前に終了を依頼する | グループへ `SIGTERM` を送り、猶予の後に `SIGKILL` を送ります。 | `CREATE_NEW_PROCESS_GROUP` で起動し、`GenerateConsoleCtrlEvent` で `CTRL_BREAK_EVENT` を送ります。`CTRL_C_EVENT` は、特定のグループに限定して送れません。 | 出典 (GenerateConsoleCtrlEvent) |
| シェル経由で実行する | `/bin/sh -c <文字列>` を起動します。`system()` が実行する内容と同じです。 | `cmd.exe /d /s /c "<文字列>"` を起動します。`/s` は、文字列の最初と最後の引用符だけを取り除き、残りを変更しません。`/d` は AutoRun の実行を無効にします。 | 出典 (system (3)、cmd) |

Windows でジョブへ入れる方法は 2 つあります。

Table: Windows でプロセスをジョブへ入れる方法

| 方法 | 内容 | 条件 | 確認 |
| --- | --- | --- | --- |
| 起動時に指定する | 属性リストに `PROC_THREAD_ATTRIBUTE_JOB_LIST` を加えます。既存の属性リストの個数を 1 から 2 に増やす変更になります。 | Windows 10 と Windows Server 2016 以降 | 出典 (UpdateProcThreadAttribute) |
| 起動後に割り当てる | `CREATE_SUSPENDED` で起動し、`AssignProcessToJobObject` を呼んでから `ResumeThread` で再開します。 | 呼び出し元がすでにジョブに入っている場合は、Windows 8 と Windows Server 2012 以降が必要です。それより前は `ERROR_ACCESS_DENIED` で失敗します。 | 出典 (AssignProcessToJobObject、Process Creation Flags) |

このリポジトリで、Windows の最小対応バージョンを定めた記載は見つかりませんでした (`_WIN32_WINNT`、`NTDDI_VERSION`、`WINVER` を検索)。

#### OS の仕様による制約

Table: OS の仕様による制約

| 制約 | 内容 | 確認 |
| --- | --- | --- |
| Linux で子孫がグループを抜けられる | `setsid()` を呼んだプロセスは、新しいセッションと新しいプロセス グループの先頭になります。`setpgid()` は、自分自身を対象に呼べます。 | 出典 (setsid (2)、setpgid(2)) |
| 別グループの子には端末の Ctrl-C が届かない (Linux) | 端末が生成したシグナルは、フォアグラウンドのプロセス グループへ送られます。バックグラウンドのグループが端末から読むと、`SIGTTIN` で停止します。 | 出典 (setpgid(2)) |
| 別グループの子には Ctrl-C が届かない (Windows) | `CREATE_NEW_PROCESS_GROUP` を指定すると、新しいグループ内の全プロセスで Ctrl-C が無効になります。 | 出典 (Process Creation Flags) |
| 終了の依頼がコンソールを共有するプロセスにしか届かない (Windows) | `GenerateConsoleCtrlEvent` は、呼び出し元とコンソールを共有するプロセスへだけ通知します。 | 出典 (GenerateConsoleCtrlEvent) |
| ジョブから抜ける設定がある (Windows) | ジョブに `JOB_OBJECT_LIMIT_BREAKAWAY_OK` または `JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK` を設定した場合だけ、子がジョブから抜けられます。設定しなければ抜けられません。 | 出典 (Job Objects) |
| バッチ ファイルへの引数を安全に引用できない場合がある (Windows) | `cmd.exe` は独自の規則で引数を分割するため、通常の引用では引数がコマンドとして実行される場合があります (CVE-2024-24576)。Rust は、すべての場合に正しく引用する方法を見つけられず、安全に引用できない引数をエラーにしました。 | 出典 (Rust の告知) |
| シェルの場所が環境変数で変わる (Windows) | Windows の `system()` は、環境変数 `COMSPEC` と `PATH` でコマンド インタープリターを探します。 | 出典 (system, _wsystem) |
| `system()` がシグナルの設定を変える (Linux) | 実行中、呼び出し元のプロセスで `SIGCHLD` をブロックし、`SIGINT` と `SIGQUIT` を無視します。`system()` 自体は MT-Safe です。 | 出典 (system(3)) |

#### 実行体かどうかの判定

Table: 実行体かどうかの判定に関する事実

| 項目 | 内容 | 確認 |
| --- | --- | --- |
| Linux の判定 | `execve()` の失敗が `ENOEXEC` であれば、OS が直接実行できないファイルです。既存の `exec_with_path()` は、この場合に探索を打ち切って `ENOEXEC` を報告します。 | コード |
| Linux の `#!` 行つきスクリプト | カーネルが直接実行します。 | 未確認 |
| Windows のバッチ ファイル | 出典は、バッチ ファイルを実行するにはコマンド インタープリターを起動し、`cmd.exe` に `/c` とバッチ ファイル名を渡す必要があるとしています。 | 出典 (CreateProcessW) |
| Windows の拡張子の補完 | `CreateProcessW` は、ファイル名に拡張子がない場合に `.exe` だけを補います。探索順は、アプリケーションのディレクトリ、カレント ディレクトリ、システム ディレクトリ、Windows ディレクトリ、`PATH` です。 | 出典 (CreateProcessW) |
| 文字列の解析 | `cmd.exe` の引用符の扱いは、`/s` の有無、引用符の組の数、特殊文字の有無などの条件で変わります。 | 出典 (cmd) |

#### 既存の規範と機能仕様との関係

Table: 規範と機能仕様の関係する記載

| 項目 | 内容 | 確認 |
| --- | --- | --- |
| 構造体へのメンバー追加 | 共通コーディング規範は、再コンパイルで解消する構造体について、必要なメンバーを直接追加することを第一選択とし、予約フィールドを置かないと定めています。 | コード (`app/general/docs/coding-guideline.md` の「予約フィールド」) |
| 機能要件 | `CPLAT-RUNTIME-FUNC-004` は、子プロセスの起動、起動するユーザーの指定、完了待ち、終了状態の取得、強制終了を定めています。シェル経由の実行、子孫の終了、終了の依頼は含みません。 | コード (`runtime.md`) |
| 適用範囲外 | 「標準入出力のリダイレクトと子プロセスとの対話」と「強制終了またはクラッシュ時の後処理保証」を適用範囲外としています。 | コード (`runtime.md`) |
| 公開関数の追加に伴う作業 | `mock_cplat` への mock の追加、エクスポート テストの表の更新、`api-cheatsheet.md` の更新が必要です。 | コード (`app/cplat/AGENTS.md`) |
| テストの前例 | `processTest.cc` には、Linux で `/bin/sh` を実際に起動して `SIGTERM` を無視する子を強制終了するテストと、Windows で `C:\Windows\System32\cmd.exe` を起動するテストがあります。 | コード |

#### Windows での実機確認の結果

出典で確認できなかった事項を、2026-12-04 に試作プログラムで確認しました。

確認の条件は次のとおりです。

- OS: Windows 11 Pro for Workstations (バージョン 10.0.26300)
- コンパイラ: MSVC 14.50.35717 (x64)
- 権限: エージェントによる実行は管理者権限なし。T7a と T7b、T6d の 2 回目は、ユーザーが自分のターミナルで実行した結果です (2026-12-04 に出力を受領)。ユーザーの実行では `CreateProcessWithTokenW` が成功しているため、管理者権限のターミナルと推定しています。
- 環境変数: エージェントの実行環境では `NoDefaultCurrentDirectoryInExePath` が `1` に設定されています。
- 実行元: Claude Code の PowerShell ツール。試作プログラムはジョブに入っておらず、コンソールを持ちますが、コンソールのウィンドウはありません (`GetConsoleWindow()` が `NULL`、`CONIN$` は開けます)。
- 試作プログラム: セッション用の一時ディレクトリ `C:\Users\tetsuo\AppData\Local\Temp\claude\s\905171061966\scratchpad\managed-system-probe` の `probe.c` と `child.c`。リポジトリの管理対象ではなく、一時ディレクトリの掃除で消える場合があります。

各項目は 1 回から 2 回の実行結果です。繰り返し実行による安定性の確認は行っていません。

Table: Windows での実機確認の結果

| 番号 | 確認した内容 | 結果 |
| --- | --- | --- |
| T2 | 属性リストの `PROC_THREAD_ATTRIBUTE_JOB_LIST` でジョブを指定して起動し、子が孫を起動した後に `TerminateJobObject` を呼ぶ | 子と孫の両方がジョブに入り、両方が終了しました。継承ハンドルの一覧と同じ属性リストに併せて指定できました。 |
| T3 | ジョブを使わずに起動し、子へ `TerminateProcess` を呼ぶ | 子は終了し、孫は 2000[ms] 後も動き続けました。現在の `cplat_process_terminate()` と同じ状況です。 |
| T4 | `CREATE_SUSPENDED` で起動し、`AssignProcessToJobObject` の後に `ResumeThread` を呼ぶ | 割り当ては成功し、子と孫の両方がジョブに入り、`TerminateJobObject` で両方が終了しました。 |
| T2、T4 | `TerminateJobObject` が終了の完了を待つか | 待ちません。呼び出しは約 0.2[ms] で戻り、直後の時点では子と孫が終了していませんでした。2000[ms] 以内には終了しました。終了を待つ処理が別に必要です。 |
| T5a | `CREATE_NEW_PROCESS_GROUP` で起動した子へ `CTRL_BREAK_EVENT` を送る (標準入出力は継承) | 子のハンドラーが呼ばれました。 |
| T5b | 同じ確認を、標準入出力を NUL デバイスへ接続して行う | 子のハンドラーが呼ばれました。標準入出力の接続先は、通知の到達に影響しませんでした。 |
| T5c | `cmd.exe /d /s /c` を新しいグループで起動し、その子 (孫) がハンドラーを持つ | 孫のハンドラーが呼ばれ、`cmd.exe` は孫の終了コードで終了しました。通知はグループ内の孫へ届きました。 |
| T5d | `CREATE_NEW_PROCESS_GROUP` を指定せずに起動した子の PID を指定して `CTRL_BREAK_EVENT` を送る | `GenerateConsoleCtrlEvent` は成功を返しましたが、子のハンドラーは呼ばれませんでした。成功の戻り値は、通知の到達を意味しません。 |
| T6a | `lpApplicationName` を `NULL` にして、バッチ ファイルの完全なパスを `CreateProcessW` へ渡す | バッチ ファイルが実行されました。出典は `cmd.exe` を明示的に起動する必要があるとしていますが、この環境では直接渡しても実行されます。 |
| T6b | T6a と同じ渡し方で、引数 `a" & echo INJECTED & rem` を既存の `append_windows_quoted_arg()` と同じ規則で引用して渡す | `echo INJECTED` が別のコマンドとして実行されました。バッチ ファイルが受け取った引数は `"a\"` でした。 |
| T6c | `build.bat` だけがあるディレクトリで、`build` を渡す | `CreateProcessW` はエラー 2 (`ERROR_FILE_NOT_FOUND`) で失敗しました。 |
| T6d | 同じディレクトリで、パスなしの `build.bat` を渡す | 実行環境で結果が分かれました。ユーザーのターミナルでは、バッチ ファイルが実行されました。エージェントの実行環境では、`CreateProcessW` は成功しましたが、起動された `cmd.exe` が「内部コマンドまたは外部コマンドとして認識されていません」という内容のメッセージを出し、終了コード 1 で終了しました。エージェントの実行環境だけに環境変数 `NoDefaultCurrentDirectoryInExePath` が設定されており、これが原因と推定しています (この環境変数を外した再実行は行っていません)。パスなしのバッチ ファイル名は、環境変数によって実行の可否が変わります。 |
| T8 | `cmd.exe /d /s /c "echo "a b" & echo second"` と、`/s` を外した同じ文字列を実行する | どちらも `"a b"` と `second` を出力しました。この文字列では、`/s` の有無による差はありませんでした。 |
| T7a | 自プロセスのトークンを複製し、`CreateProcessWithTokenW` に `CREATE_SUSPENDED` を指定する | エージェントの実行環境では、エラー 1314 (`ERROR_PRIVILEGE_NOT_HELD`) で失敗しました。ユーザーのターミナルでは成功しました。起動したプロセスは、起動の時点ですでに別のジョブに入っていました。そのうえで、新しく作ったジョブへの `AssignProcessToJobObject` は成功しました。`CREATE_SUSPENDED` はエラーにならず受け付けられましたが、この確認の方法では、実際に一時停止したかどうかを判別できていません (T7c で確認しました)。 |
| T7c | `CreateProcessWithTokenW` に `CREATE_SUSPENDED` を指定し、起動の直後に目印のファイルを書く子を起動する。2000[ms] 後に目印の有無を確かめてから、ジョブへ割り当てて再開し、`TerminateJobObject` を呼ぶ (ユーザーのターミナルで実行) | 再開の前は目印がなく、実際に一時停止していました。起動の時点で別のジョブに入っていましたが、新しいジョブへの割り当ては成功し、割り当て後はそのジョブに入っていました。再開の後に目印が書かれ、`TerminateJobObject` でプロセスが終了しました。この経路でも、一時停止の間に割り当てる方法で、起動からジョブによる管理の開始までに隙間なく管理できます。孫を起動させての確認は行っていません。 |
| T7b | T7a に加えて、`EXTENDED_STARTUPINFO_PRESENT` と、ジョブを指定した属性リストを渡す | どちらの実行環境でも、エラー 87 (`ERROR_INVALID_PARAMETER`) で失敗しました。T7a が成功するユーザーのターミナルでも失敗したため、`CreateProcessWithTokenW` では、属性リストによるジョブの指定は使えません。原因が `EXTENDED_STARTUPINFO_PRESENT` と属性リストのどちらにあるかは、切り分けていません。 |

T6b の結果は、既存の `cplat_process_start()` に関係します。既存の Windows の実装は、`lpApplicationName` を `NULL` にし、T6b と同じ規則で引用したコマンド ラインを `CreateProcessW` へ渡します。`argv[0]` にバッチ ファイルを指定し、外部から受け取った文字列を引数に渡すと、同じ結果になると考えられます。`cplat_process_start()` を通した再現は行っていません ([Q-016](261204-managed-system-discussion.md#q-016-既存の起動関数でのバッチ-ファイルの扱い))。

最初の実行では、T5d の直後に試作プログラムの出力が途中で止まり、終了コード 1 で終了しました。T5d だけを単独で実行した場合は、正常に終了しました。原因は特定しておらず、再現もしていません。グループの先頭でない PID へ通知を送る操作は、動作が安定しない可能性があるものとして扱います。

#### 確認できていない事項

次の事項は、この環境の権限では確認できませんでした ([Q-020](261204-managed-system-discussion.md#q-020-起動ユーザー指定の経路の追加確認))。

- `CreateProcessWithLogonW` の動作 (一時停止した状態で起動できるか、起動後にジョブへ割り当てられるか)。別のユーザーの名前とパスワードが必要です。

次の事項は、試作の対象にしていません。

- コンソールを持たない親 (サービスなど) から `CTRL_BREAK_EVENT` を送った場合の動作。出典は、呼び出し元とコンソールを共有するプロセスへだけ通知するとしています。
- Windows 11 以外の版での動作。
- 既存の `append_windows_quoted_arg()` が、バックスラッシュの直後に二重引用符が続く引数を正しく引用するか。コードを読んだ範囲で疑いがあり、残課題一覧 (`261204-managed-system-backlog.md`) に記録しました。

#### 最初の調査結果からの訂正

2026-12-04 08:08 の版から、次の 2 点を訂正しました。

- 「`CreateProcessWithTokenW` と `CreateProcessWithLogonW` は属性リストを受け取らない」と断定していました。出典では確認できませんでした。その後の実機確認 (T7b) で、`CreateProcessWithTokenW` は属性リストによるジョブの指定を受け付けないことを確認しました。`CreateProcessWithLogonW` は確認していません。
- 「`system()` を複数のスレッドから呼ぶと、シグナルの設定の復元が競合する」と記載していました。出典は `system()` を MT-Safe としています。問題は競合ではなく、実行中にプロセス全体で `SIGINT` と `SIGQUIT` が無視されることです。

#### 出典

2026-12-04 に本文を取得して確認しました。

- [setpgid(2)](https://man7.org/linux/man-pages/man2/setpgid.2.html)
- [setsid(2)](https://man7.org/linux/man-pages/man2/setsid.2.html)
- [kill(2)](https://man7.org/linux/man-pages/man2/kill.2.html)
- [system(3)](https://man7.org/linux/man-pages/man3/system.3.html)
- [Job Objects](https://learn.microsoft.com/en-us/windows/win32/procthread/job-objects)
- [AssignProcessToJobObject](https://learn.microsoft.com/en-us/windows/win32/api/jobapi2/nf-jobapi2-assignprocesstojobobject)
- [TerminateJobObject](https://learn.microsoft.com/en-us/windows/win32/api/jobapi2/nf-jobapi2-terminatejobobject)
- [UpdateProcThreadAttribute](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute)
- [GenerateConsoleCtrlEvent](https://learn.microsoft.com/en-us/windows/console/generateconsolectrlevent)
- [Process Creation Flags](https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags)
- [CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw)
- [CreateProcessWithTokenW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithtokenw)
- [CreateProcessWithLogonW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw)
- [system, _wsystem](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/system-wsystem)
- [cmd](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/cmd)
- [CVE-2024-24576 に関する Rust の告知](https://blog.rust-lang.org/2024/04/09/cve-2024-24576/)

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 想定する呼び出し元と「安全に終了できる」の意味が回答で確定しました ([Q-001](261204-managed-system-discussion.md#q-001-想定する呼び出し元)、[Q-006](261204-managed-system-discussion.md#q-006-安全に終了できるの意味))。LADR-002、LADR-006 |
| 範囲・境界 | 確認済み | 終了させる範囲、起動ユーザー指定との組み合わせ、標準出力の取り込み、既存の起動関数でのバッチ ファイルの扱いが確定しました (LADR-004、LADR-005、LADR-008、LADR-010)。argv の入口は既存の関数とし、シェルへの回送は項目で有効にした場合だけ行います ([Q-029](261204-managed-system-discussion.md#q-029-argv-の入口とシェルへの回送の適用範囲)、LADR-003)。中継と取り込みの対象、資格情報の経路の扱いも確定しました ([Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認)、LADR-007、LADR-008、LADR-010) |
| 入力・根拠 | 確認済み | 出典 URL と Windows での実機確認の結果は確認済みです。`CreateProcessWithLogonW` は確認の対象外です (LADR-001)。Windows の最小の版は Windows 10 と Windows Server 2016 以降に確定し、記載先も確定しました (LADR-005、LADR-014) |
| 整合性・依存関係 | 確認済み | 新しい指定の持たせ方、シグナルの設定、終了の理由の伝え方が確定しました (LADR-009、LADR-011)。[Q-010](261204-managed-system-discussion.md#q-010-既存の起動オプションとの関係) と既存の API 仕様 (`process.h` の 228 行目) との整合は、[Q-029](261204-managed-system-discussion.md#q-029-argv-の入口とシェルへの回送の適用範囲) の回答で確かめました |
| 実現性・例外 | 確認済み | Q-039 A と Q-040 A を LADR-016 と最終仕様の「終了要求を受けた後の親の扱い」、AC-31 に反映 |
| 受入条件・検証 | 確認済み | 実プロセスを起動するテストを Linux と Windows の双方で行い、OS の関数の失敗の経路は testfw の mock で確かめます (LADR-012) |

## 質問一覧

各 Q の本文は検討用 Markdown にあります。

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261204-managed-system-discussion.md#q-001-想定する呼び出し元) | 想定する呼び出し元 | 解決済み | なし | [LADR-002](261204-managed-system-lightadr.md#ladr-002-想定する呼び出し元) |
| [Q-002](261204-managed-system-discussion.md#q-002-コマンドの受け取り方) | コマンドの受け取り方 | 解決済み | Q-001 | [LADR-003](261204-managed-system-lightadr.md#ladr-003-コマンドの受け取り方と実行経路) |
| [Q-003](261204-managed-system-discussion.md#q-003-文字列で受け取った場合の実行経路) | 文字列で受け取った場合の実行経路 | 解決済み | Q-002 | [LADR-003](261204-managed-system-lightadr.md#ladr-003-コマンドの受け取り方と実行経路) |
| [Q-004](261204-managed-system-discussion.md#q-004-シェルへ回す対象) | シェルへ回す対象 | 解決済み | Q-002 | [LADR-003](261204-managed-system-lightadr.md#ladr-003-コマンドの受け取り方と実行経路) |
| [Q-005](261204-managed-system-discussion.md#q-005-終了させる範囲) | 終了させる範囲 | 解決済み | なし | [LADR-005](261204-managed-system-lightadr.md#ladr-005-終了させる範囲と-os-ごとの手段) |
| [Q-006](261204-managed-system-discussion.md#q-006-安全に終了できるの意味) | 安全に終了できるの意味 | 解決済み | なし | [LADR-006](261204-managed-system-lightadr.md#ladr-006-終了の依頼と猶予時間) |
| [Q-007](261204-managed-system-discussion.md#q-007-端末の-ctrl-c-の扱い) | 端末の Ctrl-C の扱い | 解決済み | Q-001、Q-005 | [LADR-007](261204-managed-system-lightadr.md#ladr-007-終了要求の中継) |
| [Q-008](261204-managed-system-discussion.md#q-008-起動ユーザー指定との組み合わせ) | 起動ユーザー指定との組み合わせ | 解決済み | Q-005、Q-019 | [LADR-008](261204-managed-system-lightadr.md#ladr-008-起動ユーザー指定との組み合わせ) |
| [Q-009](261204-managed-system-discussion.md#q-009-バッチ-ファイルへ渡す引数の扱い) | バッチ ファイルへ渡す引数の扱い | 解決済み | Q-004 | [LADR-004](261204-managed-system-lightadr.md#ladr-004-windows-のシェルとバッチ-ファイルの扱い) |
| [Q-010](261204-managed-system-discussion.md#q-010-既存の起動オプションとの関係) | 既存の起動オプションとの関係 | 解決済み | なし | [LADR-009](261204-managed-system-lightadr.md#ladr-009-新しい指定の持たせ方) |
| [Q-011](261204-managed-system-discussion.md#q-011-標準出力の取り込み) | 標準出力の取り込み | 解決済み | なし | [LADR-010](261204-managed-system-lightadr.md#ladr-010-標準出力の取り込み) |
| [Q-012](261204-managed-system-discussion.md#q-012-グループを抜けた子孫の扱い) | グループを抜けた子孫の扱い | 解決済み | Q-005 | [LADR-005](261204-managed-system-lightadr.md#ladr-005-終了させる範囲と-os-ごとの手段) |
| [Q-013](261204-managed-system-discussion.md#q-013-windows-で使うシェルの決め方) | Windows で使うシェルの決め方 | 解決済み | Q-003、Q-004 | [LADR-004](261204-managed-system-lightadr.md#ladr-004-windows-のシェルとバッチ-ファイルの扱い) |
| [Q-014](261204-managed-system-discussion.md#q-014-実プロセスを起動するテスト) | 実プロセスを起動するテスト | 解決済み | Q-005 | [LADR-012](261204-managed-system-lightadr.md#ladr-012-テストの手段) |
| [Q-015](261204-managed-system-discussion.md#q-015-system-関数のシグナル処理の再現) | system 関数のシグナル処理の再現 | 解決済み | Q-007 | [LADR-011](261204-managed-system-lightadr.md#ladr-011-シグナルの設定と終了の理由の伝え方) |
| [Q-016](261204-managed-system-discussion.md#q-016-既存の起動関数でのバッチ-ファイルの扱い) | 既存の起動関数でのバッチ ファイルの扱い | 解決済み | Q-004、Q-009 | [LADR-004](261204-managed-system-lightadr.md#ladr-004-windows-のシェルとバッチ-ファイルの扱い) |
| [Q-017](261204-managed-system-discussion.md#q-017-windows-でジョブへ入れる方法) | Windows でジョブへ入れる方法 | 解決済み | Q-005、Q-008 | [LADR-005](261204-managed-system-lightadr.md#ladr-005-終了させる範囲と-os-ごとの手段)、[LADR-014](261204-managed-system-lightadr.md#ladr-014-前提とする環境の記載先) |
| [Q-018](261204-managed-system-discussion.md#q-018-windows-での拡張子のないコマンド名の解決) | Windows での拡張子のないコマンド名の解決 | 解決済み | Q-004 | [LADR-003](261204-managed-system-lightadr.md#ladr-003-コマンドの受け取り方と実行経路) |
| [Q-019](261204-managed-system-discussion.md#q-019-実機での事前確認) | 実機での事前確認 | 解決済み | Q-008、Q-016 | [LADR-001](261204-managed-system-lightadr.md#ladr-001-windows-の未確認事項の実機確認) |
| [Q-020](261204-managed-system-discussion.md#q-020-起動ユーザー指定の経路の追加確認) | 起動ユーザー指定の経路の追加確認 | 解決済み | Q-008、Q-019 | [LADR-001](261204-managed-system-lightadr.md#ladr-001-windows-の未確認事項の実機確認) |
| [Q-021](261204-managed-system-discussion.md#q-021-新しく呼ぶ-os-の関数の-mock-の用意) | 新しく呼ぶ OS の関数の mock の用意 | 解決済み | Q-014、Q-017 | [LADR-012](261204-managed-system-lightadr.md#ladr-012-テストの手段) |
| [Q-022](261204-managed-system-discussion.md#q-022-終了の依頼から強制終了までの猶予時間の決め方) | 終了の依頼から強制終了までの猶予時間の決め方 | 解決済み | Q-006 | [LADR-006](261204-managed-system-lightadr.md#ladr-006-終了の依頼と猶予時間) |
| [Q-023](261204-managed-system-discussion.md#q-023-強制終了の後の回収を待つ範囲) | 強制終了の後の回収を待つ範囲 | 解決済み | Q-005、Q-012 | [LADR-005](261204-managed-system-lightadr.md#ladr-005-終了させる範囲と-os-ごとの手段) |
| [Q-024](261204-managed-system-discussion.md#q-024-cplat-の中の既存の外部コマンドの実行の置き換え) | cplat の中の既存の外部コマンドの実行の置き換え | 解決済み | Q-001、Q-011 | [LADR-013](261204-managed-system-lightadr.md#ladr-013-既存の外部コマンドの実行の置き換え) |
| [Q-025](261204-managed-system-discussion.md#q-025-終了の理由の伝え方) | 終了の理由の伝え方 | 解決済み | Q-015 | [LADR-011](261204-managed-system-lightadr.md#ladr-011-シグナルの設定と終了の理由の伝え方) |
| [Q-026](261204-managed-system-discussion.md#q-026-終了要求の中継の方式) | 終了要求の中継の方式 | 解決済み | Q-006、Q-007、Q-022 | [LADR-007](261204-managed-system-lightadr.md#ladr-007-終了要求の中継) |
| [Q-027](261204-managed-system-discussion.md#q-027-標準出力の取り込みの受け渡し方) | 標準出力の取り込みの受け渡し方 | 解決済み | Q-011、Q-024 | [LADR-010](261204-managed-system-lightadr.md#ladr-010-標準出力の取り込み) |
| [Q-028](261204-managed-system-discussion.md#q-028-cplat-の前提とする環境の記載先) | cplat の前提とする環境の記載先 | 解決済み | Q-017 | [LADR-014](261204-managed-system-lightadr.md#ladr-014-前提とする環境の記載先) |
| [Q-029](261204-managed-system-discussion.md#q-029-argv-の入口とシェルへの回送の適用範囲) | argv の入口とシェルへの回送の適用範囲 | 解決済み | Q-002、Q-004、Q-010 | [LADR-003](261204-managed-system-lightadr.md#ladr-003-コマンドの受け取り方と実行経路) |
| [Q-030](261204-managed-system-discussion.md#q-030-service_linuxc-の外部コマンドの実行の期限) | service_linux.c の外部コマンドの実行の期限 | 解決済み | Q-022、Q-024 | [LADR-013](261204-managed-system-lightadr.md#ladr-013-既存の外部コマンドの実行の置き換え) |
| [Q-031](261204-managed-system-discussion.md#q-031-回答の解釈の確認) | 回答の解釈の確認 | 解決済み | Q-008、Q-026、Q-027 | [LADR-007](261204-managed-system-lightadr.md#ladr-007-終了要求の中継)、[LADR-008](261204-managed-system-lightadr.md#ladr-008-起動ユーザー指定との組み合わせ)、[LADR-010](261204-managed-system-lightadr.md#ladr-010-標準出力の取り込み) |
| [Q-032](261204-managed-system-discussion.md#q-032-終了要求の中継のためのシグナル-ハンドラーの設置) | 終了要求の中継のためのシグナル ハンドラーの設置 | 解決済み | Q-015、Q-026 | [LADR-007](261204-managed-system-lightadr.md#ladr-007-終了要求の中継)、[LADR-015](261204-managed-system-lightadr.md#ladr-015-シグナル-ハンドラーの制約の記載先) |
| [Q-033](261204-managed-system-discussion.md#q-033-systemctl-の実行の期限と猶予時間の値) | systemctl の実行の期限と猶予時間の値 | 解決済み | Q-022、Q-030 | [LADR-013](261204-managed-system-lightadr.md#ladr-013-既存の外部コマンドの実行の置き換え) |
| [Q-034](261204-managed-system-discussion.md#q-034-中継の対象の実行中に終了要求コールバックを登録していない親が終了要求を受けた場合の扱い) | 中継の対象の実行中に、終了要求コールバックを登録していない親が終了要求を受けた場合の扱い | 解決済み | Q-005、Q-026、Q-032 | [LADR-007](261204-managed-system-lightadr.md#ladr-007-終了要求の中継) |
| [Q-035](261204-managed-system-discussion.md#q-035-cplat-の前提の文書の名前と範囲) | cplat の前提の文書の名前と範囲 | 解決済み | Q-028、Q-032 | [LADR-014](261204-managed-system-lightadr.md#ladr-014-前提とする環境の記載先)、[LADR-015](261204-managed-system-lightadr.md#ladr-015-シグナル-ハンドラーの制約の記載先) |
| [Q-036](261204-managed-system-discussion.md#q-036-ゼロ初期化の指定で-windows-のバッチ-ファイルを指定した場合の扱い) | ゼロ初期化の指定で Windows のバッチ ファイルを指定した場合の扱い | 解決済み | Q-016、Q-029 | [LADR-004](261204-managed-system-lightadr.md#ladr-004-windows-のシェルとバッチ-ファイルの扱い) |
| [Q-037](261204-managed-system-discussion.md#q-037-windows-の時間の上限があるコンソール制御イベントでの終了の保留) | Windows の時間の上限があるコンソール制御イベントでの終了の保留 | 解決済み | Q-005、Q-006、Q-021、Q-034 | [LADR-016](261204-managed-system-lightadr.md#ladr-016-windows-の時間の上限があるコンソール制御イベントでの終了の保留)、[LADR-012](261204-managed-system-lightadr.md#ladr-012-テストの手段) |
| [Q-038](261204-managed-system-discussion.md#q-038-終了を保留している間に始まった中継の対象の同期の実行の扱い) | 終了を保留している間に始まった中継の対象の同期の実行の扱い | 解決済み | Q-005、Q-025、Q-034 | [LADR-007](261204-managed-system-lightadr.md#ladr-007-終了要求の中継) |
| [Q-039](261204-managed-system-discussion.md#q-039-時間の上限に収まるかの判定で差し引く余裕) | 時間の上限に収まるかの判定で差し引く余裕 | 解決済み | Q-034、Q-037、Q-040 | LADR-016 |
| [Q-040](261204-managed-system-discussion.md#q-040-ctrl_shutdown_event-で取得する上限) | CTRL_SHUTDOWN_EVENT で取得する上限 | 解決済み | Q-005、Q-037、Q-039 | LADR-016 |
| [Q-041](261204-managed-system-discussion.md#q-041-猶予時間に負の値や無期限を指定した場合の扱い) | 猶予時間に負の値や無期限を指定した場合の扱い | 解決済み | 作業 4.4 から 4.8 | LADR-017 |
| [Q-042](261204-managed-system-discussion.md#q-042-終了要求の中継の後に子を回収できなかった場合の結果) | 終了要求の中継の後に子を回収できなかった場合の結果 | 解決済み | 作業 4.4 から 4.8 | LADR-017 |
| [Q-043](261204-managed-system-discussion.md#q-043-直接の子が終了した後の子孫の終了の依頼) | 直接の子が終了した後の子孫の終了の依頼 | 解決済み | 作業 4.4 から 4.8 | LADR-017 |
| [Q-044](261204-managed-system-discussion.md#q-044-パイプや-pidfd-を使えない場合の確認の間隔) | パイプや pidfd を使えない場合の確認の間隔 | 解決済み | 作業 4.4 から 4.8 | LADR-017 |
| [Q-045](261204-managed-system-discussion.md#q-045-終了要求とほぼ同時に始まった実行の扱い) | 終了要求とほぼ同時に始まった実行の扱い | 解決済み | 作業 4.4 から 4.8 | LADR-017 |
| [Q-046](261204-managed-system-discussion.md#q-046-scm-への接続の記録をディスパッチャーが戻った後も保つか) | SCM への接続の記録を、ディスパッチャーが戻った後も保つか | 解決済み | Q-040 | LADR-017 |

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261204-managed-system-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 8 (Q-001 から Q-031 が解決済み。2026-12-05)

最終仕様 (design.md) の合意版 (第 2 ゲート): 未承認 (2026-12-05 に案を作成。ユーザーの承認待ち)

更新予定の成果物: 最終仕様の「書き込み先のファイル」のとおりです。要約は次のとおりです。

- framework/testfw: `include/mock_windows.h`、`include/mock_unistd.h`、`libsrc/mock_libc/` の新しい mock (11 関数)
- app/cplat の実装: `prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c`、`prod/libsrc/cplat/runtime/shutdown.c`、`prod/libsrc/cplat/service/service_linux.c`
- app/cplat のテスト: `mock_cplat` (`cplat_process_run_shell_sync` の追加)、`exportTest.cc`、`processTest`、`shutdownTest`、`serviceLinuxTest`
- app/cplat の文書: `docs/prerequisites.md` (新規。題名は「cplat の前提」)、`docs/functional-spec/runtime.md`、`docs/api-cheatsheet.md`、`docs/README.md`、`docs/account-session-manual-verification.md`
- ルート: サブモジュールの参照

受入条件: 最終仕様の「受入条件」の AC-01 から AC-33 です。Linux の局所テスト、Windows 側のセッションへの依頼 (cplat のテスト全体で約 2 時間。実装の段階 8 の後に 1 回)、CI と対応づけています。

最終仕様の未決定の事項 (追加の Q の回答で確定):

- なし (Q-039 と Q-040 の回答を反映済み)

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-04 08:08 | 案件の開始 | ユーザーの依頼を受けて実現性を調査し、全体管理文書と検討用 Markdown を作成しました。決定事項はまだないため、簡易 ADR は作成していません。 |
| 2026-12-04 08:16 | 前提の詳細調査 | ユーザーの指示を受けて、既存実装の未読部分、規範、機能仕様、テスト、利用箇所を調査し、OS の仕様の出典 16 件を取得して確認しました。調査結果を全面的に書き直し、最初の版の誤り 2 点を訂正しました。Q-001、Q-008、Q-009、Q-010、Q-014、Q-015 の **Context** を更新し、Q-016 から Q-019 を追加しました (検討用 Markdown の版を 2 に更新)。 |
| 2026-12-04 08:25 | Windows での実機確認 | ユーザーの対話での指示 (「試作できる範囲で試作検証して」) を Q-019 の回答として記録し、試作プログラムで確認しました。結果を「Windows での実機確認の結果」に記載し、Q-008、Q-016、Q-017 の **Context** を更新しました。権限の不足で確認できなかった事項について Q-020 を追加しました (検討用 Markdown の版を 3 に更新)。簡易 ADR と残課題一覧を作成しました。 |
| 2026-12-04 08:45 | ユーザーによる追加確認 | ユーザーが自分のターミナルで試作プログラムを実行し、出力を対話で渡しました。Q-020 の回答 (選択肢 A) として記録し、T6d、T7a、T7b の結果を更新しました。Q-008 の **Context** を更新しました (検討用 Markdown の版を 4 に更新)。一時停止が実際に効くかを確認する T7c を、試作プログラムに追加しました。 |
| 2026-12-04 08:49 | T7c の結果の受領 | ユーザーが `probe.exe t7` を実行し、出力を対話で渡しました。`CreateProcessWithTokenW` で一時停止が実際に効くことを確認し、T7c の結果を追加しました。Q-008 の **Context** を更新し、Q-020 に **History** を追記しました (検討用 Markdown の版を 5 に更新)。作業 WBS の 1.7 を完了にしました。 |
| 2026-12-05 08:55 | WSL 側への指揮の移行と確認項目の追加 | ユーザーの指示により、WSL 側のセッションがこの案件を指揮します。検討文書を cplat `797d22a3` と照合し、Q-001 から Q-018 の整合を確かめました。不足していた論点について Q-021 から Q-025 を追加しました (検討用 Markdown の版を 6 に更新)。作業 WBS に 1.8 を追加し、4.7 に Windows 側のセッションへの検証の依頼を明記しました。 |
| 2026-12-05 11:57 | 回答の記録と追加の Q | Q-001 (A と B)、Q-006 A、Q-007 A、Q-011 B (推奨は A)、Q-024 A (推奨は B。Q-011 が B のため整合)、ほかは推奨案を記録し、Q-001 から Q-025 を解決済みとした。Q-015 の補足 (API 仕様で言及) と Q-017 の補足 (cplat 全体の前提を 1 つの文書に明記) を記録。中継の方式 (Q-026)、取り込みの受け渡し方 (Q-027)、前提の記載先 (Q-028) を追加し、検討用 Markdown を版 7 にした |
| 2026-12-05 12:19 | 追加の Q の回答の記録 | Q-027 A、Q-028 A を記録。Q-026 は未回答 |
| 2026-12-05 12:30 | 追加の Q の回答の記録 | Q-026 A を記録し、全 Q を解決済みとした |
| 2026-12-05 12:38 | 回答の検証と簡易 ADR への反映 | Q-001 から Q-028 の回答を検証し、決定事項を簡易 ADR の LADR-002 から LADR-014 に記録しました (LADR-001 は変更なし)。質問一覧の「反映先の決定」を更新しました。検証で、最終仕様の作成に必要な判断が 2 点不足していることが分かりました (argv の入口とシェルへの回送の適用範囲、`service_linux.c` の置き換えの後の期限)。第 1 ゲートを通過せず、作業 WBS の 1.4 をブロック中にしました。残課題一覧の BL-001 に、Q-016 の回答を反映しました。 |
| 2026-12-05 16:04 | 最終仕様の作成の前の追加の Q | 簡易 ADR に LADR-002 から LADR-014 を記録した後、最終仕様の作成の前の確認で、既存の API 仕様 (`process.h` の 228 行目、ENOEXEC で実行し直さない) と Q-004、Q-010 の回答の食い違い、`service_linux.c` の外部コマンドの実行の期限の未決、回答の解釈の 3 点が見つかったため、Q-029 から Q-031 を追加し、検討用 Markdown を版 8 にした |
| 2026-12-05 16:33 | 追加の Q の回答の記録 | Q-029 A、Q-030 B、Q-031 A。LADR への反映と最終仕様の案の作成へ進む |
| 2026-12-05 16:41 | 回答の検証と簡易 ADR への反映 | Q-029、Q-030、Q-031 の回答を検証し、LADR-003、LADR-007、LADR-008、LADR-010、LADR-013 の決定を補足しました。質問一覧の「反映先の決定」と観点別の確認を更新しました。作業 WBS の 1.4 を完了にしました。 |
| 2026-12-05 16:41 | 第 1 ゲートの通過 | 全 Q (Q-001 から Q-031) が解決済みで、観点別の確認がすべて確認済みであること、簡易 ADR の各決定が源泉の Q の回答と一致することを確かめました。検討用 Markdown の合意版は版 8 です。Q-030 の期限の値と期限を過ぎた場合の扱いは、回答のとおり最終仕様の案で示し、承認の際に確定します。最終仕様の作成に着手しました。 |
| 2026-12-05 16:45 | 最終仕様の案の作成と作業 WBS の見直し | `261204-managed-system-design.md` を作成し、受入条件 (AC-01 から AC-28) と仕様の対応を確かめました。作業 WBS の項目 4 を、最終仕様の案の実装の段階分けに合わせて見直しました。残課題一覧の BL-001 に、今回の範囲に含めないことを追記しました。第 2 ゲート (ユーザーの承認) を待ちます。 |
| 2026-12-05 16:52 | 追加の Q | 最終仕様の案の作成で、終了要求の中継にはシグナル ハンドラーの設置が要り、Q-015 の回答 (シグナルの設定を変えない) との関係を確かめる必要があると分かったため、Q-032 を追加し、検討用 Markdown を版 9 にした (ユーザーが追加を許可) |
| 2026-12-05 17:05 | 追加の Q の回答の記録 | Q-032 A (補足: シグナル ハンドラーの制約を cplat の前提の文書 1 つに集約する)。簡易 ADR と最終仕様の案へ反映する |
| 2026-12-05 22:16 | Q-032 の回答の反映 | LADR-007 の決定を補足し (ハンドラーの設置)、LADR-015 (シグナル ハンドラーの制約の記載先) を追加しました。最終仕様の案に、「cplat の前提」の文書 (`docs/prerequisites.md`) への集約、`console/README.md` の参照への置き換え、受入条件 AC-27 と AC-28 を反映しました。文書の名前と範囲、中継の後の親の扱いは、承認の際に確かめる点として残しています。 |
| 2026-12-05 23:21 | 承認の際の確認点の Q 化 | 最終仕様の案が「承認の際に確かめる点」とした 4 点 (`systemctl` の期限と猶予時間の値、登録していない親が終了要求を受けた場合の扱い、前提の文書の名前と範囲、ゼロ初期化でのバッチ ファイルの扱い) は回答から一意に決まらないため、ユーザーの指示 (承認の際に扱えるのは自明なものだけ) により Q-033 から Q-036 として追加し、検討用 Markdown を版 10 にした。前提の文書での既存の記載の参照への置き換えは Q-028 の回答 A で決まっているため、Q にしていない |
| 2026-12-06 11:31 | 追加の Q の回答の記録 | 追加の Q 4 件の回答を記録した。簡易 ADR と最終仕様へ反映する |
| 2026-12-06 12:10 | 追加の Q の回答の反映と追加の Q | Q-033 A、Q-034 C、Q-035 A、Q-036 A を簡易 ADR に反映 (LADR-004、LADR-007、LADR-013、LADR-015 を補足。LADR-014 は Q-028 で決めた記載先 `platform-requirements.md` を `prerequisites.md` へ変更し、経緯に記録)。最終仕様の「承認の際」の注記を決定した内容に置き換え、Q-034 C に合わせて「終了要求を受けた後の親の扱い」(終了の保留) を新設し、テスト、段階 7、受入条件 (AC-17、AC-27 を改め、AC-29 と AC-30 を追加)、知見の反映計画、未確認の事項を改めた。点検で、Q-034 C の実装に回答から一意に決まらない判断が 2 点見つかったため、Q-037 (Windows の時間の上限があるコンソール制御イベントでの終了の保留) と Q-038 (終了を保留している間に始まった中継の対象の同期の実行の扱い) を追加し、検討用 Markdown を版 11 にした (ユーザーが追加を許可)。最終仕様の該当箇所は未決定と注記した |
| 2026-12-06 13:08 | 追加の Q の回答の記録 | 追加の Q 2 件の回答を記録した。簡易 ADR と最終仕様へ反映する |
| 2026-12-06 13:40 | 追加の Q の回答の反映と追加の Q | Q-037 B (推奨は A) を簡易 ADR に LADR-016 として新設し、mock の用意を LADR-012 に補足した。Q-038 B を LADR-007 に補足した。最終仕様の「終了要求を受けた後の親の扱い」の未決定の注記を、時間の上限があるイベントの判定 (`SystemParametersInfoW` による上限の取得、実行ごとの判定、取得に失敗した場合の直ちの強制終了) と、保留の間の新しい実行の `CPLAT_ERR_CANCELED` に置き換え、testfw の mock (`SystemParametersInfoW`)、テスト、段階 7、書き込み先、知見の反映計画、受入条件 (AC-31 から AC-33 を追加)、未確認の事項 (`User32.dll` の読み込み) を改めた。点検で、判定で差し引く余裕の値 (Q-037 の案 B では例示だけ) と、`CTRL_SHUTDOWN_EVENT` で取得するパラメーター (サービスのプロセスかどうかで分かれる) が回答から一意に決まらないため、Q-039 と Q-040 を追加し、検討用 Markdown を版 12 にした (ユーザーが追加を許可)。最終仕様の該当箇所は未決定と注記した |
| 2026-12-06 13:25 | 追加の Q の回答の記録と反映 | Q-039 A (固定の 1000[ms] を差し引く)、Q-040 A (SCM へ接続したプロセスはサービスの上限) を記録し、LADR-016、最終仕様の「終了要求を受けた後の親の扱い」の表と判定の式、AC-31 へ反映した。自明でない判断は残っていない。最終仕様の承認待ち |
| 2026-12-06 14:33 | 最終仕様の承認 (第 2 ゲート) | ユーザーが最終仕様を承認。委譲は kiro-cli (auto)、kiro-cli (claude-opus-5.5)、grok (grok コマンド) を使い、統括がレビュー、検証、コミットを行う |
| 2026-12-06 17:10 | 実装中の判断の Q 化 | 作業 4.4 から 4.8 の実装 (kiro-cli の claude-opus-5.5) で、最終仕様から一意に決まらない扱いを担当が仮に決めていたため、Q-041 から Q-045 を追加した (検討用 Markdown を版 13)。親の再送出の前にシグナルのブロックを解くこと (Q-034 C の「既存の手順で終了」を満たすために必要) と、親の `setpgid()` の `EACCES` と `ESRCH` を成功として扱うこと (子が先に exec した場合と終了した場合の、親と子の双方で呼ぶ定型の競合) は、自明として扱った |
| 2026-12-06 18:24 | 実装の続きと Q の追加 | `service_windows.c` の `service_main` の先頭で SCM への接続を記録し (Q-040 A)、`shutdown.h` の Doxygen に前提の文書への参照を加えた (AC-22)。`api-cheatsheet.md` に新しい API を記載した (grok)。記録をディスパッチャーが戻った後も保つかが仕様から決まらないため、Q-046 を追加した。この内部関数は DLL から公開されないため、serviceWindowsTest ではテストの翻訳単位の代替関数で呼び出しを確かめる (serviceCommonTest と同じ形。mock_cplat の既定の委譲が成り立たないため、自明として扱った) |
| 2026-12-06 21:12 | 追加の Q の回答の記録と反映 | Q-041 から Q-046 の回答 (Q-045 だけ B、ほかは A。いずれも推奨) を記録し、簡易 ADR に LADR-017 を新設し、最終仕様の該当箇所と受入条件 AC-34 へ反映した。WBS に作業 4.10 (Q-045 B の競合の修正) を加えた。Linux の局所テスト (processTest 78 件、shutdownTest 22 件、serviceLinuxTest、exportTest、traceFileIntegrationTest) と process-orchestration-sample の再ビルドは、統括がロックのラッパー経由で実行して合格 (作業 4.9 の再ビルドの確認) |
| 2026-12-06 21:42 | Q-045 B の競合の修正 | 競合の経路は、登録の側が待機中の数を増やしてから保留の判定をするまでの間にシグナルが届くと、取り消しの経路が「最後の実行」として親を終了させるものだった。`shutdown.c` で、待機中の数と「親の終了が決まった」ビットを 1 語にまとめ、登録の側は排他ロックの中の比較交換で、ハンドラーはロックなしの比較交換で順序を定めた (kiro-cli の claude-opus-5.5 に委譲し、統括がレビュー)。シグナル ハンドラーはロックを取れないため、最終仕様と LADR-017 の「同じ排他ロックの中で」を「不可分に」へ改めた (Q-045 B の契約を満たす唯一の手段として、自明として扱った)。AC-34 のテストは、登録の直前と直後の境界の契約を確かめる。修正前の競合の窓には関数の呼び出しがなく、注入で再現できない。登録の後に子の起動に失敗した実行が最後の要素の場合に親が終了するのは、保留が子を待つためのもので、待つ子がなければ保留を終える Q-034 C の手順どおりとして扱った。既存のハンドラーの排他ロックは残課題一覧の BL-002 へ記録した。新しいファイルの空行を `check_c_blank_lines.py --fix` で直した |
| 2026-12-06 22:00 | 実装のコミットと Linux の局所テスト | testfw 480d824、cplat 34792a61、ルート 607a128c。統括がロックのラッパー経由で、cplat の make、processTest (78 件)、shutdownTest (24 件)、serviceLinuxTest (67 件)、exportTest、traceFileIntegrationTest、process-orchestration-sample の再ビルドを実行し、すべて成功。内容のある `.warn` はなし |
| 2026-12-07 02:09 | Windows での確認 | Windows 側のセッション (c-modernization-kit 担当) が、ルート bcf6341b で testfw、cplat、process-orchestration-sample をビルドし、cplat の make test (97 ディレクトリ、2339 件) が失敗 0 件。processTest.cc の C4996 の 4 件 (AC-25) は統括が `_dupenv_s` と `fopen_s` へ直し (cplat c543ed8e)、再実行で警告 0 件、50 件が合格。`User32.dll` は変更前から `SHELL32.dll` 経由で読み込まれていた (直接の依存は今回から)。AC-07、08、09、14 (再開を除く)、15、16、18、25、31、33、34 は合格。AC-13、29、30 は Windows の実プロセスのテストがなく、AC-14 の再開の失敗のテストもないため、最終仕様のとおりにテストを補う (kiro-cli の claude-opus-5.5 に委譲) |
| 2026-12-07 02:47 | Windows の不足のテストの補完と AC-19 の確認 | kiro-cli (claude-opus-5.5) が、Windows の実プロセスのテスト (AC-02、03、04、05、10、11、13、29、30、32。補助の親に新しいコンソールを持たせ、自分へ `CTRL_C_EVENT` と `CTRL_BREAK_EVENT` を送る。イベントが届かない環境では理由を表示して省略) と、AC-14 の再開の失敗、AC-33 の未注入時の委譲のテストを加えた (cplat 664ee122)。Linux の processTest 78 件、shutdownTest 24 件は合格。Windows での実行は Windows 側のセッションへ依頼した。AC-19 は、mock 自体の確認のための一時的なテスト (mock の実体がない場合と、mock を作り期待だけを置いた場合の 2 件) を Linux で作って合格を確かめ、確認の後に削除した |
| 2026-12-07 02:56 | 追加のテストの Windows での実行 | Windows 側のセッションが、ルート 385fbe80 (cplat 664ee122) で cplat をビルドし、processTest (62 件) と shutdownTest (21 件) が全件合格。スキップ 0 件 (コンソール制御イベントのテストも実行された)。内容のある `.warn` はなく、テストの実行中に make やセッションのコンソールへイベントが届いた形跡もない。`CTRL_BREAK_EVENT` でも親の終了コードは `STATUS_CONTROL_C_EXIT` で合格。CI を起動する |
| 2026-12-07 06:40 | CI の Windows のジョブの失敗 | CI (run 47682146358) は Linux の 3 環境、docs、verify-gen、警告のまとめが成功し、Windows のジョブがテストの工程で失敗した。並列に実行していた `app/zlib` のテストの make が Error 130 (Ctrl+C 相当) で止まった。今回加えた Windows のコンソール制御イベントのテストが、CI の共有のコンソールへイベントを送った可能性が高い (送る前の確認が「テストのプロセスを含まない」ことだけで、make やシェルを含む場合をすり抜ける)。安全の条件を「送り先のコンソールに付いているのが補助の親とその子孫だけ」に強める修正を kiro-cli (claude-opus-5.5) に委譲した (未コミット、`processTest.cc`)。ユーザーの指示により、この修正は Windows 側のセッションでの確認を省き、CI で確かめる。再開時は、`git -C app/cplat diff` の修正の内容をレビューし、Linux の processTest を実行してからコミットし、CI を起動する。委譲先が途中で止まった場合は、差分の状態を確かめて続きを行う |
| 2026-12-07 06:50 | 修正のコミットと CI の起動 | 修正を確認してコミットし (ルート d2b557ba)、CI (run 47706330277) を起動した。Windows 側のセッションでの確認は、ユーザーの指示により省いた。再開時は、この CI の結果 (注釈と `*-warns` を含む) を確かめ、Windows のジョブの processTest のコンソール制御イベントのテストが合格かスキップか (スキップの場合はその理由) を記録してから、作業 4.12 へ進む |
| 2026-12-07 08:17 | 作業の再開 | 新しいセッションで作業 4.11 を再開した。CI (run 47706330277) は全ジョブがビルドの工程を実行中 (docs は成功)。完了を待って結果を確かめる |
| 2026-12-09 06:26 | 第 3 ゲートの通過 | 全案件の一括提示に対し、ユーザーが対話で「承認」と回答した。未確認の事項と未達の項目は、提示した扱い (残課題一覧) のまま受け入れた |

## 反映と検証の記録

主なコミット: testfw 480d824、cplat 34792a61、c543ed8e、664ee122、コンソール制御イベントのテストの修正、010746bb (console の README のリンク)。ルートの参照の更新と CI: d2b557ba (run 47706330277)、a9aa57cd。

Table: 受入条件の確認結果

| ID | 結果 | 根拠 |
| --- | --- | --- |
| AC-01 | 合格 | Linux の processTest 78 件、Windows の processTest 62 件、CI run 47706330277 の全ジョブ |
| AC-02 から AC-05、AC-10、AC-11、AC-13、AC-29、AC-30、AC-32 | 合格 | Linux の実プロセスのテスト。Windows の実プロセスのテスト (cplat 664ee122。Windows 側のセッションで全件合格、スキップ 0 件)。CI run 47706330277 の Windows の processTest もスキップ 0 件 |
| AC-06 | 合格 | Linux の processTest、CI |
| AC-07、AC-08、AC-09、AC-15、AC-16、AC-31、AC-33 | 合格 | Windows 側のセッションでの cplat の make test (2,339 件、失敗 0 件)、CI |
| AC-12、AC-34 | 合格 | Linux と Windows の processTest、shutdownTest、CI |
| AC-14 | 合格 | mock による失敗の経路のテスト (再開の失敗は cplat 664ee122 で追加)、Linux と Windows |
| AC-17 | 合格 | `service_linux.c` に `popen()` の呼び出しなし (コメントのみ)。`SYSTEMCTL_STOP_TIMEOUT_SEC` 200、`SYSTEMCTL_DEFAULT_TIMEOUT_SEC` 30、`SYSTEMCTL_GRACE_PERIOD_SEC` 5。serviceLinuxTest 67 件 |
| AC-18 | 合格 | exportTest (Linux と Windows)、CI |
| AC-19 | 合格 | `mock_cplat_process_run_shell_sync.cc`。既定の委譲は一時的なテストで確認し、確認の後に削除 |
| AC-20、AC-27、AC-28 | 合格 | `docs/prerequisites.md` の節の構成、7 つの文書からの参照、Windows の版の前提の記載は 1 か所、`platform-requirements.md` なし |
| AC-21、AC-22、AC-23 | 合格 | 作業 4.3 から 4.6 の差分の確認 |
| AC-24 | 合格 | process-orchestration-sample の再ビルドと局所テスト |
| AC-25 | 要確認 | 局所の `.warn` に内容なし。CI run 47706330277 の docs-warns に cplat の doxy_internal.warn 2 件 (この案件で加えたリンク)。cplat 010746bb で直し、手元の make doxy で 0 件。CI (a9aa57cd) の確認待ち |
| AC-26 | 合格 | 変更した Markdown の `text_style_jp.py --dry-run` の指摘 0 件 |
