<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-17 18:19:27 JST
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
整理状態: 整理済み

## 残課題一覧

Table: 残課題

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | ipcClientTest が ol8 の CI で不定期に異常終了する | CI で摘出 | 中 | 検討中 |

## BL-001 ipcClientTest が ol8 の CI で不定期に異常終了する

### 概要と問題点

CI 49497729181 (root 4e315e39) の ol8 のジョブで、`ipcClientTest.ClientOpenLockCreateFailure` が `CPLAT_ABORT: local lock を破棄できません` (`prod/libsrc/cplat/sync/sync_linux.c` の `cplat_local_lock_dispose`、`pthread_mutex_destroy` の失敗) で異常終了しました。同じバッチの残り 24 件は未実行になりました。直前に `cplat_timespan_infinity()` の uninteresting call の警告が 2 回出ています。

### 経緯と見送り理由

この案件の変更とは関係がありません。CI 49459199303 の ol8 では同じテストが成功しており、ol9 と ol10 でも成功したため、一過性と判断して失敗したジョブを再実行しました。失敗したジョブの再実行 (attempt 2) では成功し、再発しませんでした。この案件の範囲外のため、原因の調査は見送りました。

2026-12-17 に、CI 49966541317 (root 256ea644) の ol10 のジョブで、同じテストが同じメッセージ (`sync_linux.c` の 255 行目) で異常終了し、再発しました。一過性ではないものとして、原因を調べます。

### 影響範囲とリスク

影響範囲は cplat の ipc の持続接続 (`cplat_ipc_client_open` と、試験の `cplat_ipc_server_dispose`) です。製品コードで使用中の排他を破棄する経路があれば、利用側のプロセスが異常終了します。試験だけの問題であっても、CI が不定期に失敗し、再実行に約 3 時間かかります。

### 推奨される対応策

`cplat_ipc_client_open` の排他の作成に失敗した経路と、試験の `TearDown` の `cplat_ipc_server_dispose` が破棄する排他を調べ、`pthread_mutex_destroy` が失敗する条件 (EBUSY) を特定します。排他の作成の失敗を注入した試験の中で、サーバー側のスレッドが同じ mock の注入を消費していないかも確かめます。再現には、ol8 のコンテナーで ipcClientTest を繰り返し実行します。
