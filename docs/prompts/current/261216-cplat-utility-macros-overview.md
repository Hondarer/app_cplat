<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
下流文書: `261216-cplat-utility-macros-discussion.md`、`261216-cplat-utility-macros-lightadr.md`、`261216-cplat-utility-macros-design.md`、`261216-cplat-utility-macros-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261216 cplat 便利マクロ 全体管理

## 案件の識別

検討 ID: 261216-cplat-utility-macros

検討用 Markdown の版: 9

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (候補の洗い出し、処理系ごとの書き方、cplat と porter とルートの app と framework の使用件数、GCC 8.5 での試しのコンパイル。Fable に委譲。結果は「[候補の調査結果](#候補の調査結果)」)
    - ✅ 1.2. 課題・論点の抽出と確認項目 (版 1 の質問 [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界) から [Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐)) の作成 (Fable に委譲)
    - ✅ 1.3. ユーザー回答の受付と記録 (版 1。Q-001 から Q-024)
    - ✅ 1.4. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し (版 2 で Q-025 から Q-027 を追加)
    - ✅ 1.5. ユーザー回答の受付と記録 (版 2。Q-025 から Q-027)
    - ✅ 1.6. 回答検証、簡易 ADR 反映、WBS 見直し (版 3 で Q-028 を追加)
    - ✅ 1.7. ユーザー回答の受付と記録 (版 3。Q-028)
    - ✅ 1.8. 回答検証、簡易 ADR 反映、WBS 見直し (版 4。全質問の解決)
    - ✅ 1.9. ユーザー回答の受付と記録 (版 5。WBS 3.1 の測定で見つかった [Q-029](261216-cplat-utility-macros-discussion.md#q-029-測定で見つかった属性のない-2-関数))
    - ✅ 1.10. 回答検証、簡易 ADR 反映、最終仕様の対象の関数の見直し (A。2 関数を加えて測り直し、新しい警告は 0 件。LADR-002 と最終仕様を 8 関数に更新)
    - ✅ 1.11. ユーザー回答の受付と記録 (版 7。WBS 4.7 と CI で見つかった [Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか)) (A。定義にも注釈を付け、mock と stub の定義も対象。LADR-002 を更新)
    - ✅ 1.12. ユーザー回答の受付と記録 (版 8。4.8 で phantom-shadows-internal が残ったため追加した [Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法)) (A。cplat に Doxygen の設定の断片を置き、cplat の属性を使う app が `@INCLUDE` で取り込む。LADR-002 を更新)
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
    - ✅ 2.3. Q-029 の解決後の残懸念の再確認と合意版 (版 6) の記録
    - ✅ 2.4. Q-030 の解決後の残懸念の再確認と合意版 (版 7) の記録
    - ✅ 2.5. Q-031 の解決後の残懸念の再確認と合意版 (版 9) の記録
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 属性を付けた場合に新しく出る警告の件数の測定 (一時ディレクトリへ複製したソースで測る。[Q-005](261216-cplat-utility-macros-discussion.md#q-005-書式の属性の付け漏れの扱い) と [Q-018](261216-cplat-utility-macros-discussion.md#q-018-属性の追加で増える警告の扱い) の回答による) (kiro-cli に委譲。`--trust-all-tools` で起動)。6 関数の新しい警告は 0 件。最終仕様の「新しく出る警告」に記載
    - ✅ 3.2. 最終仕様 (`261216-cplat-utility-macros-design.md`) の作成
    - ✅ 3.3. 受入条件と整合性の確認
    - ✅ 3.4. 最終仕様の承認の受付 (第 2 ゲート)
    - ✅ 3.5. Q-030 による最終仕様の改訂 (定義への注釈、Doxygen の記述、受入条件 A-9、WBS 4.8)
    - ✅ 3.6. 改訂した最終仕様の承認の受付 (第 2 ゲート)
    - ✅ 3.7. Q-031 による最終仕様の改訂 (Doxygen の設定の断片 `Doxyfile.cplat-attributes` と 4 つの app の取り込み、WBS 4.8、知見の反映先)
    - ✅ 3.8. 再改訂した最終仕様の承認の受付 (第 2 ゲート)
- ✅ 4. 承認された最終仕様に従った作業の実施 (char 配列の容量の案件の全体の検証の完了後に着手)
    - ✅ 4.1. `attribute.h` と `macro.h` の新設、`compiler.h` からの移動と改名 (`app/cplat/prod/include/cplat/base/`) (kiro-cli に委譲。`--trust-all-tools` で起動)
    - ✅ 4.2. cplat の公開ヘッダーの直書きの置き換え、付け漏れの関数への属性の付与、改名と移動の利用箇所の移行 (cplat) (kiro-cli に委譲。`--trust-all-tools` で起動)
    - ✅ 4.3. cplat に依存する app の移行と、新しく出た警告の解消 (porter、override-sample、struct-meta の生成器を含む、string-catalog-sample ほか) (kiro-cli に委譲。`--trust-all-tools` で起動)
    - ✅ 4.4. testfw の書式のマクロの改名 (framework/testfw) (kiro-cli に委譲。`--trust-all-tools` で起動)
    - ✅ 4.5. 規範と文書の更新 (cplat の規範と文書、共通の規範) (kiro-cli に委譲。`--trust-all-tools` で起動)
    - ✅ 4.6. 局所テストと、使い捨ての確認用のソースでの展開の確認 (WSL)
    - ✅ 4.7. Windows での確認 (Windows 側のセッション。7 か所の `make` と `make test`、MSVC の C と C++ での展開の確認)
    - ✅ 4.8. 書式の注釈の定義への付与と、Doxygen の記述の修正 (Doxygen の警告と MSVC の `/analyze` の C28251 の解消)。変更した app の `make` と `make test` (WSL と Windows) (kiro-cli に委譲。`--trust-all-tools` で起動)。定義への注釈、引数の説明の欠落と節のラベルの重複の解消は完了 (cplat ba55cbf4、testfw 2ded50d、porter 25ca0f8)。Doxygen の設定の断片 `Doxyfile.cplat-attributes` を新設し、4 つの app の `Doxyfile.part.*` で取り込みました。WSL の `make doxy` で 4 つの app の `.warn` は 0 件です。CI の 4 回目 (50424836787) で `docs-warns` がないことを確かめました
    - ✅ 4.9. 受入条件との照合と、簡易 ADR の最終確認 (A-1 から A-9 に適合。A-3 の検証のコマンドを C と C++ のソースに限るよう規範を修正)
    - ✅ 4.10. 残課題一覧の整理 (BL-001。整理済み)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: 未確定 (候補: `app/cplat/prod/include/cplat/base/compiler.h`、`app/cplat/prod/include/cplat/base/compiler.md`、書式の属性を直接書いている cplat の公開ヘッダー 7 ファイル、`app/cplat/prod/include/cplat/trace/tracer.h`、`app/cplat/docs/api-cheatsheet.md`、`app/cplat/docs/coding-guideline.md`、`app/general/docs/coding-guideline.md`、`app/cplat/test/src/libcplatTest/base/compilerTest/compilerTest.cc`、porter と override-sample と struct-meta の該当ファイル)

今回の対象範囲: 未確定 (ご指示は「コンパイラや OS で書き方が変わるマクロの抽象化」。境界は [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界)、候補ごとの採否は Q-002 から Q-010 で確認します)

書き込み可能な検討文書: この文書、検討用 Markdown (`discussion.md`)、簡易 ADR (`lightadr.md`)、残課題一覧 (`backlog.md`、必要時)

参照資料と版:

- ユーザーの指示 (2026-12-16 17:50 JST)。配列の要素数を求めるマクロ `ARRAY_SIZE` の例を示し、「こういった便利マクロを cplat に置くとすると、どこがいいか。また、他に候補はあるか」と質問のうえ、「上記の抽象化について案件ファイルを作成して。懸念や確認事項もすべて含み、候補を Fable に考えさせてください」と指示。
- app/cplat の確定版 (HEAD)。作業ツリーには、別のエージェントによる公開の定数の改名の未コミットの変更があるため、件数は `git grep <pattern> HEAD` で数えました。
- app/porter、ルートのリポジトリ、framework/testfw、framework/makefw の確定版 (HEAD)。
- `app/general/docs/coding-guideline.md` (前提とする言語標準、マクロ、予約識別子の回避、整数演算の安全性、エラー処理と戻り値規約、制御構造の制限、restrict と inline の節)。
- `app/cplat/docs/coding-guideline.md` (汎用ヘルパー マクロの名前、整数演算の安全性)、`app/cplat/prod/include/cplat/base/compiler.md`、`app/cplat/docs/api-cheatsheet.md`。
- `app/general/docs/prompts/current/261215-char-array-size-design.md` (CPLAT_COUNTOF の仕様。実施中の案件)。
- `framework/makefw/makefiles/_flags.mk` と `app/makepart.mk` (言語標準と警告の指定)。
- GCC 8.5.0 (この環境のコンパイラ) と、その文書 (<https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/>)。
- Microsoft の文書 (<https://learn.microsoft.com/en-us/cpp/>)。MSVC はこの環境で実行できないため、記憶している文書の内容に基づく記載で、URL の内容をこの作業では再確認していません。

### 前提となる事実

- 言語標準は C17 と C++17 です。C23 でだけ使える機能は、規範で使用しないと定めています。
- Linux のコンパイラは GCC 8.5.0 です。`STRICT` の既定は `ON` で、`-Wpedantic` が付きます。app の警告の指定は `-Wall -Wextra -Wformat=2 -Wshadow -Wundef -Wpointer-arith -Wcast-qual -Wcast-align -Wswitch-enum -Wswitch-default -Wpacked -Wpadded -Wunknown-pragmas -Wconversion -Wsign-conversion` です。
- Windows の警告の指定は `/W4` です。`/analyze` の指定はありません。`-Werror` と `/WX` は設定せず、警告は `.warn` ファイルと CI の成果物で確かめます。
- `compiler.h` は Clang をサポート対象外とし、`COMPILER_UNKNOWN` に分類します。この環境に Clang はありません。
- cplat の規範は、処理環境を表す既存のマクロ (`PLATFORM_*`、`COMPILER_*`、`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL`) の現行名を維持すると定めています。`CPLAT_COUNTOF` は `CPLAT_` を付けています。
- framework は app を参照しません。testfw は cplat のマクロを使えません。

### 候補の調査結果

件数は、確定版 (HEAD) の C と C++ のソースとヘッダーに対する `git grep -E` の行数です。「cplat」は製品コード (`prod`) とテスト (`test`) の順、「app」は porter を除くルートの app です。正規表現による概数で、コメントの中の一致を含みます。

Table: コンパイラや OS で書き方が変わる候補

| ID | 候補 | GCC (Clang も同じ構文) | MSVC | C23 と C++ の標準 | 使用件数 | 結論 | 関連 Q |
| --- | --- | --- | --- | --- | --- | --- | --- |
| C-01 | 書式の検査 | `__attribute__((format(printf, m, n)))` | 属性はない。SAL の `_Printf_format_string_` を `/analyze` で検査 | なし | cplat の公開ヘッダーに直書き 21 (printf 19、scanf 2)。testfw に `PRINTF_ATTR` など 17 行。属性のない関数が 6 | 推奨する | Q-002 から Q-005 |
| C-02 | 戻り値の無視の警告 | `__attribute__((warn_unused_result))`。`(void)` で抑止できない | `_Check_return_` (`/analyze`)。C++17 は `[[nodiscard]]` | C23 と C++17 の `[[nodiscard]]` | 直書き 0。`(void)cplat_xxx(...)` が cplat 388 と 644、porter 242、app 264 | 条件付き (この案件では見送りを推奨) | Q-007 |
| C-03 | fallthrough | `__attribute__((fallthrough))`、または認識されるコメント | C に印はない。C++17 は `[[fallthrough]]` | C23 と C++17 の `[[fallthrough]]` | 属性 0。コメントが porter に 2 | 推奨する (効果は小) | Q-006 |
| C-04 | 未使用の引数と変数 | `__attribute__((unused))`、`(void)name;` | `UNREFERENCED_PARAMETER`、`(void)name;` (C4100 を抑止) | C23 と C++17 の `[[maybe_unused]]` | 属性 0。`(void)name;` が cplat 151 と 154、porter 53、app 53、testfw 1685 | 置かない | Q-010 |
| C-05 | 廃止の印 | `__attribute__((deprecated("...")))` | `__declspec(deprecated("..."))` | C23 と C++14 の `[[deprecated]]` | 0 | 置かない | Q-010 |
| C-06 | 戻らない関数 | `__attribute__((noreturn))` | `__declspec(noreturn)` | C11 の `_Noreturn` (C++ で使えない)、C23 と C++11 の `[[noreturn]]` | `NO_RETURN` が既存。使用 1 (`abort.h`)。テストに `[[noreturn]]` が 1 | 既存のまま (改名だけを確認) | Q-013 |
| C-07 | `likely` と `unlikely` | `__builtin_expect` | C に同等の機能はない | C++20 の `[[likely]]` | 0 | 置かない | Q-010 |
| C-08 | `restrict` | `restrict` (C)、`__restrict` (C++) | `restrict` (C11 以降の指定)、`__restrict` | C99 の `restrict`。C++ にはない | 0 | 置かない | Q-010 |
| C-09 | `packed` | `__attribute__((packed))` | `#pragma pack` | なし | 0 | 置かない | Q-010 |
| C-10 | `alignof` と `alignas` | `_Alignof`、`__alignof__` | `_Alignof` (C11 以降の指定)、`__alignof` | C11 の `_Alignof` と `<stdalign.h>`、C++11 の `alignof` | `_Alignof` と `alignof` が cplat 20 と 34、app 10。`<stdalign.h>` は 0 | 置かない | Q-010 |
| C-11 | `static_assert` | `_Static_assert`、`<assert.h>` の `static_assert` | 同じ (C11 以降の指定) | C11 と C++11 | `static_assert` が cplat 225 と 118、porter 179、app 38 | 置かない (規範で統一済み) | Q-010 |
| C-12 | 関数名 | `__func__`、`__FUNCTION__`、`__PRETTY_FUNCTION__` | `__func__`、`__FUNCTION__`、`__FUNCSIG__` | C99 と C++11 の `__func__` | `__func__` が cplat 2 と 565、porter 7、app 5、testfw 450。ほかは 0 | 置かない | Q-010 |
| C-13 | デバッグ ブレーク | `__builtin_trap`、`raise(SIGTRAP)` | `__debugbreak` | なし | 0 | 置かない | Q-010 |
| C-14 | 到達しない箇所 | `__builtin_unreachable` | `__assume(0)` | C23 の `unreachable`、C++23 の `std::unreachable` | 0 | 置かない | Q-010 |
| C-15 | ビット演算の組み込み | `__builtin_popcount`、`__builtin_clz` など | `__popcnt`、`_BitScanForward` など | C23 の `<stdbit.h>`、C++20 の `<bit>` | 0 | 置かない | Q-010 |
| C-16 | 整数のオーバーフローの検査 | `__builtin_add_overflow` など | `<intsafe.h>` の `SizeTAdd` など | C23 の `<stdckdint.h>` | 組み込み 0 (規範で禁止)。手書きの事前検査の候補が cplat 11 と 18、porter 26、app 15 | 条件付き (関数として別の案件を推奨) | Q-008 |
| C-17 | バイト オーダーの変換 | `__builtin_bswap32`、`htonl` など | `_byteswap_ulong`、`htonl` など | C23 の `<stdbit.h>` のエンディアンの判定だけ | cplat の `cplat_hton16` などが既存。関連の行が cplat 24 と 115、porter 222 | 置かない (既存の関数で足りる) | Q-010 |
| C-18 | ゼロ クリア | `memset`、`explicit_bzero` | `memset`、`SecureZeroMemory` | C23 の `memset_explicit` | `memset(..., 0, ...)` が cplat 146 と 75、porter 144、app 29 | 置かない (規範と `memory_lock.h` で足りる) | Q-010 |
| C-19 | 配列の要素数 | なし (カーネルの `ARRAY_SIZE` はユーザー空間にない) | `_countof`、`ARRAYSIZE` | C2y の `_Countof`、C++17 の `std::size` | `CPLAT_COUNTOF` が既存 (cplat 11 と 14)。割り算の直書きが cplat 42 と 175、porter 32、app 22 (char 配列の容量の案件が移行中) | 対象外 (追加済み) | Q-023 |
| C-20 | 型の幅の検査 | `static_assert(sizeof(型) == 値, ...)` | 同じ | 同じ | `sizeof` と数値の比較が cplat 51 と 22、porter 18、app 14 | 置かない | Q-010 |
| C-21 | 警告の抑止 | `#pragma GCC diagnostic`、`_Pragma` | `#pragma warning`、`__pragma` | なし | cplat 16 と 6 (うち C4206 の抑止が 13)、porter 4、app 6、testfw 28 | 置かない | Q-010 |
| C-22 | シンボルの可視性 | `__attribute__((visibility("default")))` | `__declspec(dllexport)` | なし | `CPLAT_EXPORT` と `dll_exports.h` が既存 | 対象外 (既存) | なし |
| C-23 | ライブラリの読み込み時の処理 | `__attribute__((constructor))` | `DllMain` | なし | `shared_lib_lifecycle.h` が既存 | 対象外 (既存) | なし |
| C-24 | インラインの強制と抑止、スレッド ローカル | `always_inline`、`noinline`、`_Thread_local` | `__forceinline`、`__declspec(noinline)`、`__declspec(thread)` | C11 の `_Thread_local`、C++11 の `thread_local` | `FORCE_INLINE` の使用 0、`NO_INLINE` 3、`THREAD_LOCAL` 2 | 既存のまま (改名だけを確認) | Q-013 |

