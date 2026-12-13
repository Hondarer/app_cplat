<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-06 11:55:00 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261205-service-dispatcher-testfw-mock-overview.md` (全体管理文書)、`261205-service-dispatcher-testfw-mock-discussion.md` (検討用 Markdown)、`261205-service-dispatcher-testfw-mock-lightadr.md` (簡易 ADR)、対策元の残課題一覧 `261201-clock-time-types-followup-backlog.md` (BL-003)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261205 サービス ディスパッチャーの mock 統一 最終仕様

ファイル名: `261205-service-dispatcher-testfw-mock-design.md`

## 目的

外部関数 (OS の API) の mock は、testfw で用意する方針です。cplat の `serviceApiTest` は、`StartServiceCtrlDispatcherW` だけを自前の fake へ差し替えており、この方針に合っていません。

この案件は、次の 2 点を実現します。

- `StartServiceCtrlDispatcherW` の mock を testfw の `mock_windows` に加え、`serviceApiTest` の自前の fake を廃止します。将来、testfw に同じ関数の mock が加わったときに起きる置換マクロの重なり (MSVC の警告 C4005) を、あらかじめ防ぎます。
- mock への置き換えで初めて作れる条件 (W 版の失敗) を使い、`StartServiceCtrlDispatcherU()` が W 版の戻り値と LastError をそのまま伝えることを確かめます。

## 対象と範囲

### 対象

- testfw の `mock_windows` への `StartServiceCtrlDispatcherW` の mock の追加
- cplat の `serviceApiTest` の自前の fake の廃止と、testfw の mock への置き換え
- `serviceApiTest` へのテスト 1 件の追加 (W 版が `FALSE` と LastError を返した場合の伝播)

### 対象外

- 製品のコード (`app/cplat/prod/`)。変更しません。
- 2 要素以上のサービス テーブルの変換を確かめるテスト。追加しません。
- `serviceWindowsTest`。このテストは `mock_cplat` の `StartServiceCtrlDispatcherU` を使っており、W 版を呼びません。変更せず、回帰の確認だけを行います。
- 対策元の残課題一覧のほかの項目 (システム休止の実機確認、性能の再測定)

### 基準とする版

この文書の行番号とファイルの有無は、2026-12-05 の作業ツリー (ルート 5b6312c5、cplat 55a19892、testfw ccd54c1) で確かめました。実装は、着手時の main を基準にした独立した追加の変更とします。着手時に行番号がずれている場合は、関数名と記載の内容で位置を特定します。

### 現状

Table: 現状の構成 (2026-12-05 の作業ツリー)

| 項目 | 場所 | 内容 |
| --- | --- | --- |
| 置換マクロ | `app/cplat/test/src/libcplatTest/win32/serviceApiTest/service_api_fake.h` の 21 行目 | `#define StartServiceCtrlDispatcherW fake_StartServiceCtrlDispatcherW` |
| 強制インクルード | 同 `makepart.mk` の 8〜12 行目 | Windows の `CFLAGS` と `CXXFLAGS` に `/FIservice_api_fake.h` を指定 |
| 自前の fake | 同 `serviceApiTest.cc` の 69〜76 行目 | 呼び出し回数、先頭の要素の名前と関数ポインター、終端を記録し、常に `TRUE` を返す |
| 製品の呼び出し | `app/cplat/prod/libsrc/cplat/win32/service_api.c` の 262 行目 | `StartServiceCtrlDispatcherU()` (218〜282 行目) の中。W 版を呼ぶ製品のコードはこの 1 か所だけ |
| testfw の mock | `framework/testfw/include/mock_windows.h` | `SetServiceStatus` と `ChangeServiceConfig2W` の mock はあり、`StartServiceCtrlDispatcherW` の mock はない |
| テストの件数 | `serviceApiTest.cc` | `TEST_F` は 10 件。うちディスパッチャーに関するものは `ConvertsServiceTable`、`RejectsNullServiceTable`、`RealDelegateRejectsNullTable` の 3 件 |

`service_api.c` を `TEST_SRCS` または `ADD_SRCS` に指定しているテストは、`serviceApiTest` だけです。このテストは `mock_libc` をリンク済みです (`makepart.mk` の 14 行目)。そのため、置換の対象に関数を加えても、ほかのテストで `mock_StartServiceCtrlDispatcherW` が未解決になることはありません。

