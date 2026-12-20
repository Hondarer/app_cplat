<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-21 02:32:49 JST
最終更新エージェント: claude code (Opus 5.5、委譲先のサブエージェント) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-fork-child-contract-overview.md`、`261220-cplat-fork-child-contract-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261220 cplat の fork 子契約と残課題 簡易 ADR

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-fork-の子の契約) | fork の子の契約 | 2026-12-20 | [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-002](261220-cplat-fork-child-contract-discussion.md#q-002-fork-の子での登録と中継の対象の実行の結果)、[Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲)、[Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) |
| [LADR-002](#ladr-002-死亡テストの方式とテストの構成) | 死亡テストの方式とテストの構成 | 2026-12-20 | [Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式)、[Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成)、[Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い) |
| [LADR-003](#ladr-003-porter-の-tcpserver-の-fork-の子) | porter の tcpServer の fork の子 | 2026-12-20 | [Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) |
| [LADR-004](#ladr-004-account-session-の検証用サービス) | account-session の検証用サービス | 2026-12-20 | [Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス) |
| [LADR-005](#ladr-005-bl-004-と-testfw-の文書) | BL-004 と testfw の文書 | 2026-12-20 | [Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い)、[Q-010](261220-cplat-fork-child-contract-discussion.md#q-010-testfw-の文書への-mock-の寿命の前提の追記) |
| [LADR-006](#ladr-006-検証の範囲と対策元の更新) | 検証の範囲と対策元の更新 | 2026-12-20 | [Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲)、[Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) |

## LADR-001 fork の子の契約

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

exec しない fork の子へ cplat のプロセスの状態をどう引き継ぐかの契約が、1 モジュールにしかなく、POSIX の規則とも両立しません。

### 得られた事実

- Q-001 から Q-003 で cplat の契約の全体を、[Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) から [Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い) でテストの構成を、[Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) で利用する app の結合を決めます。 ([Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) の Context)
- 子を検出できるのは、親が終了処理を準備した後 (子のハンドラーを登録した後) の `fork()` です。 ([Q-002](261220-cplat-fork-child-contract-discussion.md#q-002-fork-の子での登録と中継の対象の実行の結果) の Context)
- [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) は終了処理の扱いだけを決めます。 ([Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲) の Context)
- 内部の後始末を登録する `cplat_internal_cleanup_register()` は、`prepare_shutdown()` を通った後に `shutdown_lock()` で終了処理のロックを取ります。親の別のスレッドがこのロックを持ったまま `fork()` すると、子はここで止まります。 ([Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) の Context)
- `cplat_internal_cleanup_register()` の呼び出し元は、`argparser.c` の既定パーサーの初期化 (失敗すると、そのプロセスでは既定パーサーを使えない) と、`elevated_process.c` の Windows の区間です。 ([Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) の Context)

### 決定

- exec しない fork の子と終了処理の状態の契約: 子プロセスへ終了処理の状態を引き継がない契約にする。`exec` しない `fork()` の子では、終了のシグナルは既定の動作、`exit()` では cplat の処理を何も呼ばず、専用のスレッドの作り直しを削除する
- fork の子での登録と中継の対象の実行の結果: ロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す (中継の対象の実行は起動しない)
- fork の子での内部の後始末の登録の結果: `cplat_internal_cleanup_register()` も、公開の登録関数と同じく、ロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す。`shutdown_internal.h` の `@retval` に追加する
- fork の子で使える cplat の関数の範囲: POSIX の `fork()` の規則に従うと書き、cplat が加える条件は終了処理 (子では働かない) だけにする

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-002](261220-cplat-fork-child-contract-discussion.md#q-002-fork-の子での登録と中継の対象の実行の結果) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲) | A | なし | 新規に決定 |
| 2026-12-20 17:27 | [Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) | A | なし | 内部の後始末の登録の結果を追加 |

## LADR-002 死亡テストの方式とテストの構成

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

死亡テストの子プロセスの起動方式と、processTest と shutdownTest の構成を決める必要があります。

### 得られた事実

- gtest の既定の方式 `fast` は、Linux で `exec` しない `fork()` の子でテストの文を実行します。 ([Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) の Context)
- 同じ 4 シナリオが、OS ごとに別の仕組みで二重に実装されています。 ([Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成) の Context)
- [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) の案 A では、作り直しの処理がなくなります。 ([Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い) の Context)

### 決定

- Linux の死亡テストの子プロセスの起動方式: testfw の 2 つの main で `death_test_style` を `threadsafe` にし、両 OS で死亡テストの子を起動し直したプロセスにする
- processTest の中継のシナリオの構成: 役の表と本体を両 OS 共通にし、Linux も自己再起動の役で動かす (`EXPECT_EXIT` の 4 テストを廃止する)
- shutdownTest の fork テストの扱い: 検討時の 1252 行のテスト (`test_forked_child_terminates_by_default_without_reregistration`。登録し直さない子は既定の動作で終わる) を維持し、作り直しの 3 テストを、拒否 (ロックを持った状態の `fork()` を含む) と `exit()` の扱いを確かめる 2 テストに置き換える

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い) | A | なし | 新規に決定 |

## LADR-003 porter の tcpServer の fork の子

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

porter の tcpServer の fork の子の終わり方を、新しい契約に合わせる必要があります。

### 得られた事実

- tcpServer は、リポジトリで唯一、cplat を使うプロセスで `exec` しない `fork()` を行う製品のコードです。 ([Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) の Context)

### 決定

- porter の tcpServer の fork の子の終わり方: 子も `cplat_exit()` で終え、コメントを新しい契約の記述に合わせる

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) | A | なし | 新規に決定 |

## LADR-004 account-session の検証用サービス

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

手動の検証の手順が、個別の app (service-sample) を参照しています。

### 得られた事実

- BL-001 は、`app/cplat/docs/account-session-manual-verification.md` の 689 行にある service-sample の README へのリンクを指摘しています。照合すると、service-sample への依存はリンクだけでなく、検証項目の表、Windows の DLL の複製元、M9 の本文、後始末にもあります。 ([Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス) の Context)

### 決定

- account-session の M9 の検証用サービス: 付録の `cplatverify` にサービスのイベントを書くサブコマンドを加え、M9 と DLL の複製元を含めて、service-sample への参照をすべてなくす

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス) | A | なし | 新規に決定 |

## LADR-005 BL-004 と testfw の文書

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

BL-004 の扱いと、testfw の文書への mock の寿命の前提の追記を決める必要があります。

### 得られた事実

- `261217-testfw-mock-teardown-race` が、`framework/testfw/include/mock_instance.h` に呼び出しのガードと、登録の解除での最大 10 秒の待ちを入れました (testfw のコミット `7ed7877`、`2edf2a8`)。cplat の mock の呼び出し口も移行済みです (cplat のコミット `b29b11f4`)。 ([Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) の Context)
- ipcClientTest の 7 か所は、サーバーを止めてから mock を作る形に直されています。ipcServerTest の 17 か所は、全件でサーバーの起動前に mock を作り、mock の破棄の前にサーバーを破棄しています。 ([Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) の Context)
- `261217-testfw-mock-teardown-race` は、WBS 4.6 (CI の確認) が要注意、第 3 ゲートが一括提示待ちで、まだ最終承認されていません。 ([Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) の Context)
- BL-004 の「ほかに 14 本」は、現在の数と一致しません (`Mock_cplat` とスレッドを併用するのは、ipc の 2 ファイルを除いて 12 ファイル)。 ([Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) の Context)
- BL-004 の推奨は「バックグラウンドのスレッドが mock 経由の関数を呼んでいる間は、mock を生成も破棄もしない」規則を書くことでした。 ([Q-010](261220-cplat-fork-child-contract-discussion.md#q-010-testfw-の文書への-mock-の寿命の前提の追記) の Context)

### 決定

- BL-004 の扱い: `261217-testfw-mock-teardown-race` で対策済みとし、本案件では対策元の状態の更新だけを行う
- testfw の文書への mock の寿命の前提の追記: `how-to-mock.md` のガードの節に、前提の 2 点だけを書き加える

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-010](261220-cplat-fork-child-contract-discussion.md#q-010-testfw-の文書への-mock-の寿命の前提の追記) | A | なし | 新規に決定 |

## LADR-006 検証の範囲と対策元の更新

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

変更後の検証の範囲と、対策元の残課題一覧の更新の時期を決める必要があります。

### 得られた事実

- [Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) の案 A は framework (testfw) を変更するため、全 app の Linux の死亡テストへ影響します。 ([Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲) の Context)
- agree-before-implement スキルは、過去の `backlog.md` を対策する場合に、案件の開始、検討と設計、実装と検証、整理の各時点で状態を更新する手順を定めています。 ([Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) の Context)

### 決定

- 変更後の検証の範囲: 死亡テストを持つディレクトリと変更したディレクトリに絞って、両 OS で局所検証する
- 対策元の残課題一覧の更新時期: 第 1 ゲートの通過後から、スキルの手順どおり各時点で更新する

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) | A | なし | 新規に決定 |
