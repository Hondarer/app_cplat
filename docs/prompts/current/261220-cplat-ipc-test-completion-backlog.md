<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-21 00:06:52 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-ipc-test-completion-overview.md`、`261220-cplat-ipc-test-completion-design.md`、`261220-cplat-ipc-test-completion-discussion.md`、`261220-cplat-ipc-test-completion-lightadr.md` (削除あり)
下流文書: 未作成 (継続作業の開始時に追記。削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261220 cplat_ipc テストの補完 残課題一覧

## 案件の識別

案件名: cplat_ipc テストの補完  
作成日: 2026-12-20  
整理状態: 整理済み

## 残課題一覧

Table: 継続案件の対象と着手状況

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | Windows 専用ソースの条件網羅の規範制定と全 app への適用 | 過去 backlog からの転記 | 低 (転記元の BL-017) | 未着手 |
| BL-002 | mock_cplat と exportTest の API 表の共通化 | 検討時見送り | 未設定 | 未着手 |
| BL-003 | 変更したテストと mock の既存の空行の指摘が P06 の対象外に残る | 作業中摘出 | 未設定 | 未着手 |

## BL-001 Windows 専用ソースの条件網羅の規範制定と全 app への適用

### 概要と問題点

- **現状の事象**: `framework/testfw/docs/how-to-test.md` は条件網羅 (C2) を原則とし、計測の正本を Linux の gcov と gcovr とします。Windows の OpenCppCoverage で確認できるのは行網羅だけです。Windows でしかコンパイルされないソースの C2 をどう判定するかの規範は、リポジトリ全体にありません。IPC では `app/cplat/prod/libsrc/cplat_ipc/` の `ipc_transport_unix_windows.c`、`ipc_transport_pipe_windows.c`、`ipc_win_security.c` の C2 が未確認です。
- **本来あるべき姿**: OS 専用ファイルには OS の API の呼び出しと結果コードへの変換だけを置き、状態の遷移、再試行、期限の計算、引数の検査は OS に依存しないソースへ移して Linux で C2 を計測していること。薄い OS 層は、Windows の行網羅と testfw の mock による API の失敗の注入で判定し、その規範が `how-to-test.md` に定められ、全 app に適用されていること。

### 経緯と見送り理由

- **摘出契機**: 過去 backlog からの転記 ([転記元の残課題一覧](../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md) の BL-017)。
- **今回の見送り理由**: BL-017 は 3 ソースの問題ではなく、規範の欠落の 1 つの現れです。規範の制定と全 app の移行を同じ案件で行うため、新しい案件へ移しました。`261220-cplat-account-of-peer-and-owner-security` が接続相手と所有者の確認方法を変え、IPC の Windows 専用ソースの一部を削除または書き換えるため、その実装の完了後に始めます。
- **継続作業での経緯と対処**: 未着手。

### 影響範囲とリスク

- **影響対象**: 全 app の Windows 専用ソース (`app/cplat/prod/` だけで `*_windows.c` が 20 本前後、約 14,000 行。共有ファイル内の Windows の分岐は別)、OS の API を差し替える `framework/testfw` の mock、`framework/testfw/docs/how-to-test.md`。IPC では `app/cplat/test/src/libcplat_ipcTest/` 配下の `ipcTransportUnixWindowsTest`、`ipcTransportPipeTest`、`ipcWinSecurityTest` が該当します。
- **放置した場合のリスク**: 行網羅だけでは、複合条件の一部や OS の API が失敗したときの処理を検証し損ねます。Windows 専用ソースを持つ案件のたびに、同じ残課題が生じます。

### 推奨される対応策

- **恒久対応案**: `framework/testfw/docs/how-to-test.md` の「計測は Linux を正本とする」節に、次の 2 段の判定を定め、全 app に適用します。
    1. 状態の遷移、再試行、期限の計算、引数の検査を OS に依存しないソースへ移し、Linux の gcov で C2 を計測します。
    2. OS 専用ファイルには API の呼び出しと結果コードへの変換を残し、Windows の行網羅と、mock による API の失敗の注入でエラー処理を検証します。薄い層に複合条件が残る場合は、各条件が真と偽になるテストをテストのコメントに記録します。
- 失敗を注入する Windows API の mock が testfw にない場合は、testfw に追加します。追加する一覧は、`261220-cplat-account-of-peer-and-owner-security` の実装後のソースの呼び出し箇所から確定します (2026-12-20 時点で未定義だったのは `WSASocketW`、`SetFileInformationByHandle`、`CreateMutexW`、`CreateIoCompletionPort`、`PeekNamedPipe`、`LocalFree`、`EqualSid`、`ConvertStringSecurityDescriptorToSecurityDescriptorW`)。
- 移行後も薄い層の分岐が多く残る場合は、clang-cl と llvm-cov による Windows の分岐の計測の導入を改めて検討します。
- **参考情報**: [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock)、簡易 ADR の LADR-001、LADR-002、`framework/testfw/docs/how-to-test.md` の「到達できない条件への対処」。

## BL-002 mock_cplat と exportTest の API 表の共通化

### 概要と問題点

- **現状の事象**: `mock_cplat` は、関数の宣言、Windows のリンク指定 (`MOCK_CPLAT_LINK_IMPL`)、既定動作と関数ラッパーを個別に管理しています (2026-12-20 時点で `.cc` が 597 本、`MOCK_CPLAT_LINK_IMPL` が 691 件)。`app/cplat/test/src/libcplatTest/exportTest/exportTest.cc` にも公開関数の一覧があり、公開 API を変えるたびに複数の一覧を更新する必要があります。`mock_cplat` にはライブラリ単位の恒久テストがなく、mock ライブラリごとの恒久テストの規範 (`framework/testfw/docs/how-to-mock.md`) に合わない次の関数ごとのテストが残っています。
    - `app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` (`delegates_to_library`、`overrides_both_functions`)
    - `app/cplat/test/src/libcplatTest/crt/stdioTest/stdioFgetsTest.cc` の `delegates_line_buffer_operations`
    - `app/cplat/test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc` の `RealDelegateRejectsNullInfo`、`RealDelegateRejectsNullTable`
- **本来あるべき姿**: `mock_cplat_ipc` と同じく、公開関数の API 表から mock の各定義と Windows のリンク指定を生成し、`exportTest` が同じ表で照合していること。`mockCplatTest` が生成した呼び出し経路を確かめ、上記の関数ごとのテストがないこと。

### 経緯と見送り理由

- **摘出契機**: 前提検討時に見送り ([Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期))。
- **今回の見送り理由**: 先行する `261220-cplat-test-placement-exceptions` と `261220-cplat-account-of-peer-and-owner-security` がともに `mock_cplat` を変更するため、移行を分けました。`mock_cplat` は表の方式への移行で定義が作り替わり、手書きの形で恒久テストを書くと書き直しになるため、恒久テストの追加と関数ごとのテストの削除も移行の案件へ送りました。この案件では `mock_cplat_ipc` を表の方式へ移し、`mock_cplat` を除く 6 つの mock ライブラリに恒久テストを置きました。
- **継続作業での経緯と対処**: 未着手。上記 2 案件の完了後に、新しい案件として開始します。

### 影響範囲とリスク

- **影響対象**: `app/cplat/test/include/mock_cplat.h`、`app/cplat/test/libsrc/mock_cplat/`、`app/cplat/test/src/libcplatTest/exportTest/exportTest.cc` と、`mock_cplat` をリンクする `app/cplat/test/` のほぼすべてのテスト。
- **放置した場合のリスク**: 関数名の誤りや `MOCK_CPLAT_LINK_IMPL` の登録漏れはビルドでは見つからず、実関数への委譲や Windows のリンクの失敗として後から顕在化します。規範に合わない関数ごとのテストが残り、ほかの mock ライブラリと構成が非対称のままになります。

### 推奨される対応策

- **恒久対応案**: 公開関数の API 表から mock の各定義と Windows のリンク指定を生成し、`exportTest` は同じ表で公開ヘッダーの宣言と実ライブラリの公開シンボルを照合します。実関数に委譲しない内部関数、呼び出し元の情報を渡す `_caller` 関数、可変長引数を `va_list` 版へ渡す関数の扱いは、`app/cplat/docs/mock-cplat-guideline.md` の規則を維持します。
- 同じ案件で `app/cplat/test/src/libcplatTest/mockCplatTest/` を追加し、表から生成した呼び出し経路 (未登録時の実委譲、既定の `ON_CALL` からの委譲、`EXPECT_CALL` による差し替え) を少数のケースで確かめます。`mockCplatTest` の成功を確認した後に、`mockKeyAndAddressTest` をディレクトリごと削除し、`stdioFgetsTest.cc` と `serviceApiTest.cc` は該当ケースだけを削除して、残りのケースの成功を両 OS で確認します。
- **参考情報**: `app/cplat/test/include/mock_cplat_ipc_api_table.h` (移行の前例)、`app/general/docs/shared-library-mock-guideline.md`、`framework/testfw/docs/how-to-mock.md` の「mock ライブラリの恒久テスト」、簡易 ADR の LADR-003、LADR-004。

## BL-003 変更したテストと mock の既存の空行の指摘が P06 の対象外に残る

### 概要と問題点

- **現状の事象**: この案件で変更した次のファイルに、変更前からある `app/general/bin/check_c_blank_lines.py` の指摘が残っています (2026-12-21 00:06 JST に Linux で実行。追加・変更した行への指摘は 0 件)。
    - `app/cplat/test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsTest.cc`: 48 件 (`comment` 46、`final-return` 2)
    - `app/cjson/test/src/libcjsonTest/mockCjsonTest/mockCjsonTest.cc`: 12 件 (`comment` 12)
    - `framework/testfw/libsrc/mock_syslog/mock_syslog.c`: 1 件 (`after-block` 1、53 行)
- 既存の指摘は直さず推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md`) の案件 P06 に任せると決めましたが、P06 が扱うのは IPC のテスト (`app/cplat/test/src/libcplat_ipcTest/` と `app/cplat/test/src/integration/ipc/`) の指摘 (対策元の BL-022) だけです。上記 3 ファイルは、どの残課題にも記録されていません。
- **本来あるべき姿**: 上記 3 ファイルに対する `check_c_blank_lines.py` の指摘が 0 件であること。