## 仕様

### testfw の mock の追加

`framework/testfw` の `mock_windows` に、既存の `ChangeServiceConfig2W` の mock と同じ構成で `StartServiceCtrlDispatcherW` の mock を加えます。作業は create-testfw-mock スキルと `framework/testfw/docs/how-to-mock.md` に従います。

Table: testfw に加える要素

| 要素 | ファイル | 内容 |
| --- | --- | --- |
| mock 関数の宣言 | `include/mock_windows.h` (C リンケージの宣言の並び。`mock_ChangeServiceConfig2W` は 146 行目) | `extern BOOL mock_StartServiceCtrlDispatcherW(const char *, const int, const char *, const SERVICE_TABLE_ENTRYW *);` |
| 置換マクロ | `include/mock_windows.h` (`_IN_OVERRIDE_HEADER_WINDOWS_H` の分岐。`ChangeServiceConfig2W` は 362〜363 行目) | `StartServiceCtrlDispatcherW(service_start_table)` を `mock_StartServiceCtrlDispatcherW(__FILE__, __LINE__, __func__, service_start_table)` へ置き換える |
| real delegate の宣言 | `include/mock_windows.h` (`delegate_real_ChangeServiceConfig2W` は 505 行目) | `extern BOOL delegate_real_StartServiceCtrlDispatcherW(const char *, const int, const char *, const SERVICE_TABLE_ENTRYW *);` |
| Mock クラスのメソッド | `include/mock_windows.h` (`Mock_windows` の `ChangeServiceConfig2W` は 648 行目) | `MOCK_METHOD(BOOL, StartServiceCtrlDispatcherW, (const char *, const int, const char *, const SERVICE_TABLE_ENTRYW *));` |
| 既定の動作 | `libsrc/mock_libc/mock_windows.cc` (`ChangeServiceConfig2W` の `ON_CALL` は 125 行目) | `ON_CALL(*this, StartServiceCtrlDispatcherW(_, _, _, _)).WillByDefault(Invoke(delegate_real_StartServiceCtrlDispatcherW));` |
| mock 関数と real delegate の実装 | `libsrc/mock_libc/mock_StartServiceCtrlDispatcherW.cc` (新規) | 下記のとおり |

新規の `mock_StartServiceCtrlDispatcherW.cc` は、`mock_ChangeServiceConfig2W.cc` と同じ構成にします。

- 全体を `#ifdef _WIN32` で囲みます。Linux では空の翻訳単位になります。
- `#pragma comment(lib, "Advapi32.lib")` を置きます。
- `delegate_real_StartServiceCtrlDispatcherW()` は、呼び出し元の情報を使わず、実際の `StartServiceCtrlDispatcherW()` を呼んで戻り値を返します。
- `mock_StartServiceCtrlDispatcherW()` は、`_mock_windows` が設定されていれば `Mock_windows` のメソッドへ、設定されていなければ real delegate へ委譲します。
- トレース出力は、同じライブラリの既存の実装と形式をそろえます。出力するのは関数名とテーブルのポインターです。詳細のレベルでは、呼び出し元のファイル名と行番号、戻り値を加えます。
- 関数へ `WEAK_ATR` を付けません。fake delegate は設けません。

各ファイルへ加える位置は、サービス関連の既存の行 (`ChangeServiceConfig2W`) の直後とします。

> [!NOTE]
> real delegate は、実際のサービス制御マネージャーへの接続を試みます。`serviceApiTest` は、`SetUp()` で必ず記録用の関数へ差し替えるため、テストの実行中に real delegate が W 版を呼ぶことはありません。

### cplat のテストの置き換え

`app/cplat/test/src/libcplatTest/win32/serviceApiTest/` を、次のとおり変更します。

- `service_api_fake.h` を削除します。
- `makepart.mk` から、強制インクルードの指定 (8〜12 行目の `ifeq ($(OS),Windows_NT)` から `endif` までと、その説明のコメント) を除きます。`TEST_SRCS`、`ADD_SRCS`、`LIBS += mock_libc mock_cplat` は変えません。
- `serviceApiTest.cc` の `fake_StartServiceCtrlDispatcherW` (69〜76 行目) を削除し、無名の名前空間の中に記録用の関数 `record_start_service_ctrl_dispatcher_w()` を置きます。
- `SetUp()` に、`mock_windows` の `StartServiceCtrlDispatcherW` への `ON_CALL` を加え、記録用の関数を呼ぶようにします。形は、同じ `SetUp()` の `ChangeServiceConfig2W` の `ON_CALL` (43〜47 行目) と同じです。

