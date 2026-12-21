<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-20 11:32:29 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-test-placement-exceptions-overview.md`、`261220-cplat-test-placement-exceptions-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261220 cplat テスト配置の例外解消 簡易 ADR

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-ファイル識別子の試験の場所) | ファイル識別子の試験の場所 | 2026-12-20 | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所) |
| [LADR-002](#ladr-002-ファイル識別子の内部関数の置き換え) | ファイル識別子の内部関数の置き換え | 2026-12-20 | [Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) |
| [LADR-003](#ladr-003-ファイル識別子の試験の補い) | ファイル識別子の試験の補い | 2026-12-20 | [Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会)、[Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験) |
| [LADR-004](#ladr-004-端末処理の試験の振り分け) | 端末処理の試験の振り分け | 2026-12-20 | [Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け)、[Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作)、[Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲)、[Q-016](261220-cplat-test-placement-exceptions-discussion.md#q-016-端末の内部関数を置き換える手段) |
| [LADR-005](#ladr-005-変更前後の比較と受入の確認) | 変更前後の比較と受入の確認 | 2026-12-20 | [Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準)、[Q-011](261220-cplat-test-placement-exceptions-discussion.md#q-011-両-os-の受入確認) |
| [LADR-006](#ladr-006-配置の規則の走査と理由の記録) | 配置の規則の走査と理由の記録 | 2026-12-20 | [Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲)、[Q-013](261220-cplat-test-placement-exceptions-discussion.md#q-013-配置理由の記録先) |
| [LADR-007](#ladr-007-本番コードの変更の範囲) | 本番コードの変更の範囲 | 2026-12-20 | [Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) |
| [LADR-008](#ladr-008-置き換えの手段の優先順位) | 置き換えの手段の優先順位 | 2026-12-20 | [Q-018](261220-cplat-test-placement-exceptions-discussion.md#q-018-パスの同一性のテストで識別子の比較を置き換える範囲) |
| [LADR-009](#ladr-009-正規表現のテストの改名の取り込みの解消) | 正規表現のテストの改名の取り込みの解消 | 2026-12-21 | [Q-019](261220-cplat-test-placement-exceptions-discussion.md#q-019-正規表現のテストに残る改名の取り込みの扱い)、[Q-020](261220-cplat-test-placement-exceptions-discussion.md#q-020-c-の内部関数の-mock-を-windows-で成り立たせる方法) |

## LADR-001 ファイル識別子の試験の場所

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

`app/cplat/prod/libsrc/cplat/crt/file_id.c` を、`fileTest`、`fileIdTest`、`pathIdentityTest` の 3 つのテスト ディレクトリが `TEST_SRCS` に指定しており、1 本のソースにテスト ディレクトリは 1 つという規則に反していました。

### 得られた事実

- 既存の Linux の計測では、`fileIdTest` で実行された 16 行が、`fileTest` の 14 行と `pathIdentityTest` の 6 行をすべて含みます ([Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所) の Context)。

### 決定

- `file_id.c` の試験は `fileIdTest` だけで行い、`fileTest` と `pathIdentityTest` の `TEST_SRCS` から `file_id.c` を外します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:50 | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所) | A | なし | 新規に決定 |

## LADR-002 ファイル識別子の内部関数の置き換え

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

fileTest と pathIdentityTest から file_id.c を外すと、file.c と path_identity.c から呼ぶ file_id.c の内部関数を別の手段で用意する必要がありました。ユーザーは、試験の対象の外は ADD_SRCS で取り込まず mock にする方針を示しました (Q-002 の補足)。

### 得られた事実

- [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験) の補足で、試験の対象の外の関数は `ADD_SRCS` で取り込まず、mock にする方針が示されました。 ([Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) の Context)

### 決定

- ファイル識別子の内部関数を mock にする方法: `mock_cplat` に 2 つの内部関数の mock を足し、各テストが `ON_CALL` で既定の動作を設定する。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:55 | [Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) | A | なし | 新規に決定 |

## LADR-003 ファイル識別子の試験の補い

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

fileTest と pathIdentityTest から file_id.c を外すと、両ディレクトリが確かめていた識別子の取得の経路を、別の方法で確かめる必要がありました。

### 得られた事実

- [pathIdentityTest.cc](../../../test/src/libcplatTest/crt/pathIdentityTest/pathIdentityTest.cc#L535) の 535〜560 行は `CreateFileW` と `GetFileInformationByHandleEx` を各 2 回確認します。 ([Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会) の Context)
- 既存の `results/all_tests/file_id.c.gcov.md` で実行回数が正の行を照合しました。 ([Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験) の Context)

### 決定

- Windows のパス照会: Windows だけ取得結果を制御します。
- 識別子の補足試験: 不足した確認と実行行だけ補います。
- `pathIdentityTest` では、両 OS で比較関数 (`cplat_internal_file_id_equals`) を `mock_cplat` の mock にし、比較の処理はテストの補助手順に持ちます。Linux の `stat` は testfw の mock (既定は実関数へ委譲) のまま使います。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 09:38 | [Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会) | A | なし | 新規に決定 |
| 2026-12-20 09:38 | [Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験) | A | なし | 新規に決定 |
| 2026-12-20 11:32 | [Q-018](261220-cplat-test-placement-exceptions-discussion.md#q-018-パスの同一性のテストで識別子の比較を置き換える範囲) | A | OS や言語の関数の mock を優先 (LADR-008) | 決定を追加 |

## LADR-004 端末処理の試験の振り分け

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

pinnedPromptTest は端末の処理のソースを #include で取り込み、#define で関数名を変えており、テストの配置の規則に反していました。

### 得られた事実

- [共通](../../../test/src/libcplatTest/prompt/promptPlatformTest/makepart.mk#L1) の 1 行、[Linux](../../../test/src/libcplatTest/prompt/promptLinuxTest/makepart.mk#L6) の 6〜7 行、[Windows](../../../test/src/libcplatTest/prompt/promptWindowsTest/makepart.mk#L3) の 3〜4 行ですでに各ソースを指定しています。 ([Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け) の Context)
- [promptPlatformFake.c](../../../test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c#L41) の 41〜66 行は Linux 実装の静的変数を直接操作します。 ([Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作) の Context)
- [pinnedPromptTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc#L2263) の 2263〜2341 行は部分入力と破棄後の標準入力を、2350〜2453 行は ESC 待ち、履歴、復元失敗の優先を確認します。 ([Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験) の Context)

### 決定

- 端末処理の直接試験の振り分け: 既存ケースと確認単位で照合し、不足分を既存ファイルに組み込みます。
- Linux の内部状態の操作: Linux 固有の操作を既存の 1 組に集約します。
- 実際の入力待ちを解除する試験: 実 FD の確認を Linux 側に移します。
- 端末の内部関数 (`prompt_platform_*`) は `mock_cplat` に mock を足して置き換え、入力の列などの状態は `pinnedPromptTest` 専用の補助手順に持ちます。`promptTest` の代わりの実装とは共有しません。
- 端末の内部関数の宣言と型を持つ `prompt_platform.h` は、内部共有ヘッダー (`prod/include_internal/cplat/prompt/`) へ移し、`mock_cplat.h` から参照します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 09:38 | [Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け) | A | なし | 新規に決定 |
| 2026-12-20 09:38 | [Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作) | A | なし | 新規に決定 |
| 2026-12-20 09:38 | [Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験) | A | なし | 新規に決定 |
| 2026-12-20 09:51 | [Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲) | A | なし | 固定表示用に独立させる方針を追加 |
| 2026-12-20 09:51 | [Q-016](261220-cplat-test-placement-exceptions-discussion.md#q-016-端末の内部関数を置き換える手段) | B | なし | 置き換えの手段を mock_cplat の mock に確定 |
| 2026-12-20 11:32 | [Q-017](261220-cplat-test-placement-exceptions-discussion.md#q-017-端末の内部関数の宣言を-mock-から参照する方法) | A | なし | 決定を追加 |

## LADR-005 変更前後の比較と受入の確認

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

テストを移したときに、確認の内容と実行される行が失われていないことを示す基準が必要でした。

### 得られた事実

- [先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L102) の 102〜108 行には名前の組、`results.md`、実行行集合、配置の比較があります。 ([Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) の Context)
- [先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L97) の 97〜111 行では局所確認と CI を分けています。 ([Q-011](261220-cplat-test-placement-exceptions-discussion.md#q-011-両-os-の受入確認) の Context)

### 決定

- 変更前後の比較基準: ケース別の確認内容とソース別の実行行を照合します。
- 両 OS の受入確認: 両 OS の CI 成功も条件にします。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 09:38 | [Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) | A | なし | 新規に決定 |
| 2026-12-20 09:38 | [Q-011](261220-cplat-test-placement-exceptions-discussion.md#q-011-両-os-の受入確認) | A | なし | 新規に決定 |

## LADR-006 配置の規則の走査と理由の記録

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

同じ種類の例外がほかにも残っていないかと、例外として残す配置の理由をどこに書くかを決める必要がありました。

### 得られた事実

- [現在の直接取り込み](../../../test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c#L34) は 34、40、68 行の 3 件です。 ([Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲) の Context)
- [テスト構成](../../../../../framework/testfw/docs/how-to-test.md#L113) の 113 行では `makepart.mk` に補助ソースと代替実装の役割を記すよう求めています。 ([Q-013](261220-cplat-test-placement-exceptions-discussion.md#q-013-配置理由の記録先) の Context)

### 決定

- 配置規則の走査範囲: 取り込み、改名、重複のすべてを全域で調べます。
- 配置理由の記録先: 各テストの設定と補助コードに記録します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 09:38 | [Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲) | A | なし | 新規に決定 |
| 2026-12-20 09:38 | [Q-013](261220-cplat-test-placement-exceptions-discussion.md#q-013-配置理由の記録先) | A | なし | 新規に決定 |

## LADR-007 本番コードの変更の範囲

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

テストの側だけで依存を置き換えられない場合に、本番のコードの変更をどこまで検討するかを決める必要がありました。

### 得られた事実

- [file_id.c](../../../prod/libsrc/cplat/crt/file_id.c#L29) の 29、53、114 行では取得と比較を同じファイルに定義しています。 ([Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) の Context)

### 決定

- 本番コードの変更範囲: 内部実装の分割も設計候補に含めます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 09:38 | [Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) | B | なし | 新規に決定 |

## LADR-008 置き換えの手段の優先順位

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

試験の対象の外にある処理を置き換える手段として、OS や言語の関数の mock と、cplat の内部関数の mock のどちらを優先するかが、Q-018 の補足で示されました。

### 得られた事実

- [Q-018](261220-cplat-test-placement-exceptions-discussion.md#q-018-パスの同一性のテストで識別子の比較を置き換える範囲) の補足で、ユーザーは「可能な限り、OS や言語の関数を mock にする方式を採ることが testfw の優先事項」と、その理由 (将来のアプリケーションの作成時にテストを組みやすくなる) を示しました。
- testfw の OS や言語の関数の mock は、`TEST_SRCS` に指定したソースの中の呼び出しにだけ効きます ([Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) の Context)。

### 決定

- 試験の対象の外にある処理は、可能な限り OS や言語の関数の mock (testfw の mock) で置き換えます。将来のアプリケーションの作成時にテストを組みやすくするためです。
- cplat の内部関数の mock は、OS や言語の関数の mock が試験の対象に届かない場合、または置き換える処理が OS や言語の関数を呼ばない場合に限って使います。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 11:32 | [Q-018](261220-cplat-test-placement-exceptions-discussion.md#q-018-パスの同一性のテストで識別子の比較を置き換える範囲) | A | 可能な限り OS や言語の関数を mock にする方式が testfw の優先事項。将来のアプリケーションの作成時にテストを組みやすくなるため | 新規に決定 |

## LADR-009 正規表現のテストの改名の取り込みの解消

決定者: Tetsuo Honda  
最終更新日: 2026-12-21

### 背景と課題

配置規則の全件走査で、この案件の対象の外にある改名の取り込みが 1 件見つかりました。最終仕様は、既存の別件をこの案件の範囲に含めるかを改めて確認すると定めていました。

### 得られた事実

- `regex/regexTest/regexUtf8Fake.cc` の 13〜15 行が、`cplat_internal_regex_utf8_decode` と `cplat_internal_regex_utf8_encode` を改名して `prod/libsrc/cplat/regex/regex_utf8.cc` を取り込んでいます ([Q-019](261220-cplat-test-placement-exceptions-discussion.md#q-019-正規表現のテストに残る改名の取り込みの扱い) の Context)。

### 決定

- この案件で直します。`regexTest` は `regex_utf8.cc` を取り込まず、`cplat_internal_regex_utf8_decode` と `cplat_internal_regex_utf8_encode` を `mock_cplat` の内部関数の mock に置き換えます。本物の変換は `regexUtf8Test` で確かめます。`regexUtf8Fake.cc` とモードの切り替えは削除します。
- 置き換える 5 つの内部関数 (`cplat::regex_detail` の関数) は、Linux と Windows の両方で mock に差し替わるよう、名前空間の外の `extern "C"` の内部関数にします。名前は `cplat_internal_` で始まる現行のまま保ちます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 22:22 | [Q-019](261220-cplat-test-placement-exceptions-discussion.md#q-019-正規表現のテストに残る改名の取り込みの扱い) | A | なし | この案件で直す |
| 2026-12-21 06:22 | [Q-020](261220-cplat-test-placement-exceptions-discussion.md#q-020-c-の内部関数の-mock-を-windows-で成り立たせる方法) | A | なし (対話での回答) | 5 つの内部関数を extern "C" にする |
