<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-20 11:40:27 JST
最終更新エージェント: grok
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-test-placement-exceptions-overview.md`、`261220-cplat-test-placement-exceptions-discussion.md`、`261220-cplat-test-placement-exceptions-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261220 cplat テスト配置の例外解消 最終仕様

`app/cplat/test/src/libcplatTest/` に残っているテスト配置の例外を 2 件解消します。  
1 件目は `file_id.c` を 3 つのテスト ディレクトリが `TEST_SRCS` に重複指定している問題です。  
2 件目は `pinnedPromptTest` が本番ソース (`prompt_platform.c`、`prompt_linux.c`、`prompt_windows.c`) を `#include` し、`#define` で関数名を変更して取り込んでいる問題です。

## 対象範囲と配置方針

1 本の本番ソースは、1 つのテスト ディレクトリだけが `TEST_SRCS` に指定します。  
テスト対象外の内部関数は、`ADD_SRCS` や本番 `.c` の `#include` で取り込まず、`mock_cplat` に追加した内部関数の mock で置き換えます。

- `file_id.c` の直接試験と計測は、`crt/fileIdTest/` だけに集約します。
- `crt/fileTest/` と `crt/pathIdentityTest/` の `TEST_SRCS` から `file_id.c` を外します。
- `prompt_platform.c`、`prompt_linux.c`、`prompt_windows.c` の直接試験と計測は、既存の `prompt/promptPlatformTest/`、`prompt/promptLinuxTest/`、`prompt/promptWindowsTest/` に集約します。
- `prompt/pinnedPromptTest/` から本番 `.c` の `#include`、`#define` による改名、および Linux 静的状態の操作を取り除きます。
- 端末の内部関数の宣言と型を持つ `prompt_platform.h` は、`prod/include_internal/cplat/prompt/` へ移します。処理は変えません。
- 公開 API の変更と、テスト用分岐の本番ソースへの追加は行いません。

## 内部関数 mock の方式と本番ソース分割の要否

試験の対象の外にある処理は、可能な限り OS や言語の関数の mock (testfw の mock) で置き換えます。置き換えるのは、将来のアプリケーションの作成時にテストを組みやすくするためです。

cplat の内部関数の mock は、OS や言語の関数の mock が試験の対象に届かない場合、または置き換える処理が OS や言語の関数を呼び出さない場合に限って使います。届かない場合とは、`ADD_SRCS` で取り込んだソースの中で OS や言語の関数が呼び出される場合です。

### mock_cplat に内部関数の mock を追加する方式

内部関数の mock は、既存の前例 `app/cplat/test/libsrc/mock_cplat/console/mock_cplat_console_dispose_on_shutdown.cc` と `app/cplat/test/include/mock_cplat.h` の方式に合わせます。

- `app/cplat/test/include/mock_cplat.h` の Windows 専用ブロックに `MOCK_CPLAT_LINK_IMPL(<関数名>)` を追加し、MSVC で弱リンク実装オブジェクトがリンク対象から脱落するのを防ぎます。
- `Mock_cplat` クラスへ該当関数の `MOCK_METHOD` を追加します。
- 各 mock 実装は `TESTFW_MOCK_ACQUIRE(_mock_cplat)` でインスタンスを取得し、`MOCK_WEAK_IMPL` で弱リンク定義とします。
- 弱リンク定義のため、実関数のソースをリンクしたテストでは実関数が優先され、リンクしないテストでは mock が使われます。

> [!IMPORTANT]
> `libcplat` は既定の可視性を hidden としてビルドされるため、`cplat_internal_*` や `prompt_platform_*` のシンボルは共有ライブラリから公開されません (`nm -D` で 0 件)。  
> そのため、`mock_cplat` に追加するこれらの内部関数の mock は、公開 API の mock のように実関数へ既定委譲 (`resolveSharedSymbolOrExit`) できません。  
> 各テストで `ON_CALL(...).WillByDefault(Invoke(...))` を使って動作や状態を設定します。  
> `ON_CALL` を設定しない場合は、GoogleMock の既定動作 (戻り値 `0` または `void`、出力引数は未設定) で動作します。

### 対象となる内部関数の一覧

Table: mock_cplat に追加する内部関数 mock