記録用の関数の動作は、次のとおりです。

- 呼び出し回数 (`s_dispatch_calls`) を増やします。
- 先頭の要素のサービス名を `std::wstring` (`s_service_name`) へ複製し、関数ポインター (`s_service_proc`) を記録します。
- 2 番目の要素の両方のメンバーが `nullptr` であるか (`s_terminated`) を記録します。
- 戻り値を指定する変数 `s_dispatch_result` が `FALSE` の場合は、LastError を指定する変数 `s_dispatch_error` の値を `SetLastError()` で設定します。
- `s_dispatch_result` を返します。

`SetUp()` は、`s_dispatch_result` を `TRUE`、`s_dispatch_error` を `ERROR_SUCCESS` に初期化します。

> [!NOTE]
> 戻り値を変数で指定する形は、同じテストの `ChangeServiceConfig2W` の置き換え (`s_config_result` と `record_change_service_config2w()`) にそろえたものです。置き換えを同じ形にするという決定を、そのまま適用しています。`s_dispatch_error` は、LastError の伝播を確かめるために、同じ形で 1 つ加える変数です。記録用の関数の名前も、既存の `record_change_service_config2w()` の付け方に合わせています。

> [!IMPORTANT]
> 製品は、W 版の呼び出しの後に変換したテーブルを解放します。記録用の関数は、呼び出しの中で名前と関数ポインターを複製します。呼び出しの後にテーブルのポインターを参照してはいけません。

既存の 3 件のテスト (`ConvertsServiceTable`、`RejectsNullServiceTable`、`RealDelegateRejectsNullTable`) は、確認の内容と件数を変えません。コメントの「テスト側の W 版 fake」などの表現は、置き換え後の実態 (記録用の関数) に合わせて直します。自前の fake がなくなり、元の表現が指す対象がなくなるためです。

### 追加するテスト

`serviceApiTest` に、テストを 1 件加えます。`TEST_F` は 10 件から 11 件になります。

Table: 追加するテスト

| 項目 | 内容 |
| --- | --- |
| 目的 | W 版が失敗した場合に、`StartServiceCtrlDispatcherU()` が戻り値と LastError をそのまま返すことの確認 |
| 条件 | 1 要素と終端のテーブルを渡す。W 版 (記録用の関数) が、LastError に `ERROR_FAILED_SERVICE_CONTROLLER_CONNECT` を設定して `FALSE` を返す |
| 確認 | 戻り値が `FALSE` であること。呼び出しの直後の `GetLastError()` が `ERROR_FAILED_SERVICE_CONTROLLER_CONNECT` であること。W 版が 1 回呼び出されること |
| 確認の区分 | 異常系 |

このテストは、変換したテーブルの解放が LastError を保つこと (`cplat_internal_win32_free_keep_last_error()`) を、結果として確かめます。上位の `service_windows.c` は、この LastError の値でログの文面を分けるため (`write_dispatcher_error()`)、伝播が崩れると診断に影響します。

> [!NOTE]
> LastError の値 `ERROR_FAILED_SERVICE_CONTROLLER_CONNECT` は、確認の範囲を決めたときに例として示した値です。サービスとして起動していないプロセスがディスパッチャーを呼んだ場合に OS が返す値で、上位の `service_windows.c` が文面を分ける値でもあります。`serviceWindowsTest` も、同じ失敗の入力にこの値を使っています (`serviceWindowsTest.cc` の 488 行目)。伝播の確認は、`ERROR_SUCCESS` 以外のどの値でも成り立つため、値の違いで確認の内容は変わりません。

テストの名前は `PreservesDispatcherFailure` とします。同じファイルの `PreservesNativeFailure` (`ChangeServiceConfig2U` の失敗の伝播) と同じ付け方で、対象の違いが分かる名前です。