Table: 標準の C で書ける便利マクロの候補

| ID | 候補 | 書き方 | 使用件数 | 懸念 | 結論 | 関連 Q |
| --- | --- | --- | --- | --- | --- | --- |
| C-25 | stringify と連結 | `#` と `##` の 2 段のマクロ | 定義は override-sample のテストの 1 ファイル。cplat に非公開の `CPLAT_DLL_PP_CAT`、testfw に `CAT` | 使用が少ない。MSVC は `/Zc:preprocessor` を指定済みで、展開の差は出にくい | 置かない (Q-001 が B の場合は候補) | Q-009 |
| C-26 | `container_of` | `(type *)((char *)(pointer) - offsetof(type, member))` | Windows 専用のファイルが SDK の `CONTAINING_RECORD` を 2 か所で使用 | 型の検査がない。`-Wcast-qual` と `-Wcast-align` への配慮が要る | 置かない | Q-009 |
| C-27 | メンバーの大きさ | `sizeof(((type *)0)->member)` | porter 3、struct-meta の生成器の出力 2 | 生成器の出力は cplat に依存しない契約に関わる | 置かない (Q-001 が B の場合は候補) | Q-009 |
| C-28 | MIN と MAX | 三項演算子のマクロ、または GCC の文の式 | マクロの定義 0。C++ は `std::min` と `std::max` | 引数の 2 回の評価、三項演算子の禁止、型の混在の警告、文の式は `-Wpedantic` の警告で MSVC では使えない | 置かない | Q-009 |
| C-29 | 切り上げと整列 | `((value + (alignment - 1)) & ~(alignment - 1))` | cplat の hashtable に検査付きの関数 | 加算のオーバーフローの検査が要る | 置かない | Q-009 |
| C-30 | ビットの定数 | `(1U << index)` | porter に定義 1。シフトの定数が cplat 11、porter 34 | 幅と符号の指定が要る | 置かない | Q-009 |