| 対象モジュール | 関数名 | 宣言ヘッダー |
| --- | --- | --- |
| `crt/file_id.c` | `cplat_internal_file_id_from_handle` | `prod/include_internal/cplat/crt/file_id_internal.h` |
| `crt/file_id.c` | `cplat_internal_file_id_equals` | `prod/include_internal/cplat/crt/file_id_internal.h` |
| `prompt/prompt_platform.c` | `prompt_platform_is_tty` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_platform.c` | `prompt_platform_get_size` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_platform.c` | `prompt_platform_enter_raw` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_platform.c` | `prompt_platform_leave_raw` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_read_char` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_read_char_nb` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_init_cancelable` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_dispose` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_stop_input` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_is_input_canceled` | `prod/include_internal/cplat/prompt/prompt_platform.h` |
| `prompt/prompt_linux.c` / `prompt_windows.c` | `prompt_platform_read_line` | `prod/include_internal/cplat/prompt/prompt_platform.h` |

### 本番ソースの内部実装を分割する必要性の確認結果

本番のコードで変えるのは、`prod/libsrc/cplat/prompt/prompt_platform.h` を `prod/include_internal/cplat/prompt/prompt_platform.h` へ移すことと、そのヘッダーをインクルードしている本番のファイルのインクルードの書き方です。処理は変えません。内部実装のファイル分割は行いません。

- `prod/libsrc/cplat/crt/file_id.c` の `cplat_internal_file_id_from_handle` と `cplat_internal_file_id_equals` は、`mock_cplat` の mock で置き換えます。このファイルの分割も、処理の変更も行いません。
- `pinned_prompt.c` が呼び出す `prompt_platform_*` の 11 関数は、`mock_cplat` の mock で置き換えます。`prompt_platform.c`、`prompt_linux.c`、`prompt_windows.c`、`pinned_prompt.c` の分割も、処理の変更も行いません。

## 変更するファイルと変更内容

パスはすべて `app/cplat/` を起点とします。

### prompt_platform.h の移動

`prod/libsrc/cplat/prompt/prompt_platform.h` を `prod/include_internal/cplat/prompt/prompt_platform.h` へ移します。宣言と型の中身は変えません。

`test/include/mock_cplat.h` は、移したヘッダーを `<cplat/prompt/prompt_platform.h>` でインクルードします。

次のファイルの `#include "prompt_platform.h"` は、`#include <cplat/prompt/prompt_platform.h>` へ変えます。ビルドは、自 app の `prod/include_internal` をインクルード探索パスへ自動で追加します。

Table: prompt_platform.h のインクルードを変えるファイル

| 区分 | ファイル |
| --- | --- |
| 本番のソース | `prod/libsrc/cplat/prompt/pinned_prompt.c` |
| 本番のソース | `prod/libsrc/cplat/prompt/prompt_edit.c` |
| 本番のソース | `prod/libsrc/cplat/prompt/prompt_linux.c` |
| 本番のソース | `prod/libsrc/cplat/prompt/prompt_platform.c` |
| 本番のヘッダー | `prod/libsrc/cplat/prompt/prompt_state.h` |
| 本番のソース | `prod/libsrc/cplat/prompt/prompt_windows.c` |
| テストのソース | `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCompletionKeysTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCompletionWidthTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptFailureTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptResizeTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTestSupport.h` |
| テストのソース | `test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxFailureTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/promptPlatformTest/promptPlatformTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsFailureTest.cc` |
| テストのソース | `test/src/libcplatTest/prompt/promptWindowsTest/prompt_windows.inject.h` |

`TEST_SRCS` が生成する本番ソースの複製は、本番側のインクルードに従います。複製は直接編集しません。削除する `test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c` は、インクルードの書き換え対象にしません。

### mock_cplat の変更

Table: mock_cplat 側の変更対象

| ファイル | 変更内容 |
| --- | --- |
| `test/include/mock_cplat.h` | `<cplat/prompt/prompt_platform.h>` をインクルードする。`MOCK_CPLAT_LINK_IMPL` (MSVC 専用ブロック) と `MOCK_METHOD` に `cplat_internal_file_id_from_handle`、`cplat_internal_file_id_equals`、および `prompt_platform_*` 11 関数を追加 |
| `test/libsrc/mock_cplat/crt/` 配下の新規 `.cc` | `cplat_internal_file_id_from_handle` と `cplat_internal_file_id_equals` の `MOCK_WEAK_IMPL` 実装を追加 (実関数への委譲なし) |
| `test/libsrc/mock_cplat/prompt/` 配下の新規 `.cc` | `prompt_platform_*` 11 関数の `MOCK_WEAK_IMPL` 実装を追加 (実関数への委譲なし) |
| `test/libsrc/mock_cplat/mock_cplat.cc` | 必要に応じて内部関数 mock の注記を追加 (共有ライブラリから見えないため実関数委譲の `ON_CALL` は登録しない) |

