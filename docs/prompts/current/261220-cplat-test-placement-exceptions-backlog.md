<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-20 18:30:06 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-test-placement-exceptions-overview.md`、`261220-cplat-test-placement-exceptions-design.md`、`261220-cplat-test-placement-exceptions-discussion.md`、`261220-cplat-test-placement-exceptions-lightadr.md` (削除あり)
下流文書: (未作成)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261220 cplat のテスト配置の例外 残課題一覧

## 案件の識別

案件名: cplat のテスト配置の例外  
作成日: 2026-12-20  
整理状態: 随時追記中

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | 引き込みから外したソースの複製が make clean で残る | 作業中摘出 | 中 | 未着手 |

## BL-001 引き込みから外したソースの複製が make clean で残る

### 概要と問題点

- **現状の事象**: Windows では、`TEST_SRCS` と `ADD_SRCS` で引き込むソースを、テスト ディレクトリへ複製します。make clean が消すのは、その時点の `TEST_SRCS` と `ADD_SRCS` にあるファイルだけです。そのため、指定から外したソースの古い複製は、make clean の後も残ります。残った複製はディレクトリの `.c` としてコンパイルされ、本番の実体がリンクされます。
- **本来あるべき姿**: 指定から外したソースの複製も、make clean (または次の make) で消え、テストの結果が作業コピーの履歴に左右されないこと。

### 経緯と見送り理由

- **摘出契機**: テスト中に発覚。cplat d5a425ba で `crt/fileTest` と `crt/pathIdentityTest` の `TEST_SRCS` から `file_id.c` を外した後、Windows の作業コピーに 12-13 の複製が残りました。mock_cplat の弱シンボルへの差し替えが効かず、pathIdentityTest が 20 件中 17 件の成功になりました。複製を消して再実行し、20 件とも成功しました。
- **今回の見送り理由**: スコープ外。原因は framework/makefw の clean の仕組みにあり、この案件の変更範囲 (app/cplat のテスト配置) の外です。
- **継続作業での経緯と対処**: (未着手)

### 影響範囲とリスク

- **影響対象**: framework/makefw を使う全 app の Windows のテスト ディレクトリ。Linux はシンボリック リンクで引き込みますが、外したソースのリンクが残るかは確かめていません。
- **放置した場合のリスク**: 引き込みの指定を変えるたびに、古い作業コピーだけで、テストが失敗したり、mock が効かないまま成功したりします。git status に `??` として出るだけで、気付きにくい不具合です。

### 推奨される対応策

- **恒久対応案**: makefw が引き込んだファイルの一覧をテスト ディレクトリに記録し、make clean と次の make で、一覧にあって現在の指定にないファイルを消す形を検討します。Linux のシンボリック リンクも同じ扱いにそろえます。
- **参考情報**: cplat d5a425ba、[テスト方法](../../../../../framework/testfw/docs/how-to-test.md)
