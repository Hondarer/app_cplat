<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-06 11:55:00 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261205-service-dispatcher-testfw-mock-overview.md` (全体管理文書)、`261205-service-dispatcher-testfw-mock-discussion.md` (検討用 Markdown)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認します。存在しない場合は、この文書を単体の決定事項の記録として扱います。この文書は正式な ADR ではありません。正式な ADR への転記はユーザーが必要時に行うため、エージェントは依頼なしに転記や正式な ADR の作成・更新を行わないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261205 サービス ディスパッチャーの mock 統一 簡易 ADR

ファイル名: `261205-service-dispatcher-testfw-mock-lightadr.md`

この文書は、検討で得られた事実、ユーザーの選択とコメント、およびそれらに基づく決定事項を、決定 1 件ごとにまとめた簡易 ADR (Architecture Decision Record: 設計判断の記録) です。正式な ADR ではなく、対案の比較や決定の影響の評価は記載していません。  
各決定の「決定」は、方針が変わるたびに書き換え、常に最新の決定だけを示します。変更の推移は「経緯」に時系列で記録します。

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-置き換えに伴って追加する確認の範囲) | 置き換えに伴って追加する確認の範囲 | 2026-12-05 | [Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) |
| [LADR-002](#ladr-002-実装の担当と-windows-の検証の方法) | 実装の担当と Windows の検証の方法 | 2026-12-06 | [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当)、[Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期) |

## LADR-001 置き換えに伴って追加する確認の範囲

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

cplat の `serviceApiTest` は、`StartServiceCtrlDispatcherW` を自前の fake へ差し替えています。これを testfw の `mock_windows` の mock へ置き換える際に、テストの確認をどこまで追加するかを決める必要がありました。testfw の mock へ置き換えると、W 版の戻り値と LastError をテストから指定できるようになります。

### 得られた事実

- 自前の fake は、`app/cplat/test/src/libcplatTest/win32/serviceApiTest/service_api_fake.h` の置換マクロと、`serviceApiTest.cc` の 69〜76 行目の `fake_StartServiceCtrlDispatcherW` です。fake は常に `TRUE` を返します。`makepart.mk` は、Windows の `CFLAGS` と `CXXFLAGS` に `/FIservice_api_fake.h` を指定しています (cplat 55a19892 の作業ツリーで確認)。
- `framework/testfw/include/mock_windows.h` には、`SetServiceStatus` と `ChangeServiceConfig2W` の mock があり、`StartServiceCtrlDispatcherW` の mock はありません (testfw ccd54c1 の作業ツリーで確認)。
- ディスパッチャーに関する既存のテストは、`ConvertsServiceTable`、`RejectsNullServiceTable`、`RealDelegateRejectsNullTable` の 3 件です (`serviceApiTest.cc`)。
- 製品の `StartServiceCtrlDispatcherU()` (`app/cplat/prod/libsrc/cplat/win32/service_api.c` の 218〜282 行目) は、W 版の戻り値をそのまま返し、変換したテーブルを `cplat_internal_win32_free_keep_last_error()` で解放します。W 版が `FALSE` を返した場合の戻り値と LastError の伝播、および 2 要素以上のテーブルの変換を確かめるテストはありません。
- 同じテストの `ChangeServiceConfig2W` は、testfw の mock へ置き換え済みで、`SetUp()` の `ON_CALL` から記録用の関数 `record_change_service_config2w()` を呼ぶ形です (`serviceApiTest.cc` の 43〜47 行目、54〜66 行目)。

### 決定

`StartServiceCtrlDispatcherW` の自前の fake を testfw の mock へ置き換え、既存の 3 件の確認を保ちます。加えて、W 版が `FALSE` と LastError を返した場合に、`StartServiceCtrlDispatcherU()` が同じ戻り値と LastError を返すことを確かめるテストを 1 件加えます。

2 要素以上のテーブルの変換を確かめるテストは、この案件では加えません。

置き換えの形は、同じテストの `ChangeServiceConfig2W` と同じ形 (`SetUp()` の `ON_CALL` から記録用の関数を呼ぶ形) にします。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:55 | [Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) | B: 置き換えと既存の確認の維持に加え、`FALSE` と LastError の伝播の確認を加える | なし | 新規に決定 |

## LADR-002 実装の担当と Windows の検証の方法

決定者: Tetsuo Honda  
最終更新日: 2026-12-06

### 背景と課題

変更するコードは Windows 専用で、Linux (WSL) ではコンパイルも実行もされません。実装と Windows/MSVC での検証を、どの担当と方法で進めるかを決める必要がありました。Windows で使える手段は、Windows 側のセッションでの局所検証と、CI の Windows のジョブです。

### 得られた事実

- 変更するコードは、testfw の `mock_windows` (`#ifdef _WIN32` の中) と、cplat の `serviceApiTest` (`#if defined(PLATFORM_WINDOWS)` の中) です (各ファイルの先頭の条件で確認)。
- CI の Windows のジョブは、1 回に 3〜4 時間かかります (検討用 Markdown の Q-002 の Context)。
- Windows 側のセッションは、案件 261204-managed-system を担当しています。同じ作業ツリーで make を並行して実行できません (検討用 Markdown の Q-002 の Context)。
- 管理者権限、サービスの登録、実際のサービス制御マネージャーへの接続は要りません。mock が呼び出しを受けるためです (検討用 Markdown の Q-002 の Context)。
- 統括が整理した案件の間の書き込みの順序では、この案件は testfw で 5 番目、cplat で 4 番目で、案件 261204-managed-system のコミットより後です (検討用 Markdown の Q-003 の Context)。

### 決定

Linux 側のエージェントが実装します。push の前に、Windows 側のセッションへ局所ビルドと、`serviceApiTest` と `serviceWindowsTest` の実行を依頼します。

Windows 側のセッションへの依頼は、整理済みの案件の間の書き込みの順序を保ったまま、この案件の実装の後に、この案件だけの依頼として行います。案件 261204-managed-system の Windows の確認とは別の回にし、ほかの案件の依頼ともまとめません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 11:55 | [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当) | B: Linux 側のエージェントが実装し、push の前に Windows 側のセッションへ局所検証を依頼する | なし | 新規に決定 |
| 2026-12-05 23:30 | 統括の依頼による最終仕様の案の監査 | なし (ユーザーの選択ではない) | なし | 決定を訂正 (依頼の時期を案件 261204-managed-system の確認と合わせる記載を削除。この記載はユーザーの回答に含まれず、[Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期) の回答で決める) |
| 2026-12-06 11:29 | [Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期) | A: 順序を保ち、この案件の実装の後に、この案件だけの依頼として行う | なし | 決定を補足 (依頼の時期を確定) |
| 2026-12-07 08:31 | 統括の作業の割り当て (ユーザーの指示「Windows と WSL で分担して順次進める」を受けたもの) | なし (ユーザーの選択ではない) | なし | 決定と異なる実施 (実装を Windows 側のセッションが行い、testfw と cplat の sdm-wip ブランチに置いた。統括が 2026-12-07 に main へ取り込み、Linux の確認と、Windows 側のセッションでの main の再確認を行った)。決定の本文は変えず、第 3 ゲートで報告する |
