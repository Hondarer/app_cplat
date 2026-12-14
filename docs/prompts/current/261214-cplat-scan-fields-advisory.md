<!--
生成元: agree-before-implement スキルを参考に作成
文書種別: アドバイザリ (advisory)
最終更新日時: 2026-12-14 20:53:30 JST
最終更新エージェント: agy / セッション ID: 19cfb050-966c-456b-98e3-b31d864d1c54
稼働 OS: Linux (WSL)
上流文書: 対話での cplat 調査依頼
下流文書: 261214-cplat-scan-fields-backlog.md (未作成・削除の場合あり)
再開手順: agree-before-implement の SKILL.md を環境内で探索して読み込み、BL-001 を起点に新規案件として検討してください。対策元の残課題一覧を保持し、継続作業の進捗を記録してください。
-->

# 261214 cplat の空白区切り行解析 アドバイザリ

## ユーザーから提示された課題

ユーザーは、空白区切りの定義行を複数の変数へ読み込む際に、幅のない `%s` では格納先を越えて書き込むおそれがあり、`%20s` では配列容量と幅の二重管理が必要になると指摘しました。既存の cplat で二重管理を避けられるか、どのような API なら安全かつ簡潔に記述できるかを質問しました。

## 本文書の位置付けと合意状態

**最終仕様はユーザーと未合意です**。

本文書には、ユーザーの問題提起に対する AI の調査結果、技術的見解、比較評価、推奨案を記録しています。型付き API の採否、関数名とマクロ名、対応する型、解析失敗時に全出力を維持する動作は、今後ユーザーと検討する事項です。実装に先立ち、対応範囲、仕様、受け入れ条件についてユーザーと合意してください。

## 現行の cplat_sscanf では読み取り幅を呼び出し側が管理する

2026-12-14 に cplat の公開ヘッダー、実装、テストを調べました。文字列の格納容量から `sscanf` の読み取り幅を自動的に決定する仕組みは見つかりませんでした。

固定形式の定義行なら、既存の `cplat_strtok_r`、`cplat_strcpy`、`cplat_parse_uint16` を組み合わせて読み取り幅の二重管理を解消できます。初回の推奨は型付き API の追加でした。既存関数による実測を踏まえ、まず固定形式で試し、複数の利用箇所で項目数の検査や一括更新が重複する場合に型付き API を共通化する案を推奨します。既存の `cplat_sscanf` は固定幅や部分変換を使う処理のために維持します。

### 公開 API と実装

[文字列操作の公開ヘッダー](../../../prod/include/cplat/crt/string.h) には、次の関数があります。宣言例ではエクスポート指定、呼び出し規約、属性を省略しています。

```c
int cplat_sscanf(const char *buffer, const char *format, ...);
int cplat_vsscanf(const char *buffer, const char *format, va_list args);
```

[文字列操作の実装](../../../prod/libsrc/cplat/crt/string.c) で、`cplat_sscanf` は可変長引数を `cplat_vsscanf` に渡します。その先は標準ライブラリへの委譲です。

```c
int cplat_vsscanf(const char *buffer, const char *format, va_list args)
{
    return vsscanf(buffer, format, args);
}
```

Doxygen は `%s`、`%S`、`%[` に対して格納先の容量より小さい幅を指定するよう求めています。`%c` と `%C` は終端を追加しません。GCC 用の書式検査属性はありますが、格納先の容量を実行時に渡す引数はありません。[公開 API の逆引き](../../api-cheatsheet.md) でラッパーを選んだ後も、呼び出し側で幅の管理が必要です。

[文字列操作の単体テスト](../../../test/src/libcplatTest/crt/stringTest/stringTest.cc) の `sscanf_reads_three_tokens` でも幅を直接指定しています。

```c
cplat_sscanf("one two three", "%7s %7s %7s", token1, token2, token3);
```

同じファイルに、入力不足時の変換数、連続する空白とタブ、`%3s` での読み取り幅、`va_list` 版の幅指定を確認するテストがあります。

## 幅を指定しても 1 項目を 2 項目として読み取る場合がある