### 試しのコンパイルの結果

一時ディレクトリの使い捨てのソースを、GCC 8.5.0 で `-std=c17` と `-std=c++17` (どちらも `-Wpedantic -Wall -Wextra`) でコンパイルした結果です。MSVC では確かめていません。

| 確かめたこと | C17 | C++17 |
| --- | --- | --- |
| マクロ経由の `format(printf, ...)` が、書式と引数の不一致を警告する | 警告する (`-Wformat=`) | 警告する |
| 関数ポインターの typedef に `format` の属性を付けられる | 通る | 通る |
| `__attribute__((fallthrough));` が注釈のない fallthrough の警告を抑止する | 抑止する。`-Wpedantic` の警告なし | 同じ |
| `/* fall through */` のコメントが警告を抑止する | 抑止する | 抑止する |
| 注釈のない fallthrough が警告になる | 警告する (`-Wimplicit-fallthrough=`) | 警告する |
| `__attribute__((fallthrough));` を `switch` の外に書く | コンパイル エラー | 未確認 |
| `warn_unused_result` を付けた関数の呼び出しに `(void)` を付ける | 警告が残る (`-Wunused-result`) | 警告が残る |
| `[[nodiscard]]` を付けた関数の呼び出しに `(void)` を付ける | `[[nodiscard]]` がコンパイル エラー | 警告なし |
| `[[noreturn]]` と `[[fallthrough]]` | コンパイル エラー | 通る |
| `_Noreturn` と `_Alignof` | 通る | コンパイル エラー |
| 属性のある宣言の後に、属性のない再宣言と定義を書く (mock と同じ形) | 通る。属性は引き継がれる | 未確認 |
| `__attribute__((unused))`、`__attribute__((deprecated("...")))`、`__builtin_unreachable`、`__builtin_expect`、`__builtin_trap` | 通る | 通る |
| `<assert.h>` の `static_assert` と `<stdalign.h>` の `alignof` | 通る | 通る |
| GCC の文の式で書いた MIN に `int` と `unsigned` を渡す (app の警告の指定) | `-Wpedantic`、`-Wsign-compare`、`-Wsign-conversion` の警告 | 未確認 |

