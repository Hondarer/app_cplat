<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-20 08:55:27 JST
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

- [Q-002](#q-002-疑似-fd-を使う取得試験) の補足で、試験の対象の外の関数は `ADD_SRCS` で取り込まず、mock にする方針が示されました。 ([Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) の Context)

### 決定

- ファイル識別子の内部関数を mock にする方法: `mock_cplat` に 2 つの内部関数の mock を足し、各テストが `ON_CALL` で既定の動作を設定する。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 08:55 | [Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) | A | なし | 新規に決定 |
