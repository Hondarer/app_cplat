<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-21 00:08:24 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-ipc-test-completion-overview.md`、`261220-cplat-ipc-test-completion-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261220 cplat_ipc テストの補完 簡易 ADR

この文書は、検討で得られた事実、ユーザーの選択とコメント、および現時点で有効な決定事項をまとめた簡易 ADR (Architectural Decision Record) です。

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-windows-専用ソースの条件網羅の規範) | Windows 専用ソースの条件網羅の規範 | 2026-12-20 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) |
| [LADR-002](#ladr-002-bl-017-の移管と-testfw-の-windows-api-の-mock) | BL-017 の移管と testfw の Windows API の mock | 2026-12-20 | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock) |
| [LADR-003](#ladr-003-cplat-の-mock-の-api-表方式への移行) | cplat の mock の API 表方式への移行 | 2026-12-20 | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成)、[Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件) |
| [LADR-004](#ladr-004-mock-自体のテストの規範) | mock 自体のテストの規範 | 2026-12-20 | [Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、[Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期)、[Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-mock_syslog-の-syslog-が差し替えられない不具合の扱い) |
| [LADR-005](#ladr-005-ライブラリ内部の呼び出しの-os-差) | ライブラリ内部の呼び出しの OS 差 | 2026-12-20 | [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) |
| [LADR-006](#ladr-006-既存の空行の指摘と受入確認の範囲) | 既存の空行の指摘と受入確認の範囲 | 2026-12-20 | [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘)、[Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) |

## LADR-001 Windows 専用ソースの条件網羅の規範

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

Windows 専用のソースの条件網羅 (C2) を判定する規範が、リポジトリ全体にありません。

### 得られた事実

- BL-017 は 3 ファイルの問題に見えますが、規範の欠落の 1 つの現れです。 ([Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) の Context)

### 決定

- Windows 専用ソースの条件網羅の規範: OS 専用ファイルを薄くする規範を testfw に定め、判断の論理は Linux で C2 を計測し、薄い OS 層は行網羅と mock による失敗の注入で判定する。全 app に適用する。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 13:20 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) | A | なし | 新規に決定 |

## LADR-002 BL-017 の移管と testfw の Windows API の mock

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

BL-017 は 3 ソースだけの問題ではなく、規範の制定と全件の移行が必要です。

### 得られた事実

- 推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` 180〜182 行、210 行) は、P08 (この案件) を P09、P10 (アカウントの案件) より先に置いています。 ([Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) の Context)
- 現行の 3 ソースが呼ぶ API のうち、`WSASocketW`、`SetFileInformationByHandle`、`CreateMutexW`、`CreateIoCompletionPort`、`PeekNamedPipe`、`LocalFree`、`EqualSid`、`ConvertStringSecurityDescriptorToSecurityDescriptorW` は、`framework/testfw/include/mock_*.h` と `app/cplat/test/include/` のどちらにも定義がありません。 ([Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock) の Context)

### 決定

- BL-017 を扱う案件と時期: BL-017 を、規範の制定と全件の移行を行う新しい案件へ移し、アカウントの案件の実装の後に始める。
- testfw に足りない Windows API の mock: 足りない mock を testfw に追加し、失敗の経路へ到達させる。追加する一覧は、BL-017 を扱う案件 ([Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)) で、変更後のソースから確定する。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 13:20 | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) | A | なし | 新規に決定 |
| 2026-12-20 13:20 | [Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock) | A | なし | 新規に決定 |

## LADR-003 cplat の mock の API 表方式への移行

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

cplat の 2 つの mock は関数の一覧を手で複数か所に書いており、第三者ライブラリの mock の API 表方式と非対称です。

### 得られた事実

- BL-013 の危険 (動的に解決する関数名の誤り、Windows の `MOCK_CPLAT_IPC_LINK_IMPL` の登録の漏れ) は、同じ関数の一覧を手で 4 か所に書いていることから生じます。 ([Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成) の Context)
- `mock_cplat` は `.cc` が 597 本、`MOCK_CPLAT_LINK_IMPL` が 691 件で、`app/cplat/test/` のほぼすべてのテストがリンクします。 ([Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件) の Context)

### 決定

- cplat の mock の構成: `mock_cplat` と `mock_cplat_ipc` を API 表の方式へ移し、`exportTest` も同じ表で照合する。
- mock_cplat を API 表方式へ移す案件: この案件で `mock_cplat_ipc` を移し、`mock_cplat` は新しい案件で、先行する 2 案件の完了の後に移す。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 13:20 | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成) | A | なし | 新規に決定 |
| 2026-12-20 13:20 | [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件) | A | なし | 新規に決定 |

## LADR-004 mock 自体のテストの規範

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

mock 自体のテストを一時的とする運用が正本に書かれておらず、恒久テストも残っています。

### 得られた事実

- 2026-09-30 にユーザーが示した運用は「mock 自体の委譲を確かめるテストは確認の後に削除する」で、正本の文書には書かれていません。 ([Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範) の Context)
- 14 の mock ライブラリのうち、`mock_cplat`、`mock_libc`、`mock_libssh`、`mock_syslog` (`framework/testfw/libsrc/`)、`mock_calc`、`mock_calcbase` (`app/calc/test/libsrc/`)、`mock_porter` (`app/porter/test/libsrc/`) の 7 つに、ライブラリ単位のテストがありません。いずれも API 表の方式ではありません。 ([Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) の Context)
- 削除する関数ごとのテストは、`mock_cplat` を対象とするもの (`mockKeyAndAddressTest`、`stdioFgetsTest` の `delegates_line_buffer_operations`、`serviceApiTest` の 2 ケース) と、`mock_libc` を対象とするもの (`promptWindowsTest` の `readconsole_mock_uses_real_delegate`、`framework/testfw/test/src/mockInterfacesTest/`) です。 ([Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) の Context)
- `app/calc` は親リポジトリの管理下で、`app/porter` はサブモジュールです。 (2026-12-20 の作業ツリーの `.gitmodules`)
- 未登録時の動作は mock ごとに異なります。`mock_libc` と `mock_porter` は実関数へ委譲し、`mock_libssh` は `USE_REAL_LIBSSH` の定義がなければ偽の実装を返し、`mock_calc` と `mock_calcbase` は実関数へ委譲しません。`mock_syslog` は `LD_PRELOAD` で読み込む共有ライブラリで、`SYSLOG_TEST_FD` のパイプへ出力を書きます。 (2026-12-20 の作業ツリーの各 mock のソース)
- `mockSyslogTest` は実装時に 1 件中 0 件の成功でした。makefw が共有ライブラリを `-fvisibility=hidden` でビルドし、`mock_syslog.c` の `syslog()` に公開の指定がないため、`LD_PRELOAD` で読み込んでも `syslog()` が差し替わりませんでした。 ([Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-mock_syslog-の-syslog-が差し替えられない不具合の扱い) の Context)

### 決定

- mock 自体のテストの規範: 関数ごとの確認は表の照合に任せ、生成の仕組みを確かめる恒久テストを mock ライブラリごとに 1 つ置く。特定の関数だけのテストは削除する。
- 恒久テストを置く時期: この案件で、`mock_cplat` を除く 6 つ (`mock_libc`、`mock_libssh`、`mock_syslog`、`mock_calc`、`mock_calcbase`、`mock_porter`) に恒久テストを置き、`mock_libc` を対象とする関数ごとのテストを削除する。`mock_cplat` の恒久テスト (`mockCplatTest`) と、`mock_cplat` を対象とする関数ごとのテストの削除は、BL-002 の移行の案件で行う。
- 恒久テストで見つかった mock の不具合: `mock_syslog.c` の `syslog()` に `__attribute__((visibility("default")))` を付けて、この案件で直す。mock の動作 (処理の内容) は変えず、公開範囲だけを直す例外とする。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 13:20 | [Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範) | A | なし | 新規に決定 |
| 2026-12-20 17:25 | [Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) | B | なし | 恒久テストを置く時期を追加 |
| 2026-12-20 18:57 | [Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-mock_syslog-の-syslog-が差し替えられない不具合の扱い) | A | なし | 恒久テストで見つかった `mock_syslog` の公開範囲の不具合を、この案件で直す例外を追加 |

## LADR-005 ライブラリ内部の呼び出しの OS 差

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

Linux の共有ライブラリでは内部の呼び出しが mock に割り込まれ、Windows と扱いが異なります。

### 得られた事実

- `cplat_ipc_server_start` と `cplat_ipc_server_dispose` は内部で `cplat_ipc_server_stop` を呼びます (`app/cplat/prod/libsrc/cplat_ipc/ipc_server.c` 489、498、603 行)。 ([Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) の Context)

### 決定

- ライブラリ内部の呼び出しの OS 差: makefw の Linux の共有ライブラリのリンクに `-Wl,-Bsymbolic-functions` を加え、内部の呼び出しを両 OS で同じ扱いにする。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 13:20 | [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) | A | なし | 新規に決定 |

## LADR-006 既存の空行の指摘と受入確認の範囲

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

変更するテストの既存の指摘と、受入確認の範囲を決める必要があります。

### 得られた事実

- 2026-12-20 12:12 JST に `python3 app/general/bin/check_c_blank_lines.py app/cplat/test/src/libcplat_ipcTest` を実行し、50 件の指摘を確かめました。 ([Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘) の Context)
- Windows の DLL の探索とリンクの保持は Windows でしか確かめられません。 ([Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) の Context)

### 決定

- 変更するテストの既存の空行の指摘: 既存の指摘は直さず P06 に任せ、この案件で追加・変更する行は指摘 0 件にする。
- 受入確認の範囲: 変更したディレクトリの局所の確認を両 OS で行い、framework を変更した場合は CI の両 OS の結果も確かめる。全体テストは、必要と判断した時点でコストを示してユーザーに確認する。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 13:20 | [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘) | B | なし | 新規に決定 |
| 2026-12-20 13:20 | [Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) | A | なし | 新規に決定 |