### 確かめられなかった点

- MSVC での動作のすべて (空に展開したマクロを宣言の末尾に置いた場合のコンパイル、`[[fallthrough]]` と `[[nodiscard]]` の C++17 での動作、SAL の注釈の検査、C での C23 の属性への対応)。
- Clang での動作。
- 属性のない 6 関数に属性を付けた場合に、新しく出る警告の件数 (ビルドを伴うため、作業 WBS の 3.1 で測ります)。
- `(void)cplat_xxx(...)` の件数は行単位の正規表現によるもので、複数行にまたがる呼び出しを含みません。

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 目的はユーザーの指示 (コンパイラや OS で書き方が変わるマクロの抽象化) で示されています。対象の境界は [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界)、利用者への義務づけは [Q-016](261216-cplat-utility-macros-discussion.md#q-016-規範での使用の義務づけ) |
| 範囲・境界 | 確認済み | 属性を付ける関数は [Q-029](261216-cplat-utility-macros-discussion.md#q-029-測定で見つかった属性のない-2-関数) で 8 関数に決めました。版 1 と版 2 の回答で範囲と移行の範囲を決めました ([LADR-001](261216-cplat-utility-macros-lightadr.md#ladr-001-範囲と標準-c-の便利マクロ)、[LADR-005](261216-cplat-utility-macros-lightadr.md#ladr-005-置かないマクロ)、[LADR-007](261216-cplat-utility-macros-lightadr.md#ladr-007-既存の直書きの移行))。`compiler.h` からの取り込みは Q-028 で決めました |
| 入力・根拠 | 確認済み | 件数と GCC の動作は「[候補の調査結果](#候補の調査結果)」と「[試しのコンパイルの結果](#試しのコンパイルの結果)」で確認済みです。MSVC の動作は、使い捨ての確認用のソースで実装時に 1 回確かめます (Q-020)。新しく出る警告の件数は、最終仕様の承認の前に WBS 3.1 で測ります (Q-018) |
| 整合性・依存関係 | 確認済み | Doxygen が宣言の末尾の属性を引数の並びとして読むため、cplat に設定の断片を置き、cplat の属性を使う app が `@INCLUDE` で取り込むと [Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法) で決めました。汎用層の doxyfw に cplat の名前を書きません。書式の注釈は、MSVC の `/analyze` の C28251 と Doxygen の警告を避けるため、宣言と定義の両方に付けると [Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか) で決めました。規範の文言と `CPLAT_COUNTOF` の食い違いは [Q-012](261216-cplat-utility-macros-discussion.md#q-012-新設マクロの接頭辞) と [Q-013](261216-cplat-utility-macros-discussion.md#q-013-既存マクロの改名の範囲)、[Q-014](261216-cplat-utility-macros-discussion.md#q-014-旧名の互換定義)。置き場所は [Q-011](261216-cplat-utility-macros-discussion.md#q-011-新設マクロの置き場所)。実施中の案件との順序は [Q-021](261216-cplat-utility-macros-discussion.md#q-021-char-配列の容量の案件との順序)。mock は [Q-019](261216-cplat-utility-macros-discussion.md#q-019-mock-の宣言への属性の付与) |
| 実現性・例外 | 確認済み | Clang は [Q-004](261216-cplat-utility-macros-discussion.md#q-004-clang-での属性の有効化)、C23 の分岐は [Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐)、警告の増加は [Q-018](261216-cplat-utility-macros-discussion.md#q-018-属性の追加で増える警告の扱い) |
| 受入条件・検証 | 確認済み | [Q-017](261216-cplat-utility-macros-discussion.md#q-017-機械検査の方法)、[Q-020](261216-cplat-utility-macros-discussion.md#q-020-検証方法)、[Q-022](261216-cplat-utility-macros-discussion.md#q-022-置かない候補の記録先) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界) | 案件の範囲の境界 | 解決済み | Q-009、Q-010 | [LADR-001](261216-cplat-utility-macros-lightadr.md#ladr-001-範囲と標準-c-の便利マクロ) |
| [Q-002](261216-cplat-utility-macros-discussion.md#q-002-書式検査マクロの採否) | 書式検査マクロの採否 | 解決済み | Q-003、Q-004、Q-005、Q-015 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |
| [Q-003](261216-cplat-utility-macros-discussion.md#q-003-sal-の書式注釈の採否) | SAL の書式注釈の採否 | 解決済み | Q-002 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |
| [Q-004](261216-cplat-utility-macros-discussion.md#q-004-clang-での属性の有効化) | Clang での属性の有効化 | 解決済み | Q-002、Q-006 | [LADR-003](261216-cplat-utility-macros-lightadr.md#ladr-003-clang-での展開) |
| [Q-005](261216-cplat-utility-macros-discussion.md#q-005-書式の属性の付け漏れの扱い) | 書式の属性の付け漏れの扱い | 解決済み | Q-002、Q-015、Q-018 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |
| [Q-006](261216-cplat-utility-macros-discussion.md#q-006-fallthrough-マクロの採否) | fallthrough マクロの採否 | 解決済み | Q-004、Q-016、Q-024 | [LADR-004](261216-cplat-utility-macros-lightadr.md#ladr-004-fallthrough-のマクロと-c23-の分岐) |
| [Q-007](261216-cplat-utility-macros-discussion.md#q-007-戻り値の無視の警告の採否) | 戻り値の無視の警告の採否 | 解決済み | Q-019、Q-024 | [LADR-005](261216-cplat-utility-macros-lightadr.md#ladr-005-置かないマクロ) |
| [Q-008](261216-cplat-utility-macros-discussion.md#q-008-整数オーバーフロー検査の扱い) | 整数オーバーフロー検査の扱い | 解決済み | Q-010 | [LADR-005](261216-cplat-utility-macros-lightadr.md#ladr-005-置かないマクロ) |
| [Q-009](261216-cplat-utility-macros-discussion.md#q-009-標準-c-で書ける便利マクロの採否) | 標準 C で書ける便利マクロの採否 | 解決済み | Q-001 (A の場合は回答不要) | [LADR-001](261216-cplat-utility-macros-lightadr.md#ladr-001-範囲と標準-c-の便利マクロ) |
| [Q-010](261216-cplat-utility-macros-discussion.md#q-010-置かない候補の再検討) | 置かない候補の再検討 | 解決済み | Q-001、Q-008、Q-022 | [LADR-005](261216-cplat-utility-macros-lightadr.md#ladr-005-置かないマクロ) |
| [Q-011](261216-cplat-utility-macros-discussion.md#q-011-新設マクロの置き場所) | 新設マクロの置き場所 | 解決済み | Q-012、Q-013 | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前) |
| [Q-012](261216-cplat-utility-macros-discussion.md#q-012-新設マクロの接頭辞) | 新設マクロの接頭辞 | 解決済み | Q-011、Q-013 | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前) |
| [Q-013](261216-cplat-utility-macros-discussion.md#q-013-既存マクロの改名の範囲) | 既存マクロの改名の範囲 | 解決済み | Q-012、Q-014、Q-021 | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前) |
| [Q-014](261216-cplat-utility-macros-discussion.md#q-014-旧名の互換定義) | 旧名の互換定義 | 解決済み | Q-013 (B の場合は回答不要) | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前) |
| [Q-015](261216-cplat-utility-macros-discussion.md#q-015-既存の直書きの移行範囲) | 既存の直書きの移行範囲 | 解決済み | Q-002、Q-005、Q-006、Q-016 | [LADR-007](261216-cplat-utility-macros-lightadr.md#ladr-007-既存の直書きの移行) |
| [Q-016](261216-cplat-utility-macros-discussion.md#q-016-規範での使用の義務づけ) | 規範での使用の義務づけ | 解決済み | Q-015、Q-017 | [LADR-008](261216-cplat-utility-macros-lightadr.md#ladr-008-規範と機械検査) |
| [Q-017](261216-cplat-utility-macros-discussion.md#q-017-機械検査の方法) | 機械検査の方法 | 解決済み | Q-016 | [LADR-008](261216-cplat-utility-macros-lightadr.md#ladr-008-規範と機械検査) |
| [Q-018](261216-cplat-utility-macros-discussion.md#q-018-属性の追加で増える警告の扱い) | 属性の追加で増える警告の扱い | 解決済み | Q-005、Q-020 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |
| [Q-019](261216-cplat-utility-macros-discussion.md#q-019-mock-の宣言への属性の付与) | mock の宣言への属性の付与 | 解決済み | Q-005、Q-007、Q-020 | [LADR-009](261216-cplat-utility-macros-lightadr.md#ladr-009-mock-と検証) |
| [Q-020](261216-cplat-utility-macros-discussion.md#q-020-検証方法) | 検証方法 | 解決済み | Q-018、Q-019、Q-023 | [LADR-009](261216-cplat-utility-macros-lightadr.md#ladr-009-mock-と検証) |
| [Q-021](261216-cplat-utility-macros-discussion.md#q-021-char-配列の容量の案件との順序) | char 配列の容量の案件との順序 | 解決済み | Q-013、Q-023 | [LADR-010](261216-cplat-utility-macros-lightadr.md#ladr-010-char-配列の容量の案件との順序) |
| [Q-022](261216-cplat-utility-macros-discussion.md#q-022-置かない候補の記録先) | 置かない候補の記録先 | 解決済み | Q-010 | [LADR-005](261216-cplat-utility-macros-lightadr.md#ladr-005-置かないマクロ) |
| [Q-023](261216-cplat-utility-macros-discussion.md#q-023-cplat_countof-の扱い) | CPLAT_COUNTOF の扱い | 解決済み | Q-020、Q-021 | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前)、[LADR-010](261216-cplat-utility-macros-lightadr.md#ladr-010-char-配列の容量の案件との順序) |
| [Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐) | C23 の属性構文への分岐 | 解決済み | Q-006、Q-007 | [LADR-004](261216-cplat-utility-macros-lightadr.md#ladr-004-fallthrough-のマクロと-c23-の分岐) |
| [Q-025](261216-cplat-utility-macros-discussion.md#q-025-属性以外のマクロの置き場所) | 属性以外のマクロの置き場所 | 解決済み | Q-009、Q-011、Q-023 | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前) |
| [Q-026](261216-cplat-utility-macros-discussion.md#q-026-testfw-の書式のマクロの新しい名前) | testfw の書式のマクロの新しい名前 | 解決済み | Q-003、Q-015 | [LADR-007](261216-cplat-utility-macros-lightadr.md#ladr-007-既存の直書きの移行) |
| [Q-027](261216-cplat-utility-macros-discussion.md#q-027-標準-c-の便利マクロの移行範囲) | 標準 C の便利マクロの移行範囲 | 解決済み | Q-009、Q-015、Q-016 | [LADR-001](261216-cplat-utility-macros-lightadr.md#ladr-001-範囲と標準-c-の便利マクロ) |
| [Q-028](261216-cplat-utility-macros-discussion.md#q-028-compilerh-からの取り込み) | compiler.h からの取り込み | 解決済み | Q-011、Q-014、Q-025 | [LADR-006](261216-cplat-utility-macros-lightadr.md#ladr-006-置き場所と名前) |
| [Q-029](261216-cplat-utility-macros-discussion.md#q-029-測定で見つかった属性のない-2-関数) | 測定で見つかった属性のない 2 関数 | 解決済み | Q-005、Q-018 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |
| [Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか) | 書式の注釈を関数の定義にも付けるか | 解決済み | Q-005、Q-029 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |
| [Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法) | Doxygen に書式の検査の属性を読ませる方法 | 解決済み | Q-030 | [LADR-002](261216-cplat-utility-macros-lightadr.md#ladr-002-書式検査のマクロ) |

## 対象成果物と合意版

最終仕様の設計書: `261216-cplat-utility-macros-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 9 (2026-12-19。Q-001 から Q-031 がすべて解決済み)

最終仕様の合意版 (第 2 ゲート): 2026-12-17 承認 (Q-001 から Q-029 を反映した版。8 関数への属性の付与を含む)。Q-030 を反映した改訂版は 2026-12-19 承認。Q-031 を反映した再改訂版は 2026-12-19 承認

更新予定の成果物: 未確定 (候補は「[対象と参照資料](#対象と参照資料)」の対象成果物の行)

受入条件: 未確定

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-16 17:50 | 案件の開始 | ユーザーの指示で開始。候補の洗い出しと案件文書の作成を Fable に委譲 |
| 2026-12-16 18:03 | 検討用 Markdown の版 1 の作成 | 全体管理文書と検討用 Markdown を作成。候補 30 件を調査し、質問 [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界) から [Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐) を提示 |
| 2026-12-17 19:36 | 版 1 の回答の反映と版 2 の作成 | [Q-001](261216-cplat-utility-macros-discussion.md#q-001-案件の範囲の境界) から [Q-024](261216-cplat-utility-macros-discussion.md#q-024-c23-の属性構文への分岐) の回答を反映し、Q-023 以外を解決済みにしました。簡易 ADR を作成しました (LADR-001 から LADR-010)。Q-023 の補足と Q-009、Q-015 の回答から一意に決まらない点を、Q-025 から Q-027 として追加しました (版 2) |
| 2026-12-17 19:44 | 版 2 の回答の反映と版 3 の作成 | [Q-025](261216-cplat-utility-macros-discussion.md#q-025-属性以外のマクロの置き場所) (B)、[Q-026](261216-cplat-utility-macros-discussion.md#q-026-testfw-の書式のマクロの新しい名前) (A)、[Q-027](261216-cplat-utility-macros-discussion.md#q-027-標準-c-の便利マクロの移行範囲) (B) の回答を反映し、Q-023 も解決済みにしました。Q-027 の Context の「生成物は cplat に依存しない契約」は誤りで、struct-meta の生成コードはすでに libcplat に依存していると分かりました。3 ヘッダーへの分割で生じる取り込みの扱いを [Q-028](261216-cplat-utility-macros-discussion.md#q-028-compilerh-からの取り込み) として追加しました (版 3) |
| 2026-12-17 19:46 | 版 3 の回答の反映と第 1 ゲートの通過 | [Q-028](261216-cplat-utility-macros-discussion.md#q-028-compilerh-からの取り込み) (A) の回答を反映し、全質問が解決しました (版 4)。6 観点を確認済みとし、第 1 ゲートを自動通過しました。WBS 3.1 (属性の追加で新しく出る警告の件数の測定) を kiro-cli に委譲しました (`--trust-all-tools` で起動) |
| 2026-12-17 21:17 | WBS 3.1 の完了と Q-029 の追加 | kiro-cli の測定で、6 関数の新しい警告は 0 件でした (最終仕様に記載)。6 関数のほかに属性のない 2 関数が見つかったため、[Q-029](261216-cplat-utility-macros-discussion.md#q-029-測定で見つかった属性のない-2-関数) を追加しました (版 5) |
| 2026-12-17 21:26 | 版 5 の回答の反映と第 1 ゲートの再通過、第 2 ゲートの提示 | [Q-029](261216-cplat-utility-macros-discussion.md#q-029-測定で見つかった属性のない-2-関数) (A) の回答を反映し、2 関数を加えて測り直しました (新しい警告は 0 件)。全質問が解決し (版 6)、第 1 ゲートを再通過しました。最終仕様を完成させ、承認を依頼しました |
| 2026-12-17 21:34 | 第 2 ゲートの通過 | ユーザーが対話で最終仕様を承認しました。実装は、同じ cplat を変える char 配列の容量の案件の全体の検証 (WBS 4.13、4.14) の完了の後に着手します |
| 2026-12-18 06:34 | 4.1 から 4.4 の着手 | char 配列の容量の案件の全体の検証が終わったため、実装に着手しました。cplat のヘッダーを変えると cplat の mock のライブラリを作り直すため、4.1 から 4.4 のコードの変更をまとめて kiro-cli に委譲しました (`--trust-all-tools` で起動)。cplat の全体のビルドとテストは、変更がそろってから行います |
| 2026-12-18 06:54 | 4.1 から 4.4 のコードの変更と 4.5 の着手 | kiro-cli が、`attribute.h` と `macro.h` を新設し、cplat (72 ファイル)、porter (16)、testfw (3)、override-sample、string-catalog-sample、struct-meta (11) を移しました。`make -C app/cplat/prod` と testfw の 2 つのライブラリのビルドは警告なしで成功し、使い捨てのソースで GCC の C17 と C++17 の展開を確かめました。宣言の末尾に属性のマクロを置くと、`check_c_doxygen_marker.py` が関数名を読み違えて誤った指摘を出すため、末尾の大文字の名前の属性のマクロを読み飛ばすよう直し、テストを加えました (29 件成功)。cplat の一括のヘッダー `cplat.h` に 2 つのヘッダーの取り込みを加えました。porter の `tcpServer_windows.c` の `__declspec(noreturn)` を `CPLAT_NO_RETURN` に改め、`regexCoverageTest.cc` に `compiler.h` の直接の取り込みを加えました。コミットは cplat 96701530、porter a82de75、testfw 83a6865、ルート 1a977d58 です。4.5 (規範と文書) を kiro-cli に委譲しました (`--trust-all-tools` で起動) |
| 2026-12-18 06:58 | 4.5 の完了 | kiro-cli が、cplat の規範 (使用の義務と検証の grep)、共通の規範、`compiler.md`、新設の `attribute.md` と `macro.md`、`api-cheatsheet.md`、`platform-abstraction-guideline.md` を更新しました。`compiler.md` の対応表の `container_of` の行に、最終仕様にない代わりの書き方が加わっていたため取り除きました。旧名の検索は 0 件、規範の検証の grep 2 本はコードで 0 件、`text_style_jp.py` の指摘はありません (cplat 94cb901a、ルート c659495a)。全体のビルドとテスト (WSL で約 5 時間、Windows で約 6 時間) の進め方をユーザーに確認しています |
| 2026-12-18 08:27 | 4.6 の着手 | ユーザーが、WSL の全体のビルドとテストの後に Windows で同じ確認を行う進め方 (A) を選びました。WSL で、framework/testfw、cplat、porter、string-catalog-sample、struct-meta、override-sample、process-orchestration-sample の `make` と `make test` を直列で始めました |
| 2026-12-18 15:16 | 4.6 の完了と 4.7 の依頼 | WSL で、framework/testfw (315 秒)、cplat (16897 秒)、porter (5974 秒)、string-catalog-sample (418 秒)、struct-meta (610 秒)、override-sample (159 秒)、process-orchestration-sample (107 秒) の `make` と `make test` がすべて終了コード 0 で、内容のある `.warn` はありませんでした。GCC の C17 と C++17 の展開は 4.1 から 4.4 の作業で確認済みです (A-4 の WSL の分)。WSL のページ キャッシュを捨ててから、Windows 側のセッションに 7 か所の確認と、MSVC の C と C++ の展開の確認 (同じ確認用のソースを MSVC 向けに直したもの) を依頼しました |
| 2026-12-18 21:31 | CI の docs のジョブの警告の摘出 | 別案件の CI の実行 50258618840 (ルート 5e24b288) の `docs-warns` に、この案件の変更による Doxygen の警告が出ました。cplat の `doxy_public.warn` と `doxy_internal.warn` に、書式の関数の引数の説明の欠落 (25 件) と、`attribute.h`、`macro.h`、`compiler.h` の節のラベル `usage` の重複があります。porter、struct-meta、override-sample、cplat の `doxy_internal.warn` に、`CPLAT_PRINTF_FORMAT_STRING` を付けた関数の phantom-shadows-internal があります。引数の説明の欠落は、`attribute.h` の DOXYGEN 用の `#define` の本体に書いた `/**< */` の説明が、マクロを展開する説明の欠落の検査で引数へ入るためと、小さな再現で確かめました。phantom-shadows-internal の原因は調べています。受入条件 A-5 (内容のある `.warn` が増えない) に反するため、4.8 の前に扱います |
| 2026-12-18 22:46 | 4.7 の完了と Q-030 の追加 (版 7) | Windows 側のセッションが、7 か所の `make` と `make test` (すべて終了コード 0、失敗 0) と A-4 の (a)(b)(c) を確かめました。cplat の警告 3 件は前回と同じ表示の警告で、内容のある `.warn` はありません。4.1 から 4.4 を完了にしました。A-4 の `/analyze` で、宣言だけに注釈がある定義に C28251 が出ました。CI の phantom-shadows-internal も、宣言だけに注釈がある関数で出ています。定義にも注釈を付けるかは最終仕様に定めがないため、[Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか) を追加し、Doxygen の警告の解消 (4.8) を止めました |
| 2026-12-19 06:10 | 版 7 の回答の反映、第 1 ゲートの再通過、最終仕様の改訂と第 2 ゲートの提示 | [Q-030](261216-cplat-utility-macros-discussion.md#q-030-書式の注釈を関数の定義にも付けるか) (A) の回答を反映し、LADR-002 を更新しました。6 観点を確認済みとし、第 1 ゲートを再通過しました。最終仕様に、書式の注釈を定義にも付ける規則、注釈を付ける定義の範囲、Doxygen の記述の修正、受入条件 A-9、WBS 4.8 を加え、承認を依頼しました |
| 2026-12-19 06:13 | 改訂した最終仕様の承認と 4.8 の着手 | ユーザーが対話で改訂した最終仕様を承認しました。書式の注釈の定義への付与と Doxygen の記述の修正 (4.8) を kiro-cli に委譲しました (`--trust-all-tools` で起動) |
| 2026-12-19 08:07 | 4.8 の一部の完了と Q-031 の追加 (版 8) | kiro-cli が、宣言に注釈がある 39 関数の定義 (mock と stub を含む) に注釈を付け、`attribute.h` の説明の位置と節のラベルを直し、規範と `attribute.md` に規則と検証のコマンドを加えました。testfw の `mock_stdio.h` で注釈が先頭の引数に付いていた 6 関数を書式の引数へ直し、`mock_snprintf` に注釈を足しました。`make` はすべて終了コード 0、`make doxy` で引数の説明の欠落と節のラベルの重複は消えました。phantom-shadows-internal は、宣言の末尾の `CPLAT_PRINTF_FORMAT(...)` を Doxygen が引数の並びとして読むことが原因で残りました。読ませ方の判断が要るため [Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法) を追加し、4.8 を止めました |
| 2026-12-19 08:11 | Windows の `/analyze` の確認と残課題の記録 | Windows 側のセッションが、ルート 1f96637f で、A-4 の確認用のソース (定義に注釈を付けたもの) と `stdio.c`、`mock_printf.cc` を `/analyze` でコンパイルしました。C28251 は 0 件で、書式の不一致の C6273、C6328、C6067 は前回どおり出ました。`mock_printf.cc` の前からある C6387 (トレースの null の参照) を、残課題一覧の BL-001 に記録しました |
| 2026-12-19 09:19 | 版 8 の回答の反映 (版 9)、第 1 ゲートの再通過、最終仕様の再改訂と第 2 ゲートの提示 | [Q-031](261216-cplat-utility-macros-discussion.md#q-031-doxygen-に書式の検査の属性を読ませる方法) (A) の回答を反映し、LADR-002 を更新しました。一時ディレクトリの再現で、`app/<name>/prod` を起点にした `@INCLUDE` の相対パスで断片を取り込め、宣言の末尾の属性が空として読まれることを確かめました。6 観点を確認済みとし、第 1 ゲートを再通過しました。最終仕様に、Doxygen の設定の断片と 4 つの app の取り込み、WBS 4.8 の範囲、知見の反映先を加え、承認を依頼しました |
| 2026-12-19 09:21 | 再改訂した最終仕様の承認と 4.8 の再開 | ユーザーが対話で再改訂した最終仕様を承認しました。Doxygen の設定の断片の新設と 4 つの app の取り込みに着手しました |
| 2026-12-19 09:28 | Doxygen の設定の断片の追加と `make doxy` の確認 | `app/cplat/prod/Doxyfile.cplat-attributes` を新設し、cplat、porter、struct-meta、override-sample の `Doxyfile.part.public` と `Doxyfile.part.internal` の末尾で `@INCLUDE` で取り込みました。規範と `attribute.md` に取り込みの規則を加えました。WSL の `make doxy` (cplat 224 秒、porter 87 秒、struct-meta 39 秒、override-sample 19 秒) はすべて終了コード 0 で、`doxy_*.warn` は 4 つの app とも作られませんでした (前回は phantom-shadows-internal が cplat 56 行、porter 10 行、struct-meta 12 行、override-sample 3 行) |
| 2026-12-19 11:55 | 定義への注釈の CI の結果 | 実行 50407715594 (ルート 1f96637f) は 25 ジョブすべてが成功しました。`docs-warns` は phantom-shadows-internal だけで (cplat 56 行、porter 10 行、struct-meta 12 行、override-sample 3 行)、引数の説明の欠落と節のラベルの重複は消えました。phantom-shadows-internal は 2fe72605 の設定の断片で解消する見込みで、CI の 4 回目 (ルート cb5071e5) で確かめます。注釈はほかに、サブモジュールの取得の接続の打ち切り (再試行で成功) と github-pages の 1 GB 超 (前からある) です |
| 2026-12-19 14:41 | 4.8 の完了、受入条件の照合、残課題の整理 | CI の 4 回目 (50424836787、ルート cb5071e5) は 25 ジョブすべてが成功し、`docs-warns` はありませんでした (phantom-shadows-internal の解消を確認)。受入条件を照合しました。A-2 の旧名は doxyfw の一般の例 2 か所だけで、対象外です。A-3 は、規範の検証のコマンドが属性の対応を説明する文書と検査スクリプトのテストの入力 (`app/general/bin_test`) にも一致し 0 件にならなかったため、対象を C と C++ のソースとヘッダーに限るよう `app/cplat/docs/coding-guideline.md` を直し、0 件を確かめました。A-9 の注釈の照合のコマンドは 0 件、4 つの app の `make doxy` の警告は 0 件、MSVC の `/analyze` の C28251 は 0 件です。A-1、A-4 から A-8 は 4.6 と 4.7 の結果のとおりです。簡易 ADR は実装と一致しています。残課題一覧 (BL-001) を整理済みにしました。4.9 と 4.10 の着手の記録を省いて、完了の時点でまとめて記録しました。第 3 ゲートは一括で進めている案件の完了時にまとめて提示します |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
