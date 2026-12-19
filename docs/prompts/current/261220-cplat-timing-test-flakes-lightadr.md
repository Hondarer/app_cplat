<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-20 08:55:27 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-timing-test-flakes-overview.md`、`261220-cplat-timing-test-flakes-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261220 cplat の時間判定テストの安定化 簡易 ADR

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-待機のテストの判定) | 待機のテストの判定 | 2026-12-20 | [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定)、[Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法)、[Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い) |
| [LADR-002](#ladr-002-ipc-の繰り返し切断のテストの判定と記録) | IPC の繰り返し切断のテストの判定と記録 | 2026-12-20 | [Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定)、[Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)、[Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否)、[Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件) |
| [LADR-003](#ladr-003-調査と修正の範囲) | 調査と修正の範囲 | 2026-12-20 | [Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件)、[Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲)、[Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) |
| [LADR-004](#ladr-004-局所検証の対象) | 局所検証の対象 | 2026-12-20 | [Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) |

## LADR-001 待機のテストの判定

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

syncSleepMsTest の負値と 0 の指定のテストは、経過時間の上限で合否を決めており、全体テストの負荷で失敗しました。上限に代わる判定を決める必要がありました。

### 得られた事実

- [syncSleepMsTest.cc 28–43 行](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc#L28) は戻り値を捨て、経過時間だけを判定します。 ([Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定) の Context)
- [sync_linux.c 1025–1068 行](../../../prod/libsrc/cplat/sync/sync_linux.c#L1025) と [sync_windows.c 822–860 行](../../../prod/libsrc/cplat/sync/sync_windows.c#L822) は期限の作成に失敗した場合と待機時間が 0 の場合に、待機ループの手前で戻ります。 ([Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法) の Context)
- [syncSleepMsTest.cc 8–24 行](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc#L8) と 28–43 は同じ 100 ms 未満という条件を使います。 ([Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い) の Context)

### 決定

- 待機時間の上限に代わる判定: 引数エラーと待機処理に入らないことを確認します。
- 待機処理の監視方法: 両 OS で時計の取得を監視し、Linux では nanosleep も監視します。
- ゼロ指定の扱い: 0 ms も上限判定を外し、成功と待機の有無を確認します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:55 | [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定) | A | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法) | A | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い) | A | なし | 新規に決定 |

## LADR-002 IPC の繰り返し切断のテストの判定と記録

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

RepeatedIdleDisconnectsAreSafe/0 は、40 回の呼び出しのうち 1 回が CPLAT_OK にならずに失敗し、原因 (負荷による時間の外れか、切断の競合か) を切り分けられませんでした。合否の条件と、記録する情報を決める必要がありました。

### 得られた事実

- [ipcIntegrationBackendTest.cc 698–725 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L698) では各周で 4 回、計 10 周にわたり接続を試みます。 ([Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定) の Context)
- [ipcIntegrationBackendTest.cc 705–724 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L705) は詳細エラーに nullptr を渡し、失敗数だけを残します。 ([Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲) の Context)
- [ipcIntegrationBackendTest.cc 718–729 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L718) は CPLAT_OK 以外をすべて失敗とします。 ([Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否) の Context)
- [ipcIntegrationBackendTest.cc 681–719 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L681) ではワーカー 2、最大接続数 16、アイドル期限 100 ms で、各周の接続後に 250 ms 待ちます。 ([Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件) の Context)

### 決定

- 接続を開けなかった場合の判定: 接続失敗を要求失敗と分けて数え、全 40 接続の成功を求めます。
- 接続状態の記録範囲: まず公開 API の結果と操作履歴を記録します。
- 切断境界での合否: 調査中は全要求の成功を求め、例外を設けません。
- アイドル切断の試験条件: まず元の待機条件を保ちます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:55 | [Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定) | A | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲) | A | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否) | A | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件) | A | なし | 新規に決定 |

## LADR-003 調査と修正の範囲

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

失敗が再現しない可能性と、原因が製品側にある可能性があり、案件の成果と修正の範囲を決める必要がありました。

### 得られた事実

- BL-001 の 43–49 行は切断の競合の可能性を残し、診断情報を追加した再現調査を勧めています。 ([Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件) の Context)
- [ipc_client.c 243–275 行](../../../prod/libsrc/cplat_ipc/ipc_client.c#L243) の送信処理と [ipc_server.c 1164–1177 行](../../../prod/libsrc/cplat_ipc/ipc_server.c#L1164) の回収処理は、統合テストとは別の製品ソースにあります。 ([Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲) の Context)
- [261217-testfw-mock-teardown-race-overview.md 133–135 行](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md#L133) には全体テストでの失敗と再実行の経緯があります。 ([Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) の Context)

### 決定

- 原因未確定時の完了条件: 調査結果を成果とし、解消を立証できない項目は残します。
- 実装修正の範囲: この案件を再検討し、修正まで含めます。
- 負荷をかけた再現調査: 局所的な負荷試験から始めます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:55 | [Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件) | A | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲) | B | なし | 新規に決定 |
| 2026-12-20 08:55 | [Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) | A | なし | 新規に決定 |

## LADR-004 局所検証の対象

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

変更するテストの確認の範囲を決める必要がありました。

### 得られた事実

- [ipcIntegrationBackendTest.cc 734–739 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L734) は Linux で AF_UNIX、Windows で AF_UNIX と名前付きパイプを登録します。 ([Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) の Context)

### 決定

- 局所検証の対象: 両 OS で対象の 2 つのテスト実行体をすべて確認します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:55 | [Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | A | なし | 新規に決定 |
