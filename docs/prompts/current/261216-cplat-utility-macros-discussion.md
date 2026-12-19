<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-19 09:19:10 JST
最終更新エージェント: claude code (Fable)
稼働 OS: Linux (WSL)
上流文書: `261216-cplat-utility-macros-overview.md` (削除あり)
下流文書: `261216-cplat-utility-macros-lightadr.md`、`261216-cplat-utility-macros-design.md`、`261216-cplat-utility-macros-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261216 cplat 便利マクロ 検討

## 明確化のための確認項目

### Q-001 案件の範囲の境界

**Status**

解決済み

**Question**

この案件で cplat に置くマクロは、コンパイラや OS で書き方が変わるものに限りますか?

**Context**

- **経緯と背景**: ご指示は「コンパイラや OS で書き方が変わるマクロの抽象化」です。一方、挙げていただいた候補には、標準の C だけで書けるもの (stringify、連結、`container_of`、MIN と MAX、切り上げ、ビットの定数) も含まれます。前者は cplat が吸収する差異があり、後者は差異がなく、書き方の統一だけが目的になります。境界によって、採否の基準と案件の大きさが変わります。
- **根拠資料**: [候補の調査結果](261216-cplat-utility-macros-overview.md#候補の調査結果) の C-01 から C-24 が差異のある候補、C-25 から C-30 が標準の C で書ける候補です。[コーディング規範](../../../../general/docs/coding-guideline.md) の「マクロにしてよい用途」は、「処理系・ABI の抽象」を許す一方、「仮引数を本体で複数回評価する計算」をマクロにせず関数へ移すと定めています。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): 差異があるものだけを置く。標準の C で書けるものは、規範の書き方をそのまま使う */
CPLAT_EXPORT int CPLAT_API cplat_snprintf(char *dest, size_t dest_size, const char *format, ...)
    CPLAT_PRINTF_FORMAT(3, 4); /* GCC の属性を包む */
```

```c
/* 案 B: 標準の C で書ける便利マクロも置く */
#define CPLAT_STRINGIFY(token)            CPLAT_STRINGIFY_EXPAND(token)
#define CPLAT_SIZEOF_MEMBER(type, member) (sizeof(((type *)0)->member))
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) コンパイラや OS で書き方が変わるものに限ります。標準の C で書ける便利マクロは、この案件に入れません。
- ✅ B: 標準の C で書ける便利マクロも範囲に入れます。入れるものは [Q-009](#q-009-標準-c-で書ける便利マクロの採否) で選びます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

標準の C で書ける便利マクロも範囲に含めます。採否は [Q-009](#q-009-標準-c-で書ける便利マクロの採否) の回答 (B と C) で決まります。補足はありません。反映先は LADR-001 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、次に C 標準と同じ使い勝手を優先しました。  
理由: 差異のない処理は、標準の書き方 (`offsetof`、`static_assert`、`#` と `##`) をそのまま読めるほうが、C 標準と同じ使い勝手になります。標準の C で書ける候補の使用件数は少なく (定義は stringify が 1 ファイル、メンバーの `sizeof` が 4 か所、`container_of` 相当が Windows 専用の 2 か所)、MIN と MAX は規範 (複数回の評価の禁止、三項演算子の禁止) に反します。B を選ぶ場合も、採否は候補ごとに決められます。

**Related**

