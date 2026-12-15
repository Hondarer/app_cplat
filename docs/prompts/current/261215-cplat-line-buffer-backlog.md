<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-15 21:46:48 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261215-cplat-line-buffer-overview.md`、`261215-cplat-line-buffer-design.md`、`261215-cplat-line-buffer-discussion.md`、`261215-cplat-line-buffer-lightadr.md` (削除あり)
下流文書: (この残課題一覧を対策する継続作業の生成物パスを追記。未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261215 cplat 行バッファー 残課題一覧

## 案件の識別

案件名: cplat 行バッファー  
作成日: 2026-12-15  
整理状態: 随時追記中

## 残課題一覧

Table: 残課題

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | ipcClientTest が ol8 の CI で異常終了した | CI で摘出 | 未定 | 未着手 |

## BL-001 ipcClientTest が ol8 の CI で異常終了した

### 概要と問題点

CI 49497729181 (root 4e315e39) の ol8 のジョブで、`ipcClientTest.ClientOpenLockCreateFailure` が `CPLAT_ABORT: local lock を破棄できません` (`prod/libsrc/cplat/sync/sync_linux.c` の `cplat_local_lock_dispose`、`pthread_mutex_destroy` の失敗) で異常終了しました。同じバッチの残り 24 件は未実行になりました。直前に `cplat_timespan_infinity()` の uninteresting call の警告が 2 回出ています。

### 経緯と見送り理由

この案件の変更とは関係がありません。CI 49459199303 の ol8 では同じテストが成功しており、ol9 と ol10 でも成功したため、一過性と判断して失敗したジョブを再実行しました。再発した場合は、ロックしたままの破棄か、試験のサーバーと注入の干渉かを調べます。

### 影響範囲とリスク

製品コードで、使用中の排他を破棄する経路があれば、プロセスの異常終了になります。試験だけの問題であれば、CI が不定期に失敗します。

### 推奨される対応策

`cplat_ipc_client_open` の排他の作成に失敗した経路と、試験の `TearDown` の `cplat_ipc_server_dispose` が破棄する排他を調べ、`pthread_mutex_destroy` が失敗する条件 (EBUSY) を特定します。