フェーズのコメントと確認のタグは、着手時点の `framework/testfw/docs/about-test-phase.md` の規則に従います。案件 261205-test-tag-placement の後の規則では、確認のタグは、対象の行の末尾に収まらない場合に直前の行へ置きます。直後のコメント行へは置けません (`EXPECT_CALL` と `ON_CALL` も同じです)。1 つの行に複数のタグが付く場合は、直前の行に並べます。

### 実装の担当と検証の進め方

- 実装は、Linux 側のエージェントが行います。既存の `ChangeServiceConfig2W` の mock と、その置き換えを手本にします。
- 変更するコードは Windows 専用で、Linux ではコンパイルされません。Linux で確かめるのは、Linux のビルドとテストに影響がないことだけです。
- push の前に、Windows 側のセッションへ局所検証を依頼します。依頼の内容は、testfw の mock のライブラリの作り直し、cplat の `serviceApiTest` と `serviceWindowsTest` のビルドと実行、内容のある `.warn` の確認です。
- Windows 側のセッションへの依頼は、この案件の実装の後に、この案件だけの依頼として行います。案件 261204-managed-system の Windows の確認とは別の回にし、ほかの案件の依頼ともまとめません。「並行する案件との関係とコミットの順序」に記載した順序は変えません。同じ Windows の作業ツリーで make を並行して実行しません。
- 管理者権限、サービスの登録、別のユーザーは要りません。
- `serviceWindowsTest` は、案件 261205-porter-test-diagnostics が同じディレクトリの中で 2 本のファイル (`serviceWindowsTest.cc` と `serviceWindowsSessionTest.cc`) に分割します。回帰の確認は、分割の後の 2 本に対して行います。
- Windows の局所検証で誤りが見つかった場合は、Linux 側のエージェントが修正し、同じ検証を再び依頼します。
- CI の全体のジョブは、push の後の回帰の確認に使います。

> [!NOTE]
> この案件の依頼は、testfw の mock のライブラリ 1 つの作り直しと、2 つのテストの実行だけです。単独の回にすると、誤りが見つかった場合の切り分けの対象がこの案件に限られます。

## 書き込み先のファイル

Table: 実装で書き込むファイル

| リポジトリ | ファイル | 操作 |
| --- | --- | --- |
| testfw (`framework/testfw`) | `include/mock_windows.h` | 変更 (宣言、置換マクロ、real delegate の宣言、`MOCK_METHOD` の 4 か所) |
| testfw (`framework/testfw`) | `libsrc/mock_libc/mock_windows.cc` | 変更 (`ON_CALL` の 1 か所) |
| testfw (`framework/testfw`) | `libsrc/mock_libc/mock_StartServiceCtrlDispatcherW.cc` | 新規 |
| cplat (`app/cplat`) | `test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc` | 変更 |
| cplat (`app/cplat`) | `test/src/libcplatTest/win32/serviceApiTest/makepart.mk` | 変更 |
| cplat (`app/cplat`) | `test/src/libcplatTest/win32/serviceApiTest/service_api_fake.h` | 削除 (`rm` で削除し、`git rm` は使わない) |
| cplat (`app/cplat`) | `docs/prompts/current/261205-service-dispatcher-testfw-mock-*.md`、`docs/prompts/current/261201-clock-time-types-followup-backlog.md` | 検討文書と、対策元の残課題一覧の状態と経緯の更新 |
| ルート | サブモジュールの参照 (`app/cplat`、`framework/testfw`) | 統括がコミットで更新 |

次のファイルは変更しません。

- `framework/testfw/libsrc/mock_libc/makefile`。`mock_libc` には `makepart.mk` がなく、新規の `.cc` を個別に登録する箇所はありません (既存の `mock_ChangeServiceConfig2W.cc` と同じ扱い)。
- `framework/testfw/include_override/windows.h`。既存の override ヘッダーが `mock_windows.h` を取り込むため、override ヘッダーの新設はありません。
- `framework/testfw/docs/how-to-mock.md`。`mock_windows` の対象の関数の一覧はなく、更新する箇所がありません。

## 並行する案件との関係とコミットの順序

### 前提

いまのイテレーションの案件 (261205-makefw-windows-long-path と 261205-blank-line-migration) の完了とコミットの後に着手します。

### testfw への書き込みの順序

testfw へ書き込む案件は、次の順に直列で進めます。この案件は 5 番目です。