`cplat_internal_file_id_from_handle` はプラットフォームで第 1 引数の型が異なります (`PLATFORM_LINUX` では `int`、`PLATFORM_WINDOWS` では `HANDLE`)。  
`mock_cplat.h` と `.cc` の宣言・定義は `file_id_internal.h` と同じ条件分岐で揃えます。

### ファイル識別子関連テストの変更

Table: crt 配下の変更対象

| ファイル | 変更内容 |
| --- | --- |
| `test/src/libcplatTest/crt/fileTest/makepart.mk` | `TEST_SRCS` から `file_id.c` を削除し、`file.c` のみにする。識別子の OS 照会は `fileIdTest` で確認する理由をコメントに記録 |
| `test/src/libcplatTest/crt/fileTest/fileTest.cc` | 疑似 FD を使う比較試験で、`mock_cplat` の `ON_CALL` により `cplat_internal_file_id_from_handle` と `cplat_internal_file_id_equals` を制御し、公開 API の一致・不一致を確認 |
| `test/src/libcplatTest/crt/fileTest/fileFailureInjectionTest.cc` | `EBADF` の伝達確認で、`mock_cplat` の `ON_CALL` により `cplat_internal_file_id_from_handle` の失敗を注入 |
| `test/src/libcplatTest/crt/pathIdentityTest/makepart.mk` | `TEST_SRCS` から `file_id.c` を削除し、`path_identity.c` のみにする。コメントには次を記録する。比較関数 `cplat_internal_file_id_equals` は両 OS で `mock_cplat` の mock とこのテストの補助手順に持つ。Linux の `stat` は testfw の mock (既定は実関数へ委譲) のまま実ファイルで試験する。Windows の `cplat_internal_file_id_from_handle` の結果は mock で制御する。識別子の OS 照会の引数と回数は `fileIdTest` で確認する |
| `test/src/libcplatTest/crt/pathIdentityTest/pathIdentityTest.cc` | 両 OS で `cplat_internal_file_id_equals` を `mock_cplat` の `ON_CALL` にし、比較の処理 (`volume` を比べ、`index` の 16 バイトを比べる) はこのテストの補助手順に持つ。Linux の `stat` は `path_identity.c` が直接呼び出すため、testfw の mock (既定は実関数へ委譲) のまま実ファイルで試験する。Windows は `cplat_internal_file_id_from_handle` の結果も mock で制御し、取得失敗では委譲回数、詳細エラー、`CloseHandle`、`same` の保持を確認する。OS 照会の引数と回数の直接確認は `fileIdTest` へ移す |
| `test/src/libcplatTest/crt/fileIdTest/fileIdTest.cc` | 既存の直接試験と移動元の確認内容・実行行を照合し、不足する確認と実行行だけを補足 |

`crt/support/fileIdFake.c` や `crt/fileIdTestSupport.h` のような共有 fake 実装は作成しません。

### 固定表示プロンプトおよび端末処理関連テストの変更

Table: prompt 配下の変更対象

