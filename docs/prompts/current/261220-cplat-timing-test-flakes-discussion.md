<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 08:03:34 JST
最終更新エージェント: codex
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-timing-test-flakes-overview.md` (削除あり)
下流文書: `261220-cplat-timing-test-flakes-lightadr.md`、`261220-cplat-timing-test-flakes-design.md`、`261220-cplat-timing-test-flakes-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat の時間判定テストの安定化 検討

## 明確化のための確認項目

### Q-001 待機時間の上限に代わる判定

**Status**

解決済み

**Question**

負の時間幅を渡したとき、何を合否の基準にしますか。

**Context**

- **経緯と背景**: [syncSleepMsTest.cc 28–43 行](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc#L28) は戻り値を捨て、経過時間だけを判定します。BL-001 の 32 行にある 109 ms は呼び出し前後の差で、OS が待機した証拠にはなりません。上限を延ばす案にも同じ問題が残り、新たな上限判定は依頼で示された方針に反します。
- **根拠資料**: [cplat_test_timespan.h 19–32 行](../../../test/src/cplat_test_timespan.h#L19) が作る -1 ms は秒部が -1、ナノ秒部が 999000000 です。44–50 行の無期限とは異なります。[sync.md 62–63 行](../../../docs/functional-spec/sync.md#L62) と [deadline.c 28–36 行](../../../prod/libsrc/cplat/clock/deadline.c#L28)、82–90 行によれば、有限負値は引数エラーです。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
EXPECT_LT(after - before, 100U);
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
const int rc = cplat_sleep(cplat_test_timespan_from_milliseconds(-1));
EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc);  // さらに待機経路への進入を監視
```

```text
案 B
EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc);  // 戻り値だけを確認
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 引数エラーと待機処理に入らないことを確認します。
- ➖ B: 引数エラーだけを確認します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 負荷に左右されず、待機後にエラーを返す誤りも検出すること  
理由: B では誤って待機してから同じ値を返しても成功します。A の検出範囲は監視する関数に依存します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-002](#q-002-待機処理の監視方法)、[Q-003](#q-003-ゼロ指定の扱い)、[Q-010](#q-010-局所検証の対象)

### Q-002 待機処理の監視方法

**Status**

解決済み

**Question**

待機しないことを、どの関数の呼び出し回数で確かめますか。

**Context**

- **経緯と背景**: [sync_linux.c 1025–1068 行](../../../prod/libsrc/cplat/sync/sync_linux.c#L1025) と [sync_windows.c 822–860 行](../../../prod/libsrc/cplat/sync/sync_windows.c#L822) は期限の作成に失敗した場合と待機時間が 0 の場合に、待機ループの手前で戻ります。[deadline.c 105–113 行](../../../prod/libsrc/cplat/clock/deadline.c#L105) では正の有限時間に対して単調増加時計を読みます。無期限の場合は時計を読まずに待機できるため、時計の監視だけでは OS 待機の有無を断定できません。
- **根拠資料**: [makepart.mk 2–14 行](../../../test/src/libcplatTest/sync/syncTest/makepart.mk#L2)、[syncTestHelper.h 5–7 行](../../../test/src/libcplatTest/sync/syncTest/syncTestHelper.h#L5)、[mock_cplat.h 2490 行](../../../test/include/mock_cplat.h#L2490) と [syncSleepMsTest.cc 50–94 行](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc#L50) で、共通の時計と Linux の nanosleep のモックを確認できます。Windows の Sleep は直接呼び出しており、この構成での置換は未確認です。[coding-guideline.md 835–844 行](../../../../../app/general/docs/coding-guideline.md#L835) に従って変数名を付け、[about-test-phase.md 28–36 行](../../../../../framework/testfw/docs/about-test-phase.md#L28) に従って事前の期待に確認タグを付けます。実ライブラリの追加でモック不足を補う案は [how-to-test.md 191–203 行](../../../../../framework/testfw/docs/how-to-test.md#L191) に反します。
- **現状または判断対象のコード引用**: 両 OS の実装から待機箇所を抜粋します。

```text
// Linux
if (nanosleep(&request, NULL) != 0 && errno != EINTR)
// Windows
Sleep((DWORD)wait_ms);
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
testing::NiceMock<Mock_cplat> mock_cplat;
EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(testing::_)).Times(0);
#if defined(PLATFORM_LINUX)
testing::NiceMock<Mock_time> mock_time;
EXPECT_CALL(mock_time, nanosleep(_, _, _, _, _)).Times(0);
#endif
```

```text
案 B
Linux: nanosleep の期待回数 = 0
Windows: Sleep の期待回数 = 0 (置換方法の設計が必要)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 両 OS で時計の取得を監視し、Linux では nanosleep も監視します。
- ➖ B: 各 OS の待機 API を直接監視します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 既存のモックで検出できる範囲と変更量  
理由: A は既存の構成で有限待機への誤った進入を検出できます。Windows で Sleep の不呼び出しを直接保証する必要があれば B を選び、モックの配置と対象ファイルを追加質問で決めます。負値と 0 の両方で監視を省く場合は、その他に「適用なし」と記入してください。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-001](#q-001-待機時間の上限に代わる判定)、[Q-003](#q-003-ゼロ指定の扱い)、[Q-009](#q-009-実装修正の範囲)

### Q-003 ゼロ指定の扱い

**Status**

解決済み

**Question**

同じ上限判定を使う 0 ms のテストも今回変更しますか。

**Context**

- **経緯と背景**: [syncSleepMsTest.cc 8–24 行](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc#L8) と 28–43 は同じ 100 ms 未満という条件を使います。47–115 行の正値のテストは Linux で待機要求、Windows で経過時間の下限を確認します。BL-001 に 0 ms の失敗記録はありません。
- **根拠資料**: [sync.h 559–571 行](../../../prod/include/cplat/sync/sync.h#L559) は 0 で OS 待機をせず成功することを明記しています。[deadline.c 105–110 行](../../../prod/libsrc/cplat/clock/deadline.c#L105) は時計を読まずに no_wait を設定します。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
EXPECT_LT(after - before, 100U);
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
const int rc = cplat_sleep(cplat_test_timespan_from_milliseconds(0));
EXPECT_EQ(CPLAT_OK, rc);  // 待機経路も監視
```

```text
案 B
変更対象 = negative_returns_immediately のみ
zero_returns_immediately = 現状維持
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 0 ms も上限判定を外し、成功と待機の有無を確認します。
- ➖ B: 0 ms は別件として残します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 同じ原因による失敗の予防  
理由: 同じファイルの同じ判定を一緒に直せます。正値の下限確認は目的が異なるため、どちらの案でも維持します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-001](#q-001-待機時間の上限に代わる判定)、[Q-002](#q-002-待機処理の監視方法)、[Q-010](#q-010-局所検証の対象)

### Q-004 接続を開けなかった場合の判定

**Status**

解決済み

**Question**

IPC の接続開始に失敗した場合、テストを失敗としますか。

**Context**

- **経緯と背景**: [ipcIntegrationBackendTest.cc 698–725 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L698) では各周で 4 回、計 10 周にわたり接続を試みます。成功した接続だけに要求を送るため、BL-001 の 31 行にある 40 回は呼び出しの最大数です。全接続に失敗しても failures は 0 のままです。
- **根拠資料**: [ipcIntegrationBackendTest.cc 728–731 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L728) では要求の失敗数だけを検査します。[ipc_client.c 140–147 行](../../../prod/libsrc/cplat_ipc/ipc_client.c#L140)、192 行では open 自体が接続を試みます。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
if (cplat_ipc_client_open(&ep, span_ms(2000), &c, nullptr) == CPLAT_OK)
{
    clients.push_back(c);
}
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
接続試行 = 40、成功 = 39、要求成功 = 39 → 失敗 (接続失敗 1 件)
```

```text
案 B
接続試行 = 40、成功 = 39、要求成功 = 39 → 成功 (接続失敗を記録)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 接続失敗を要求失敗と分けて数え、全 40 接続の成功を求めます。
- ➖ B: 接続失敗は記録し、開けた接続だけで判定します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 試験の実施件数を保証すること  
理由: B では試験の対象が 0 件でも成功し得ます。A では失敗を記録して処理を続け、開いたハンドルとサーバーを解放してから集計結果を確認できます。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-005](#q-005-接続状態の記録範囲)、[Q-006](#q-006-切断境界での合否)、[Q-010](#q-010-局所検証の対象)

### Q-005 接続状態の記録範囲

**Status**

解決済み

**Question**

失敗時の接続状態をどこまで記録しますか。

**Context**

- **経緯と背景**: [ipcIntegrationBackendTest.cc 705–724 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L705) は詳細エラーに nullptr を渡し、失敗数だけを残します。[ipc.h 138 行](../../../prod/include/cplat/ipc/ipc.h#L138)、258–274 行ではハンドルの内部は非公開です。status_out は IPC が成功したときだけ有効です。[error.h 501–506 行](../../../prod/include/cplat/base/error.h#L501) の詳細エラーにも接続状態のフィールドはありません。
- **根拠資料**: [ipc_client.c 243–275 行](../../../prod/libsrc/cplat_ipc/ipc_client.c#L243) では送信前の生存確認、再接続、送受信、接続の破棄を区別できます。[makepart.mk 6–17 行](../../../test/src/integration/ipc/ipcIntegrationTest/makepart.mk#L6) にはすでに実ライブラリと一部の実装を併用する指定があります。さらに ipc_client.c を ADD_SRCS に足して内部を見る案は [coding-guideline.md 5199–5201 行](../../../../../app/general/docs/coding-guideline.md#L5199) と矛盾します。統合テストへの通常の TEST_SRCS 追加も [how-to-test.md 238–245 行](../../../../../framework/testfw/docs/how-to-test.md#L238) の原則に反します。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
failures++;
```

- **各案の具体例・コード比較**: 診断出力の例です。数値は説明用です。

```text
案 A (推奨)
cplat_error detail{};
const int rc = cplat_ipc_client_call(c, kMethodEcho, "x", 1U, buf, sizeof(buf),
                                     &out_len, nullptr, span_ms(2000), &detail);
// 失敗時の出力例
backend=AF_UNIX round=3 slot=2 open_rc=CPLAT_OK phase=call rc=<結果>
detail.domain=<値> detail.result=<値> detail.code=<値> peer=unknown
```

```text
案 B
A の記録 + 送信前の conn_peer_alive、再接続の結果、exchange の結果、接続破棄の有無
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) まず公開 API の結果と操作履歴を記録します。
- ➖ B: 初めから製品内部の接続状態の変化も追跡します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 再現条件を保ち、観測できた事実を区別すること  
理由: A はテスト内で各操作に初期化済みの cplat_error を渡し、失敗時だけ診断を出せます。詳細エラーは設定された範囲で参照し、呼び出し自体の戻り値を必ず残します。接続番号には open 時の添字を保存します。相手の切断時点までは分からないため、必要なら B の計測箇所と方法を別途合意します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-004](#q-004-接続を開けなかった場合の判定)、[Q-006](#q-006-切断境界での合否)、[Q-007](#q-007-アイドル切断の試験条件)、[Q-008](#q-008-原因未確定時の完了条件)、[Q-009](#q-009-実装修正の範囲)

### Q-006 切断境界での合否

**Status**

解決済み

**Question**

原因を調べる段階で、要求の成功条件をどうしますか。

**Context**

- **経緯と背景**: [ipcIntegrationBackendTest.cc 718–729 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L718) は CPLAT_OK 以外をすべて失敗とします。[ipc.md 38 行](../../../docs/functional-spec/ipc.md#L38)、51–53 行と [ipc.h 269–274 行](../../../prod/include/cplat/ipc/ipc.h#L269) は送信前の切断なら再接続し、送信直後の切断なら CPLAT_ERR_EOF を返して再送しないと定めています。今回の戻り値は不明です。
- **根拠資料**: [ipc_client.c 244–275 行](../../../prod/libsrc/cplat_ipc/ipc_client.c#L244) は失敗した要求を再送しません。EOF の一律容認では切断の時点を区別できません。製品が同じ要求を自動再送する案は二重実行のおそれがあり、仕様に反します。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
EXPECT_EQ(0, failures);
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
rc != CPLAT_OK → 失敗として記録し、原因を調査
```

```text
案 B
送信直後のアイドル切断と確認できた EOF → 同じハンドルで別の要求を 1 回送る
新しい要求が成功 → 回復を確認。それ以外のエラーや連続した EOF → 失敗
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 調査中は全要求の成功を求め、例外を設けません。
- ➖ B: 切断境界と立証できた EOF に限り、次の独立した要求で回復を確認します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 未知の失敗を見逃さないこと  
理由: A は現象をそのまま残せます。仕様上許される EOF も調査対象に含むため、失敗だけで製品の欠陥とは判定できません。B には送信と切断の順序を示す証拠が必要です。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-004](#q-004-接続を開けなかった場合の判定)、[Q-005](#q-005-接続状態の記録範囲)、[Q-007](#q-007-アイドル切断の試験条件)、[Q-008](#q-008-原因未確定時の完了条件)

### Q-007 アイドル切断の試験条件

**Status**

解決済み

**Question**

再現調査で 250 ms の固定待機をどう扱いますか。

**Context**

- **経緯と背景**: [ipcIntegrationBackendTest.cc 681–719 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L681) ではワーカー 2、最大接続数 16、アイドル期限 100 ms で、各周の接続後に 250 ms 待ちます。接続と要求の期限はそれぞれ 2000 ms です。250 ms は合否を決める上限ではありません。
- **根拠資料**: [ipc_server.c 1164–1177 行](../../../prod/libsrc/cplat_ipc/ipc_server.c#L1164) は期限を調べて接続を回収します。テスト側の待機が終わっても、サーバーの回収が済んだかは分かりません。[ipcIntegrationBackendTest.cc 306–343 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L306) の別テストも固定待機を使います。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
std::this_thread::sleep_for(std::chrono::milliseconds(250));
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
100 ms の期限 → 250 ms 待機 → 各接続で要求
```

```text
案 B
100 ms の期限 → 各接続の回収通知を確認 → 要求
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) まず元の待機条件を保ちます。
- ➖ B: 回収の完了を確認してから要求します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 元の失敗条件を変えずに原因を調べること  
理由: B は切断後の再接続に絞れますが、切断と送信が重なる機会を除きます。通知の取得方法と通知が来ない場合の中止方法も設計が必要です。A で成功しても切断の成立までは証明できません。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-005](#q-005-接続状態の記録範囲)、[Q-006](#q-006-切断境界での合否)、[Q-008](#q-008-原因未確定時の完了条件)

### Q-008 原因未確定時の完了条件

**Status**

解決済み

**Question**

IPC の失敗が再現しない場合、どこまでを今回の成果としますか。

**Context**

- **経緯と背景**: BL-001 の 43–49 行は切断の競合の可能性を残し、診断情報を追加した再現調査を勧めています。[ipcIntegrationBackendTest.cc 718–729 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L718) から過去の戻り値を復元することはできません。
- **根拠資料**: [261217-testfw-mock-teardown-race-overview.md 134–135 行](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md#L134) によれば Windows の再実行では依存先まで実行できました。既存の [results.md 83–84 行](../../../test/src/integration/ipc/ipcIntegrationTest/results/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/Backends/0/results.md#L83) も成功例です。どちらも最初の失敗の理由を示していません。
- **現状または判断対象のコード引用**: 実行条件または結果の要約です。

```text
初回 = 失敗、単独実行 = 成功、原因 = 未確定
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
受入対象 = 診断追加と調査記録。未再現なら原因究明と恒久対策を残課題にする
```

```text
案 B
受入対象 = 原因の特定、恒久対策、再発防止の確認。未再現なら継続する
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 調査結果を成果とし、解消を立証できない項目は残します。
- ➖ B: 恒久対策を確認できるまで案件を継続します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 確認できた成果と未解決の問題を区別すること  
理由: 再現の有無で同期テストの改善まで止めずに済みます。A でも BL-001 全体を解消済みとは扱えません。原因が判明した場合は根拠と修正案を提示し、仕様を再検討します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-005](#q-005-接続状態の記録範囲)、[Q-006](#q-006-切断境界での合否)、[Q-007](#q-007-アイドル切断の試験条件)、[Q-009](#q-009-実装修正の範囲)、[Q-011](#q-011-負荷をかけた再現調査)

### Q-009 実装修正の範囲

**Status**

解決済み

**Question**

原因が製品側にあると分かった場合、修正をこの案件で扱いますか。

**Context**

- **経緯と背景**: [ipc_client.c 243–275 行](../../../prod/libsrc/cplat_ipc/ipc_client.c#L243) の送信処理と [ipc_server.c 1164–1177 行](../../../prod/libsrc/cplat_ipc/ipc_server.c#L1164) の回収処理は、統合テストとは別の製品ソースにあります。[ipc.h 269–274 行](../../../prod/include/cplat/ipc/ipc.h#L269) の契約に照らし、仕様上の切断と実装の誤りを区別する必要があります。
- **根拠資料**: [how-to-test.md 215–217 行](../../../../../framework/testfw/docs/how-to-test.md#L215) と [makepart.mk 1–6 行](../../../test/src/integration/ipc/ipcIntegrationTest/makepart.mk#L1) によれば、実ライブラリの挙動を調べるテストは統合テストです。テストだけの変更と製品の変更では検証範囲が変わります。
- **現状または判断対象のコード引用**: 現行の記述を抜粋します。

```text
LIBS += cplat_ipc cplat
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
今回 = テストと診断。製品の修正 = 根拠を添えて別案件にする
```

```text
案 B
今回 = 原因箇所を特定した後に最終仕様を改版し、再承認を経て修正
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 製品側の修正は別案件にします。
- ✅ B: この案件を再検討し、修正まで含めます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 原因が判明してから変更範囲を確定すること  
理由: A なら根拠のない製品変更を避けられます。B でも既存の承認を拡大解釈せず、変更ファイルと回帰試験を再提示します。いずれも今回の書き込み許可は検討文書 2 件に限られます。

**Assessment**

B を選択しました (推奨 (A) と異なる案)。補足はありません。原因が製品側 (`ipc_client.c`、`ipc_server.c` など) にあると分かった場合は、この案件の最終仕様を改版し、再承認を経て修正まで行います。[Q-008](#q-008-原因未確定時の完了条件) の A (再現しない場合は調査結果を成果とし、解消を立証できない項目を残す) とは、原因が分かった場合と分からない場合で適用が分かれるため、矛盾しません。反映先は LADR-003 です。

**Related**

[Q-002](#q-002-待機処理の監視方法)、[Q-005](#q-005-接続状態の記録範囲)、[Q-008](#q-008-原因未確定時の完了条件)、[Q-010](#q-010-局所検証の対象)

### Q-010 局所検証の対象

**Status**

解決済み

**Question**

実装後の受入れには、どの環境での局所検証を求めますか。

**Context**

- **経緯と背景**: [ipcIntegrationBackendTest.cc 734–739 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L734) は Linux で AF_UNIX、Windows で AF_UNIX と名前付きパイプを登録します。[syncSleepMsTest.cc 47–115 行](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc#L47) も OS で確認方法が異なります。
- **根拠資料**: 既存の [results.md 54–55 行](../../../test/src/libcplatTest/sync/syncTest/results/syncSleepMsTest.negative_returns_immediately/results.md#L54) と [results.md 83–84 行](../../../test/src/integration/ipc/ipcIntegrationTest/results/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/Backends/0/results.md#L83) は変更前の成功例です。[how-to-test.md 38–50 行](../../../../../framework/testfw/docs/how-to-test.md#L38) では Linux と Windows で網羅率の確認方法も異なります。
- **現状または判断対象のコード引用**: 実行条件または結果の要約です。

```text
Linux: Backends/0
Windows: Backends/0、Backends/1
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
Linux と Windows: syncTest と ipcIntegrationTest の両方
```

```text
案 B
Linux: 両テスト。Windows: BL-001 の 2 件に限定し、残りは未確認と明記
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 両 OS で対象の 2 つのテスト実行体をすべて確認します。
- ➖ B: Windows の確認は失敗した 2 件に絞ります。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 失敗した環境と共有コードの回帰確認  
理由: A は名前付きパイプや正の待機時間への影響も確認できます。全件成功、診断と確認タグの整合、内容のある .warn の確認を受入条件の候補とします。今回は実行禁止のため、実施は別途許可された後です。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-001](#q-001-待機時間の上限に代わる判定)、[Q-003](#q-003-ゼロ指定の扱い)、[Q-004](#q-004-接続を開けなかった場合の判定)、[Q-009](#q-009-実装修正の範囲)、[Q-011](#q-011-負荷をかけた再現調査)

### Q-011 負荷をかけた再現調査

**Status**

解決済み

**Question**

Windows で負荷をかける調査をどの範囲で計画しますか。

**Context**

- **経緯と背景**: [261217-testfw-mock-teardown-race-overview.md 133–135 行](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md#L133) には全体テストでの失敗と再実行の経緯があります。[ipcIntegrationBackendTest.cc 681–705 行](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc#L681) の構成は 1 台のサーバーに対して各周で 4 回接続を試みます。並列の全体テストと同じ負荷になる保証はありません。
- **根拠資料**: [results.md 78–84 行](../../../test/src/integration/ipc/ipcIntegrationTest/results/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/Backends/0/results.md#L78) は単独実行の記録です。全体テストは複数の app をビルドし、他のビルドと競合するおそれがあります。依頼では現在の実行を禁止しています。
- **現状または判断対象のコード引用**: 実行条件または結果の要約です。

```text
単独実行: Backends/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/0
```

- **各案の具体例・コード比較**: 案 A と案 B を順に示します。

```text
案 A (推奨)
Windows: 対象 2 件を各 10 回、別の CPU 負荷と並行。初回失敗時に記録を保存して停止
```

```text
案 B
Windows: 元の並列全体テストを 1 回。並列度と対象の版を記録
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 局所的な負荷試験から始めます。
- ➖ B: 元の全体テストで再現を試みます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 調査コストと失敗時の記録の取りやすさ  
理由: A の回数は提案値です。負荷条件は CPU を使う別プロセス 1 個を候補とし、結果には実際の負荷も記録します。未再現でも解消の証明にはなりません。B はコストを説明して別途承認を得る必要があります。どちらも今回の実行許可を求めるものではありません。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-008](#q-008-原因未確定時の完了条件)、[Q-010](#q-010-局所検証の対象)