関連する質問は [Q-009](#q-009-標準-c-で書ける便利マクロの採否)、[Q-010](#q-010-置かない候補の再検討) です。

### Q-002 書式検査マクロの採否

**Status**

解決済み

**Question**

printf 形式と scanf 形式の書式を検査させる属性を包むマクロを、cplat に置きますか?

**Context**

- **経緯と背景**: cplat の公開ヘッダーは、GCC の `__attribute__((format(...)))` を、`#if defined(COMPILER_GCC)` で囲んで 21 か所に直接書いています (printf が 19、scanf が 2)。1 か所につき 3 行を使い、関数の宣言が読みにくくなっています。testfw には、同じ目的の `PRINTF_ATTR` と `SCANF_ATTR` が `format_attr.h` にあり、17 行で使われています。framework は app を参照できないため、cplat からは使えません。
- **根拠資料**: [stdio.h](../../../prod/include/cplat/crt/stdio.h)、[testfw の format_attr.h](../../../../../framework/testfw/include/format_attr.h)、[GCC 8.5 の関数の属性](https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/Common-Function-Attributes.html)。MSVC には、利用者が定義した関数の書式をコンパイル時に検査する属性がありません。C4473 から C4477 の警告は、CRT の printf 系の関数だけが対象です ([C4477](https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/c4477))。
- **現状または判断対象のコード引用**:

```c
/* 現状 (stdio.h) */
    CPLAT_EXPORT int CPLAT_API cplat_snprintf(char *dest, size_t dest_size, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 4)))
#endif /* COMPILER_GCC */
        ;
```

- **各案の具体例・コード比較**:

```c
/* 案 A (推奨) の理想の形。compiler.h の定義 */
#if defined(COMPILER_GCC)
    #define CPLAT_PRINTF_FORMAT(format_index, first_argument_index) \
        __attribute__((format(printf, format_index, first_argument_index)))
    #define CPLAT_SCANF_FORMAT(format_index, first_argument_index) \
        __attribute__((format(scanf, format_index, first_argument_index)))
#else /* !COMPILER_GCC */
    #define CPLAT_PRINTF_FORMAT(format_index, first_argument_index)
    #define CPLAT_SCANF_FORMAT(format_index, first_argument_index)
#endif /* COMPILER_GCC */

/* 利用側。va_list 版は、2 つ目の引数に 0 を渡す */
CPLAT_EXPORT int CPLAT_API cplat_snprintf(char *dest, size_t dest_size, const char *format, ...)
    CPLAT_PRINTF_FORMAT(3, 4);
CPLAT_EXPORT int CPLAT_API cplat_vsnprintf(char *dest, size_t dest_size, const char *format, va_list args)
    CPLAT_PRINTF_FORMAT(3, 0);
```

```c
/* 案 B: マクロを置かず、現状の直書きを続ける */
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `CPLAT_PRINTF_FORMAT` と `CPLAT_SCANF_FORMAT` を置きます (名前と置き場所は [Q-011](#q-011-新設マクロの置き場所) と [Q-012](#q-012-新設マクロの接頭辞) で決めます)。
- ➖ B: 置きません。現状の直書きを続けます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

`CPLAT_PRINTF_FORMAT` と `CPLAT_SCANF_FORMAT` を置きます。接頭辞は [Q-012](#q-012-新設マクロの接頭辞) の A と一致し、置き場所は [Q-011](#q-011-新設マクロの置き場所) の B (`cplat/base/attribute.h`) です。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先しました。  
理由: 書式と引数の不一致は、未定義動作につながります。属性を 1 行で書けるようにすると、付け漏れ (現在 6 関数。[Q-005](#q-005-書式の属性の付け漏れの扱い)) を防ぎやすくなり、cplat を使う app も同じ書き方で自分の関数に付けられます。GCC 8.5 の C17 と C++17 で、マクロ経由の属性が不一致を警告することを確かめました ([試しのコンパイルの結果](261216-cplat-utility-macros-overview.md#試しのコンパイルの結果))。MSVC では空に展開され、検査は働きません。

**Related**

関連する質問は [Q-003](#q-003-sal-の書式注釈の採否)、[Q-004](#q-004-clang-での属性の有効化)、[Q-005](#q-005-書式の属性の付け漏れの扱い)、[Q-015](#q-015-既存の直書きの移行範囲) です。

### Q-003 SAL の書式注釈の採否

**Status**

解決済み

**Question**

MSVC の SAL の書式注釈 (`_Printf_format_string_` と `_Scanf_format_string_`) を包むマクロも置きますか?

**Context**

- **経緯と背景**: MSVC で利用者の関数の書式を検査する手段は、引数に付ける SAL の注釈です。この注釈は、コード分析 (`/analyze`) を有効にしたビルドでだけ検査されます ([SAL の注釈](https://learn.microsoft.com/en-us/cpp/code-quality/annotating-function-parameters-and-return-values))。makefw の既定の警告の指定は `/W4` で、`/analyze` を指定している箇所は makefw、`app/makepart.mk`、CI の定義にありません (grep で 0 件)。testfw の `format_attr.h` は `PRINTF_FMT` として定義していますが、同じ理由で、現在のビルドでは検査されていません。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): 属性のマクロだけを使う */
CPLAT_EXPORT int CPLAT_API cplat_fprintf(FILE *stream, const char *format, ...) CPLAT_PRINTF_FORMAT(2, 3);
```

```c
/* 案 B: 引数にも注釈のマクロを付ける (Windows では _Printf_format_string_ に、ほかでは空に展開する) */
CPLAT_EXPORT int CPLAT_API cplat_fprintf(FILE *stream, CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
    CPLAT_PRINTF_FORMAT(2, 3);
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 置きません。`/analyze` の導入を残課題一覧に記録し、導入する案件で注釈を加えます。
- ✅ B: 置きます。21 か所と付け漏れの関数の引数に注釈を付けます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

SAL の注釈を包むマクロ (`CPLAT_PRINTF_FORMAT_STRING` と `CPLAT_SCANF_FORMAT_STRING`) も置き、21 か所と付け漏れの関数の引数に付けます。現在のビルドは `/analyze` を使わないため、注釈は検査されません。この点は、推奨の理由に示した事実のままです。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、効果を確かめられることを条件にしました。  
理由: 現在のビルドでは注釈が検査されず、付けても安全性は上がりません。正しく付いたかどうかも確かめられません。宣言が長くなり、`mock_cplat` の再宣言と Doxygen の引数の表示にも影響します。`/analyze` を導入する場合は、ビルド時間と既存の指摘の件数を測る必要があり、別の案件として扱うのが適切です。MSVC での SAL の動作は、この環境では確かめていません。

**Related**

関連する質問は [Q-002](#q-002-書式検査マクロの採否) です。

### Q-004 Clang での属性の有効化

**Status**

解決済み

**Question**

新設する属性のマクロは、Clang でも属性に展開しますか?

**Context**

- **経緯と背景**: `compiler.h` は Clang をサポート対象外とし、`COMPILER_UNKNOWN` に分類します。現状の書式の属性は `#if defined(COMPILER_GCC)` で囲まれているため、Clang では検査が働きません。一方、`CPLAT_COUNTOF` は `defined(COMPILER_GCC) || defined(__clang__)` で、Clang でも型の検査を有効にしています。新設するマクロでどちらに合わせるかを決める必要があります。この環境に Clang はなく、Clang での動作は確かめていません。
- **根拠資料**: [compiler.h](../../../prod/include/cplat/base/compiler.h)、[compiler.md](../../../prod/include/cplat/base/compiler.md) の「設計の考え方」。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `CPLAT_COUNTOF` と同じく、GCC と Clang の両方で属性に展開します。
- ➖ B: 現状の書式の属性と同じく、GCC だけで属性に展開します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

GCC と Clang の両方で属性に展開します。`CPLAT_COUNTOF` の分岐と一致します。反映先は LADR-003 です。

**Recommendation**

推奨: A  
優先した基準: 安全と、既存の実装 (`CPLAT_COUNTOF`) との統一を優先しました。  
理由: Clang は GCC の `__attribute__` の構文を受け付けるため、利用者が Clang でビルドした場合にも検査が働きます。サポート対象外であることは変わらず、検証は GCC と MSVC だけで行います。Clang で確かめていないことは、最終仕様に明記します。

**Related**

関連する質問は [Q-002](#q-002-書式検査マクロの採否)、[Q-006](#q-006-fallthrough-マクロの採否) です。

### Q-005 書式の属性の付け漏れの扱い

**Status**

解決済み

**Question**

書式の属性が付いていない既存の 6 関数に、この案件で属性を付けますか?

**Context**

- **経緯と背景**: printf 形式の書式を受け取るのに属性のない関数が、次の 6 つあります。属性を付けると、呼び出し側の書式と引数の不一致が警告されます。`app/makepart.mk` は `-Wformat=2` を指定しており、文字列リテラルでない書式を渡す呼び出しにも警告 (`-Wformat-nonliteral`) が出ます。新しく出る警告の件数は、ビルドを伴うため、まだ測っていません。

| 場所 | 関数 |
| --- | --- |
| cplat の公開ヘッダー `cplat/trace/tracer.h` | `cplat_tracer_writef_at`、`cplat_tracer_write_hexf_at`、`cplat_tracer_vwrite_hexf_at` |
| porter の内部ヘッダー `porter/infra/potr_trace.h` | `potr_internal_trace_socket_failure_at` |
| override-sample の公開ヘッダー `base/base_spec.h` | `base_console_output` |
| struct-meta の内部ヘッダー `struct_meta/parse/diagnostic.h` | `struct_meta_internal_diagnose` |

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 6 関数すべてに付けます。新しく出た警告は、同じ案件で呼び出し側を直します。
- ➖ B: cplat の 3 関数だけに付けます。ほかの app の 3 関数は残課題一覧に記録します。
- ➖ C: 付けません。マクロの追加と、既存の 21 か所の置き換えだけを行います。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

付け漏れの 6 関数すべてに属性を付け、新しく出た警告は同じ案件で直します。[Q-018](#q-018-属性の追加で増える警告の扱い) の A と一致します。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、規範の追加と同じ変更で既存のコードを移行する方針に従いました。  
理由: トレースの書式は、cplat の中で呼び出しが最も多い書式の入口です。付け漏れを残すと、マクロを用意しても検査の穴が残ります。警告の件数が多い場合に備え、最終仕様の前に一時ディレクトリで件数を測り、[Q-018](#q-018-属性の追加で増える警告の扱い) の方針で扱います。porter、override-sample、struct-meta は、いずれも cplat に依存しており、cplat のマクロを使えます。

**Related**

関連する質問は [Q-002](#q-002-書式検査マクロの採否)、[Q-015](#q-015-既存の直書きの移行範囲)、[Q-018](#q-018-属性の追加で増える警告の扱い) です。

### Q-006 fallthrough マクロの採否

**Status**

解決済み

**Question**

`switch` の意図した fallthrough を示すマクロを、cplat に置きますか?

**Context**

- **経緯と背景**: GCC は `-Wextra` に含まれる `-Wimplicit-fallthrough` で、注釈のない fallthrough を警告します。現在の注釈は、porter の `/* fall through */` というコメントが 2 か所だけで、cplat とほかの app にはありません。コメントによる抑止は GCC の機能で、MSVC は解釈しません。MSVC の C には、fallthrough の警告がありません (C++ には C26819 と C5262 がありますが、既定では出ません。[C26819](https://learn.microsoft.com/en-us/cpp/code-quality/c26819)、[C5262](https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/c5262))。
- **根拠資料**: [GCC 8.5 の警告のオプション](https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/Warning-Options.html)、[GCC 8.5 の文の属性](https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/Statement-Attributes.html)。GCC 8.5 の C17 と C++17 で、`__attribute__((fallthrough));` が `-Wpedantic` の下でも警告なく通ること、C17 では `[[fallthrough]]` がコンパイル エラーになることを確かめました。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨) の理想の形 */
#if defined(COMPILER_GCC)
    #define CPLAT_FALLTHROUGH __attribute__((fallthrough))
#elif defined(__cplusplus)
    #define CPLAT_FALLTHROUGH [[fallthrough]] /* C++17 */
#else
    #define CPLAT_FALLTHROUGH ((void)0)
#endif

switch (state)
{
case SAMPLE_STATE_OPENING:
    prepare();
    CPLAT_FALLTHROUGH;
case SAMPLE_STATE_OPEN:
    run();
    break;
default:
    break;
}
```

```c
/* 案 B: マクロを置かず、コメントで示す (現状の porter) */
    prepare();
    /* fall through */
case SAMPLE_STATE_OPEN:
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `CPLAT_FALLTHROUGH` を置き、porter の 2 か所を置き換えます。
- ➖ B: 置きません。コメントで示す書き方を規範に定めます。
- ➖ C: 置きません。規範にも定めません (現状のまま)。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

`CPLAT_FALLTHROUGH` を置き、porter の 2 か所を置き換えます。C23 の分岐は [Q-024](#q-024-c23-の属性構文への分岐) の B に従います。反映先は LADR-004 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先しました。  
理由: コメントは、文言が GCC の認識する形から外れると警告が戻り、整形やコメントの見直しで意図せず変わることがあります。マクロは文として書くため、コンパイラが構文として検査します (`switch` の外に書くと GCC がエラーにします)。使用箇所は 2 か所と少なく、効果は限定的です。効果の小ささを重く見る場合は B が妥当です。

**Related**

関連する質問は [Q-004](#q-004-clang-での属性の有効化)、[Q-016](#q-016-規範での使用の義務づけ)、[Q-024](#q-024-c23-の属性構文への分岐) です。

### Q-007 戻り値の無視の警告の採否

**Status**

解決済み

**Question**

戻り値を使わない呼び出しを警告させる属性を包むマクロを、この案件で cplat に置きますか?

**Context**

- **経緯と背景**: cplat の公開関数の多くは、結果コードを `int` で返します (`CPLAT_EXPORT int` の宣言が 636 行)。戻り値の無視を警告できれば、検査の漏れを検出できます。ただし、規範は、失敗を伝える先がない呼び出しを `(void)` で明示的に破棄することを認めています。GCC の `warn_unused_result` は、`(void)` を付けても警告します。GCC 8.5 の C17 と C++17 で確かめました。cplat の `process.c` にも「glibc の warn_unused_result は (void) で抑止できない」というコメントがあります。
- **影響の件数**: `(void)cplat_xxx(...)` の形の呼び出しは、cplat の製品コードに 388 行、cplat のテストに 644 行、porter に 242 行、ほかの app に 264 行あります (合計 1538 行)。全公開関数に `warn_unused_result` を付けると、これらがすべて警告になります。
- **処理系ごとの手段**:

| 処理系 | 手段 | `(void)` での抑止 |
| --- | --- | --- |
| GCC の C (8.5) | `__attribute__((warn_unused_result))` | できない (確認済み) |
| GCC の C++17 | `[[nodiscard]]` | できる (確認済み) |
| GCC の C17 での `[[nodiscard]]` | コンパイル エラー (確認済み) | なし |
| MSVC の C++17 | `[[nodiscard]]` ([C4834](https://learn.microsoft.com/en-us/cpp/error-messages/compiler-warnings/c4834)) | できる (未確認) |
| MSVC の C | `_Check_return_` (`/analyze` のときだけ。[C6031](https://learn.microsoft.com/en-us/cpp/code-quality/c6031)) | 未確認 |

- **各案の具体例・コード比較**:

```c
/* 案 B の形: C++ から取り込んだ場合だけ [[nodiscard]] に展開する */
#if defined(__cplusplus)
    #define CPLAT_NODISCARD [[nodiscard]]
#else
    #define CPLAT_NODISCARD
#endif

CPLAT_NODISCARD CPLAT_EXPORT int CPLAT_API cplat_strcpy(char *dest, size_t dest_size, const char *source);
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) この案件では置きません。構文解析に基づく検出 (規範が候補に挙げる clang-tidy の `bugprone-unused-return-value`) の検討とあわせて、残課題一覧に記録します。
- ➖ B: C++ から取り込んだ場合だけ `[[nodiscard]]` に展開するマクロを置き、cplat の公開関数に付けます。
- ➖ C: GCC の C でも `warn_unused_result` に展開するマクロを置き、`(void)` による破棄を別の書き方に改めます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: (void) による破棄を許容し、検査しないとして Backlog に残さない。

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

選択肢にチェックはなく、補足の自由回答「`(void)` による破棄を許容し、検査しない。残課題一覧にも残さない」が回答です。戻り値の無視を警告するマクロは置かず、検出の手段の検討を残課題一覧にも記録しません。選択肢 A の前半 (置かない) と同じで、後半 (残課題一覧への記録) を行わない内容として一意に解釈できます。反映先は LADR-005 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、既存の規範 (明示的な破棄) との整合を条件にしました。  
理由: C の製品コードで検査が働く手段は、GCC 8.5 では `warn_unused_result` だけで、規範の `(void)` と両立しません。C は 1538 行の書き換えと、破棄の規範の改定を伴います。B は検査が C++ のテスト コードに限られ、製品コードの C には効きません。そのうえ、636 の宣言に付ける作業と、`mock_cplat` と エクスポート テストへの影響の確認が必要です。効果と変更量が見合わないため、この案件では見送り、検出の手段を別の案件で検討することを推奨します。

**Related**

関連する質問は [Q-019](#q-019-mock-の宣言への属性の付与)、[Q-024](#q-024-c23-の属性構文への分岐) です。

### Q-008 整数オーバーフロー検査の扱い

**Status**

解決済み

**Question**

整数の加減乗算のオーバーフロー検査 (`__builtin_*_overflow` と `<intsafe.h>` の抽象化) を、この案件の範囲に入れますか?

**Context**

- **経緯と背景**: 共通の規範は、処理系の組み込み (`__builtin_add_overflow` など) を使わず、演算の前に上限との関係で検査すると定めています。同じ節に「加減乗算の検査を共通 API へ切り出す必要が生じた時点で、cplat への追加を検討します」とあります。cplat の規範も「一般の加減乗算を検査する API は提供しません」としています。手書きの事前検査とみられる行は、粗い検索 (`SIZE_MAX` や `INT_MAX` との比較) で、cplat の製品コードに 11 行、cplat のテストに 18 行、porter に 26 行、ほかの app に 15 行あります。
- **根拠資料**: [コーディング規範](../../../../general/docs/coding-guideline.md) の「符号付き整数のオーバーフロー」、[cplat コーディング規範](../../coding-guideline.md) の「整数演算の安全性」、[GCC の組み込み](https://gcc.gnu.org/onlinedocs/gcc-8.5.0/gcc/Integer-Overflow-Builtins.html)、[intsafe.h](https://learn.microsoft.com/en-us/windows/win32/api/intsafe/)。
- **各案の具体例・コード比較**:

```c
/* 案 B の理想の形: マクロではなく、型ごとの関数にする (結果コードを返し、出力引数に結果を書く) */
CPLAT_EXPORT int CPLAT_API cplat_size_add(size_t left, size_t right, size_t *sum_out);
CPLAT_EXPORT int CPLAT_API cplat_size_multiply(size_t left, size_t right, size_t *product_out);

if (cplat_size_add(header_size, body_size, &total_size) != CPLAT_OK)
{
    return CPLAT_ERR_OUT_OF_RANGE;
}
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) この案件に入れません。検査付きの演算の関数を追加する別の案件として、残課題一覧に記録します。
- ➖ B: この案件に入れ、関数として設計します。
- ✅ C: 入れません。残課題一覧にも記録しません (規範の現状のまま)。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

整数のオーバーフロー検査のマクロは入れず、残課題一覧にも記録しません。反映先は LADR-005 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、案件の範囲を 1 つの目的に保つことを条件にしました。  
理由: オーバーフローの検査は、マクロではなく公開関数として設計するのが適切です (型ごとの関数、結果コード、mock、機能仕様、エクスポート テストが要ります)。属性のマクロとは設計の論点が異なり、同じ案件に入れると合意と検証が長くなります。安全への効果は大きいため、記録を残して別の案件にすることを推奨します。

**Related**

関連する質問は [Q-010](#q-010-置かない候補の再検討) です。

### Q-009 標準 C で書ける便利マクロの採否

**Status**

解決済み

**Question**

標準の C で書ける便利マクロのうち、cplat に置くものはどれですか? ([Q-001](#q-001-案件の範囲の境界) で A を選んだ場合は、回答は不要です)

**Context**

- **経緯と背景**: 候補ごとの現状は次のとおりです。件数は、確定版 (HEAD) に対する `git grep` の行数です。

| 候補 | 理想の形 | 現状 | 懸念 |
| --- | --- | --- | --- |
| stringify と連結 | `CPLAT_STRINGIFY(token)`、`CPLAT_CONCAT(left, right)` | 定義は override-sample のテストの `TOSTRING` と `_STRINGIFY` だけ。cplat に非公開の `CPLAT_DLL_PP_CAT`、testfw に `CAT` | 利用が 1 ファイル。`_STRINGIFY` は予約識別子で規範違反 (この案件と別に直せる) |
| メンバーの大きさ | `CPLAT_SIZEOF_MEMBER(type, member)` | `sizeof(((type *)0)->member)` が porter に 3 行、struct-meta の生成器の出力に 2 行 | 生成器の出力は、cplat に依存しない生成物の契約に関わる |
| `container_of` | `CPLAT_CONTAINER_OF(pointer, type, member)` | Windows 専用の `ipc_transport_pipe_windows.c` が SDK の `CONTAINING_RECORD` を 2 か所で使用。Linux 側は 0 件 | `const` を外すキャストと、型の検査がない点 |
| MIN と MAX | なし | マクロの定義は 0 件。C++ のテストは `std::min` と `std::max` | 引数を 2 回評価する。三項演算子を使う。型の混在で `-Wsign-compare` と `-Wsign-conversion` が出る (確認済み)。GCC の文の式は `-Wpedantic` で警告になり、MSVC では使えない |
| 切り上げと整列 | なし | cplat の hashtable に、検査付きの関数 `hashtable_align_up_checked` | オーバーフローの検査が要るため、マクロに向かない |
| ビットの定数 | `CPLAT_BIT(index)` | porter に定義が 1 つ | 幅と符号を型で決める必要がある。規範はビット フラグを `#define` の整数定数で書く |

**Answer**

選択方式: 複数選択

- ➖ A: (推奨) どれも置きません。
- ✅ B: stringify と連結
- ✅ C: メンバーの大きさ
- ➖ D: `container_of`
- ➖ E: MIN と MAX
- ➖ F: 切り上げと整列
- ➖ G: ビットの定数
- ➖ H: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

複数選択で、B (stringify と連結) と C (メンバーの大きさ) を置きます。[Q-001](#q-001-案件の範囲の境界) の B と整合します。マクロの名前は Context の理想の形 (`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER`) とし、接頭辞は [Q-012](#q-012-新設マクロの接頭辞) の A と一致します。置き場所は、[Q-011](#q-011-新設マクロの置き場所) が属性のマクロだけを扱っていたため、[Q-025](#q-025-属性以外のマクロの置き場所) で確認します。既存の使用箇所の移行の範囲は、[Q-015](#q-015-既存の直書きの移行範囲) が処理系の属性だけを扱っていたため、[Q-027](#q-027-標準-c-の便利マクロの移行範囲) で確認します。反映先は LADR-001 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、次に C 標準と同じ使い勝手を優先しました。  
理由: MIN と MAX、切り上げは、規範に反するか、検査付きの関数のほうが安全です。残りは使用件数が少なく、標準の書き方で読めます。必要になった時点で、利用箇所とともに追加できます。[Q-001](#q-001-案件の範囲の境界) で B を選ぶ場合は、利用実績のある B (stringify と連結) と C (メンバーの大きさ) が候補になります。

**Related**

関連する質問は [Q-001](#q-001-案件の範囲の境界) です。

### Q-010 置かない候補の再検討

**Status**

解決済み

**Question**

置かないと判断した差異のある候補のうち、検討に戻すものはどれですか?

**Context**

- **経緯と背景**: 次の候補は、調査の結果、cplat にマクロを置かないことを推奨します。詳細は [候補の調査結果](261216-cplat-utility-macros-overview.md#候補の調査結果) にあります。検討に戻すものを選んでいただいた場合は、候補ごとに理想の形を示す質問を追加します。

| 候補 | 置かない理由 |
| --- | --- |
| 未使用の引数と変数 (`[[maybe_unused]]`、`UNREFERENCED_PARAMETER`) | `(void)name;` が GCC と MSVC の両方で通り、cplat の製品コードだけで 151 行の実績がある。属性は C17 の GCC 8.5 で使えない |
| 廃止の印 (`deprecated`) | 使用 0 件。破壊的変更を認める方針で、段階的な廃止を行っていない |
| `noreturn` の標準の書き方 | `NO_RETURN` がすでにある。`_Noreturn` は C++ でエラー、`[[noreturn]]` は C17 の GCC 8.5 でエラー (確認済み)。属性での実装が、共有ヘッダーで使える唯一の形 |
| `likely` と `unlikely` | 使用 0 件。効果は計測でしか確かめられず、MSVC の C に同等の機能がない |
| `restrict` | 規範が `.c` の中の `static` 関数に限定しており、C17 のキーワードで足りる |
| `packed` | 使用 0 件。規範は、パディングを明示のメンバーで表す |
| `alignof` と `alignas` | C のソースは `_Alignof` (cplat の製品コードに 20 行) で、GCC と MSVC の両方で通る。C++ と共有するヘッダーでの使用は 0 件 |
| `static_assert` | 規範が `<assert.h>` の `static_assert` に統一済み (cplat に 343 か所) |
| 関数名 (`__func__`) | C99 の標準で、両方で使える。`__FUNCTION__` などの使用は 0 件 |
| デバッグ ブレーク | 使用 0 件。異常の検出は `CPLAT_ABORT` と `cplat_abort_at` が受け持つ |
| 到達しない箇所 (`unreachable`) | 使用 0 件。到達した場合に未定義動作になり、安全の優先に反する。規範は、異常の検出に `CPLAT_ABORT` を使う |
| ビット演算の組み込み (popcount など) | 使用 0 件。必要になった場合は関数として追加する |
| 型の幅の検査 | `static_assert(sizeof(型) == 値, ...)` で足りる |
| バイト オーダーの変換 | `cplat/net/byteorder.h` の `cplat_hton16` などの関数がすでにある |
| ゼロ クリア | 規範が `= {0}` と `memset` の使い分けを定めている。秘匿データの消去は `cplat/runtime/memory_lock.h` の関数が受け持つ |
| 警告の抑止の `#pragma` | マクロにするには `_Pragma` と `__pragma` が要り、抑止を書きやすくする。規範は、抑止より原因の解消を求める |

**Answer**

選択方式: 複数選択

- ✅ A: (推奨) 検討に戻すものはありません。
- ➖ B: 未使用の引数と変数
- ➖ C: 廃止の印
- ➖ D: `likely` と `unlikely`
- ➖ E: `alignof` と `alignas`
- ➖ F: デバッグ ブレーク
- ➖ G: 到達しない箇所
- ➖ H: ビット演算の組み込み
- ➖ I: 警告の抑止の `#pragma`
- ➖ J: その他 (表のほかの候補、または表にない候補)
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

検討に戻す候補はありません。反映先は LADR-005 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、次に C 標準と同じ使い勝手を優先しました。  
理由: どの候補も、標準の書き方か既存の cplat の機能で足りるか、使用実績がありません。使われないマクロは、検証されないまま残り、Windows と Linux の一方で壊れても気付けません。

**Related**

関連する質問は [Q-001](#q-001-案件の範囲の境界)、[Q-008](#q-008-整数オーバーフロー検査の扱い)、[Q-022](#q-022-置かない候補の記録先) です。

### Q-011 新設マクロの置き場所

**Status**

解決済み

**Question**

新設するマクロは、どのヘッダーに置きますか?

**Context**

- **経緯と背景**: 候補は、関数の宣言に付ける属性 (書式の検査) と、文として書く印 (fallthrough) です。属性は公開ヘッダーの宣言に付けるため、置き場所のヘッダーは、多くの公開ヘッダーから取り込まれます。`compiler.h` は、すでに 12 の公開ヘッダーと `platform.h` から取り込まれており、`FORCE_INLINE`、`NO_RETURN`、`CPLAT_COUNTOF` を持ちます。`platform.h` は OS とアーキテクチャーの判定を受け持ち、コンパイラの属性は扱っていません。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨) */
#include <cplat/base/compiler.h> /* CPLAT_PRINTF_FORMAT、CPLAT_FALLTHROUGH、CPLAT_COUNTOF、判定マクロ */
```

```c
/* 案 B: 属性のヘッダーを分ける */
#include <cplat/base/attribute.h> /* CPLAT_PRINTF_FORMAT、CPLAT_FALLTHROUGH と、既存の属性のマクロ */
#include <cplat/base/compiler.h>  /* 判定マクロと CPLAT_COUNTOF */
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) `cplat/base/compiler.h` に集めます。
- ✅ B: 新しいヘッダー (`cplat/base/attribute.h`) に、新設のマクロと既存の属性のマクロを移します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

新しいヘッダー `cplat/base/attribute.h` に、新設の属性のマクロと既存の属性のマクロ (`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL`。[Q-013](#q-013-既存マクロの改名の範囲) により `CPLAT_` 付きに改名) を移します。`compiler.h` には判定マクロを残します。属性以外のマクロ (`CPLAT_COUNTOF` と [Q-009](#q-009-標準-c-で書ける便利マクロの採否) のマクロ) の置き場所は、[Q-025](#q-025-属性以外のマクロの置き場所) で確認します。反映先は LADR-006 です。

**Recommendation**

推奨: A  
優先した基準: 設計の統一と、利用側の分かりやすさを優先しました。  
理由: `compiler.h` の役割は「コンパイラの差異を 1 か所に集約する」ことで、新設のマクロはこの役割に当たります。追加するマクロは 3 つ (推奨どおりの場合) で、ファイルを分けるほどの量がありません。分けると、利用側が 2 つのヘッダーを使い分ける必要が生じます。属性のマクロが今後 10 を超えるなど、`compiler.h` が読みにくくなった時点で分けられます。

**Related**

関連する質問は [Q-012](#q-012-新設マクロの接頭辞)、[Q-013](#q-013-既存マクロの改名の範囲) です。

### Q-012 新設マクロの接頭辞

**Status**

解決済み

**Question**

新設するマクロの名前に、`CPLAT_` を付けますか?

**Context**

- **経緯と背景**: 共通の規範は、公開ヘッダーのマクロにライブラリの接頭辞を求めます。例外として、処理環境そのものを表す汎用のマクロ (`PLATFORM_WINDOWS`、`COMPILER_GCC`、`FORCE_INLINE`、`NO_INLINE`、`THREAD_LOCAL`) に、用途が分かる接頭辞を認めています。cplat の規範は「新設する同種のマクロにも用途を表す接頭辞を使用」するとしています。一方、最近追加した `CPLAT_COUNTOF` は `CPLAT_` を付けています。規範の文言と、直近の実装が食い違っています。
- **衝突の事実**: testfw の `format_attr.h` は `PRINTF_ATTR` と `SCANF_ATTR` を、接頭辞なしで定義しています。テストは cplat のヘッダーと testfw のヘッダーの両方を取り込みます。同梱の OSS (zlib、lua、sqlite、cjson、openssl) には、`FORCE_INLINE`、`NO_RETURN`、`THREAD_LOCAL` などと同じ名前の定義はありません (grep で 0 件)。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨) */
int sample_log(const char *format, ...) CPLAT_PRINTF_FORMAT(1, 2);
CPLAT_FALLTHROUGH;
```

```c
/* 案 B: 用途を表す名前だけにする */
int sample_log(const char *format, ...) PRINTF_FORMAT(1, 2);
FALLTHROUGH;
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `CPLAT_` を付けます (`CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`、`CPLAT_FALLTHROUGH`)。cplat の規範の「新設する同種のマクロ」の文言を、これに合わせて改めます。
- ➖ B: `CPLAT_` を付けません。cplat の規範の現在の文言に従います。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

新設のマクロに `CPLAT_` を付け、cplat の規範の「新設する同種のマクロ」の文言を改めます。反映先は LADR-006 です。

**Recommendation**

推奨: A  
優先した基準: 安全 (名前の衝突の回避) を優先しました。  
理由: 接頭辞のない短い名前は、ほかのライブラリやテストの基盤のマクロと衝突しやすく、衝突するとマクロが黙って再定義されます。`CPLAT_COUNTOF` と同じ形にそろえると、「cplat が提供する道具は `CPLAT_`」という 1 つの規則で説明できます。既存の `FORCE_INLINE` などの扱いは [Q-013](#q-013-既存マクロの改名の範囲) で決めます。

**Related**

関連する質問は [Q-011](#q-011-新設マクロの置き場所)、[Q-013](#q-013-既存マクロの改名の範囲) です。

### Q-013 既存マクロの改名の範囲

**Status**

解決済み

**Question**

`CPLAT_` の付いていない既存のマクロのうち、どこまでを `CPLAT_` 付きに改名しますか?

**Context**

- **経緯と背景**: 新設のマクロに `CPLAT_` を付けると ([Q-012](#q-012-新設マクロの接頭辞) の A)、`compiler.h` の中で、`CPLAT_` の付く名前と付かない名前が混在します。既存のマクロは、性質で 2 つに分けられます。1 つは、`#if` で判定に使うマクロ (`COMPILER_*`、`PLATFORM_*`、`ARCH_NAME`) です。もう 1 つは、宣言に付ける道具 (`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL`) です。
- **利用側の件数** (確定版の行数。定義と文書の行を含む):

| マクロ | cplat の製品コード | cplat のテスト | porter | ほかの app | 実際の使用箇所 |
| --- | --- | --- | --- | --- | --- |
| `FORCE_INLINE` | 6 | 0 | 0 | 0 | 0 (定義と文書の例だけ) |
| `NO_INLINE` | 8 | 2 | 0 | 0 | 3 (`memory_lock.c` に 2、`regexCoverageTest.cc` に 1) |
| `NO_RETURN` | 5 | 0 | 0 | 0 | 1 (`abort.h`) |
| `THREAD_LOCAL` | 8 | 0 | 0 | 0 | 2 (`error.c`、`abort.c`) |
| `COMPILER_GCC` など 5 つ | 128 | 8 | 5 | 12 | 多数 |
| `PLATFORM_*` | 886 | 1424 | 477 | 92 | 多数 |

- **文書への影響**: 共通の規範 (例外の例示、`static FORCE_INLINE` の規則、検証コマンド)、cplat の規範の「汎用ヘルパー マクロの名前」の表、`api-cheatsheet.md` の対応表、`compiler.md` が、改名に合わせた更新の対象になります。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): 宣言に付ける道具だけを改名する。判定マクロは維持する */
#if defined(COMPILER_GCC) && defined(PLATFORM_LINUX)
static CPLAT_THREAD_LOCAL cplat_error cplat_error_last;
CPLAT_EXPORT CPLAT_NO_RETURN void CPLAT_API cplat_abort_at(/* ... */);
#endif
```

```c
/* 案 C: 判定マクロも改名する */
#if defined(CPLAT_COMPILER_GCC) && defined(PLATFORM_LINUX)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 宣言に付ける 4 つ (`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL`) を `CPLAT_` 付きに改名します。判定マクロ (`COMPILER_*`、`PLATFORM_*`、`ARCH_NAME`) は維持します。
- ➖ B: 改名しません。新設のマクロだけが `CPLAT_` を持ちます。
- ➖ C: A に加えて、`COMPILER_*` の 5 つも改名します。
- ➖ D: C に加えて、`PLATFORM_*` と `ARCH_NAME` も改名します。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

宣言に付ける 4 つ (`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL`) を `CPLAT_` 付きに改名し、判定マクロ (`COMPILER_*`、`PLATFORM_*`、`ARCH_NAME`) は維持します。反映先は LADR-006 です。

**Recommendation**

推奨: A  
優先した基準: 安全 (名前の衝突の回避) と設計の統一を優先し、理想の最終形を先送りしない方針に従いました。  
理由: `FORCE_INLINE`、`NO_RETURN`、`THREAD_LOCAL` は、ほかのライブラリが同じ名前を定義しやすい一般的な語です。実際の使用箇所は合計 6 か所で、移行は小さく済みます。A の後は、「判定は `PLATFORM_` と `COMPILER_`、cplat が提供する道具は `CPLAT_`」という規則で説明できます。判定マクロは `#if` の条件として読む名前で、`PLATFORM_*` は 2879 行に及びます。改名の効果 (衝突の回避) に対して変更が大きく、別の利点がないため、維持を推奨します。ただし、判定マクロも同じ規則にそろえることを理想とされる場合は、C または D が該当します。

**Related**

関連する質問は [Q-012](#q-012-新設マクロの接頭辞)、[Q-014](#q-014-旧名の互換定義)、[Q-021](#q-021-char-配列の容量の案件との順序) です。

### Q-014 旧名の互換定義

**Status**

解決済み

**Question**

マクロを改名する場合、旧名の定義を互換のために残しますか? ([Q-013](#q-013-既存マクロの改名の範囲) で B を選んだ場合は、回答は不要です)

**Context**

- **経緯と背景**: 旧名を残すと、cplat の外の利用者のコードがそのままコンパイルできます。一方、名前の衝突の懸念は残り、2 つの名前が併存します。リポジトリの中の利用箇所は、同じ変更ですべて移行できます ([Q-013](#q-013-既存マクロの改名の範囲) の件数)。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 残しません。リポジトリの中の利用箇所を、同じ変更ですべて新しい名前に改めます。
- ➖ B: 残します (旧名を新しい名前の別名として定義します)。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

旧名の互換定義は残さず、リポジトリの中の利用箇所を同じ変更ですべて改めます。反映先は LADR-006 です。

**Recommendation**

推奨: A  
優先した基準: 理想の最終形を保つ方針と、破壊的変更を認める方針に従いました。  
理由: 旧名を残すと、改名の目的 (衝突の回避と規則の統一) が達成されません。製造中の段階であり、互換のための定義は不要と考えます。

**Related**

関連する質問は [Q-013](#q-013-既存マクロの改名の範囲) です。

### Q-015 既存の直書きの移行範囲

**Status**

解決済み

**Question**

処理系の属性を直接書いている既存の箇所は、どの範囲まで新しいマクロに置き換えますか?

**Context**

- **経緯と背景**: 置き換えの対象になりうる箇所は、次のとおりです。

| 場所 | 現状 | 件数 |
| --- | --- | --- |
| cplat の公開ヘッダー | `__attribute__((format(...)))` を `#if defined(COMPILER_GCC)` で囲む | 21 か所 |
| cplat のテスト `stackLimitTest.cc` | `__attribute__((noinline))` と `[[noreturn]]` (Linux 専用の C++ のテスト) | 2 か所 |
| porter の製品コード | `/* fall through */` のコメント | 2 か所 |
| testfw | `PRINTF_ATTR`、`SCANF_ATTR`、`PRINTF_FMT`、`SCANF_FMT` | 17 行 |

- **制約**: framework は app を参照しないため、testfw は cplat のマクロを使えません。可視性 (`CPLAT_EXPORT` など)、`constructor` と `destructor` (`shared_lib_lifecycle.h`)、testfw の `weak` は、それぞれ専用の仕組みがすでにあり、この案件の対象にしません。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) cplat と、cplat に依存するすべての app (porter を含む) の該当箇所を、同じ変更で置き換えます。testfw は対象外とします。
- ➖ B: cplat の中だけを置き換えます。ほかの app は残課題一覧に記録します。
- ✅ C: A に加えて、testfw の `format_attr.h` のマクロの名前も、衝突しない名前に改めます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

cplat と、cplat に依存するすべての app (porter を含む) の処理系の属性の直書きを、同じ変更で置き換えます。あわせて、testfw の `format_attr.h` のマクロの名前を、衝突しない名前に改めます。新しい名前は一意に決まらないため、[Q-026](#q-026-testfw-の書式のマクロの新しい名前) で確認します。反映先は LADR-007 です。

**Recommendation**

推奨: A  
優先した基準: 規範の追加と同じ変更で既存のコードを移行する方針と、汎用層から個別の app を参照しない制約に従いました。  
理由: 対象は 25 か所で、同じ変更で移行できる量です。testfw のマクロは、接頭辞がないものの、cplat の新しい名前 (`CPLAT_` 付き) とは衝突しません。testfw の名前の見直しは、testfw の案件として扱うのが適切です。`stackLimitTest.cc` の `[[noreturn]]` は C++17 の標準の書き方で、C++ だけのファイルでは置き換える必要がありません (`__attribute__((noinline))` だけを置き換えます)。

**Related**

関連する質問は [Q-002](#q-002-書式検査マクロの採否)、[Q-005](#q-005-書式の属性の付け漏れの扱い)、[Q-006](#q-006-fallthrough-マクロの採否)、[Q-016](#q-016-規範での使用の義務づけ) です。

### Q-016 規範での使用の義務づけ

**Status**

解決済み

**Question**

新設するマクロの使用を、コーディング規範で義務づけますか?

**Context**

- **経緯と背景**: 共通の規範は、処理系の拡張 (`__attribute__`、`__declspec`) の参照を認めています。cplat は任意の依存であり、cplat を使わない app もあります (共通の規範は、関数を伴う部分を cplat の規範に置く分担を取っています)。義務づける場合は、どの文書に何を書くかを決める必要があります。
- **各案の具体例・コード比較**:

```text
案 A (推奨) の規範の文面の例 (cplat の規範):
- printf 形式または scanf 形式の書式を受け取る関数の宣言には、CPLAT_PRINTF_FORMAT または CPLAT_SCANF_FORMAT を付けます。
- __attribute__((format(...))) と __attribute__((fallthrough)) を直接書きません。
- switch の意図した fallthrough には、CPLAT_FALLTHROUGH; を書きます。コメントだけで示しません。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) cplat の規範で、cplat と cplat に依存する app に義務づけます。共通の規範には、cplat の規範への参照だけを加えます。
- ➖ B: 義務づけません。`compiler.md` と `api-cheatsheet.md` に使い方を載せるだけにします。
- ➖ C: 共通の規範で、すべての app に義務づけます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

cplat の規範で、cplat と cplat に依存する app に使用を義務づけ、共通の規範には cplat の規範への参照だけを加えます。反映先は LADR-008 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、cplat が任意の依存であることとの整合を条件にしました。  
理由: 書式を受け取る関数に属性を付けることを義務にしないと、付け漏れが再び生じます。C は、cplat に依存しない app (framework の利用例など) に cplat を強制することになり、既存の分担と合いません。

**Related**

関連する質問は [Q-015](#q-015-既存の直書きの移行範囲)、[Q-017](#q-017-機械検査の方法) です。

### Q-017 機械検査の方法

**Status**

解決済み

**Question**

規範を守れていることを、どの方法で確かめますか?

**Context**

- **経緯と背景**: 共通の規範は、節ごとに「検証」として grep のコマンドを載せる形式を取っています。char 配列の容量の案件は、専用の検査スクリプトを追加しています。この案件で検査したい点は、属性の直書きがないことと、書式を受け取る関数に属性が付いていることの 2 つです。前者は 1 行の正規表現で検出できます。後者は、宣言が複数行にまたがるため、行単位の grep では候補の抽出にとどまります。

```bash
# 案 A の検証コマンドの例 (0 件であること)
git grep -nE '__attribute__ *\(\((format|fallthrough|noinline|noreturn|always_inline)' -- 'app/*/prod' 'app/*/test' \
    ':!app/cplat/prod/include/cplat/base/compiler.h'
# 書式の引数を持つ宣言の候補 (属性の有無を目視で確かめる)
git grep -nE 'const char \*(format|fmt)[a-z_]*, *(\.\.\.|va_list)' -- 'app/*/prod/include*'
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 規範の「検証」に grep のコマンドを載せます。専用のスクリプトは作りません。
- ➖ B: 専用の検査スクリプトを作り、書式を受け取る宣言に属性がないことをエラーにします。
- ➖ C: 機械検査を加えません。レビューで確かめます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

規範の「検証」に grep のコマンドを載せ、専用のスクリプトは作りません。反映先は LADR-008 です。

**Recommendation**

推奨: A  
優先した基準: 検査の確実さと、道具の保守の量の釣り合いを優先しました。  
理由: 直書きの検出は grep で確実に行えます。書式を受け取る宣言は、リポジトリ全体で 30 程度と少なく、候補の抽出と目視で足ります。専用のスクリプトは、宣言の構文解析とテストが必要になり、対象の少なさに対して保守の量が大きくなります。

**Related**

関連する質問は [Q-016](#q-016-規範での使用の義務づけ) です。

### Q-018 属性の追加で増える警告の扱い

**Status**

解決済み

**Question**

属性を付けたことで新しく出る警告は、どう扱いますか?

**Context**

- **経緯と背景**: この案件は、新しい警告のオプションを足しません。`-Wimplicit-fallthrough` は `-Wextra` に、書式の検査は `-Wall` と `-Wformat=2` に含まれ、すでに有効です。警告が増えるのは、属性のなかった 6 関数 ([Q-005](#q-005-書式の属性の付け漏れの扱い)) に属性を付けた場合です。書式と引数の不一致 (`-Wformat=`) と、文字列リテラルでない書式 (`-Wformat-nonliteral`) が、呼び出し側に出る可能性があります。リポジトリは `-Werror` を設定せず、警告を `.warn` ファイルと CI の成果物で確かめ、0 件に保つ運用です。件数は、最終仕様の前に、一時ディレクトリへ複製したソースで測る予定です。
- **MSVC**: 属性のマクロは空に展開されるため、MSVC の警告は増えません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 同じ案件で、すべて解消します (呼び出し側の書式または引数を直します)。件数が多い場合は、最終仕様の承認の前に件数と内訳を示します。
- ➖ B: 書式と引数の不一致だけを解消します。文字列リテラルでない書式の警告は、該当する関数に属性を付けないことで避けます。
- ➖ C: 警告が出た関数には属性を付けず、残課題一覧に記録します。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

属性の追加で増える警告は、同じ案件ですべて解消します。件数が多い場合は、最終仕様の承認の前に件数と内訳を示します (WBS 3.1 で測ります)。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: 安全を優先し、警告を 0 件に保つ運用に従いました。  
理由: 新しく出る警告は、これまで検査されていなかった不一致の候補です。直すことが、この案件の効果そのものです。文字列リテラルでない書式を意図して渡す箇所 (書式を転送する関数) は、転送する側の関数にも属性を付けることで、警告なく書けます。警告の抑止の `#pragma` は使いません。

**Related**

関連する質問は [Q-005](#q-005-書式の属性の付け漏れの扱い)、[Q-020](#q-020-検証方法) です。

### Q-019 mock の宣言への属性の付与

**Status**

解決済み

**Question**

`mock_cplat` が持つ関数の宣言と定義にも、属性のマクロを付けますか?

**Context**

- **経緯と背景**: `mock_cplat` は、公開ヘッダーの宣言を取り込んだうえで、同じ名前の関数を `MOCK_WEAK_IMPL` で属性なしに定義し、実体へ委譲する `delegate_real_*` を別に宣言します。GCC では、先の宣言の属性が後の宣言にも引き継がれます (`warn_unused_result` で確かめました)。属性のない再宣言は、エラーにも警告にもなりません。エクスポート テストは、書式の属性の付いた関数ポインターの型を比較するときの `-Wignored-attributes` を、`#pragma` ですでに抑止しています。testfw の mock (標準ライブラリの差し替え) は、cplat の属性の影響を受けません。
- **判断が要る点**: 書式を受け取る `delegate_real_*` (たとえば `delegate_real_cplat_snprintf`) は、テストのコードからだけ呼ばれます。属性がなくても、公開の関数の側で検査されます。
- **根拠資料**: [mock-cplat-guideline.md](../../mock-cplat-guideline.md)、`test/include/mock_cplat.h`、`test/src/libcplatTest/exportTest/exportTest.cc`。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 付けません。公開ヘッダーの宣言の属性だけで検査します。属性を新しく付けた関数 ([Q-005](#q-005-書式の属性の付け漏れの扱い)) について、`mock_cplat` とエクスポート テストがコンパイルできることを確かめます。
- ➖ B: `delegate_real_*` の宣言にも付けます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

mock の宣言には属性を付けず、属性を新しく付けた関数について `mock_cplat` とエクスポート テストがコンパイルできることを確かめます。反映先は LADR-009 です。

**Recommendation**

推奨: A  
優先した基準: 変更量の抑制と、検査の実効を優先しました。  
理由: `delegate_real_*` は、mock の内部から、整形済みの文字列を渡して呼ばれます。属性を付けても、検査される呼び出しが実質的にありません。公開の関数の検査は、公開ヘッダーの宣言で働きます。MSVC での mock のビルドへの影響は、属性が空に展開されるため、ないと考えますが、Windows で確かめる必要があります。

**Related**

関連する質問は [Q-005](#q-005-書式の属性の付け漏れの扱い)、[Q-007](#q-007-戻り値の無視の警告の採否)、[Q-020](#q-020-検証方法) です。

### Q-020 検証方法

**Status**

解決済み

**Question**

マクロが期待どおりに警告またはエラーを出すことを、どの方法で確かめますか?

**Context**

- **経緯と背景**: 確かめたいことは 3 種類あります。1 つ目は、正しい使い方がコンパイルできることです (Linux と Windows、C と C++)。2 つ目は、誤った使い方が警告になることです (書式と引数の不一致、注釈のない fallthrough)。3 つ目は、警告のない状態が保たれることです。2 つ目は「コンパイルが失敗する、または警告が出る」ことの確認で、通常の単体テスト (Google Test) では表せません。`CPLAT_COUNTOF` は、使い捨ての確認用のソースで 1 回確かめ、結果を全体管理文書に記録する方式を取りました。
- **各案の具体例**:

```text
案 A (推奨):
- 正しい使い方: 既存の製品コード (公開ヘッダーの宣言、porter の switch) のビルドと、compilerTest への使用例の追加で確かめる。
- 誤った使い方: 使い捨ての確認用のソースを、GCC の C と C++、MSVC の C と C++ で 1 回コンパイルし、
  警告の有無を全体管理文書の「反映と検証の記録」に書く。MSVC は Windows 側のセッションに依頼する。
- 警告のない状態: 変更した範囲の .warn ファイルと、CI の警告のまとめで確かめる。
```

```text
案 B:
- 誤った使い方のソースをリポジトリに置き、make test で「警告が出ること」を検査するテストの仕組みを加える。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 使い捨ての確認用のソースで 1 回確かめ、結果を記録します (`CPLAT_COUNTOF` と同じ方式)。
- ➖ B: 警告またはエラーが出ることを検査するテストを、リポジトリに常設します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

使い捨ての確認用のソースで 1 回確かめ、結果を記録します。反映先は LADR-009 です。

**Recommendation**

推奨: A  
優先した基準: 既存の方式との統一と、道具の保守の量を優先しました。  
理由: 常設のテストは、警告の文言とコンパイラの版に依存し、makefw と testfw に新しい仕組みが要ります。マクロの定義は変わりにくく、1 回の確認と記録で足ります。常設の仕組みは、`CPLAT_COUNTOF` を含めた共通の課題として、必要になった時点で framework の案件にできます。

**Related**

関連する質問は [Q-018](#q-018-属性の追加で増える警告の扱い)、[Q-019](#q-019-mock-の宣言への属性の付与)、[Q-023](#q-023-cplat_countof-の扱い) です。

### Q-021 char 配列の容量の案件との順序

**Status**

解決済み

**Question**

この案件の実装は、実施中の char 配列の容量の案件と、どの順序で進めますか?

**Context**

- **経緯と背景**: char 配列の容量の案件 (`261215-char-array-size`) は実施中で、`compiler.h`、`compiler.md`、`api-cheatsheet.md`、cplat の規範、共通の規範を変更します。あわせて、別のエージェントが、公開の定数を規則に合わせる改名を、app/cplat と app/porter の作業ツリーで進めています (未コミット)。この案件も、同じファイルと、多数の公開ヘッダー (書式の属性の 21 か所) を変更します。同じファイルを並行して変更すると、作業ツリーで変更が混ざります。
- **根拠資料**: [char 配列の容量の案件の最終仕様](../../../../general/docs/prompts/current/261215-char-array-size-design.md)。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 検討と最終仕様の作成 (フェーズ 1 から 3) は並行して進めます。実装 (フェーズ 4) は、char 配列の容量の案件と公開の定数の改名がコミットされた後に始めます。
- ➖ B: 実装も並行して進めます。同じファイルの変更は、まとめ役が調整します。
- ➖ C: char 配列の容量の案件が完了するまで、この案件の検討も止めます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

検討と最終仕様の作成は並行して進め、実装は char 配列の容量の案件と公開の定数の改名がコミットされた後に始めます。公開の定数の改名は、2026-12-17 にコミット済みです (char 配列の容量の案件の WBS 4.6 から 4.11)。反映先は LADR-010 です。

**Recommendation**

推奨: A  
優先した基準: 作業ツリーの安全 (並行する変更の混在の回避) を優先しました。  
理由: 検討用の文書は、ほかの案件のファイルと重なりません。実装は、同じヘッダーの同じ宣言の近くを変更するため、順に進めるほうが、差分の確認とコミットの分離が確実です。件数の調査は確定版 (HEAD) で行ったため、先行する案件のコミットの後に、件数を数え直します。

**Related**

関連する質問は [Q-013](#q-013-既存マクロの改名の範囲)、[Q-023](#q-023-cplat_countof-の扱い) です。

### Q-022 置かない候補の記録先

**Status**

解決済み

**Question**

置かないと判断した候補と理由は、どこに記録しますか?

**Context**

- **経緯と背景**: 候補の多くは、置かない判断になる見込みです ([Q-010](#q-010-置かない候補の再検討))。記録がないと、同じ候補が再び提案され、同じ調査を繰り返します。一方、正本の文書には経緯を残さず、最終の仕様だけを書く方針があります。「未使用の引数は `(void)name;` と書く」のように、マクロの代わりに使う書き方は、経緯ではなく現行の仕様として書けます。
- **各案の具体例・コード比較**:

```markdown
<!-- 案 A (推奨): compiler.md に、現行の書き方の対応表を載せる (経緯は書かない) -->
Table: マクロを用意しない処理と、その書き方

| 処理 | 書き方 |
| --- | --- |
| 未使用の引数 | `(void)name;` |
| コンパイル時の検査 | `<assert.h>` の `static_assert` |
| 到達しない箇所 | `CPLAT_ABORT` |
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 判断と理由は、この案件の簡易 ADR と最終仕様に記録します。`compiler.md` には、マクロを用意しない処理の書き方の対応表だけを載せます。
- ➖ B: この案件の簡易 ADR と最終仕様だけに記録します。正本の文書には載せません。
- ➖ C: `compiler.md` に、候補ごとの置かない理由も載せます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

置かない候補の判断と理由は、この案件の簡易 ADR と最終仕様に記録し、`compiler.md` には、マクロを用意しない処理の書き方の対応表だけを載せます。反映先は LADR-005 です。

**Recommendation**

推奨: A  
優先した基準: 正本の文書に経緯を残さない方針と、利用者が書き方を引けることを優先しました。  
理由: 利用者が知りたいのは「この処理はどう書くか」で、対応表はその答えになります。置かない理由の詳細は判断の記録であり、案件の文書に置くのが方針に合います。

**Related**

関連する質問は [Q-010](#q-010-置かない候補の再検討) です。

### Q-023 CPLAT_COUNTOF の扱い

**Status**

解決済み

**Question**

`CPLAT_COUNTOF` を、この案件の変更の対象に含めますか?

**Context**

- **経緯と背景**: ご提示の `ARRAY_SIZE` に当たるマクロは、char 配列の容量の案件で `CPLAT_COUNTOF(array)` として `compiler.h` に追加済みです。Windows の `_countof` と Linux のカーネルの `ARRAY_SIZE` を抽象化し、GCC の C と C++ でポインターをコンパイル エラーにします。この案件で同じ機能を重ねて作ることはしません。残る論点は、名前と置き場所を見直すかどうかと、未了の確認 (MSVC の C++ でポインターがコンパイル エラーになること。char 配列の容量の案件の受入条件 A-7) をどちらの案件で扱うかです。
- **根拠資料**: [char 配列の容量の案件の最終仕様](../../../../general/docs/prompts/current/261215-char-array-size-design.md) の「CPLAT_COUNTOF の仕様」、[_countof](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/countof-macro)。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 含めません。名前と置き場所は現状のままとし、未了の確認は char 配列の容量の案件で完了させます。
- ➖ B: 未了の確認 (MSVC の C++) を、この案件の検証 ([Q-020](#q-020-検証方法)) とあわせて行います。
- ✅ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 2 ファイルに分ける決定をしたので、適切な場所に置いてください。

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

「その他」で、補足は「2 ファイルに分ける決定をしたので、適切な場所に置いてください」です。名前 (`CPLAT_COUNTOF`) は変えず、置き場所を [Q-011](#q-011-新設マクロの置き場所) の 2 ファイルの分担に合わせる意図と読めます。ただし、`CPLAT_COUNTOF` は属性ではなく判定マクロでもないため、どちらのファイルが適切かは回答から一意に決まりません。[Q-009](#q-009-標準-c-で書ける便利マクロの採否) の標準の C のマクロも同じ問題を持つため、あわせて [Q-025](#q-025-属性以外のマクロの置き場所) で確認します。[Q-025](#q-025-属性以外のマクロの置き場所) の B (2026-12-17 19:43:23 JST) で `macro.h` に置くことが決まり、解決しました。未了の確認 (MSVC の C++ でポインターがコンパイル エラーになること) は、2026-12-17 にユーザーが char 配列の容量の案件の全体の検証 (WBS 4.14) の実施を承認したため、その案件で行います。

**Recommendation**

推奨: A  
優先した基準: 案件ごとの責任の明確さを優先しました。  
理由: `CPLAT_COUNTOF` の名前 (`CPLAT_` 付き) と置き場所 (`compiler.h`) は、この案件の推奨 ([Q-011](#q-011-新設マクロの置き場所)、[Q-012](#q-012-新設マクロの接頭辞)) と一致しており、見直す点がありません。受入条件の確認は、条件を定めた案件で完了させるほうが、記録が 1 か所にまとまります。Windows 側のセッションへの依頼を 1 回にまとめたい場合は、B が該当します。

**Related**

関連する質問は [Q-020](#q-020-検証方法)、[Q-021](#q-021-char-配列の容量の案件との順序) です。

### Q-024 C23 の属性構文への分岐

**Status**

解決済み

**Question**

新設するマクロに、C23 の属性の構文 (`[[fallthrough]]` など) へ展開する分岐を持たせますか?

**Context**

- **経緯と背景**: 規範は C17 を前提とし、C23 でだけ使える機能を使いません。GCC 8.5 は、C で `[[...]]` の構文を受け付けません (確認済み)。一方、`CPLAT_COUNTOF` は、`__STDC_VERSION__` が 202311L より大きい場合に `_Countof` へ展開する分岐を持ちます。MSVC の C には fallthrough の印がないため、MSVC が C23 の属性に対応した場合は、分岐があると MSVC の C でも印が解釈されます。MSVC の C が C23 の属性に対応しているかどうかは、確かめていません。
- **各案の具体例・コード比較**:

```c
/* 案 B: C23 の分岐を持つ */
#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 202311L)
    #define CPLAT_FALLTHROUGH [[fallthrough]]
#elif defined(COMPILER_GCC)
    #define CPLAT_FALLTHROUGH __attribute__((fallthrough))
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 持たせません。C17 と C++17 で確かめられる分岐だけを実装します。
- ✅ B: 持たせます (`CPLAT_COUNTOF` と同じく、将来の標準への分岐を先に用意します)。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:30:13 JST

**Assessment**

新設するマクロのうち、C23 に標準の属性があるもの (`CPLAT_FALLTHROUGH` → `[[fallthrough]]`) に、`__STDC_VERSION__ >= 202311L` の分岐を持たせます。書式の属性には C23 の標準の属性がないため、分岐はありません。対象は「新設するマクロ」で、改名するだけの既存のマクロ ([Q-013](#q-013-既存マクロの改名の範囲)) には分岐を加えません。この環境のコンパイラは C23 の分岐をコンパイルできないため、分岐の正しさは確かめられません。反映先は LADR-004 です。

**Recommendation**

推奨: A  
優先した基準: 安全 (検証できる経路だけを持つこと) を優先しました。  
理由: この環境のコンパイラでは C23 の分岐をコンパイルできず、正しさを確かめられません。GCC は `__attribute__` の構文をどの標準の指定でも受け付けるため、C23 の分岐がなくても動作は変わりません。`_Countof` の分岐は、MSVC の C でポインターを検出できるという固有の効果があり、事情が異なります。

**Related**

関連する質問は [Q-006](#q-006-fallthrough-マクロの採否)、[Q-007](#q-007-戻り値の無視の警告の採否) です。

### Q-025 属性以外のマクロの置き場所

**Status**

解決済み

**Question**

属性ではないマクロ (`CPLAT_COUNTOF`、`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER`) は、どのヘッダーに置きますか?

**Context**

- **経緯と背景**: [Q-011](#q-011-新設マクロの置き場所) の B で、属性のマクロを新しいヘッダー `cplat/base/attribute.h` に移し、`compiler.h` に判定マクロを残すことが決まりました。[Q-023](#q-023-cplat_countof-の扱い) の補足は「2 ファイルに分ける決定をしたので、適切な場所に置いてください」です。`CPLAT_COUNTOF` は、関数の宣言や文に付ける属性ではなく、式として使うマクロです。[Q-009](#q-009-標準-c-で書ける便利マクロの採否) で置くことにした 3 つのマクロも、式やトークンを作るマクロです。[Q-011](#q-011-新設マクロの置き場所) の B の例では、`compiler.h` に「判定マクロと `CPLAT_COUNTOF`」と書いていました。
- **事実**: `CPLAT_COUNTOF` の実装は、C++、C2y の `_Countof`、GCC と Clang、そのほかの処理系で分岐します。`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER` は、処理系による分岐を持ちません。`compiler.h` は、12 の公開ヘッダーと `platform.h` から取り込まれています。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): 2 ファイル */
#include <cplat/base/attribute.h> /* CPLAT_PRINTF_FORMAT、CPLAT_FALLTHROUGH、CPLAT_FORCE_INLINE など */
#include <cplat/base/compiler.h>  /* 判定マクロ、CPLAT_COUNTOF、CPLAT_STRINGIFY、CPLAT_CONCAT、CPLAT_SIZEOF_MEMBER */
```

```c
/* 案 B: 3 ファイル */
#include <cplat/base/attribute.h> /* 属性のマクロ */
#include <cplat/base/compiler.h>  /* 判定マクロだけ */
#include <cplat/base/macro.h>     /* CPLAT_COUNTOF、CPLAT_STRINGIFY、CPLAT_CONCAT、CPLAT_SIZEOF_MEMBER */
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) `compiler.h` に置きます。`compiler.h` は「判定マクロと、式やトークンを作るマクロ」、`attribute.h` は「宣言や文に付ける属性」を受け持ちます。
- ✅ B: 新しいヘッダー `cplat/base/macro.h` に置き、`compiler.h` には判定マクロだけを残します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:43:23 JST

**Assessment**

新しいヘッダー `cplat/base/macro.h` に、`CPLAT_COUNTOF`、`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER` を置き、`compiler.h` には判定マクロだけを残します。`CPLAT_COUNTOF` は `compiler.h` から `macro.h` へ移ります。ヘッダーは `attribute.h`、`compiler.h`、`macro.h` の 3 つになります。`compiler.h` からほかの 2 つを取り込むかどうかは回答から一意に決まらないため、[Q-028](#q-028-compilerh-からの取り込み) で確認します。反映先は LADR-006 です。

**Recommendation**

推奨: A  
優先した基準: ご回答の「2 ファイルに分ける」との一致と、利用側が取り込むヘッダーの少なさを優先しました。  
理由: `CPLAT_COUNTOF` はすでに `compiler.h` にあり、処理系による分岐を持つため、`compiler.h` の「コンパイラの差異を集約する」役割に当たります。標準の C の 3 つのマクロは 4 つのうち処理系の分岐を持たない側ですが、件数が少なく、別のヘッダーを作るほどの量がありません。B は役割の分担がより明確になりますが、3 ファイルになり、ご回答の 2 ファイルと異なります。

**Related**

関連する質問は [Q-009](#q-009-標準-c-で書ける便利マクロの採否)、[Q-011](#q-011-新設マクロの置き場所)、[Q-023](#q-023-cplat_countof-の扱い) です。

### Q-026 testfw の書式のマクロの新しい名前

**Status**

解決済み

**Question**

testfw の `format_attr.h` の 4 つのマクロ (`PRINTF_ATTR`、`SCANF_ATTR`、`PRINTF_FMT`、`SCANF_FMT`) を、どの名前に改めますか?

**Context**

- **経緯と背景**: [Q-015](#q-015-既存の直書きの移行範囲) の C で、testfw の `format_attr.h` のマクロの名前を、衝突しない名前に改めることが決まりました。新しい名前は回答から一意に決まりません。framework は app を参照しないため、testfw は cplat のマクロを使えず、独自の名前が必要です。
- **事実**: 4 つのマクロは `framework/testfw/include/format_attr.h` で定義され、testfw の `mock_stdio.h` と `test_com.h` が使います (17 行)。app からの使用はありません。testfw の公開ヘッダーには、`TESTFW_` などの共通の接頭辞の慣例はありません。インクルード ガードの `_FORMAT_ATTR_H` は予約識別子で、規範に反するため、名前とあわせて改めます。
- **各案の具体例・コード比較**:

| 現在の名前 | 案 A (推奨) | 案 B |
| --- | --- | --- |
| `PRINTF_ATTR(fmt_index, first_arg)` | `TESTFW_PRINTF_FORMAT(fmt_index, first_arg)` | `TEST_PRINTF_FORMAT(fmt_index, first_arg)` |
| `SCANF_ATTR(fmt_index, first_arg)` | `TESTFW_SCANF_FORMAT(fmt_index, first_arg)` | `TEST_SCANF_FORMAT(fmt_index, first_arg)` |
| `PRINTF_FMT` | `TESTFW_PRINTF_FORMAT_STRING` | `TEST_PRINTF_FORMAT_STRING` |
| `SCANF_FMT` | `TESTFW_SCANF_FORMAT_STRING` | `TEST_SCANF_FORMAT_STRING` |

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `TESTFW_` を付け、cplat の新しい名前と同じ語にします (表の案 A)。
- ➖ B: `TEST_` を付け、cplat の新しい名前と同じ語にします (表の案 B)。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:43:23 JST

**Assessment**

testfw のマクロを `TESTFW_PRINTF_FORMAT`、`TESTFW_SCANF_FORMAT`、`TESTFW_PRINTF_FORMAT_STRING`、`TESTFW_SCANF_FORMAT_STRING` に改めます。予約識別子のインクルード ガード `_FORMAT_ATTR_H` も、規範に従ってあわせて改めます。反映先は LADR-007 です。

**Recommendation**

推奨: A  
優先した基準: 設計の統一 (cplat と同じ語) と、名前から定義元が分かることを優先しました。  
理由: cplat の `CPLAT_PRINTF_FORMAT` などと同じ語にすると、両方を読む人が意味を取り違えません。`TESTFW_` はフレームワークの名前そのもので、定義元が分かります。`TEST_` は、gtest のマクロ (`TEST`、`TEST_F`) や各 app のテストの名前と紛れやすい語です。

**Related**

関連する質問は [Q-003](#q-003-sal-の書式注釈の採否)、[Q-015](#q-015-既存の直書きの移行範囲) です。

### Q-027 標準 C の便利マクロの移行範囲

**Status**

解決済み

**Question**

新設する標準の C のマクロ (`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER`) について、既存の同じ処理を、どの範囲まで置き換えますか?

**Context**

- **経緯と背景**: [Q-015](#q-015-既存の直書きの移行範囲) は処理系の属性の直書きだけを扱っており、[Q-009](#q-009-標準-c-で書ける便利マクロの採否) で置くことにしたマクロの既存の箇所の移行は決まっていません。[Q-016](#q-016-規範での使用の義務づけ) の A で、cplat と cplat に依存する app に新設のマクロの使用を義務づけます。
- **事実**: 既存の同じ処理は次のとおりです (2026-12-17 の確定版に対する `git grep`)。版 1 の調査で挙げた cplat の非公開の `CPLAT_DLL_PP_CAT` は、現在の cplat にはありません。

| 場所 | 現状 | 件数 | cplat への依存 |
| --- | --- | --- | --- |
| override-sample のテスト | `TOSTRING` と `_STRINGIFY` (予約識別子で規範違反) | 1 ファイル | あり |
| porter の製品コード | `sizeof(((type *)0)->member)` | 3 行 | あり |
| struct-meta の生成器の出力 | `sizeof(((type *)0)->member)` | 2 行 | 生成物は cplat に依存しない契約 |
| testfw | `CAT` | 1 か所 | framework は app を参照しない |

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) override-sample のテストと porter の製品コードを置き換えます。struct-meta の生成器の出力と testfw は、cplat に依存できないため、そのままにします。
- ✅ B: A に加えて、struct-meta の生成器の出力も、cplat のマクロを使う形に改めます (生成物が cplat に依存するようになります)。
- ➖ C: 置き換えません。新しく書くコードだけで使います。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:43:23 JST

**Assessment**

override-sample のテストと porter の製品コードに加えて、struct-meta の生成器の出力も `CPLAT_SIZEOF_MEMBER` を使う形に改めます。testfw の `CAT` は、framework が app を参照しないため、そのままにします。回答の検証で、Context の「生成物は cplat に依存しない契約」という記載が誤りであると分かりました。struct-meta の生成コードは、すでに `cplat_hashtable_attach()` を呼び、`libcplat` に依存しています (`app/struct-meta/docs/architecture.md` の永続化イメージの節)。そのため、B による新しい依存の向きの変更はありません。生成器の出力の形を説明している `architecture.md` の記載も、あわせて改めます。反映先は LADR-007 です。

**Recommendation**

推奨: A  
優先した基準: 規範を新設したら既存のコードも同じ変更で移行する方針と、依存の向きの制約に従いました。  
理由: cplat に依存するコードは、義務づけ ([Q-016](#q-016-規範での使用の義務づけ)) の対象になるため、同じ変更で移行しないと規範に反したまま残ります。override-sample の `_STRINGIFY` の規範違反も、この移行で解消します。struct-meta の生成物は cplat に依存しない契約を持ち、testfw は app を参照しないため、置き換えられません。B は、生成物の契約の変更を伴うため、この案件の範囲を超えます。

**Related**

関連する質問は [Q-009](#q-009-標準-c-で書ける便利マクロの採否)、[Q-015](#q-015-既存の直書きの移行範囲)、[Q-016](#q-016-規範での使用の義務づけ) です。

### Q-028 compiler.h からの取り込み

**Status**

解決済み

**Question**

`compiler.h` から、新しいヘッダー `attribute.h` と `macro.h` を取り込みますか?

**Context**

- **経緯と背景**: [Q-011](#q-011-新設マクロの置き場所) の B と [Q-025](#q-025-属性以外のマクロの置き場所) の B で、ヘッダーは 3 つに分かれます。`compiler.h` は判定マクロだけを持ちます。[Q-014](#q-014-旧名の互換定義) の A で、旧名の互換定義は残さず、利用箇所を同じ変更ですべて改めます。
- **事実**: 現在、`compiler.h` は 12 の公開ヘッダーと `platform.h` から取り込まれています。`FORCE_INLINE` などの属性のマクロと `CPLAT_COUNTOF` の利用側は、`compiler.h` (または、それを取り込む公開ヘッダー) を通じてマクロを得ています。char 配列の容量の案件で、`CPLAT_COUNTOF` を使うために `compiler.h` を直接取り込んだファイルもあります (`utf8Test.cc` など)。`attribute.h` と `macro.h` は、判定マクロを使うため、`compiler.h` を取り込みます。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): 取り込まない。使う側が必要なヘッダーを取り込む */
#include <cplat/base/attribute.h> /* CPLAT_PRINTF_FORMAT を使うため */
#include <cplat/base/macro.h>     /* CPLAT_COUNTOF を使うため */
```

```c
/* 案 B: compiler.h の末尾で 2 つを取り込む。利用側は compiler.h だけで済む */
#include <cplat/base/compiler.h> /* 判定マクロ、属性のマクロ、CPLAT_COUNTOF など */
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 取り込みません。マクロを使うファイルが、`attribute.h` または `macro.h` を直接取り込みます。既存の利用箇所は、同じ変更で取り込みを改めます。
- ➖ B: `compiler.h` から 2 つを取り込みます。利用側の取り込みは変えません。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 19:46:11 JST

**Assessment**

`compiler.h` から `attribute.h` と `macro.h` を取り込みません。マクロを使うファイルが必要なヘッダーを直接取り込み、既存の利用箇所の取り込みも同じ変更で改めます。[Q-014](#q-014-旧名の互換定義) の A と整合します。補足はありません。これで全質問が解決しました。反映先は LADR-006 です。

**Recommendation**

推奨: A  
優先した基準: ヘッダーの役割の分担を明確にすることと、旧名の互換定義を残さない方針 ([Q-014](#q-014-旧名の互換定義)) との一貫性を優先しました。  
理由: B では、`compiler.h` を取り込むだけで属性のマクロも使えるため、分けたヘッダーの役割が利用側から見えなくなり、分けた効果が薄れます。B は、分割前の取り込み方を互換のために残す形でもあります。A は利用箇所の取り込みの変更が増えますが、どのマクロをどこから得ているかが明確になります。

**Related**

関連する質問は [Q-011](#q-011-新設マクロの置き場所)、[Q-014](#q-014-旧名の互換定義)、[Q-025](#q-025-属性以外のマクロの置き場所) です。

### Q-029 測定で見つかった属性のない 2 関数

**Status**

解決済み

**Question**

[Q-005](#q-005-書式の属性の付け漏れの扱い) の 6 関数のほかに見つかった、書式の検査の属性のない 2 関数にも、この案件で属性を付けますか?

**Context**

- **経緯と背景**: 作業 WBS の 3.1 で、6 関数に属性を付けた場合の新しい警告を測りました (Linux の GCC。479 の翻訳単位、呼び出しは約 570 か所)。新しく出る警告は 0 件でした。測定の中で、6 関数に含まれていない次の 2 関数にも属性がないことが分かりました。どちらも `va_list` を受け取る形で、属性は `format(printf, 書式の位置, 0)` になります。

| 関数 | 宣言 | 公開の区分 |
| --- | --- | --- |
| `cplat_tracer_vwritef_at` | `app/cplat/prod/include/cplat/trace/tracer.h` | 公開 API |
| `cplat_internal_vformat_path` | `app/cplat/prod/include_internal/cplat/crt/path_format.h` | cplat の内部 |

- **事実**: 同じ形の `cplat_tracer_vwrite_hexf_at` は、6 関数に含まれています。`va_list` の形の属性は、呼び出し側の引数を検査しません。書式の文字列のリテラルの妥当性と、書式を受け取る側の関数の中での `-Wformat-nonliteral` の判定に効きます。新しい警告が出るかは、2 関数を加えて測り直して確かめます。
- **各案の具体例・コード比較**:

```c
/* 案 A: 2 関数にも付ける */
CPLAT_EXPORT int CPLAT_API cplat_tracer_vwritef_at(cplat_tracer *handle, cplat_trace_level level,
                                                   const cplat_utc_time *timestamp,
                                                   CPLAT_PRINTF_FORMAT_STRING const char *format, va_list args)
    CPLAT_PRINTF_FORMAT(4, 0);
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 2 関数にも付けます (付け漏れは 8 関数になります)。新しく出た警告は、同じ案件で直します。
- ➖ B: 公開 API の `cplat_tracer_vwritef_at` だけに付けます。内部の関数は残課題一覧に記録します。
- ➖ C: 付けません。残課題一覧に記録します。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-17 21:25:08 JST

**Assessment**

A を選択しました。補足はありません。`cplat_tracer_vwritef_at` と `cplat_internal_vformat_path` にも属性を付け、付け漏れの対象は 8 関数になります。2 関数に `format(printf, 4, 0)` と `format(printf, 3, 0)` を付けた複製で、宣言と呼び出しを含む cplat の 6 つのソース (`fcntl_format.c`、`path_format.c`、`stdio_format.c`、`sys_stat_format.c`、`unistd_format.c`、`tracer.c`) を、ビルドと同じ警告のフラグで測り直しました。新しい警告は 0 件でした。C++ の呼び出し (`pathFormatTest.cc` の可変長引数の補助関数と、mock の関数ポインターによる呼び出し) は同じ形を再現した確認用のソースで確かめ、警告は 0 件でした。`va_list` を受け取る形の属性は、呼び出し側の書式がリテラルでなくても `-Wformat-nonliteral` を出しません。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: [Q-005](#q-005-書式の属性の付け漏れの扱い) の回答の趣旨 (付け漏れをこの案件ですべて直す) を優先しました。  
理由: 2 関数は 6 関数の調査で見落としたもので、付け漏れである点は同じです。同じ形の `cplat_tracer_vwrite_hexf_at` に付けて `cplat_tracer_vwritef_at` に付けないと、規範に例外が生じます。内部の関数も、書式を組み立てる経路の検査に役立ちます。

**Related**

関連する質問は [Q-005](#q-005-書式の属性の付け漏れの扱い)、[Q-018](#q-018-属性の追加で増える警告の扱い) です。

### Q-030 書式の注釈を関数の定義にも付けるか

**Status**

解決済み

**Question**

`CPLAT_PRINTF_FORMAT_STRING` と `CPLAT_SCANF_FORMAT_STRING` (testfw の `TESTFW_PRINTF_FORMAT_STRING` を含む) を、宣言だけでなく関数の定義にも付けますか?

**Context**

- **経緯と背景**: 最終仕様は、書式の引数の注釈を宣言に付けると定めています。定義に付けるかは定めていません。そのため、現在の実装では定義に付けていません。WBS 4.7 と CI で、次の 2 つの事実が分かりました。
- **事実 1 (MSVC)**: Windows 側のセッションが A-4 の確認用のソースを `/analyze` 付きでコンパイルしたところ、宣言に注釈があり定義にない 3 関数で、C28251 (宣言と定義で注釈が一致しない) が出ました。リポジトリの実際の定義も注釈を持たないため、`/analyze` を有効にすると、注釈を付けた約 35 か所の関数のすべてで同じ警告が出ると見込まれます (cplat 26、testfw 6、porter、struct-meta、override-sample 各 1。数は宣言を grep した件数)。通常のビルドは `/analyze` を使わないため、現在の CI では出ていません。
- **事実 2 (Doxygen)**: CI の実行 50258618840 の docs のジョブで、注釈を付けた関数のうち cplat、porter、struct-meta、override-sample の関数に phantom-shadows-internal の警告が出ました。Doxygen は既定でマクロを展開しないため、宣言の引数は `CPLAT_PRINTF_FORMAT_STRING const char *format`、定義の引数は `const char *format` となり、別の関数として扱われたと考えています。警告が出た関数は、すべて宣言だけに注釈がある関数です。小さな再現ではまだ確定できていないため、定義に付けたあとに `make doxy` で確かめます。
- **どちらの案でも行う修正**: 次の 2 つは仕様の判断を含まない不具合のため、Q とせずに直します。
    - `attribute.h` の Doxygen 用の `#define` の説明 (`/**< */`) が、説明の欠落の検査でマクロと一緒に展開され、引数の説明がないという警告 (cplat で 25 件) になっています。説明を `#define` の前の行に移します。
    - `attribute.h`、`macro.h`、`compiler.h` の節のラベル `usage` が重複しています。ヘッダーごとに異なるラベルにします。
- **各案の具体例・コード比較**:

```c
/* 宣言 (現在と同じ) */
CPLAT_EXPORT int CPLAT_API cplat_snprintf(char *dest, size_t dest_size, CPLAT_PRINTF_FORMAT_STRING const char *format,
                                          ...) CPLAT_PRINTF_FORMAT(3, 4);

/* 案 A: 定義にも同じ注釈を付ける */
int cplat_snprintf(char *dest, const size_t dest_size, CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{

/* 案 B: 定義には付けず、Doxygen の設定 (PREDEFINED) で注釈を空にする */
int cplat_snprintf(char *dest, const size_t dest_size, const char *format, ...)
{
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 定義にも宣言と同じ注釈を付けます。mock の定義も対象にし、規範に「宣言と定義の両方に付ける」と記載します。
- ➖ B: 定義には付けません。Doxygen は、注釈を使う app の Doxyfile の設定で注釈を空にします。MSVC の `/analyze` の C28251 は残課題一覧に記録します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-19 06:09:30 JST

**Assessment**

A を選択しました。補足はありません。`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`、`TESTFW_PRINTF_FORMAT_STRING` を宣言に付けた関数は、定義にも同じ注釈を付けます。mock と stub の定義も対象にし、規範に「宣言と定義の両方に付ける」と記載します。あわせて、`attribute.h` の Doxygen 用の `#define` の説明を前の行へ移し、節のラベル `usage` の重複を解消します。最終仕様の改訂になるため、最終仕様を改め、改めて承認をお願いします。phantom-shadows-internal が解消するかは `make doxy` で確かめ、解消しない場合は原因を調べて報告します。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: 処理系の検査が求める正しい形を優先しました。  
理由: MSVC の SAL は、宣言と定義で注釈がそろっていることを前提とし、そろわない場合を C28251 で警告します。定義にも付ければ、`/analyze` を使うビルドで警告が出ず、Doxygen も宣言と定義を同じ形で読みます。B は、Doxygen の設定を注釈を使う app ごとに持つ必要があり、`/analyze` の警告も残ります。  
重要な制約: 案 A は最終仕様の改訂になるため、回答後に最終仕様を改め、改めて承認をお願いします。

**Related**

関連する質問は [Q-005](#q-005-書式の属性の付け漏れの扱い)、[Q-029](#q-029-測定で見つかった属性のない-2-関数) です。

### Q-031 Doxygen に書式の検査の属性を読ませる方法

**Status**

解決済み

**Question**

宣言の末尾の `CPLAT_PRINTF_FORMAT(...)` と `CPLAT_SCANF_FORMAT(...)` を Doxygen が空として読むように、どこで設定しますか?

**Context**

- **経緯と背景**: [Q-030](#q-030-書式の注釈を関数の定義にも付けるか) で定義にも注釈を付けました。その結果、引数の説明の欠落と節のラベルの重複は消えました。しかし、phantom-shadows-internal の警告は、cplat、porter、struct-meta、override-sample の `doxy_internal.warn` に残りました (cplat 56 行、porter 10 行、struct-meta 12 行、override-sample 3 行)。
- **事実 (原因)**: Doxygen の本番の生成はマクロを展開しません (`framework/doxyfw/Doxyfile` の `MACRO_EXPANSION = NO`)。そのため、宣言の末尾の `CPLAT_PRINTF_FORMAT(3, 4)` が引数の並びの一部 (`(...) FMT(2`) として読まれ、定義と別の関数になります。小さな再現で、属性を空として読ませると宣言と定義が 1 つにまとまることを確かめました。属性を宣言の先頭に置く形は、Doxygen が関数として読まなかったため候補にしません。この案件の前は、属性を `#if defined(COMPILER_GCC)` で囲んで直接書いていたため、Doxygen には見えていませんでした。
- **事実 (現状の仕組み)**: doxyfw は、各 app の `prod/Doxyfile.part.public` と `Doxyfile.part.internal` を共通の `Doxyfile` に連結して実行します。app の依存先 (`APP_DEPS`) は読みません。cjson は `Doxyfile.part.public` に `MACRO_EXPANSION = YES` と `PREDEFINED += "CJSON_PUBLIC(type)=type"` を書いています。汎用層の doxyfw に、個別の app (cplat) のマクロの名前を書くことは規範で禁じられています。
- **各案の具体例・コード比較**:

```text
# 案 A: cplat に設定の断片を 1 つ置き、cplat の属性を使う app が取り込む
# app/cplat/prod/Doxyfile.cplat-attributes (新設)
MACRO_EXPANSION        = YES
EXPAND_ONLY_PREDEF     = YES
PREDEFINED            += "CPLAT_PRINTF_FORMAT(format_index, first_arg_index)=" \
                         "CPLAT_SCANF_FORMAT(format_index, first_arg_index)=" \
                         CPLAT_PRINTF_FORMAT_STRING= CPLAT_SCANF_FORMAT_STRING=
# app/porter/prod/Doxyfile.part.internal など (各 app に 1 行)
@INCLUDE               = ../../cplat/prod/Doxyfile.cplat-attributes

# 案 B: 各 app の Doxyfile.part に、上の 3 つの設定を直接書く (cjson と同じ方式)

# 案 C: doxyfw の本番の生成でもマクロを展開する (説明の欠落の検査と同じ設定)
# framework/doxyfw: MACRO_EXPANSION = YES、EXPAND_ONLY_PREDEF = NO、
# INCLUDE_PATH に自分の include と依存先 (APP_DEPS) の include を加える
```

- **各案の影響**:
    - 案 A: マクロの一覧は cplat の 1 か所です。cplat の属性を使う app (今は cplat、porter、struct-meta、override-sample) の Doxyfile.part に 1 行ずつ足します。doxyfw の連結の後に `@INCLUDE` の相対パスが解決できるかは、実装の最初に確かめます。
    - 案 B: 設定が app ごとに重複し、マクロを足すたびにすべての app を直します。
    - 案 C: app ごとの設定は要りません。ただし、doxyfw に依存先を読む仕組みを新しく作ります。すべての app の文書で、`CPLAT_EXPORT` などのマクロが展開されて関数の表示が変わります。すべての app で `make doxy` の確かめが要り、作業の範囲は最も大きくなります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) cplat に設定の断片を置き、cplat の属性を使う app の Doxyfile.part が `@INCLUDE` で取り込みます。`@INCLUDE` が使えない場合は、改めて相談します。
- ➖ B: 各 app の Doxyfile.part に、属性を空にする設定を直接書きます。
- ➖ C: doxyfw の本番の生成でもマクロを展開し、依存先の include を読む仕組みを doxyfw に加えます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-19 09:17:48 JST

**Assessment**

A を選択しました。補足はありません。cplat に Doxygen の設定の断片 `app/cplat/prod/Doxyfile.cplat-attributes` を新設し、`MACRO_EXPANSION = YES`、`EXPAND_ONLY_PREDEF = YES` と、4 つのマクロを空にする `PREDEFINED +=` を置きます。cplat の属性を使う app (cplat、porter、struct-meta、override-sample) の `Doxyfile.part.public` と `Doxyfile.part.internal` に、`@INCLUDE = ../../cplat/prod/Doxyfile.cplat-attributes` を 1 行ずつ足します。doxyfw は `app/<name>/prod` で Doxygen を実行するため、この相対パスで解決できることを、一時ディレクトリの再現で確かめました (宣言の argsstring が `(const char *fmt,...)` になり、属性が空として読まれました)。最終仕様の改訂になるため、最終仕様を改め、改めて承認をお願いします。反映先は LADR-002 です。

**Recommendation**

推奨: A  
優先した基準: マクロを定義する cplat が、Doxygen での読み方も 1 か所で持つことを優先しました。  
理由: 汎用層の doxyfw に cplat の名前を書かずに済み、マクロの一覧の重複も生じません。C は根本的ですが、すべての app の文書の表示を変えるため、この案件の範囲を大きく超えます。  
重要な制約: どの案も最終仕様の改訂になるため、回答後に最終仕様を改め、改めて承認をお願いします。

**Related**

関連する質問は [Q-030](#q-030-書式の注釈を関数の定義にも付けるか) です。