| ファイル | 変更内容 |
| --- | --- |
| `test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c` | 削除 (本番 `.c` の `#include`、`#define` による改名、Linux 静的状態の操作を廃止) |
| `test/src/libcplatTest/prompt/pinnedPromptTest/makepart.mk` | 端末処理の直接試験を `promptPlatformTest`、`promptLinuxTest`、`promptWindowsTest` が担い、`pinnedPromptTest` は `mock_cplat` で端末依存を置き換える理由をコメントに記録 |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinned_prompt.inject.h` / `.c` | 端末専用の宣言と定義 (`test_pinned_prompt_reset_platform_state`、`test_pinned_prompt_set_resize_pending`、`test_pinned_prompt_resize_pending`、`test_pinned_prompt_set_sigwinch_installed`、`test_pinned_prompt_raise_resize_handler`、`test_pinned_prompt_set_pipe2_fn`、および端末関数を直接呼ぶアクセサー) を整理・削除し、画面内部の操作のみを残す |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTestSupport.h` | `mock_cplat` の `prompt_platform_*` に対する `ON_CALL` + `Invoke` 用の `pinnedPromptTest` 専用の状態管理 (入力列、寸法変化、取得・復元結果、画面ごとの取消状態など) を実装し、各ケース開始時の初期化条件をコメントに記録。`promptTest` の代替実装とは共有しない |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc` | 寸法・raw モード・文字入力・実 FD 待ち解除などの端末直接試験を切り出し、画面側の確認 (取消後の空文字列、履歴、復元失敗の優先、描画、`init_cancelable` 失敗時の `create` 戻り値など) を残す |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCoverageTest.cc` | 端末判定・既定の 80 列 24 行・シグナル・Windows 端末判定の直接確認を切り出す |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptFailureTest.cc` | 端末依存の失敗注入を `mock_cplat` の `ON_CALL` ベースへ移行 |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptResizeTest.cc` | 入力と寸法の設定を専用補助手順 (`pinnedPromptTestSupport.h`) 経由へ移行 |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCompletionKeysTest.cc` | 入力設定を専用補助手順経由へ移行 |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCompletionWidthTest.cc` | 入力と寸法の設定を専用補助手順経由へ移行 |
| `test/src/libcplatTest/prompt/promptPlatformTest/promptPlatformTest.cc` | `prompt_platform.c` の端末判定と寸法補正の不足分を既存ケースと照合して組み込む |
| `test/src/libcplatTest/prompt/promptPlatformTest/makepart.mk` | 配置理由のコメントを確認・補足 |
| `test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxTest.cc` | `ioctl`・`SIGWINCH`・`poll`・Linux の raw モード操作・実パイプと別スレッドによる `read_line` / `read_char_nb` の入力待ち解除の不足分を既存ケースと照合して組み込む |
| `test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxFailureTest.cc` | 既存の `test_prompt_set_pipe2_fn` を使ってパイプ生成失敗の不足分を組み込む |
| `test/src/libcplatTest/prompt/promptLinuxTest/prompt_linux.inject.h` / `.c` | Linux 静的状態 (`s_resize_pending`、`s_sigwinch_installed`、`s_pipe2_fn`) の操作をこの 1 組に集約し、必要なアクセサーの不足があれば補足 |
| `test/src/libcplatTest/prompt/promptLinuxTest/makepart.mk` | 配置理由のコメントを確認・補足 |
| `test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsTest.cc` | コンソール照会・Windows の raw モード操作・端末判定・UTF-8 の 4 バイト入力の不足分を既存ケースと照合して組み込む |
| `test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsFailureTest.cc` | Windows 端末操作の失敗経路の不足分を照合して組み込む |
| `test/src/libcplatTest/prompt/promptWindowsTest/makepart.mk` | 配置理由のコメントを確認・補足 |

変更するコードに既存のコーディング規範違反 (三項演算子など) が含まれる場合は、`if` 文などへ是正します。

## テストの配置・追加と期待される動作

### ファイル識別子の試験

- `crt/fileIdTest`: `cplat_internal_file_id_from_handle` と `cplat_internal_file_id_equals` の直接試験を担当します。OS API (`fstat`、`GetFileInformationByHandleEx`、`GetFileInformationByHandle`) の引数・呼び出し回数・エラー コード伝達を確認します。`fileTest` と `pathIdentityTest` から外した確認のうち、`fileIdTest` に不足している確認と実行行だけを補います。
- `crt/fileTest`: `file.c` の公開 API の振る舞いを確認します。疑似 FD (`kFakeFd`) に対して `mock_cplat` の `ON_CALL` で識別子値や `EBADF` 失敗を設定し、公開 API の一致・不一致およびエラー伝達を確認します。
- `crt/pathIdentityTest`: `path_identity.c` の公開 API の振る舞いを確認します。両 OS で比較関数 `cplat_internal_file_id_equals` を `mock_cplat` の mock にし、比較の処理 (`volume` を比べ、`index` の 16 バイトを比べる) はこのテストの補助手順に持ちます。Linux では `path_identity.c` が `stat` を直接呼び出すため、testfw の mock (既定は実関数へ委譲) のまま実ファイルで試験します。Windows だけ、取得関数 `cplat_internal_file_id_from_handle` の結果も mock で制御し、取得失敗では委譲回数、詳細エラー、`CloseHandle`、`same` の保持を確認します。識別子照会の引数と回数の直接確認は `fileIdTest` へ移します。