`%s` には格納先の容量が伝わりません。幅を省略すると、長い入力で境界外書き込みが起こり得ます。`%20s` は本文を最大 20 バイト読み、その後に終端 NUL を書くため、少なくとも 21 バイトの領域が必要です。配列の容量を定数にしても、書式中の 20 を更新し忘れる可能性があります。

```c
#define SAMPLE_NAME_SIZE 4U
#define SAMPLE_VALUE_SIZE 4U

char name[SAMPLE_NAME_SIZE];
char value[SAMPLE_VALUE_SIZE];

int count = cplat_sscanf(line, "%3s %3s", name, value);
```

入力例を比較します。区切りのない `"abcdef"` について、Linux/GCC で標準の `sscanf` と既存の `cplat_sscanf` の両方を実行し、いずれも変換数 2、`"abc"` と `"def"` になりました。Windows は未検証です。

Table: 4 バイトの配列 2 個に対する幅指定の結果

| 入力 | 空白区切りの項目数 | 変換数 | name | value |
| --- | --- | --- | --- | --- |
| `"abc def"` | 2 | 2 | `"abc"` | `"def"` |
| `"abcdef"` | 1 | 2 | `"abc"` | `"def"` |

最初の `%3s` は 3 バイトで止まります。書式内の空白は入力の空白が 0 個でも一致するため、次の `%3s` が同じ項目の残りを読み取ります。戻り値が期待する変換数と一致しても、項目の境界や行末までの消費は確認できません。

定義行の解析では、容量と幅の二重管理に加え、長すぎる項目、意図しない分割、項目数の過不足、数値の範囲超過、失敗時の部分的な出力更新を考慮する必要があります。

### 標準の書式からは格納先の容量を渡せない

