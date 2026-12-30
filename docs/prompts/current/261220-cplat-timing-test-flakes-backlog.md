<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-26 22:32:06 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-timing-test-flakes-overview.md`、`261220-cplat-timing-test-flakes-design.md`、`261220-cplat-timing-test-flakes-discussion.md`、`261220-cplat-timing-test-flakes-lightadr.md` (削除あり)
下流文書: `../../../../../framework/testfw/docs/prompts/current/261226-test-stability-overview.md` (全体管理文書。未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261220 cplat 時間判定テストの不安定 残課題一覧

## 案件の識別

案件名: cplat の時間の判定のテストの不安定  
作成日: 2026-12-20  
整理状態: 整理済み

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| [BL-001](#bl-001-windows-の全体テストでの-2-件の失敗の原因が未特定) | Windows の全体テストでの 2 件の失敗の原因が未特定 | 作業中摘出 | 低 | 対策済み (継続案件 261226-test-stability) |

## BL-001 Windows の全体テストでの 2 件の失敗の原因が未特定

### 概要と問題点

- **現状の事象**: Windows の全体テストで、`syncSleepMsTest.negative_returns_immediately` と `Backends/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/0` (AF_UNIX) が 1 回ずつ失敗しました。この案件では、経過時間の上限による判定を戻り値と呼び出し回数の確認に置き換え、IPC の接続と要求の失敗を分けて記録する診断を加えました。しかし、Windows で 72 個の CPU 負荷のジョブ (使用率 100%) をかけた状態で 2 件を 10 回ずつ単独に実行しても、失敗は再現しませんでした。
- **本来あるべき姿**: 失敗の原因が特定され、全体テストで同じ失敗が起きないことが確かめられていること。

### 経緯と見送り理由

- **摘出契機**: この案件の負荷をかけた再現の調査 (2026-12-20 14:19 ごろの Windows 側の報告)
- **今回の見送り理由**: 局所の負荷試験では再現せず、原因を特定できなかったため。最終仕様の定めにより、局所の負荷試験の成功をもって全体テストでの失敗の解消とはしません。
- **継続作業での経緯と対処**: 2026-12-22 18:15 JST に、検証機での全体テストの 1 回目 (2026-12-22) の結果を記録しました。CPU の数と同じ 8 並列で実行し、2 件とも成功しました。閉じる条件の 3 回のうちの 1 回と数えます。詳細は `261220-cplat-timing-test-flakes-overview.md` の「反映と検証の記録」にあります。

### 影響範囲とリスク

- **影響対象**: `app/cplat/test/src/libcplatTest/sync/syncTest/`、`app/cplat/test/src/integration/ipc/ipcIntegrationTest/` の Windows での全体テスト
- **放置した場合のリスク**: 全体テストがまれに失敗し、CI や回帰の判断を誤らせます。同期のテストは経過時間の上限を外したため、同じ形の失敗は起きにくくなっています。IPC のテストは、再発すれば追加した診断で接続と要求のどちらの失敗かが分かります。

### 推奨される対応策

- **恒久対応案**: 次に Windows の全体テストで失敗した場合に、追加した診断の出力を保存し、接続と要求のどちらで失敗したか、そのときに並行して動いていたテストのディレクトリを確かめてから、原因と対策を検討します。再現しないまま一定期間 (たとえば全体テストの 3 回) 失敗がなければ、解消として閉じる判断をユーザーと合意します。
- **参考情報**: 最終仕様 `261220-cplat-timing-test-flakes-design.md` の「Windows で負荷をかけて失敗の再現を調べる」と「調査の完了と不具合の解消を区別する」。Windows 側のログは別のセッションの scratchpad (`s32\stress`) にあり、リポジトリには残していません。

### 継続作業での経緯と対処

- 2026-12-26: [261226-test-stability](../../../../../framework/testfw/docs/prompts/current/261226-test-stability-overview.md) で検討を開始しました。2 件とも、2026-12-20 以降の CI で再発の記録はありません。失敗した AF_UNIX の組み合わせは、cplat abc19e6d でなくなりました。
- 2026-12-26: [261226-test-stability](../../../../../framework/testfw/docs/prompts/current/261226-test-stability-overview.md) 最終仕様の案に対策の方針をまとめ、承認を待っています。承認の後に、対策済みとして閉じます。
- 2026-12-26: 対策済みとして閉じました。判定を直した cplat 2a3bdfbd を含む CI で、Windows の cplat のテストが 37 回成功し、2 件の再発はありません。検証機の全体テストも 1 回成功しています。`RepeatedIdleDisconnectsAreSafe/0` の失敗の原因は特定できていませんが、失敗した Unix ドメイン ソケットの組み合わせは、cplat abc19e6d で Windows からなくなりました。再発した場合は、新しい残課題として調べます。