### 経緯と見送り理由

- **摘出契機**: 作業 4.10 (第 3 ゲート前の整理) で、変更したファイルに `check_c_blank_lines.py` を実行し、変更行以外の指摘の扱い先を照合した際に発見。
- **今回の見送り理由**: [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘) の決定により、この案件では既存の指摘を直さず、追加・変更する行だけを指摘 0 件にしました。
- **継続作業での経緯と対処**: 未着手。

### 影響範囲とリスク

- **影響対象**: 上記 3 ファイル (`app/cplat`、`app/cjson`、`framework/testfw` の 3 リポジトリ)。振る舞いへの影響はありません。
- **放置した場合のリスク**: ファイル単位で検査すると既存の指摘が多く出るため、新たに混入した空行の違反を見分けにくくなります。P06 の完了後も、この 3 ファイルの指摘は残ります。

### 推奨される対応策

- **恒久対応案**: P06 の対象に上記 3 ファイルを加えるか、別の案件として、`python3 app/general/bin/check_c_blank_lines.py --fix` (または手作業) で空行を調整します。`clang-format` の結果、Linux と Windows の `make` と `make test` (`promptWindowsTest` は Windows だけ) と、指摘 0 件を確認します。
- **参考情報**: `app/general/docs/coding-guideline.md`、`app/general/bin/check_c_blank_lines.py`、対策元の BL-022、簡易 ADR の LADR-006。
