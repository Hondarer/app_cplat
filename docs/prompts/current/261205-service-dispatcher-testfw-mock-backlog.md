<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-12 19:54:29 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261205-service-dispatcher-testfw-mock-overview.md` (全体管理文書)、`261205-service-dispatcher-testfw-mock-design.md` (最終仕様)、`261205-service-dispatcher-testfw-mock-discussion.md` (検討用 Markdown)、`261205-service-dispatcher-testfw-mock-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。 推進計画 (261211-remaining-backlog-plan): `../../../../general/docs/prompts/current/261211-remaining-backlog-plan-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (最終仕様)。 継続案件 `261212-cplat-defect-suspects-overview.md` (P03)。 最終仕様 `261212-cplat-defect-suspects-design.md`。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。上流文書が存在する場合は、各課題の背景と見送りの判断を上流文書で確認します。存在しない場合は、この文書を単体の残課題一覧として扱います。
-->

# 261205 サービス ディスパッチャーの mock 統一 残課題一覧

## 案件の識別

案件名: `261205-service-dispatcher-testfw-mock`  
作成日: `2026-12-07`  
整理状態: 整理済み (2026-12-07)

この文書は、作業中に判明したものの、今回は対策しない問題点を記録します。第 3 ゲートの前に再構築して整理します。

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | win32.h の extern "C" のガードの欠落 | 作業中摘出 | 低 | 対策済み (継続案件 261212-cplat-defect-suspects) |

## BL-001 win32.h の extern "C" のガードの欠落

### 概要と問題点

- **現状の事象**: `cplat/win32/win32.h` は、cplat の公開ヘッダーで唯一 `extern "C"` のガードを持ちません。C++ の翻訳単位から直接取り込むと、`ChangeServiceConfig2U` や `StartServiceCtrlDispatcherU` などが C++ の名前で参照され、リンクで LNK2019 になります。テスト (`serviceApiTest.cc`、`fileApiTest.cc`) は、取り込みを `extern "C"` で囲んで回避しています。
- **本来あるべき姿**: ほかの公開ヘッダーと同じく、ヘッダー自体が `extern "C"` のガードを持ち、C++ から囲まずに取り込めること。

### 経緯と見送り理由

- **摘出契機**: 2026-12-07 に Windows 側のセッションが、自前の fake (`service_api_fake.h`。取り込みを `extern "C"` で囲んでいた) を削除した際に LNK2019 で発覚しました。
- **今回の見送り理由**: 最終仕様の範囲はテストの置き換えだけで、製品の公開ヘッダーの変更を含みません。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) の案件 P03 に割り当てました (状態: 未着手)。 2026-12-12: 推進計画の案件 P03 として継続案件 `261212-cplat-defect-suspects` (全体管理文書 `261212-cplat-defect-suspects-overview.md`) を開始しました (状態: 検討中)。 2026-12-12: 継続案件 `261212-cplat-defect-suspects` の Q&A で、方針が決まりました (LADR-003)。関数の宣言だけを extern "C" で囲み、テストの回避を除きます。 2026-12-12: 継続案件の最終仕様 (`261212-cplat-defect-suspects-design.md`) を作成し、状態を「対応中」にしました。第 2 ゲートの承認の後に実装します。 2026-12-12: 継続案件 `261212-cplat-defect-suspects` で対策しました (状態: 対策済み)。`win32.h` の関数の宣言を extern "C" で囲み、serviceApiTest と fileApiTest の回避を除きました (cplat b51dbc46)。Linux と Windows の make test は成功しました。

### 影響範囲とリスク

- **影響対象**: `app/cplat/prod/include/cplat/win32/win32.h` と、C++ からそれを取り込む利用側 (テストを含む)。
- **放置した場合のリスク**: C++ の利用者がリンク エラーに遭い、テストごとに回避の記述が増えます。

### 推奨される対応策

- **恒久対応案**: `win32.h` にほかの公開ヘッダーと同じ形の `extern "C"` のガードを加え、`serviceApiTest.cc` と `fileApiTest.cc` の回避の記述を除きます。Windows/MSVC で win32 のテストと exportTest を確かめます。
