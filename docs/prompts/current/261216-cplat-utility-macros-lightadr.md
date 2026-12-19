<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-19 09:19:10 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261216-cplat-utility-macros-overview.md`、`261216-cplat-utility-macros-discussion.md` (削除あり)
下流文書: `261216-cplat-utility-macros-design.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。全体管理文書の質問一覧と照合してから更新します。
-->

# 261216 cplat 便利マクロ 簡易 ADR

## 決定事項一覧

Table: 決定事項

| 決定 ID | 題名 |
| --- | --- |
| [LADR-001](#ladr-001-範囲と標準-c-の便利マクロ) | 範囲と標準 C の便利マクロ |
| [LADR-002](#ladr-002-書式検査のマクロ) | 書式検査のマクロ |
| [LADR-003](#ladr-003-clang-での展開) | Clang での展開 |
| [LADR-004](#ladr-004-fallthrough-のマクロと-c23-の分岐) | fallthrough のマクロと C23 の分岐 |
| [LADR-005](#ladr-005-置かないマクロ) | 置かないマクロ |
| [LADR-006](#ladr-006-置き場所と名前) | 置き場所と名前 |
| [LADR-007](#ladr-007-既存の直書きの移行) | 既存の直書きの移行 |
| [LADR-008](#ladr-008-規範と機械検査) | 規範と機械検査 |
| [LADR-009](#ladr-009-mock-と検証) | mock と検証 |
| [LADR-010](#ladr-010-char-配列の容量の案件との順序) | char 配列の容量の案件との順序 |

## LADR-001 範囲と標準 C の便利マクロ

### 背景と課題

ユーザーの指示は、コンパイラや OS で書き方が変わるマクロの抽象化と、ほかの候補の検討です。標準の C で書ける便利マクロを範囲に含めるかを決める必要がありました。

### 得られた事実

- [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界) で B (標準の C で書ける便利マクロも範囲に入れる) が選ばれました。
- [Q-009](261216-cplat-utility-macros-discussion.md#q-009-標準-c-で書ける便利マクロの採否) で B (stringify と連結) と C (メンバーの大きさ) が選ばれました。
- [Q-027](261216-cplat-utility-macros-discussion.md#q-027-標準-c-の便利マクロの移行範囲) で B (struct-meta の生成器の出力も改める) が選ばれました。
- struct-meta の生成コードは、すでに `cplat_hashtable_attach()` を呼び、`libcplat` に依存しています (`app/struct-meta/docs/architecture.md`)。

### 決定

- 標準の C で書ける便利マクロも、この案件の範囲に含めます。
- `CPLAT_STRINGIFY(token)`、`CPLAT_CONCAT(left, right)`、`CPLAT_SIZEOF_MEMBER(type, member)` を置きます。
- 置き場所は `cplat/base/macro.h` です (LADR-006)。
- 既存の同じ処理は、override-sample のテスト (`TOSTRING` と `_STRINGIFY`)、porter の製品コード (3 行)、struct-meta の生成器の出力 (2 行) を、同じ変更で新しいマクロに置き換えます。testfw の `CAT` は、framework が app を参照しないため、そのままにします。

### 経緯

- 2026-12-17 19:30: [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界) で B、[Q-009](261216-cplat-utility-macros-discussion.md#q-009-標準-c-で書ける便利マクロの採否) で B と C (版 1 の回答)。
- 2026-12-17 19:43: [Q-027](261216-cplat-utility-macros-discussion.md#q-027-標準-c-の便利マクロの移行範囲) で B (版 2 の回答)。

## LADR-002 書式検査のマクロ

### 背景と課題

cplat の公開ヘッダーは、書式の検査の属性を `#if defined(COMPILER_GCC)` で囲んで直接書いており、付け漏れの関数もあります。

### 得られた事実

- [Q-002](261216-cplat-utility-macros-discussion.md#q-002-書式検査マクロの採否) で A、[Q-003](261216-cplat-utility-macros-discussion.md#q-003-sal-の書式注釈の採否) で B、[Q-005](261216-cplat-utility-macros-discussion.md#q-005-書式の属性の付け漏れの扱い) で A、[Q-018](261216-cplat-utility-macros-discussion.md#q-018-属性の追加で増える警告の扱い) で A が選ばれました。
- WBS 4.7 で、MSVC の `/analyze` が、宣言だけに注釈があり定義にない関数に C28251 (宣言と定義で注釈が一致しない) を出しました。CI の実行 50258618840 の docs のジョブで、宣言だけに注釈がある関数に phantom-shadows-internal の警告が出ました。[Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか) で A が選ばれました。
- WBS 4.8 の後も、宣言の末尾の属性を Doxygen が引数の並びとして読み、phantom-shadows-internal が残りました。[Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法) で A が選ばれました。

### 決定

- `CPLAT_PRINTF_FORMAT(fmt_index, first_arg)` と `CPLAT_SCANF_FORMAT(fmt_index, first_arg)` を置きます。
- SAL の注釈を包む `CPLAT_PRINTF_FORMAT_STRING` と `CPLAT_SCANF_FORMAT_STRING` を置き、21 か所と付け漏れの関数の書式の引数に付けます。
- 付け漏れの 8 関数すべてに属性を付けます (Q-005 の 6 関数と、測定で見つかった `cplat_tracer_vwritef_at`、`cplat_internal_vformat_path`)。
- 属性の追加で増える警告は、同じ案件ですべて解消します。件数が多い場合は、最終仕様の承認の前に件数と内訳を示します。
- 書式の引数の注釈 (`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`、testfw の `TESTFW_PRINTF_FORMAT_STRING`) は、宣言と定義の両方に付けます。mock と stub の定義も対象にし、規範に記載します。
- Doxygen が属性を空として読むように、cplat に設定の断片 `app/cplat/prod/Doxyfile.cplat-attributes` を置きます。cplat の属性を使う app (cplat、porter、struct-meta、override-sample) の `Doxyfile.part.public` と `Doxyfile.part.internal` が、`@INCLUDE` で取り込みます。

### 経緯

- 2026-12-17 19:30: [Q-002](261216-cplat-utility-macros-discussion.md#q-002-書式検査マクロの採否) で A、[Q-003](261216-cplat-utility-macros-discussion.md#q-003-sal-の書式注釈の採否) で B、[Q-005](261216-cplat-utility-macros-discussion.md#q-005-書式の属性の付け漏れの扱い) で A、[Q-018](261216-cplat-utility-macros-discussion.md#q-018-属性の追加で増える警告の扱い) で A (版 1 の回答)。
- 2026-12-17 21:25: 警告の測定で、6 関数のほかに属性のない 2 関数 (`cplat_tracer_vwritef_at`、`cplat_internal_vformat_path`) が見つかりました。[Q-029](261216-cplat-utility-macros-discussion.md#q-029-測定で見つかった属性のない-2-関数) で A が選ばれ、対象を 8 関数にしました。8 関数で新しく出る警告は 0 件でした。
- 2026-12-19 06:09: WBS 4.7 の MSVC の `/analyze` の C28251 と、CI の Doxygen の phantom-shadows-internal を受けて、[Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか) で A (定義にも同じ注釈を付ける。mock の定義も対象、規範に記載) が選ばれました。補足はありません。
- 2026-12-19 09:17: phantom-shadows-internal が残ったため、[Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法) で A (cplat に設定の断片を置き、cplat の属性を使う app が `@INCLUDE` で取り込む) が選ばれました。補足はありません。

## LADR-003 Clang での展開

### 背景と課題

`compiler.h` は Clang を `COMPILER_UNKNOWN` に分類していますが、`CPLAT_COUNTOF` は GCC と Clang の両方で分岐しています。

### 得られた事実

- [Q-004](261216-cplat-utility-macros-discussion.md#q-004-clang-での属性の有効化) で A が選ばれました。

### 決定

- 新設の属性のマクロは、GCC と Clang の両方で属性に展開します。

### 経緯

- 2026-12-17 19:30: [Q-004](261216-cplat-utility-macros-discussion.md#q-004-clang-での属性の有効化) で A (版 1 の回答)。

## LADR-004 fallthrough のマクロと C23 の分岐

### 背景と課題

porter は意図した fallthrough をコメントで示しています。C23 には標準の属性の構文があります。

### 得られた事実

- [Q-006](261216-cplat-utility-macros-discussion.md#q-006-fallthrough-マクロの採否) で A、[Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐) で B が選ばれました。

### 決定

- `CPLAT_FALLTHROUGH` を置き、porter の 2 か所のコメントを置き換えます。
- 新設のマクロのうち C23 に標準の属性があるもの (`CPLAT_FALLTHROUGH` → `[[fallthrough]]`) に、`__STDC_VERSION__ >= 202311L` の分岐を持たせます。改名するだけの既存のマクロには分岐を加えません。

### 経緯

- 2026-12-17 19:30: [Q-006](261216-cplat-utility-macros-discussion.md#q-006-fallthrough-マクロの採否) で A、[Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐) で B (版 1 の回答)。

## LADR-005 置かないマクロ

### 背景と課題

候補のうち、戻り値の無視の警告、整数のオーバーフロー検査、`container_of`、MIN と MAX、切り上げと整列、ビットの定数の扱いを決める必要がありました。

### 得られた事実

- [Q-007](261216-cplat-utility-macros-discussion.md#q-007-戻り値の無視の警告の採否) は選択肢のチェックがなく、補足で「`(void)` による破棄を許容し、検査しない。残課題一覧にも残さない」と回答されました。
- [Q-008](261216-cplat-utility-macros-discussion.md#q-008-整数オーバーフロー検査の扱い) で C、[Q-009](261216-cplat-utility-macros-discussion.md#q-009-標準-c-で書ける便利マクロの採否) で D から G は選ばれず、[Q-010](261216-cplat-utility-macros-discussion.md#q-010-置かない候補の再検討) で A、[Q-022](261216-cplat-utility-macros-discussion.md#q-022-置かない候補の記録先) で A が選ばれました。

### 決定

- 戻り値の無視を警告するマクロは置きません。`(void)` による破棄を許容し、検出の手段の検討を残課題一覧にも記録しません。
- 整数のオーバーフロー検査のマクロは置かず、残課題一覧にも記録しません。
- `container_of`、MIN と MAX、切り上げと整列、ビットの定数は置きません。
- 置かない判断と理由は、この簡易 ADR と最終仕様に記録し、`compiler.md` にはマクロを用意しない処理の書き方の対応表だけを載せます。

### 経緯

- 2026-12-17 19:30: [Q-007](261216-cplat-utility-macros-discussion.md#q-007-戻り値の無視の警告の採否) は補足の自由回答、[Q-008](261216-cplat-utility-macros-discussion.md#q-008-整数オーバーフロー検査の扱い) で C、[Q-010](261216-cplat-utility-macros-discussion.md#q-010-置かない候補の再検討) で A、[Q-022](261216-cplat-utility-macros-discussion.md#q-022-置かない候補の記録先) で A (版 1 の回答)。

## LADR-006 置き場所と名前

### 背景と課題

新設のマクロの置き場所と接頭辞、既存の属性のマクロの名前を決める必要がありました。

### 得られた事実

- [Q-011](261216-cplat-utility-macros-discussion.md#q-011-新設マクロの置き場所) で B、[Q-012](261216-cplat-utility-macros-discussion.md#q-012-新設マクロの接頭辞) で A、[Q-013](261216-cplat-utility-macros-discussion.md#q-013-既存マクロの改名の範囲) で A、[Q-014](261216-cplat-utility-macros-discussion.md#q-014-旧名の互換定義) で A が選ばれました。
- [Q-023](261216-cplat-utility-macros-discussion.md#q-023-cplat_countof-の扱い) は「その他」で、補足は「2 ファイルに分ける決定をしたので、適切な場所に置いてください」でした。
- [Q-025](261216-cplat-utility-macros-discussion.md#q-025-属性以外のマクロの置き場所) で B (`cplat/base/macro.h` に置き、`compiler.h` には判定マクロだけを残す) が選ばれました。
- [Q-028](261216-cplat-utility-macros-discussion.md#q-028-compilerh-からの取り込み) で A (`compiler.h` から取り込まない) が選ばれました。

### 決定

- 属性のマクロ (新設分と既存分) は、新しいヘッダー `cplat/base/attribute.h` に置きます。
- 属性ではないマクロ (`CPLAT_COUNTOF`、`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER`) は、新しいヘッダー `cplat/base/macro.h` に置きます。`CPLAT_COUNTOF` は `compiler.h` から移します。
- `compiler.h` には判定マクロだけを残します。`compiler.h` から `attribute.h` と `macro.h` を取り込みません。マクロを使うファイルが、必要なヘッダーを直接取り込みます。既存の利用箇所の取り込みも、同じ変更で改めます。
- 新設のマクロに `CPLAT_` を付け、cplat の規範の「新設する同種のマクロ」の文言を改めます。
- `FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL` を `CPLAT_` 付きに改名します。判定マクロ (`COMPILER_*`、`PLATFORM_*`、`ARCH_NAME`) は維持します。
- 旧名の互換定義は残さず、リポジトリの中の利用箇所を同じ変更ですべて改めます。
- `CPLAT_COUNTOF` の名前は変えません。

### 経緯

- 2026-12-17 19:30: [Q-011](261216-cplat-utility-macros-discussion.md#q-011-新設マクロの置き場所) で B、[Q-012](261216-cplat-utility-macros-discussion.md#q-012-新設マクロの接頭辞) で A、[Q-013](261216-cplat-utility-macros-discussion.md#q-013-既存マクロの改名の範囲) で A、[Q-014](261216-cplat-utility-macros-discussion.md#q-014-旧名の互換定義) で A、[Q-023](261216-cplat-utility-macros-discussion.md#q-023-cplat_countof-の扱い) で C (版 1 の回答)。
- 2026-12-17 19:43: [Q-025](261216-cplat-utility-macros-discussion.md#q-025-属性以外のマクロの置き場所) で B (版 2 の回答)。
- 2026-12-17 19:46: [Q-028](261216-cplat-utility-macros-discussion.md#q-028-compilerh-からの取り込み) で A (版 3 の回答)。

## LADR-007 既存の直書きの移行

### 背景と課題

処理系の属性の直書きが、cplat、cplat のテスト、porter、testfw にあります。

### 得られた事実

- [Q-015](261216-cplat-utility-macros-discussion.md#q-015-既存の直書きの移行範囲) で C (A に加えて、testfw の `format_attr.h` のマクロの名前も改める) が選ばれました。
- [Q-026](261216-cplat-utility-macros-discussion.md#q-026-testfw-の書式のマクロの新しい名前) で A (`TESTFW_` を付け、cplat と同じ語にする) が選ばれました。

### 決定

- cplat と、cplat に依存するすべての app (porter を含む) の処理系の属性の直書きを、同じ変更で置き換えます。
- testfw の `format_attr.h` のマクロを、`TESTFW_PRINTF_FORMAT`、`TESTFW_SCANF_FORMAT`、`TESTFW_PRINTF_FORMAT_STRING`、`TESTFW_SCANF_FORMAT_STRING` に改めます。予約識別子のインクルード ガード `_FORMAT_ATTR_H` もあわせて改めます。

### 経緯

- 2026-12-17 19:30: [Q-015](261216-cplat-utility-macros-discussion.md#q-015-既存の直書きの移行範囲) で C (版 1 の回答)。
- 2026-12-17 19:43: [Q-026](261216-cplat-utility-macros-discussion.md#q-026-testfw-の書式のマクロの新しい名前) で A (版 2 の回答)。

## LADR-008 規範と機械検査

### 背景と課題

新設のマクロの使用を義務づけるかと、その検査の方法を決める必要がありました。

### 得られた事実

- [Q-016](261216-cplat-utility-macros-discussion.md#q-016-規範での使用の義務づけ) で A、[Q-017](261216-cplat-utility-macros-discussion.md#q-017-機械検査の方法) で A が選ばれました。

### 決定

- cplat の規範で、cplat と cplat に依存する app に新設のマクロの使用を義務づけます。共通の規範には、cplat の規範への参照だけを加えます。
- 規範の「検証」に grep のコマンドを載せます。専用のスクリプトは作りません。

### 経緯

- 2026-12-17 19:30: [Q-016](261216-cplat-utility-macros-discussion.md#q-016-規範での使用の義務づけ) で A、[Q-017](261216-cplat-utility-macros-discussion.md#q-017-機械検査の方法) で A (版 1 の回答)。

## LADR-009 mock と検証

### 背景と課題

属性を付けた宣言と mock の再宣言の関係と、MSVC を含む検証の方法を決める必要がありました。

### 得られた事実

- [Q-019](261216-cplat-utility-macros-discussion.md#q-019-mock-の宣言への属性の付与) で A、[Q-020](261216-cplat-utility-macros-discussion.md#q-020-検証方法) で A が選ばれました。

### 決定

- mock の宣言には属性を付けません。属性を新しく付けた関数について、`mock_cplat` とエクスポート テストがコンパイルできることを確かめます。
- 処理系ごとの展開は、使い捨ての確認用のソースで 1 回確かめ、結果を記録します。

### 経緯

- 2026-12-17 19:30: [Q-019](261216-cplat-utility-macros-discussion.md#q-019-mock-の宣言への属性の付与) で A、[Q-020](261216-cplat-utility-macros-discussion.md#q-020-検証方法) で A (版 1 の回答)。

## LADR-010 char 配列の容量の案件との順序

### 背景と課題

char 配列の容量の案件が、`CPLAT_COUNTOF` の追加と公開の定数の改名を進めていました。

### 得られた事実

- [Q-021](261216-cplat-utility-macros-discussion.md#q-021-char-配列の容量の案件との順序) で A が選ばれました。
- char 配列の容量の案件の公開の定数の改名は、2026-12-17 にコミット済みです (同案件の WBS 4.6 から 4.11)。
- `CPLAT_COUNTOF` の MSVC の C++ での確認は、2026-12-17 にユーザーが承認した char 配列の容量の案件の WBS 4.14 で行います。

### 決定

- 検討と最終仕様の作成は並行して進め、実装は char 配列の容量の案件の改名のコミットの後に始めます。
- `CPLAT_COUNTOF` の未了の確認は、char 配列の容量の案件で完了させます。

### 経緯

- 2026-12-17 19:30: [Q-021](261216-cplat-utility-macros-discussion.md#q-021-char-配列の容量の案件との順序) で A、[Q-023](261216-cplat-utility-macros-discussion.md#q-023-cplat_countof-の扱い) の Assessment (版 1 の回答)。