1. 261204-managed-system (新しく呼ぶ OS の関数の mock)
2. 261205-porter-test-diagnostics
3. 261205-test-tag-placement
4. 261205-test-hang-and-bin-test-skip
5. この案件
6. 261205-process-orchestration-sample-backlog-phase3 (修正の段階で `ConnectNamedPipe` と `PostQueuedCompletionStatus` の mock を追加)

`include/mock_windows.h` と `libsrc/mock_libc/mock_windows.cc` は、3 つの案件が変更します。

- 案件 261204-managed-system は、この案件より先に、同じ 2 つのファイルへ 9 関数の mock を加えます。この案件は、そのコミットの後の版を基準に、追加の行を加えます。
- 案件 261205-process-orchestration-sample-backlog-phase3 は、この案件の後に、同じ 2 つのファイルへ 2 関数の mock を加えます。
- この案件が加える行は、サービス関連の行 (`ChangeServiceConfig2W`) の直後に置きます。同時に編集せず、直列に進めるため、同じ行を取り合うことはありません。

### cplat への書き込みの順序

cplat へ書き込む案件は、次の順に直列で進めます。この案件は 4 番目です。

1. 261204-managed-system
2. 261205-porter-test-diagnostics (cplat のテストの改名)
3. 261205-test-tag-placement (cplat のテストへのタグの規則の適用)
4. この案件
5. 261205-process-orchestration-sample-backlog-phase3 (`cplat_ipc` の新設)
6. 261205-systemd-live-verification (手順書)

- 案件 261205-test-tag-placement のタグの一括の移動は、`serviceApiTest.cc` にも及ぶ可能性があります。この案件はその後に着手し、追加するテストと変更するコメントを、新しいタグの規則で書きます。
- 案件 261205-porter-test-diagnostics は、`serviceApiTest` を変更しません。同案件は `serviceWindowsTest` を 2 本のファイルに分割します。この案件は `serviceWindowsTest` を変更せず、分割の後の 2 本で回帰を確認します。
- 案件 261204-managed-system が変更する cplat のファイル (`prod/libsrc/cplat/runtime/process.c`、`test/src/libcplatTest/runtime/processTest/` など) は、この案件のファイルと重なりません。

### コミットの順序

1. testfw のコミット (mock の追加)
2. cplat のコミット (テストの置き換えと追加)
3. ルートのコミット (2 つのサブモジュールの参照の更新)

testfw と cplat の変更は、同じ push にまとめ、ルートの 2 つの参照を同じコミットで更新します。testfw の mock だけを先に取り込むと、cplat の `serviceApiTest` は強制インクルードで自前の fake の置換マクロを先に定義するため、testfw の置換マクロと重なり、警告 C4005 が出ます。cplat だけを先に取り込むと、`Mock_windows` に対象のメソッドがなく、コンパイルできません。どちらの順でも片方だけでは成り立たないため、分ける選択肢はありません。

### ビルドの順序の制約

- testfw の mock のヘッダーを変えた後は、testfw の mock のライブラリ (`mock_libc`) を作り直してから、cplat のテストをビルドします。古いライブラリとリンクすると、未解決シンボルや定義の不一致が起きます。
- `service_api_fake.h` の削除と `/FI` の除去の後は、`serviceApiTest` の `obj/` を作り直します。
- 同じ作業ツリーで、ほかの案件の make と並行して実行しません。

## 知見の反映計画

Table: 知見の反映先

| 知見 | 反映先 | 内容 |
| --- | --- | --- |
| 記録用の関数が、呼び出しの中で値を複製する理由 | `serviceApiTest.cc` の記録用の関数のコメント | 製品が W 版の呼び出しの後にテーブルを解放するため、呼び出しの中で名前と関数ポインターを複製する旨を 1 文で記載 |
| 対処の内容と確認の結果 | 対策元の残課題一覧の BL-003 の「継続作業での経緯と対処」 | 実装と検証の完了時に、対処の内容と Windows の検証の結果を追記し、状態を「対応済み」に更新 |

正本文書 (`framework/testfw/docs/how-to-mock.md`、`app/cplat/docs/`) への反映はありません。この案件は既存の規則 (外部関数の mock は testfw に置く、既定は real delegate) の適用であり、新しい規則を加えないためです。`how-to-mock.md` には `mock_windows` の対象の関数の一覧がなく (関数の表は時計の 4 関数の fake delegate の表だけ)、既存の `ChangeServiceConfig2W` と `SetServiceStatus` の mock も文書に記載がないことを確かめています。