[WG14 の C11 公開草案 N1570](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf) の 7.21.6.2 と 7.21.6.7、および [POSIX の fscanf](https://man7.org/linux/man-pages/man3/fscanf.3p.html) から次の点を確認できます。

- `scanf` 系の `%*s` の `*` は代入の抑止です。`printf` 系のように読み取り幅を別の引数から取得する指定には使えません。
- 変換結果を格納先の型で表現できない場合、動作は未定義です。したがって、`%hu` で読み取った後に範囲を調べる方法では、範囲外の数値を安全に拒否できません。
- POSIX では `%ms` で文字列の領域を動的に確保できます。呼び出し側で解放が必要になり、固定配列への格納上限や項目数は別に検査します。C17 と MSVC に共通の前提にはできません。

## 既存 API だけで固定形式を解析する例

次の例は、改行を取り除いた NUL 終端の作業用コピーを受け取ります。空白とタブを区切りにし、名前、アドレス文字列、十進の番号だけを許します。入力原文が必要なら、元の行と別の領域を用意します。`work` と `out` は重ならないことが前提です。例の小さな配列は境界値を試すためのものです。

```c
#define SAMPLE_ERR_FIELD_COUNT (-10001)

typedef struct
{
    char name[4];
    char addr[16];
    uint16_t port;
} sample_row;

static int parse_row(char *work, sample_row *out)
{
    sample_row tmp = {0};
    if (work == NULL || out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    char *state = NULL;
    char *name = cplat_strtok_r(work, " \t", &state);
    char *addr = cplat_strtok_r(NULL, " \t", &state);
    char *port = cplat_strtok_r(NULL, " \t", &state);

    if (name == NULL || addr == NULL || port == NULL || cplat_strtok_r(NULL, " \t", &state) != NULL)
    {
        return SAMPLE_ERR_FIELD_COUNT; /* この例だけで使う項目数エラー */
    }

    int rc = cplat_strcpy(tmp.name, sizeof tmp.name, name);
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(tmp.addr, sizeof tmp.addr, addr);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint16(&tmp.port, port, 10);
    }
    if (rc == CPLAT_OK)
    {
        *out = tmp;
    }
    return rc;
}
```

`SAMPLE_ERR_FIELD_COUNT` は試験例専用の値です。数値型の範囲だけを検査しており、アドレスの妥当性や、サービスが許すポート番号の範囲は検査しません。必要なら構造体を代入する前に追加します。構造体の代入は失敗時の部分更新を防ぐためのもので、別スレッドからの同時アクセスを同期する機能はありません。

### Linux での実測

2026-12-14 に Linux (WSL)、GCC 8.5.0、C17、既存の `app/cplat/prod/cbin/libcplat.so` (SHA-256 先頭 12 桁 `910be187b4a6`) で実行しました。出力の初期値は `"old"`、`"init"`、42 です。ソースとバイナリの版の一致は未確認です。

Table: 固定形式の解析結果

| 入力例 | 結果 | 出力 |
| --- | --- | --- |
| `abc 192.168.1.10 65535` に行頭と末尾の空白、項目間のタブと空白を追加 | `CPLAT_OK` | `abc`、`192.168.1.10`、65535 |
| `abcd x 1` | `CPLAT_ERR_BUFFER_TOO_SMALL` | 初期値を維持 |
| `abc x 65536`、`abc x 99999`、`abc x -1` | `CPLAT_ERR_OUT_OF_RANGE` | 初期値を維持 |
| `abc x 80x` | `CPLAT_ERR_INVALID_INTEGER` | 初期値を維持 |
| 空行、`abc x`、`abc x 80 extra` | `SAMPLE_ERR_FIELD_COUNT` | 初期値を維持 |
| `abc x +80`、`abc x 0` | `CPLAT_OK` | 番号はそれぞれ 80、0 |

`+80` も変換できるため、数字だけを認めるなら変換前に表記を検査します。`cplat_parse_double` も [公開仕様](../../../prod/include/cplat/crt/stdlib.h) 上、指数表記、16 進浮動小数、`inf`、`nan` を許容します。有限値や十進表記だけを許すかはファイル形式の判断です。

### 行の取得と項目の解析を分ける

[行入力の公開仕様](../../../prod/include/cplat/crt/stdio.h) と [実装](../../../prod/libsrc/cplat/crt/stdio.c) を確認しました。`cplat_fgets` は容量を使い切り、末尾が LF ではなく EOF も未検出のとき、先頭に NUL を書いて `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。残りはストリームに残ります。取得済みの断片は NUL 終端文字列として利用できません。

前節と同じ Linux 環境と既存の `libcplat.so` で、各入力を `tmpfile` に書き込み、先頭へ戻して `cplat_fgets` を 2 回呼び出しました。以下は実測結果です。

Table: 4 バイトの配列で同じストリームを続けて 2 回読んだ結果

| ストリームの内容 | 1 回目 | 2 回目 |
| --- | --- | --- |
| `"ab\n"` | 成功、`"ab"` | EOF |
| `"abc\nnext\n"` | 容量不足 | 成功、空文字列 |
| `"abc"` (改行なし) | 容量不足 | EOF |
| `"abcd\n"` | 容量不足 | 成功、`"d"` |
| `"ab\r\n"` | 容量不足 | 成功、空文字列 |

本文の上限を M バイトとするなら、CRLF を変換せずに読む環境では本文、CR、LF、終端用に M + 3 バイトを用意し、改行を除いた本文長も別に検査する案があります。容量不足のときは、十分な大きさの作業領域で行末または EOF まで読み捨て、エラーは 1 行につき 1 回だけ報告します。読み取りエラーが起きたら処理を中止します。長い行を連結して受け付けたい場合は、断片と取得長を保持できる読み取り方法を選びます。

行中の NUL を禁止して検出する場合は、読み取ったバイト数を取得して終端を付ける前に検査する必要があります。`strlen` を使う現在の行入力や NUL 終端文字列だけを受け取る解析 API では、最初の NUL より後のデータを判定できません。

## 読み取り幅と項目境界を扱う 4 方式の比較

以下は初回調査で比較した 4 案です。既存 API の組み合わせを基準に、固定書式が必要か、複数形式に共通する検査をどこまで提供するかで選択します。

### 案 A プリプロセッサで読み取り幅を文字列化する

```c
#define SAMPLE_NAME_MAX_LEN 20
#define SAMPLE_NAME_SIZE (SAMPLE_NAME_MAX_LEN + 1U)
#define STRINGIFY_IMPL(x) #x
#define STRINGIFY(x) STRINGIFY_IMPL(x)

char name[SAMPLE_NAME_SIZE];
cplat_sscanf(line, "%" STRINGIFY(SAMPLE_NAME_MAX_LEN) "s", name);
```

本文上限が接尾辞のない十進整数のマクロなら `"%20s"` を生成できます。一方、次のように配列容量を基準にすると、文字列化の前に引き算は実行されません。

```c
#define SAMPLE_NAME_SIZE 21U
STRINGIFY(SAMPLE_NAME_SIZE - 1)
```

結果は `"21U - 1"` です。`sizeof` や算術式から幅を得たい場合には使えません。書式の検査を維持しやすい一方で、項目の分割は防げません。

### 案 B 実行時に書式文字列を生成する

```c
char name[SAMPLE_NAME_SIZE];
char format[FORMAT_SIZE];

int n = snprintf(format, sizeof(format), "%%%zus", sizeof(name) - 1U);
if (n >= 0 && (size_t)n < sizeof(format))
{
    int count = cplat_sscanf(line, format, name);
    /* count と入力の残りを別途検査する。 */
}
```

配列容量から幅を導出できますが、書式用の領域と生成失敗・切り詰めの検査が必要です。実行時に作る書式はコンパイラが引数との対応を検査しにくく、項目の分割も残ります。例は幅の生成部分だけを示しています。

### 案 C sscanf_s 相当の API に容量を渡す

```c
cplat_sscanf_s(line, "%s %d %s",
               name, sizeof(name),
               &port,
               address, sizeof(address));
```

Microsoft の `sscanf_s` に近い呼び出し形式を想定した仮の API です。この例の `port` は `int`、容量引数は `size_t` を想定しています。後述の案 D では項目順と数値型を変えています。

[Microsoft の sscanf_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/sscanf-s-sscanf-s-l-swscanf-s-swscanf-s-l?view=msvc-170) の実際の容量引数は `unsigned` です。64 bit 環境の `size_t` をそのまま渡すと型が一致しません。上の例は cplat 向けの仮仕様です。Microsoft 版に委譲する設計なら、変換前に `UINT_MAX` 以下であることを確認します。

[Microsoft の幅指定の説明](https://learn.microsoft.com/en-us/cpp/c-runtime-library/scanf-width-specification?view=msvc-170) では、幅を省略して項目全体が収まらなければ格納しません。一方、幅を指定すると項目の先頭だけを読めるため、項目境界の問題が残ります。容量引数は終端を含み、文字列の幅は終端を除きます。

従来の書式に慣れた利用者には簡潔です。Linux/GCC と Windows/MSVC で同じ動作を保証するには、書式解析や互換処理が必要になります。可変長引数では容量引数の指定漏れや型の誤りが未定義動作につながり得ます。標準の scanf 用の書式検査をそのまま使えず、対応する変換指定が増えるほど実装と試験が複雑になります。従来の書式との類似性を優先する場合の候補です。

#### 容量引数から読み取り幅を自動挿入して標準 sscanf へ委譲する実装の制約

Linux と Windows の共通実装として、可変長引数で受け取った容量 (終端 NUL 込み) から書式文字列へ読み取り幅 (`%31s` 等) を自動設定し、標準の `sscanf` または `vsscanf` へ委譲する案も考えられます。しかし、この実装方式には次の構造的な制約があります。

- **標準の `va_list` から容量引数だけを間引いて `vsscanf` へ渡せない**: 書式を `"%31s %d %63s"` へ書き換えても、元の `va_list` には容量引数が残っているためそのまま `vsscanf` へ渡せません。C 標準には `va_list` の途中から特定引数を除外して再構築する手段がないため、変換指定ごとに書式を分解して `sscanf` を 1 項目ずつ呼び出すか、最大引数数を固定して配列へ詰め替え `switch` で展開する必要があります。いずれの方式でも、長さ修飾子、`%*` (代入抑止)、`%c`、`%[...]`、`%%` を正確に解釈する書式パーサーの大部分を自前実装することになります。
- **コンパイラの書式検査が効かず、容量引数の渡し忘れが致命的な未定義動作になる**: GCC/Clang の `__attribute__((format(scanf, ...)))` は標準 `scanf` の引数並びしか検証できないため、容量引数を挟む独自規約には適用できません。呼び出し側が容量を 1 つ書き忘れた場合 (例: `cplat_sscanf_s(line, "%s %s", a, b)`)、コンパイル時に検出できず、後続のポインター引数 (`b`) の値がバッファー容量として解釈され、境界外書き込みにつながります。
- **幅の自動設定だけでは項目境界、数値範囲、部分更新の課題が残る**: 容量から幅を自動挿入して標準 `sscanf` へ委譲すると幅指定ありの変換になるため、`"abcdef"` のような長い項目を `"abc"` と `"def"` に分割して受理してしまい、容量超過をエラーとして拒否できません。また、数値の範囲超過による未定義動作や、後半の項目が失敗した際に先行出力が書き換わったままになる問題も、標準 `sscanf` への委譲では解消しません。
- **書式仕様のエッジ ケースが増えて誤用を招きやすい**: 呼び出し側がすでに幅を指定していた場合 (`"%10s"` と容量 `32`) の優先規則、代入抑止 (`%*s`) における容量引数の要否、終端 NUL を付けない `%c` や `%[...]` を対象に含めるかといった規約をすべて定める必要があります。

任意の書式文字列の表現力を保ちつつ安全化したい場合であっても、可変長引数へ容量を混在させる方式より、書式文字列と型・容量を束ねた構造体配列を渡す形式のほうが、型安全性の検証と実装の保守性の面で有利です。

### 案 D 空白区切り専用の型付き API で解析する

調査時の利用イメージは、行に続けて格納先を列挙する形式です。

```c
#define SAMPLE_NAME_SIZE 32U
#define SAMPLE_ADDRESS_SIZE 64U

char name[SAMPLE_NAME_SIZE];
char address[SAMPLE_ADDRESS_SIZE];
uint16_t port;

int result = CPLAT_SCAN_FIELDS(line,
                              CPLAT_SCAN_STRING(name),
                              CPLAT_SCAN_STRING(address),
                              CPLAT_SCAN_UINT16(&port));
```

入力が `server01 192.168.1.10 8080` なら、`name` に `"server01"`、`address` に `"192.168.1.10"`、`port` に整数の 8080 を格納します。アドレスはこの例では文字列として扱います。

書式文字列を省略し、項目ごとに格納先と変換方法を指定します。配列容量を変更しても読み取り幅の変更は不要です。任意の scanf 書式を扱う用途には既存 API を使います。

### 方式ごとの評価

調査時の相対評価です。◎ は特に適する、○ は対応しやすい、△ は制約や追加対策がある、× は方式単体では満たせないことを表します。案 C と案 D は想定する仕様に基づく評価で、実装の検証結果ではありません。

Table: 空白区切りの定義行に対する方式別の評価

| 評価項目 | 既存 API の組み合わせ | A 文字列化 | B 書式生成 | C sscanf_s 相当 | D 型付き解析 |
| --- | --- | --- | --- | --- | --- |
| 容量の一元管理 | ◎ | △ | ○ | ○ | ◎ |
| 利用側の簡潔さ | △ | △ | △ | ○ | ◎ |
| 文字列の容量超過の検出 | ◎ | × | × | ○ | ◎ |
| 項目境界の保証 | ◎ | × | × | △ | ◎ |
| 数値の範囲検査 | ◎ | × | × | △ | ◎ |
| 実装の容易さ | ○ | ◎ | ○ | △ | ○ |
| 既存の cplat API の活用 | ◎ | ○ | ○ | △ | ◎ |
| 任意の scanf 書式への対応 | × | ◎ | ◎ | ○ | × |

固定形式の例では、必要な検査を利用側で書くため、利用箇所ごとに同じ検査を繰り返すと保守負担が増えます。案 D はこの負担を共通関数に移せますが、型検査、作業領域の管理、C と C++ の両方で使える呼び出し方法の設計が加わります。評価記号の合計だけでは採否を判断できません。

## 案 D の基本 API と呼び出し用マクロ

型、格納先、容量を構造体にまとめ、基本関数に配列と要素数を渡します。呼び出し側が項目を直接列挙する形式には大文字のマクロ名を使い、基本関数と区別します。以下は設計例です。

```c
typedef enum
{
    CPLAT_SCAN_TYPE_STRING,
    CPLAT_SCAN_TYPE_INT,
    CPLAT_SCAN_TYPE_UINT16,
    CPLAT_SCAN_TYPE_DOUBLE
} cplat_scan_type;

typedef struct
{
    cplat_scan_type type;
    void *dest;
    size_t size;
} cplat_scan_field;

int cplat_scan_fields(const char *line,
                      const cplat_scan_field *fields,
                      size_t field_count);
```

基本関数を直接使う場合は、次のように項目の配列を用意します。

```c
const cplat_scan_field fields[] = {
    CPLAT_SCAN_STRING(name),
    CPLAT_SCAN_STRING(address),
    CPLAT_SCAN_UINT16(&port)
};

int result = cplat_scan_fields(line, fields,
                               sizeof(fields) / sizeof(fields[0]));
```

呼び出し用マクロで配列の構築と項目数の計算をまとめる案です。

```c
if (CPLAT_SCAN_FIELDS(line,
                      CPLAT_SCAN_STRING(name),
                      CPLAT_SCAN_STRING(address),
                      CPLAT_SCAN_UINT16(&port)) != CPLAT_OK)
{
    /* 定義行のエラー処理 */
}
```

基本関数は可変長引数を直接解釈しません。ただし `void *` に変換した後では、実際の出力型は確認できません。各マクロや補助関数で型の不一致をどこまで検出できるか、引数の二重評価を避けられるかを検証する必要があります。

### 配列とポインターを区別する

```c
char name[32];
char *ptr = name;
```

`sizeof(name)` は 32 です。ポインターが 8 バイトの環境では `sizeof(ptr)` は 8 です。ポインターの値から格納先の容量は求められません。仮引数に書いた `char name[]` も関数内ではポインターとして扱われます。

- `CPLAT_SCAN_STRING(name)` は実配列から終端込みの容量を取得します。
- `CPLAT_SCAN_STRING_BUFFER(ptr, capacity)` は呼び出し側が実際の容量をバイト単位で渡します。

配列用マクロにポインターを渡した場合は、可能な限りコンパイル時に拒否します。C17 と C++ の双方で、GCC と MSVC の検査方法、マクロ展開後の配列の寿命を確認します。

### 共通化する場合の最小構成

対象が文字列と十進整数だけなら、まず出力型を限定し、配列と件数を取る基本関数を検証します。型ごとの初期化関数に `uint16_t *` などの型を指定すると、`void *` に変換する前に不一致を検出しやすくなります。配列専用マクロの誤用を対象環境で防げなければ、ポインターと明示容量を渡す形式を基本にします。

入力を変更しない API では、項目境界を指すポインターだけを `cplat_parse_*` に渡すと後続の項目まで変換対象になります。行の作業用コピーを分割する案と、必要な項目だけを終端付きで複製する案を比較します。入力長、項目数、作業領域の上限と確保失敗時の結果も決めます。出力同士の重なりは保証の対象外とするか検査して拒否するかを決めます。

## 既存の文字列操作と数値変換の再利用

[文字列操作](../../../prod/include/cplat/crt/string.h) と [数値変換](../../../prod/include/cplat/crt/stdlib.h) に再利用の候補があります。

Table: 既存 API の用途と制約

| API | 用途と注意点 |
| --- | --- |
| `cplat_strtok_r` | 再入可能な分割。Linux では `strtok_r`、Windows では `strtok_s` を使用。入力を書き換えるため、元の行を保持するには作業用のコピーが必要 |
| `cplat_strcpy` | 終端込みの容量を検査。不足時は `CPLAT_ERR_BUFFER_TOO_SMALL` を返し、宛先の先頭に NUL を書く |
| `cplat_strncpy` | 容量不足でも切り詰めて成功を返すため、長すぎる項目を拒否する用途には不向き |
| `cplat_parse_int` | int への変換と範囲検査 |
| `cplat_parse_int32` | 32 bit 符号付き整数への変換 |
| `cplat_parse_uint16` | 16 bit 符号なし整数への変換 |
| `cplat_parse_uint64` | 64 bit 符号なし整数への変換 |
| `cplat_parse_double` | 浮動小数点数への変換 |

数値変換では、項目全体が数値として解釈できるか、対象型の範囲に収まるかを検査できます。例えば十進数のポート番号には `cplat_parse_uint16(&temporary_port, token, 10)` を使えます。整数の基数や浮動小数点数の許容範囲は定義ファイルの仕様に合わせます。

## 行全体の検証に成功した場合だけ出力を更新する案

以下は読み込み側と解析側を合わせた動作案です。行末の処理は読み込み側が担当します。既存 API の例では呼び出し側が原文を保持し、`parse_row` は作業用コピーを書き換えます。案 D では `const char *line` を受け取る解析関数が原文を保持します。

Table: 空白区切りの定義行に対する動作案

| 入力や条件 | 提案する動作 |
| --- | --- |
| 行頭、行末、連続する空白 | 許容する |
| タブ | 区切りとして許容する |
| CRLF、LF | 行末として許容する |
| 文字列の本文長が格納容量以上 | 終端を格納できないため行全体を拒否する |
| 項目不足、項目過剰 | どちらもエラーにする |
| 数値の範囲超過、数値中の不正な文字 | 項目全体を検査し、行全体を拒否する |
| 解析失敗 | すべての出力変数の値を維持する |
| 入力行 | 成功時も失敗時も変更しない |

例えば `server01 192.168.1.10 99999` の最後の値は `uint16_t` の範囲を超えます。この場合は `port` に加え、先に解析した `name` と `address` も更新しません。

1. 読み込み側で 1 行を最後まで取得できたか確認します。`cplat_fgets` が容量不足を返した場合は、行末まで読み捨ててその行をエラーにします。断片を個別の定義として渡すと、解析側だけでは分割を検出できません。
2. 元の行を保持して各項目の終わりまで調べ、項目数と文字列容量を検査します。数値は一時領域へ変換します。`cplat_strcpy` は失敗時にも宛先を変更するため、この段階で最終出力へ直接コピーしません。
3. 全項目と行末の検証が完了し、以後の処理が失敗しないことを確認してから、文字列と数値を各変数へ反映します。

## 継続検討で決める事項と試験例

成功時に `CPLAT_OK` を返す案を前提に、項目数、容量不足、数値形式、範囲超過をどの結果コードで区別するか、失敗した項目番号を返すかを決めます。空行、コメント、引用符、作業領域の確保方法、入力と出力の領域が重なる場合の扱いも未決定です。

- 本文長が容量より 1 バイト短い場合は終端まで格納できること、容量と同じ場合は拒否することを確認します。
- `"abc def"`、`"abcdef"`、`"abcd ef"`、`"abc def ghi"` を 4 バイトの配列 2 個で比較し、正常、項目不足、容量超過、項目過剰を検証します。`"abcdef"` は容量も超えるため、項目不足だけの試験には `"abc"` も使います。
- 最終項目を `65535`、`65536`、`99999`、`80x` に変え、十進数の `uint16_t` の境界と完全な変換を確認します。失敗時は全出力と元の入力行を比較します。
- Linux/GCC と Windows/MSVC で配列用とポインター用の呼び出しを検証し、既存の固定幅入力、部分変換、可変長引数版の動作も確認します。
