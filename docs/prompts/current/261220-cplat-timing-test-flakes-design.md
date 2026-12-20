<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-20 09:45:33 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-timing-test-flakes-overview.md`、`261220-cplat-timing-test-flakes-discussion.md`、`261220-cplat-timing-test-flakes-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261220 cplat の時間判定テストの安定化 最終仕様

## 待機の有無と戻り値で同期テストの合否を判定する

[syncSleepMsTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc) の既存の 2 ケースから、呼び出し前後の時刻取得と 100 ms 未満という上限判定を削除します。  
経過時間には負荷による実行の遅れも含まれるため、各ケースに戻り値と関数の呼び出し回数の確認を追加します。

### 有限負値と 0 ms で期待する戻り値

テストでは `cplat_test_timespan_from_milliseconds` で時間幅を作り、`cplat_sleep` の戻り値を確認します。

- `syncSleepMsTest.negative_returns_immediately` では、有限負値の -1 ms を指定し、`CPLAT_ERR_INVALID_ARGUMENT` を期待します。
- `syncSleepMsTest.zero_returns_immediately` では、0 ms を指定し、`CPLAT_OK` を期待します。

正の待機時間を指定する `elapses_at_least_specified_duration` では、既存の下限の確認を維持します。

### 両ケースで待機処理への進入を監視する

Linux と Windows では、`mock_cplat` で `cplat_monotonic_time_now` の呼び出し回数を確認します。  
Linux ではさらに `mock_time` で `nanosleep` を監視します。  
各関数の期待回数は 0 回とし、`cplat_sleep` を呼び出す前に `EXPECT_CALL` で `Times(0)` を指定します。

> [!NOTE]
> 有限負値の場合は期限の作成時に引数エラーが返り、0 ms の場合は時計を読まずに期限切れを示す `no_wait` が設定されます。
> どちらの場合も待機ループに入る前に処理が終わります。
> Windows では時計の取得を通じて有限待機への進入を検出します。`Sleep` の呼び出しは直接監視しません。

## IPC の接続と要求を別々に判定する

[ipcIntegrationBackendTest.cc](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc) の `ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe` に接続失敗の集計と失敗時の診断を追加します。  
バックエンドごとに 40 回の接続と 40 回の要求がすべて成功した場合に合格とします。

### アイドル期限と待機時間を維持する

サーバーのワーカー数は 2、最大接続数は 16、アイドル期限は 100 ms とします。  
接続と要求のタイムアウトはそれぞれ 2000 ms のまま、次の操作を 10 周繰り返します。

1. `cplat_ipc_client_open` で 4 回接続を試みます。成功したハンドルには接続時の添字を対応付け、失敗した場合は接続失敗として数えます。
2. 4 回の試行後に 250 ms 待機します。
3. 開いたハンドルごとに `cplat_ipc_client_call` でエコー要求を 1 回送ります。`CPLAT_OK` 以外の戻り値はすべて要求失敗として数え、再送しません。
4. 各ハンドルは要求の成否にかかわらず `cplat_ipc_client_close` で閉じます。

接続や要求に失敗しても記録を残して試行を続けます。  
全周を終えたら `cplat_ipc_server_dispose` でサーバーを解放し、接続失敗と要求失敗がそれぞれ 0 件であることを確認します。  
例えば、接続に 1 回失敗し、残りの 39 接続で要求がすべて成功した場合もテストは失敗です。

### 失敗した操作と接続履歴を特定する

接続と要求の各呼び出しに初期化済みの `cplat_error` を渡します。  
失敗時だけ次の情報を出力します。

- バックエンド、周回番号、接続時の添字
- 接続の戻り値、失敗した操作の種別、失敗した呼び出しの戻り値
- 詳細エラーのうち値が設定された `domain`、`result`、`code`
- 相手の接続状態が不明であること

詳細エラーが設定されていない場合も呼び出しの戻り値は必ず残します。  
IPC の失敗時は `status_out` が無効なため、診断に使いません。  
調査は公開 API の結果と操作履歴から始め、内部の計測が必要になった場合は計測箇所と方法を別途合意します。

> [!IMPORTANT]
> 250 ms の待機を終えても、サーバーが接続を回収したかどうかは分かりません。
> クライアントは送信前に切断を検出すると再接続しますが、送信直後に相手が切断すると要求の処理結果を判断できません。
> この場合に仕様上返り得る `CPLAT_ERR_EOF` も調査中はテストの失敗として記録します。
> この戻り値だけで製品の不具合とは判定しません。

## 判定の根拠をテストのコメントに残す

`syncSleepMsTest.cc` には、経過時間からは待機の有無を区別できない理由と、各 OS で監視する関数を記載します。  
負値には異常系、0 ms には正常系のタグを使い、呼び出し回数の期待には `Pre-Assert確認`、戻り値の検査には `確認` のタグを付けます。

`ipcIntegrationBackendTest.cc` の手順コメントには、接続を試みてから 250 ms 待つ操作を記載します。  
切断や再接続の成立を断定する表現を改め、接続と要求の成功を個別に確認する理由と、切断の境界での失敗も調査する理由を残します。  
確認タグは接続失敗と要求失敗の各集計に合わせます。

[同期の機能仕様](../../functional-spec/sync.md) の有限負値と即時指定の扱い、および [IPC の機能仕様](../../functional-spec/ipc.md) の再接続と再送禁止の要件に照らしてコメントを確認します。  
今回のテスト変更では製品の要件を変更しません。

## 作業の順序と受入条件

### 両 OS でテスト実行体の全件を確認する

1. 同期テストの判定を変更し、次に IPC テストの集計と診断を追加します。
2. 両ファイルのコメントと確認タグを更新し、実際の検査内容と照合します。
3. 実行許可を得た後、Linux と Windows のそれぞれで、両ファイルがある `syncTest` と `ipcIntegrationTest` の各ディレクトリで `make`、`make test` の順に実行します。
4. 各ディレクトリの `results/all_tests/summary.md` で全件の結果を確認します。内容のある `.warn` ファイルを調べ、診断と確認タグが判定内容に合っているかを確認します。

局所検証の合格条件は、両 OS で両テスト実行体の全件が成功することです。  
同期テストには正の待機時間のケースも含めます。  
IPC テストでは Linux で AF_UNIX、Windows で AF_UNIX と名前付きパイプを確認します。

### Windows で負荷をかけて失敗の再現を調べる

Windows では、別のプロセスで CPU 負荷をかけながら、次の 2 件をそれぞれ 10 回、局所的に繰り返し実行します。負荷の与え方 (プロセスの種類と数) は調査の時点で選び、実際の条件を記録します。

- `syncSleepMsTest.negative_returns_immediately`
- `Backends/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/0` (AF_UNIX)

実際の負荷条件と実行結果を記録し、最初に失敗した時点で診断を保存して反復を停止します。  
同期テストでは戻り値と監視対象の呼び出し回数を、IPC テストでは接続と要求のどちらが失敗したかを確認します。

### 調査の完了と不具合の解消を区別する

失敗が再現しない場合や原因を特定できない場合は、追加した診断と調査記録を受入対象とします。  
局所的な負荷試験で成功しても、元の全体テストでの失敗が解消したとは判断しません。  
解消を立証できない項目は、原因究明と恒久対策を残課題として記録します。

原因を特定した場合は、根拠と修正案を示して仕様を再検討します。  
製品側に原因がある場合は、この案件の最終仕様を改版し、変更するファイルと回帰試験を提示します。  
再承認を得てから製品を修正し、回帰試験を実施します。