### 固定表示プロンプトと端末処理の試験

- `prompt/pinnedPromptTest`: `pinned_prompt.c` の画面描画、履歴、取消後の空文字列、復元失敗の優先、`init_cancelable` 失敗時の `create` 戻り値を確認します。端末操作は `mock_cplat` と専用の補助手順 (`pinnedPromptTestSupport.h`) で再現し、各ケースの開始時に補助手順の状態を初期化します。
- `prompt/promptPlatformTest`: `prompt_platform.c` の端末判定 (`prompt_platform_is_tty`) と寸法補正 (既定の 80 列・24 行) を確認します。
- `prompt/promptLinuxTest`: `prompt_linux.c` の `ioctl`、`SIGWINCH`、`poll`、raw モード設定・復元、パイプ生成失敗 (`test_prompt_set_pipe2_fn`)、および実パイプと別スレッドによる `read_line` / `read_char_nb` の入力待ち解除を確認します。
- `prompt/promptWindowsTest`: `prompt_windows.c` のコンソール照会、端末判定、raw モード設定・復元、UTF-8 の 4 バイト入力を確認します。

各移動元から切り出すケースは、既存ケースと確認単位 (条件・期待値・呼び出し回数) で照合し、重複を避けて既存ファイルへ組み込みます。  
分割・移動した元のスイート名とケース名について、移動先と各期待値の対応を記録します。

## 受入条件と検証手順

以下の条件をすべて満たしたときに完了と判定します。

### ケース別確認内容とソース別実行行の維持

1. 変更前に、対象の各テスト ディレクトリの `results.md`、`*.c.gcov.md`、およびスイート名とケース名の一覧を記録します。変更直前の結果が欠けている場合は、実行が許可された段階で基準結果を取得します。
2. 変更後に、元の各スイート名・ケース名について、移動先・分割先と確認内容 (概要、状態、手順、期待値、件数) が保たれていることを対応表で照合します。
3. Linux において、対象ソース別に「変更前の実行行の和集合 ⊆ 変更後の実行行」が成り立つことを確認します。未計測の行を 0 件とはみなしません。

### 両 OS でのビルド・テスト・警告・CI の確認

1. Linux/GCC で変更対象のテストおよび `mock_cplat` をビルド・テストし、全件成功し、対象範囲の `.warn` ファイルに新規警告がないことを確認します。
2. Windows/MSVC で変更対象のテストおよび `mock_cplat` をビルド・テストし、全件成功し、対象範囲の `.warn` ファイルに新規警告がないことを確認します。
3. Linux と Windows の双方で CI が成功することを確認します。

> [!NOTE]
> 全体テストの実行、Git への書き込み操作、CI の起動は、作業開始時に別途ユーザーの確認を受けてから行います。

### 配置規則の全件走査

`app/cplat/test/` 全体を対象に、次を走査して違反が 0 件であることを確認します。

1. テスト ソース内の本番 `.c` ファイルの直接 `#include` が 0 件であること。`_IN_TEST_SRC` 条件下の正規の `.inject.c` 取り込みと、ビルドが生成するリンク・複製は除外して区別します。
2. `#define` による本番関数の改名取り込みが 0 件であること。
3. 全 `makepart.mk` の `TEST_SRCS` を正規化した結果、同一ソースの複数ディレクトリへの重複指定が 0 件であること。`ADD_SRCS` は重複に数えません。規定上の例外に該当する場合は理由コメントを照合します。

既存の別件が見つかった場合は、この案件の修正範囲に含めるかを改めてユーザーに確認します。

## 作業の順序

