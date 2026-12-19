<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-20 04:22:00 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261215-cplat-line-buffer-overview.md`、`261215-cplat-line-buffer-design.md`、`261215-cplat-line-buffer-discussion.md`、`261215-cplat-line-buffer-lightadr.md` (削除あり)
下流文書: `../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md` ほか同じ案件の文書 (未作成・削除あり)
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
| BL-001 | ipcClientTest が ol8 の CI で不定期に異常終了する | CI で摘出 | 中 | 対応済み (継続案件 261217-testfw-mock-teardown-race) |

## BL-001 ipcClientTest が ol8 の CI で不定期に異常終了する

### 概要と問題点

CI 49497729181 (root 4e315e39) の ol8 のジョブで、`ipcClientTest.ClientOpenLockCreateFailure` が `CPLAT_ABORT: local lock を破棄できません` (`prod/libsrc/cplat/sync/sync_linux.c` の `cplat_local_lock_dispose`、`pthread_mutex_destroy` の失敗) で異常終了しました。同じバッチの残り 24 件は未実行になりました。直前に `cplat_timespan_infinity()` の uninteresting call の警告が 2 回出ています。

### 経緯と見送り理由

この案件の変更とは関係がありません。CI 49459199303 の ol8 では同じテストが成功しており、ol9 と ol10 でも成功したため、一過性と判断して失敗したジョブを再実行しました。失敗したジョブの再実行 (attempt 2) では成功し、再発しませんでした。この案件の範囲外のため、原因の調査は見送りました。

2026-12-17 に、CI 49966541317 (root 256ea644) の ol10 のジョブで、同じテストが同じメッセージ (`sync_linux.c` の 255 行目) で異常終了し、再発しました。一過性ではないものとして、原因を調べます。

2026-12-17 に kiro-cli で原因を調べ、再現しました (`--gtest_repeat=4000` を 16 並列で、12 プロセスが同じメッセージで異常終了)。原因は製品コードではなく、テスト基盤にあります。

- 異常終了するのは、`TearDown` の `cplat_ipc_server_dispose` が破棄する `server->lock` です。gdb で見た mutex は、ロックされておらず (`__lock=0`、`__owner=0`)、利用数 `__nusers` が -1 にずれていました。lock を取らない unlock が 1 回あったため、`pthread_mutex_destroy` が EBUSY を返しています。
- `SetUp` が起動したサーバーの io スレッドは、テストの本体と並行して `cplat_local_lock_lock(server->lock, cplat_timespan_infinity())` と unlock を繰り返します。テストの本体の終わりで `NiceMock<Mock_cplat>` を破棄する途中に io スレッドが mock の呼び出し口を通ると、`ON_CALL` が消えた mock が呼ばれます。`cplat_timespan_infinity()` が {0, 0} を、`cplat_local_lock_lock` が何もせずに 0 を返すため、lock を取らないまま、実体の unlock を呼びます (CI で出た uninteresting call の警告 2 回に当たります)。
- mock の呼び出し口は `if (_mock_cplat != nullptr) _mock_cplat->...` の形で、登録の側の競合は対策済みですが、登録の解除の側の競合は対策されていません。
- テストの先頭でサーバーを止める修正 (`stop_server()`) を一時的に当てると、12 並列で 2000 回ずつ実行して全件が成功しました。ただし、`ipcClientTest.cc` には、サーバーの稼働中に `NiceMock<Mock_cplat>` を作るテストがほかに 5 つあり、同じ競合が潜んでいます。

### 影響範囲とリスク

製品コードへの影響はありません。影響範囲は、サーバーやスレッドを動かしたまま mock を作って破棄するテストです (cplat の ipcClientTest のほか、同じ形のテストが他の mock にもあれば同様)。CI が不定期に失敗し、再実行に約 3 時間かかります。

### 推奨される対応策

根本の対策として、mock の呼び出し口で実行中の呼び出しを数え、mock のデストラクターが登録を解除した後に、その数が 0 になるまで待つようにします。mock の呼び出し口は `framework/testfw` のマクロとラッパーで作られるため、testfw の共通の改修になり、cplat 以外の mock にも効きます。根本の対策を入れるまでの間は、サーバーの稼働中に mock を作るテストで、mock を作る前にサーバーを止めることで回避できます。

### 継続作業での経緯と対処

2026-12-17 に、testfw の継続案件 `261217-testfw-mock-teardown-race` (`framework/testfw/docs/prompts/current/`) で検討を始めました。状態は検討中です。

2026-12-17 に、継続案件で最終仕様を作成しました。testfw の共通の仕組み (呼び出し口で実行中の呼び出しを数え、mock の破棄は登録の解除の後に 0 になるまで待つ。上限 10 秒) を入れ、すべての mock の呼び出し口を移します。`ipcClientTest` の 6 つのテストは、mock を作る前にサーバーを止める形に改めます。状態は対応中です。

2026-12-20 に、継続案件の実装と検証を終えました。testfw の mock の登録と解除のマクロに、実行中の呼び出しの数え上げと破棄の待ち (上限 10 秒で失敗) を入れ、testfw、cplat、porter と、calc、cjson、lua、sqlite、zlib、openssl の mock の呼び出し口をガードの形に移しました。`ipcClientTest` のうちサーバーの稼働中に mock を作るテストは数え直すと 7 つあり、7 つとも mock を作る前にサーバーを止める形に改めました。再現の条件 (WSL で `ipcClientTest` を 16 並列、各 `--gtest_repeat=4000`) で、対策の前は 16 プロセスのうち 12 が異常終了していましたが、対策の後は計 64,000 回の実行で異常終了は 0 件でした。WSL と Windows の全体のテストで、破棄の待ちが上限を超えた例は 0 件です。状態は対応済みです。
