<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-13 15:56:15 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261213-windows-long-path-cplat-overview.md` (全体管理文書)、`261213-windows-long-path-cplat-design.md` (最終仕様)、`261213-windows-long-path-cplat-discussion.md` (検討用 Markdown)、`261213-windows-long-path-cplat-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
下流文書: 未作成
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。
-->

# 261213 Windows の長いパス 残課題一覧

## 案件の識別

案件名: `windows-long-path-cplat`  
作成日: `2026-12-13`  
整理状態: 随時追記中

この文書は、作業中に判明したものの、この案件では対策しない問題点を記録したものです。作業期間中は気付いた時点で随時追記し、第 3 ゲートの前に再構築して整理します。

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | ソースを ADD_SRCS と TEST_SRCS の間で移しても古いオブジェクトが使われる | 作業中摘出 | 中 | 未着手 |

## BL-001 ソースを ADD_SRCS と TEST_SRCS の間で移しても古いオブジェクトが使われる

### 概要と問題点

- **現状の事象**: テストの `makepart.mk` で、あるソースを `ADD_SRCS` から `TEST_SRCS` へ移しても、既存の作業ツリーでは、そのソースのオブジェクトが作り直されません。`TEST_SRCS` のソースだけが、mock を有効にする指定 (`-D_IN_TEST_SRC`) でコンパイルされます。そのため、mock が効かない古いオブジェクトがリンクされ、テストが失敗します。
- **本来あるべき姿**: コンパイルの指定が変わったソースは、make が作り直します。

### 経緯と見送り理由

- **摘出契機**: 段階 4 の Windows での確認で、`app/cplat/test/src/libcplatTest/crt/pathIdentityTest` の `file_id.c` を `TEST_SRCS` へ移した後も、`obj/md/file_id.obj` が作り直されませんでした (c-mod-sub-win が報告)。`make clean` の後は、期待どおりに動きました。
- **今回の見送り理由**: makefw の依存の追跡の変更で、この案件 (cplat の長いパス) の範囲外です。新しい作業ツリーで動く CI には影響しません。

### 影響範囲とリスク

- `TEST_SRCS` と `ADD_SRCS` を変更した、すべての app のテスト ディレクトリが対象です。
- 手元の作業ツリーで、原因の分かりにくいテストの失敗 (mock が呼ばれない) が起き、調査の時間を失います。

### 推奨される対応策

- makefw が、ソースごとのコンパイルの指定 (`-D_IN_TEST_SRC` の有無を含む) を、ビルドの署名 (既存の `build-signature` の仕組みなど) に含め、変わった場合はそのオブジェクトを作り直すようにします。
- 関連する文書: `framework/makefw/docs/` のビルドの署名とテストのソースの指定の節。