1. 変更前の `results.md`、`*.c.gcov.md`、スイート名とケース名の一覧を記録します。
2. `prod/libsrc/cplat/prompt/prompt_platform.h` を `prod/include_internal/cplat/prompt/prompt_platform.h` へ移します。インクルードを変えるファイルの一覧に従い、`#include "prompt_platform.h"` を `#include <cplat/prompt/prompt_platform.h>` へ変えます。`TEST_SRCS` が生成する複製は編集しません。
3. `mock_cplat` に `cplat_internal_file_id_from_handle`、`cplat_internal_file_id_equals`、および `prompt_platform_*` 11 関数の mock を追加します (`mock_cplat.h` の `<cplat/prompt/prompt_platform.h>` のインクルード、`MOCK_CPLAT_LINK_IMPL`、`MOCK_METHOD`、および各 `.cc`)。
4. `crt/fileTest/` と `crt/pathIdentityTest/` の `TEST_SRCS` から `file_id.c` を外し、`fileTest` は `mock_cplat` の `ON_CALL` へ移行します。`pathIdentityTest` では、両 OS で `cplat_internal_file_id_equals` を `mock_cplat` の mock にし、比較の処理 (`volume` を比べ、`index` の 16 バイトを比べる) をこのテストの補助手順に持ちます。Linux の `stat` は testfw の mock (既定は実関数へ委譲) のまま実ファイルで試験します。Windows は `cplat_internal_file_id_from_handle` の結果も mock で制御します。
5. `crt/fileIdTest/` に、移動元と照合して不足する確認内容と実行行だけを補足します。
6. `prompt/pinnedPromptTest/` から `promptPlatformFake.c` を削除し、端末専用アクセサーを `pinned_prompt.inject.{h,c}` から整理します。`pinnedPromptTestSupport.h` に `mock_cplat` 用の状態管理と初期化を実装します。
7. `prompt/pinnedPromptTest/` の各テスト ファイルから端末直接試験を切り出し、画面側の確認と設定呼び出しを `mock_cplat` および専用補助手順へ移行します。
8. 切り出した端末直接試験の不足分を、`prompt/promptPlatformTest/`、`prompt/promptLinuxTest/`、`prompt/promptWindowsTest/` の既存ファイルへ組み込みます。
9. 各 `makepart.mk` と補助コードに配置理由および初期化条件のコメントを記録します。
10. `framework/testfw/docs/how-to-test.md` へ、置き換えの手段の優先順位を反映します。
11. 変更先ごとの局所ビルド・テストと `.warn` 確認を Linux/GCC と Windows/MSVC で実施し、変更前後の結果・実行行・対応表を照合します。
12. `app/cplat/test/` 全体の配置規則走査を実施します。
13. 許可を受けた範囲で両 OS の CI 成功を確認します。

## 永続的な知見の反映計画

Table: 永続的な知見の反映先

| 反映先 | 反映する内容 |
| --- | --- |
| `test/src/libcplatTest/crt/fileTest/makepart.mk` | `file_id.c` を `TEST_SRCS` に含めず、識別子の OS 照会は `fileIdTest` で確認する旨のコメント |
| `test/src/libcplatTest/crt/pathIdentityTest/makepart.mk` | `file_id.c` を `TEST_SRCS` に含めない旨。比較関数は両 OS で `mock_cplat` の mock とこのテストの補助手順に持つ旨。Linux の `stat` は testfw の mock (既定は実関数へ委譲) のまま実ファイルで試験する旨。Windows の `cplat_internal_file_id_from_handle` の結果は mock で制御する旨。識別子の OS 照会の引数と回数は `fileIdTest` で確認する旨 |
| `test/src/libcplatTest/prompt/pinnedPromptTest/makepart.mk` | 端末処理の直接試験は `promptPlatformTest` / `promptLinuxTest` / `promptWindowsTest` が担い、`pinnedPromptTest` は `mock_cplat` で端末依存を置き換える旨のコメント |
| `test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTestSupport.h` | `mock_cplat` の `prompt_platform_*` 用に保持する状態と、各テスト ケース開始時の初期化条件 |
| `test/src/libcplatTest/prompt/promptPlatformTest/makepart.mk`、`promptLinuxTest/makepart.mk`、`promptWindowsTest/makepart.mk` | それぞれの担当範囲 (`prompt_platform.c`、`prompt_linux.c`、`prompt_windows.c`) と、他ディレクトリとの役割分担のコメント |
| `test/include/mock_cplat.h` および新規 mock `.cc` | 内部関数が共有ライブラリから非公開 (hidden 可視性) のため実関数へ委譲できず、各テストが `ON_CALL` で動作を設定する旨のコメント |
| `framework/testfw/docs/how-to-test.md` | 試験の対象の外にある処理は、可能な限り OS や言語の関数の mock (testfw の mock) で置き換える方針。目的は、将来のアプリケーションの作成時にテストを組みやすくすること。cplat の内部関数の mock は、OS や言語の関数の mock が試験の対象に届かない場合 (`ADD_SRCS` で取り込んだソースの中の呼び出し)、または置き換える処理が OS や言語の関数を呼び出さない場合に限る旨 |