## 受入条件

Table: 受入条件と検証の手段

| ID | 受入条件 | 検証の手段 |
| --- | --- | --- |
| AC-01 | testfw の `mock_windows` に、`StartServiceCtrlDispatcherW` の宣言、置換マクロ、real delegate、`MOCK_METHOD`、既定の動作 (real delegate への委譲)、実装のファイルがそろっている。シグネチャが宣言、`MOCK_METHOD`、`ON_CALL`、実装で一致し、`WEAK_ATR` がない | Linux での読み取りの確認 (`grep` と差分の確認) |
| AC-02 | cplat の作業ツリーに、`service_api_fake.h`、`fake_StartServiceCtrlDispatcherW`、`/FIservice_api_fake.h` が残っていない | Linux での読み取りの確認 (`grep`) |
| AC-03 | `ConvertsServiceTable`、`RejectsNullServiceTable`、`RealDelegateRejectsNullTable` の確認の内容と件数が、変更の前と同じである | Linux での差分の確認と、Windows 側のセッションでの `serviceApiTest` の実行 |
| AC-04 | W 版が `FALSE` と `ERROR_FAILED_SERVICE_CONTROLLER_CONNECT` を返す条件で、`StartServiceCtrlDispatcherU()` が同じ戻り値と LastError を返すテストが 1 件あり、成功する (`TEST_F` は 11 件) | Windows 側のセッションでの `serviceApiTest` の実行 |
| AC-05 | Linux で、testfw のビルド (`mock_libc` を含む) と cplat の `serviceApiTest` のビルドとテストが、変更の前と同じ結果で成功する。対象範囲に内容のある `.warn` がない | Linux の局所テスト (`framework/testfw` の `make`、`serviceApiTest` のディレクトリの `make test`) |
| AC-06 | 変更した C++ のファイルで、clang-format の差分と `text_style_jp.py --mode cpp --dry-run` の指摘がない。検討文書で `text_style_jp.py --dry-run` の指摘がない | Linux の局所確認 |
| AC-07 | Windows/MSVC で、testfw の mock のライブラリと cplat の `serviceApiTest`、`serviceWindowsTest` がビルドできる。警告 C4005、未解決シンボル、シグネチャの不一致がなく、対象範囲に内容のある `.warn` がない | Windows 側のセッションへの依頼 (push の前) |
| AC-08 | Windows で、`serviceApiTest` の 11 件と `serviceWindowsTest` の全件が成功する | Windows 側のセッションへの依頼 (push の前) |
| AC-09 | push の後の CI で、Linux と Windows のジョブが成功する。警告のまとめ (注釈と `*-warns` のアーティファクト) に、この変更による警告がない | CI |
| AC-10 | 対策元の残課題一覧の BL-003 に、対処の内容と確認の結果が記録され、状態が「対応済み」になっている | Linux での読み取りの確認 |

Linux の全体テストと、Windows の cplat の全体テスト (約 2 時間) は、この案件の受入条件に含めません。全体の回帰は CI (AC-09) で確かめます。

## 未確認の事項

- **MSVC でのビルドの結果**: 置換マクロの重なり、C リンケージ、`Advapi32.lib` のリンク、シグネチャの一致は、Linux では確かめられません。AC-07 と AC-08 で確かめます。
- **着手時の `mock_windows.h` の行番号**: 案件 261204-managed-system が 9 関数の mock を先に加えるため、この文書に記載した `mock_windows.h` と `mock_windows.cc` の行番号は、着手時にずれます。着手時に、`ChangeServiceConfig2W` の行を目印に位置を特定します。
- **分割の後の `serviceWindowsTest` の件数**: 案件 261205-porter-test-diagnostics の分割の後の件数は、着手時に数えます。
- **real delegate の実機での動作**: サービスとして起動していないプロセスから実際の `StartServiceCtrlDispatcherW()` を呼んだ場合の動作は、確かめていません。テストは real delegate から W 版を呼ばないため、受入条件には含めません。
- **Windows の版**: 局所検証に使える Windows は 1 つの版だけです。ほかの版での確認は CI の環境に限られます。
