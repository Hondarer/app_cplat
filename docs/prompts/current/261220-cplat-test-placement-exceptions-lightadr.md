<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-20 08:52:00 JST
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
