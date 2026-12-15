<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-15 19:30:02 JST
最終更新エージェント: claude code (Fable)
稼働 OS: Linux (WSL)
上流文書: `261215-cplat-scan-fields-overview.md`、`261215-cplat-scan-fields-discussion.md`、`261215-cplat-scan-fields-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261215 cplat 空白区切り行解析 最終仕様

## 目的と方針

文字列から項目を取り出す処理を、「空白で項目に分け、項目ごとに複製または数値へ変換する」方式に統一します。項目全体が格納先に収まる場合だけ受理し、項目の途中で切って次の項目へ回す読み方はエラーにします。

cplat には、容量を検査する複製 (`cplat_strcpy`) と、項目全体と型の範囲を検査する数値変換 (`cplat_parse_*`) がすでにあります。この案件では、足りない部品を追加し、危険な経路を閉じます。

- 空白区切りの項目分割の 2 関数を追加します。
- 下限と上限を引数に取る整数変換の 17 関数を追加します。
- 結果コード `CPLAT_ERR_MULTIPLE_LINES` を追加します。
- 行のコメントを取り除く関数と、空行を判定する関数の 2 関数を追加します。
- コマンド ラインの引数解析 (argparser) の整数の値に、下限と上限を指定できるようにします。値の型に `int64_t` と `uint64_t` を加えます。
- 引数解析に、項目が指定されたかを問い合わせる関数を追加します。
- `cplat_sscanf` と `cplat_vsscanf` は残し、用途を固定幅の数値と区切り文字の照合に絞ります。境界外へ書き込む書式は実行時に拒否します。
- 標準入力とストリームから直接読む `cplat_scanf`、`cplat_vscanf`、`cplat_fscanf`、`cplat_vfscanf` を廃止します。
- 第一者の既存コードのうち、scanf 系の呼び出し、手書きの空白区切りの分割、`strtoul` などの直接呼び出し、`cplat_parse_*` の後に利用側で範囲を検査している箇所、引数解析の後に利用側で範囲を検査している箇所を移行します。

> [!NOTE]
> 検査の対象は、読み込み済みの 1 行 (NUL で終わる文字列) です。標準入力やファイルは、`cplat_line_buffer_read` で 1 行を読んでから解析します。

次のものは追加しません。

- `sscanf_s` 相当の関数。容量の引数を書き忘れてもコンパイル エラーにならず、境界外への書き込みにつながるためです。
- 項目の位置と長さを返す形の分割。NUL で終わらない項目を受け取る複製と数値変換の関数が、別に必要になるためです。
- 書式を使わない型付きの一括解析と、`%ms` (領域を自動で確保する POSIX の拡張)。
- 引用符とエスケープの解釈、16 進のバイト列の解析。項目分割とコメントの除去のどちらも、引用符とエスケープを解釈しません。
- `#` 以外のコメントの開始文字 (`;` など)。
- 引数解析の使用方法の表示への、範囲の表示。

## 入力の形と手段の使い分け

入力の形から、使う手段が 1 つに決まります。この表を cplat のコーディング規範に記載します。

Table: 入力の形と使う手段

| 入力の形 | 例 | 使う手段 |
| --- | --- | --- |
| 項目の間に必ず 1 文字以上の空白があり、項目自身は空白を含まない | `server01 192.168.1.10 8080` | `cplat_line_split_fields` または `cplat_line_next_field` で分けた後、`cplat_strcpy` と `cplat_parse_*` |
| 区切りなしで隣り合う固定幅の数値や、決まった位置の区切り文字 | `12345678-1234-1234-1234-123456789abc`、`20261215` | `cplat_sscanf` と、幅付きの数値の変換指定 |
| 空白以外の文字で区切られた項目 | `key=value`、`a,b,c` | `cplat_strtok_r` で分けた後、`cplat_strcpy` と `cplat_parse_*` |

## 空白区切りの項目分割

### 項目と空白の定義

項目は、空白を含まない 1 バイト以上の並びです。項目を区切る空白は、次の 5 文字に固定します。

Table: 項目を区切る空白

| 文字 | 値 |
| --- | --- |
| 半角空白 | 0x20 |
| タブ (`\t`) | 0x09 |
| 垂直タブ (`\v`) | 0x0B |
| 改ページ (`\f`) | 0x0C |
| 復帰 (`\r`) | 0x0D |

- 判定は cplat の実装が持つ固定の集合で行い、標準関数の `isspace` を呼びません。ロケールの設定によって結果は変わりません。
- 0x80 以上のバイトは空白として扱いません。UTF-8 の文字の途中で分割することはありません。全角空白 (U+3000) は項目の一部です。
- 連続する空白は 1 つの区切りです。行頭と行末の空白は無視します。空の項目はありません。
- 改行 (LF、0x0A) を含む文字列は 1 行ではないものとして扱い、`CPLAT_ERR_MULTIPLE_LINES` で失敗させます。

> [!NOTE]
> `cplat_line_buffer_read` で読んだ行には LF が含まれないため、通常の使い方では LF による失敗は起きません。単独の CR は行末に残ることがあるため、区切りとして扱います。LF を区切りに含めないのは、複数の行にまたがる文字列が渡されたときに、項目の数がたまたま合って成功する経路を閉じるためです。

### 関数の仕様

2 関数とも、`cplat/crt/string.h` で宣言し、`prod/libsrc/cplat/crt/string.c` に実装します。標準関数の差し替えではないため、共通結果コードを返します。

```c
/* 1 行を空白で分け、各項目の先頭を fields に格納します。 */
CPLAT_EXPORT int CPLAT_API cplat_line_split_fields(char *line, char **fields, size_t fields_capacity,
                                                   size_t *field_count_out);

/* 1 行から、項目を先頭から 1 個ずつ取り出します。 */
CPLAT_EXPORT int CPLAT_API cplat_line_next_field(char **cursor, char **field_out);
```

名前は、cplat の命名規約の `cplat_<カテゴリ名詞>_<動詞>` に従い、カテゴリ名詞を `line` としました。行を読む `cplat_line_buffer_read` と対になります。

#### cplat_line_split_fields

項目の個数に上限がある形式 (固定の個数、または末尾の項目を省略できる形式) に使います。

Table: cplat_line_split_fields の引数

| 引数 | 向き | 内容 |
| --- | --- | --- |
| `line` | 入出力 | 分割する 1 行です。NUL で終わる、書き換えてよい文字列を渡します。NULL は指定できません。成功時は、各項目の直後の空白 1 文字を NUL に書き換えます |
| `fields` | 出力 | 各項目の先頭を格納する配列です。NULL は指定できません。成功時は、先頭から項目の個数だけ書き込みます。残りの要素は変更しません |
| `fields_capacity` | 入力 | `fields` の要素数です。1 以上を指定します |
| `field_count_out` | 出力 | 項目の個数の格納先です。NULL は指定できません |

Table: cplat_line_split_fields の戻り値

| 戻り値 | 条件 | 出力 |
| --- | --- | --- |
| `CPLAT_OK` | 項目が 0 個以上、`fields_capacity` 個以下 | 個数と各項目の先頭を格納します。項目のない行 (空の行、空白だけの行) では、個数は 0 です |
| `CPLAT_ERR_INVALID_ARGUMENT` | `line`、`fields`、`field_count_out` のいずれかが NULL、または `fields_capacity` が 0 | `line`、`fields`、`*field_count_out` を変更しません |
| `CPLAT_ERR_MULTIPLE_LINES` | `line` が LF を含む | 同上 |
| `CPLAT_ERR_TOO_MANY_ARGUMENTS` | 項目が `fields_capacity` 個を超える | 同上 |

- 失敗時は `line` を書き換えません。実装は、書き換える前に行の全体を調べ、LF の有無と項目の個数を確かめます。
- 引数の誤り、LF、項目の超過の順に判定します。LF を含み、かつ項目が `fields_capacity` 個を超える行では、`CPLAT_ERR_MULTIPLE_LINES` を返します。
- 各項目は NUL で終わる通常の文字列になり、`cplat_strcpy`、`cplat_parse_*`、`strcmp` へそのまま渡せます。
- 項目の不足は、この関数では判定しません。利用側が `*field_count_out` を期待する個数と比べます。

#### cplat_line_next_field

「コマンド名と残り全部」の形の入力と、末尾に任意の個数の項目が続く形式に使います。

Table: cplat_line_next_field の引数

| 引数 | 向き | 内容 |
| --- | --- | --- |
| `cursor` | 入出力 | 行の中の現在位置を指すポインターの格納先です。最初の呼び出しの前に、行の先頭を設定します。`cursor` と `*cursor` に NULL は指定できません。行は NUL で終わる、書き換えてよい文字列です |
| `field_out` | 出力 | 取り出した項目の先頭の格納先です。NULL は指定できません。行末まで項目がない場合は NULL を格納します |

Table: cplat_line_next_field の戻り値

| 戻り値 | 条件 | 出力 |
| --- | --- | --- |
| `CPLAT_OK` | 項目を取り出した | `*field_out` に項目の先頭を格納し、項目の直後の空白 1 文字を NUL に書き換えます。`*cursor` は、続く空白を読み飛ばした位置 (次の項目の先頭、または行の終端の NUL) へ進めます |
| `CPLAT_ERR_EOF` | 現在位置から行末までに項目がない | `*field_out` に NULL を格納し、`*cursor` を行の終端の NUL へ進めます。行は書き換えません |
| `CPLAT_ERR_INVALID_ARGUMENT` | `cursor`、`*cursor`、`field_out` のいずれかが NULL | 行、`*cursor`、`*field_out` を変更しません |
| `CPLAT_ERR_MULTIPLE_LINES` | 現在位置から行末までに LF を含む | 同上 |

- 項目を取り出した後の `*cursor` は、残りの文字列の先頭です。残りを 1 つの文字列として使う場合は、`*cursor` をそのまま使います。残りの末尾の空白は取り除きません。
- 項目の有無は、戻り値で判定します。行末に達した後に続けて呼び出しても、同じく `CPLAT_ERR_EOF` を返します。
- 項目がなくなるまで取り出す処理は、`while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)` の形で書きます。ループを抜けた後の `rc` が `CPLAT_ERR_EOF` であれば行末まで読めたことを、それ以外であれば失敗を表します。
- 呼び出しのたびに、現在位置から行末までの LF の有無を確かめます。LF の判定は、項目の有無の判定より先に行います。

> [!NOTE]
> `CPLAT_ERR_EOF` は、行を読む `cplat_line_buffer_read` が「読む行がない」ことを表すのと同じ結果コードです。行を読むループと、行の中の項目を取り出すループを、同じ形で書けます。

#### スレッド セーフ

2 関数ともスレッド セーフです。解析の状態を関数の内部に持ちません。同じ行を複数のスレッドから同時に分割する場合は、呼び出し側で同期します。

### 使用例: 個数の決まった定義行

定義ファイルの 1 行 `server01 192.168.1.10 8080` を、名前、アドレス、ポート番号に読み込みます。一時領域へ読み込み、すべて成功した場合だけ出力へ反映します。

```c
typedef struct
{
    char name[32];
    char address[64];
    uint16_t port;
} sample_server;

static int parse_server_line(char *line, sample_server *server_out)
{
    char *fields[3];
    size_t field_count = 0U;
    sample_server server;

    int rc = cplat_line_split_fields(line, fields, 3U, &field_count); /* 4 個以上あれば失敗 */
    if (rc == CPLAT_OK && field_count != 3U)
    {
        rc = SAMPLE_ERR_FIELD_COUNT; /* 項目の不足。利用側が定めるエラー */
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(server.name, sizeof server.name, fields[0]); /* 収まらなければ失敗 */
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(server.address, sizeof server.address, fields[1]);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint16_range(&server.port, fields[2], 10, 1U, 65535U); /* 8080x、0、70000、-1 は失敗 */
    }
    if (rc == CPLAT_OK)
    {
        *server_out = server; /* すべて成功した場合だけ反映 */
    }
    return rc;
}
```

Table: 4 バイトの配列 2 個に 2 項目を読む場合の結果

| 入力 | 結果 |
| --- | --- |
| `abc def` | 成功 (`abc`、`def`) |
| `abcdef` | 項目が 1 個のため、利用側が項目の不足として失敗させます |
| `abcd ef` | `abcd` が 4 バイトに収まらないため、`cplat_strcpy` が `CPLAT_ERR_BUFFER_TOO_SMALL` を返します |
| `abc def ghi` | 項目が 3 個のため、`cplat_line_split_fields` が `CPLAT_ERR_TOO_MANY_ARGUMENTS` を返します |

### 使用例: 末尾に任意の個数の項目が続く定義行

次の定義ファイルは、番号、名前、値の 3 項目の後に、1 個以上の定義名が続きます。

```text
1 entry_no_1 100 define_1
2 entry_no_2 200 define_2-1 define2-2
```

決まった 3 項目を 1 個ずつ取り出し、残りを項目がなくなるまで取り出します。

```c
#define SAMPLE_DEFINE_MAX 8U

typedef struct
{
    uint32_t number;
    char name[32];
    uint32_t value;
    char defines[SAMPLE_DEFINE_MAX][32];
    size_t define_count;
} sample_entry;

/* 必須の項目を 1 個取り出します。項目がなければ、利用側のエラーを返します。 */
static int next_required_field(char **cursor, char **field_out)
{
    int rc = cplat_line_next_field(cursor, field_out);
    if (rc == CPLAT_ERR_EOF)
    {
        rc = SAMPLE_ERR_FIELD_COUNT; /* 必須の項目がない。利用側が定めるエラー */
    }
    return rc;
}

static int parse_entry_line(char *line, sample_entry *entry_out)
{
    char *cursor = line;
    char *field = NULL;
    sample_entry entry;

    entry.define_count = 0U;

    int rc = next_required_field(&cursor, &field);
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint32(&entry.number, field, 10);
    }
    if (rc == CPLAT_OK)
    {
        rc = next_required_field(&cursor, &field);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(entry.name, sizeof entry.name, field);
    }
    if (rc == CPLAT_OK)
    {
        rc = next_required_field(&cursor, &field);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint32(&entry.value, field, 10);
    }

    /* 残りの項目を、なくなるまで取り出します。 */
    if (rc == CPLAT_OK)
    {
        while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
        {
            if (entry.define_count >= SAMPLE_DEFINE_MAX)
            {
                rc = SAMPLE_ERR_FIELD_COUNT; /* 定義名が多すぎる */
                break;
            }
            rc = cplat_strcpy(entry.defines[entry.define_count], sizeof entry.defines[0], field);
            if (rc != CPLAT_OK)
            {
                break;
            }
            entry.define_count++;
        }
        if (rc == CPLAT_ERR_EOF)
        {
            rc = CPLAT_OK; /* 行末まで読めた */
        }
    }
    if (rc == CPLAT_OK && entry.define_count == 0U)
    {
        rc = SAMPLE_ERR_FIELD_COUNT; /* 定義名が 1 個もない */
    }
    if (rc == CPLAT_OK)
    {
        *entry_out = entry;
    }
    return rc;
}
```

2 行目の `2 entry_no_2 200 define_2-1 define2-2` では、番号が 2、名前が `entry_no_2`、値が 200、定義名が `define_2-1` と `define2-2` の 2 個になります。

### 使用例: コマンド名と残りの文字列

対話コマンド `insert 12 a == b` を、コマンド名、行番号、残りの式に分けます。

```c
char *cursor = line.data;
char *command = NULL;
char *number_token = NULL;
uint32_t line_number = 0U;

int rc = cplat_line_next_field(&cursor, &command);      /* "insert"。空の行では CPLAT_ERR_EOF */
if (rc == CPLAT_OK)
{
    rc = cplat_line_next_field(&cursor, &number_token); /* "12"。行番号がなければ CPLAT_ERR_EOF */
}
if (rc == CPLAT_OK)
{
    rc = cplat_parse_uint32(&line_number, number_token, 10);
}
const char *expression = cursor;                        /* 残りの "a == b" */
```

### 追加する結果コード

改行を含む入力を表す結果コードを、入力解析の群 (-20 から -39) に追加します。

```c
#define CPLAT_ERR_MULTIPLE_LINES (-32) /**< 入力が複数の行を含みます。 */
```

Table: 結果コードの追加に伴う変更

| 対象 | 変更 |
| --- | --- |
| `prod/include/cplat/base/result.h` | 入力解析の群の末尾 (`CPLAT_ERR_MALFORMED_DEFINITION` の次) に、上の定義を追加します。`CPLAT_ERR_TOO_MANY_ARGUMENTS` の説明を「引数または項目の個数が受入数を超えています。」に改めます |
| `prod/libsrc/cplat/base/error_message.c` | 結果コードから既定の文言を選ぶ `switch` に、`CPLAT_ERR_MULTIPLE_LINES` の `case` を追加します。文言は `"input contains multiple lines"` です |
| `test/src/libcplatTest/base/resultTest/resultTest.cc` | 値が -32 であることの `static_assert` を追加し、全エラー コードの一覧に加えます |
| `test/src/libcplatTest/base/errorMessageTest/errorMessageTest.cc` | 全エラー コードの一覧 (`all_error_codes`) に加えます |
| `docs/coding-guideline.md` の「cplat 結果コードの分類・数値・意味一覧」の表 | 入力解析の分類に、`CPLAT_ERR_MULTIPLE_LINES`、-32、意味の行を追加します。`CPLAT_ERR_TOO_MANY_ARGUMENTS` の意味を「引数または項目の受入数の超過」に改めます |

- この案件で `CPLAT_ERR_MULTIPLE_LINES` を返すのは、項目分割の 2 関数だけです。
- `CPLAT_ERR_EOF` と `CPLAT_ERR_TOO_MANY_ARGUMENTS` は既存の結果コードで、値は変更しません。`CPLAT_ERR_TOO_MANY_ARGUMENTS` は、行の項目の超過にも使うため、説明だけを広げます。`CPLAT_ERR_EOF` の説明と、`CPLAT_ERR_TOO_MANY_ARGUMENTS` の既定の文言 (`"too many arguments"`) は変更しません。

> [!NOTE]
> 結果コードを列挙している箇所は、上の表の 5 か所だけです。公開 API の逆引きと機能仕様は結果コードを列挙しておらず、第一者の app に、cplat の結果コードの値を写した他言語のバインディング (.NET、Python など) はありません。mock_cplat は結果コードの定義を持ちません。

## 行のコメントと空行の読み飛ばし

### 用語

- 行コメント: 行頭 (行頭の空白の後を含む) の `#` から行末までがコメントである行です。
- 行末コメント: 項目の後ろに書いた `#` から行末までのコメントです。
- 空行: 項目が 1 個もない行です。長さ 0 の行と、空白だけの行です。コメントを取り除いた結果、空白だけになった行を含みます。

### コメントの規則

- コメントの開始文字は `#` に固定します。
- 行頭にある `#` と、空白の直後にある `#` だけを、コメントの開始として扱います。空白は、項目分割と同じ 5 文字です。
- 項目の途中にある `#` は、コメントの開始として扱いません。項目の一部です。
- 引用符とエスケープは解釈しません。引用符の中にあっても、空白の直後の `#` はコメントの開始です。

Table: コメントを取り除いた結果

| 入力の行 | 取り除いた後 | 説明 |
| --- | --- | --- |
| `# 定義ファイルの例` | 長さ 0 の行 | 行コメントです |
| (空白 2 個の後に) `# 説明` | 空白 2 個だけの行 | 行頭の空白の後の行コメントです。空行になります |
| `1 entry_no_1 100 # 説明` | `1 entry_no_1 100` と空白 1 個 | 行末コメントです。`#` の前の空白は残ります |
| `2 color#2 200` | 変更なし | 項目の途中の `#` は、項目の一部です |
| `3 entry_no_3 300# 説明` | 変更なし | `300#` の `#` は項目の途中にあるため、コメントの開始ではありません。`300#` と `説明` が項目として残り、数値変換が失敗します |
| `name "a # b" 100` | `name "a` と空白 1 個 | 引用符を解釈しないため、空白の直後の `#` から後ろを取り除きます |

> [!NOTE]
> 項目の途中の `#` をコメントとして扱わないのは、データの一部を、誤りとして検出せずに捨てる経路を作らないためです。`300# 説明` のように空白を書き忘れた行は、後続の数値変換の失敗として検出されます。POSIX のシェルと同じ規則です。

### 関数の仕様

2 関数とも、`cplat/crt/string.h` で宣言し、`prod/libsrc/cplat/crt/string.c` に実装します。1 行を読んだ後、項目に分ける前に使います。どちらも領域を広げません。

```c
/* 行のコメントを取り除きます。コメントを始める # を NUL に書き換えます。 */
CPLAT_EXPORT int CPLAT_API cplat_line_strip_comment(char *line);

/* 行が空行 (長さ 0、または空白だけ) であれば 1 を、そうでなければ 0 を返します。 */
CPLAT_EXPORT int CPLAT_API cplat_line_is_blank(const char *line);
```

#### cplat_line_strip_comment

Table: cplat_line_strip_comment の引数

| 引数 | 向き | 内容 |
| --- | --- | --- |
| `line` | 入出力 | 1 行です。NUL で終わる、書き換えてよい文字列を渡します。NULL は指定できません。コメントがある場合は、コメントを始める `#` を NUL に書き換えます |

Table: cplat_line_strip_comment の戻り値

| 戻り値 | 条件 | 出力 |
| --- | --- | --- |
| `CPLAT_OK` | コメントを取り除いた、またはコメントがない | コメントがある場合だけ、`#` の 1 文字を NUL に書き換えます。コメントのない行は変更しません |
| `CPLAT_ERR_INVALID_ARGUMENT` | `line` が NULL | なし |
| `CPLAT_ERR_MULTIPLE_LINES` | `line` が LF を含む (コメントの中の LF を含みます) | `line` を変更しません |

- 書き換えるのは、コメントを始める `#` の 1 文字だけです。`#` の前の空白は取り除きません。項目分割が行末の空白を無視するためです。
- 実装は、書き換える前に行の全体を調べ、LF の有無を確かめます。
- `cplat_line_buffer` の `length` は更新しません。取り除いた後の長さが要る場合は、利用側が `strlen` で求めます。
- 同じ行に 2 回呼び出しても、結果は変わりません。
- スレッド セーフです。同じ行を複数のスレッドから同時に書き換える場合は、呼び出し側で同期します。

#### cplat_line_is_blank

Table: cplat_line_is_blank の引数と戻り値

| 項目 | 内容 |
| --- | --- |
| `line` | 判定する 1 行 (NUL 終端) です。書き換えません。NULL を指定できます |
| 戻り値 1 | 長さ 0 の行、または空白 (項目分割と同じ 5 文字) だけの行です |
| 戻り値 0 | 空白以外の文字を 1 文字以上含む行です。LF を含む行と、`line` が NULL の場合も 0 です |

- 戻り値は `int` です。文字列を受け取って真偽を返す cplat の既存の関数 (`cplat_path_is_absolute` など) と同じ形にします。共通結果コードではなく、値そのものを返す関数です。
- LF は空白に含めません。LF を含む行は「空行ではない」と判定されるため、読み飛ばされずに後続の項目分割へ渡り、そこで `CPLAT_ERR_MULTIPLE_LINES` として検出されます。NULL も同じ考え方で、後続の関数が `CPLAT_ERR_INVALID_ARGUMENT` として検出します。
- コメントは判定しません。行コメントを空行として扱うには、先に `cplat_line_strip_comment` を呼びます。
- 1 を返す行は、`cplat_line_split_fields` で個数が 0 になり、`cplat_line_next_field` の最初の呼び出しが `CPLAT_ERR_EOF` を返す行と一致します。
- スレッド セーフです。

### 使用例: コメントのある定義ファイル

次の定義ファイルを読みます。

```text
# 定義ファイルの例
1 entry_no_1 100 define_1

2 entry_no_2 200 define_2-1 define2-2   # 定義名が 2 個
```

```c
cplat_line_buffer line;
int rc;

cplat_line_buffer_init(&line);
while ((rc = cplat_line_buffer_read(&line, fp, 0U, NULL)) == CPLAT_OK)
{
    sample_entry entry;

    rc = cplat_line_strip_comment(line.data);
    if (rc != CPLAT_OK)
    {
        break;
    }
    if (cplat_line_is_blank(line.data) != 0)
    {
        continue; /* 空行、行コメント、空白とコメントだけの行 */
    }
    rc = parse_entry_line(line.data, &entry); /* 項目分割と変換 */
    if (rc != CPLAT_OK)
    {
        break;
    }
    /* entry を使う処理 */
}
cplat_line_buffer_dispose(&line);
/* ループの後の rc が CPLAT_ERR_EOF であれば、ファイルの終わりまで読めています。 */
```

誤りのある行の番号は、`line.lines_read` で分かります。空行とコメントの行も数に含まれるため、ファイルの行番号と一致します。

## 範囲を指定する整数変換

### 関数の仕様

整数の `cplat_parse_*` の 17 関数それぞれに、下限と上限を引数に取る関数を追加します。名前は、対応する関数名の末尾に `_range` を付けます。`cplat/crt/stdlib.h` で宣言し、`prod/libsrc/cplat/crt/stdlib.c` に実装します。`cplat_parse_double` には追加しません。

Table: 追加する 17 関数

| 関数 | 結果、下限、上限の型 | 対応する既存の関数 |
| --- | --- | --- |
| `cplat_parse_int8_range` | `int8_t` | `cplat_parse_int8` |
| `cplat_parse_int16_range` | `int16_t` | `cplat_parse_int16` |
| `cplat_parse_int32_range` | `int32_t` | `cplat_parse_int32` |
| `cplat_parse_int64_range` | `int64_t` | `cplat_parse_int64` |
| `cplat_parse_uint8_range` | `uint8_t` | `cplat_parse_uint8` |
| `cplat_parse_uint16_range` | `uint16_t` | `cplat_parse_uint16` |
| `cplat_parse_uint32_range` | `uint32_t` | `cplat_parse_uint32` |
| `cplat_parse_uint64_range` | `uint64_t` | `cplat_parse_uint64` |
| `cplat_parse_char_range` | `char` | `cplat_parse_char` |
| `cplat_parse_schar_range` | `signed char` | `cplat_parse_schar` |
| `cplat_parse_uchar_range` | `unsigned char` | `cplat_parse_uchar` |
| `cplat_parse_short_range` | `short` | `cplat_parse_short` |
| `cplat_parse_ushort_range` | `unsigned short` | `cplat_parse_ushort` |
| `cplat_parse_int_range` | `int` | `cplat_parse_int` |
| `cplat_parse_uint_range` | `unsigned int` | `cplat_parse_uint` |
| `cplat_parse_longlong_range` | `long long` | `cplat_parse_longlong` |
| `cplat_parse_ulonglong_range` | `unsigned long long` | `cplat_parse_ulonglong` |

シグネチャは、対応する既存の関数の引数の後に、下限と上限を加えた形です。`uint16_t` の例を示します。ほかの 16 関数は、型だけが異なります。

```c
CPLAT_EXPORT int CPLAT_API cplat_parse_uint16_range(uint16_t *value_out, const char *text, int base,
                                                    uint16_t min_value, uint16_t max_value);
```

Table: 範囲付きの関数の引数

| 引数 | 向き | 内容 |
| --- | --- | --- |
| `value_out` | 出力 | 変換結果の格納先です。NULL は指定できません。失敗時は変更しません |
| `text` | 入力 | 変換する文字列 (NUL 終端) です。NULL は指定できません |
| `base` | 入力 | 基数です。2 から 36、または 0 (接頭辞による自動判別) を指定します |
| `min_value` | 入力 | 受け付ける値の下限です。この値を含みます |
| `max_value` | 入力 | 受け付ける値の上限です。この値を含みます。`min_value` 以上を指定します |

Table: 範囲付きの関数の戻り値

| 戻り値 | 条件 |
| --- | --- |
| `CPLAT_OK` | 文字列の全体が整数として解釈でき、値が `min_value` 以上 `max_value` 以下 |
| `CPLAT_ERR_INVALID_ARGUMENT` | `value_out` または `text` が NULL、`base` が範囲外、または `min_value` が `max_value` より大きい |
| `CPLAT_ERR_INVALID_INTEGER` | 整数として解釈できない、または末尾に余分な文字が残る |
| `CPLAT_ERR_OUT_OF_RANGE` | 値が型の範囲を超える、値が `min_value` より小さい、または `max_value` より大きい。符号なしの型では、符号 `-` で始まる入力もこの結果になります |

- 文字列の解釈の規則 (先頭の空白と符号の許容、完全な消費の検査、符号なしの型での負号の拒否) は、対応する既存の関数と同じです。実装は、対応する既存の関数で変換した後に範囲を検査します。
- 17 関数のすべてで、失敗時は `*value_out` を変更しません。
- すべてスレッド セーフです。

> [!NOTE]
> 既存の `cplat_parse_*` の仕様は変更しません。`cplat_parse_int64`、`cplat_parse_uint64`、`cplat_parse_double` の「失敗時の出力先の内容は不定」という記載も、そのままです。

### 使用例

```c
uint32_t child_id = 0U;

/* 1 から 3 の番号だけを受け付けます。"0"、"4"、"-1"、"2x"、"" は失敗します。 */
int rc = cplat_parse_uint32_range(&child_id, text, 10, 1U, 3U);
```

## 引数解析の整数の値の範囲

対象は、`cplat/argparser/argparser.h` と `prod/libsrc/cplat/argparser/argparser.c` です。

### 登録関数の構成

整数の値を登録する関数を、次の組み合わせのすべてについて用意します。

- 値の型: `int`、`int64_t`、`uint64_t`
- 項目の種類: 値を 1 個取るオプション、複数回指定できるオプション、位置引数、複数個の位置引数
- 範囲: 範囲のない版、範囲付きの版
- パーサー: プロセス共有の既定のパーサーを使う版、ハンドルを渡す版

合わせて 48 関数です。既存の 8 関数 (`int` の範囲のない版) は名前とシグネチャを変えず、40 関数を追加します。

名前は、既存の命名に次の規則を加えて決めます。

- 型の部分は、整数変換の関数 (`cplat_parse_int64`、`cplat_parse_uint64`) と同じく、`int`、`int64`、`uint64` とします。
- 範囲付きの版は、範囲のない版の名前の末尾に `_range` を付けます。`cplat_parse_<型>_range` と同じ規則です。
- ハンドルを渡す版は、既存の規則どおり、`cplat_argparser_` の直後に `handle_` を挟みます。

Table: 整数の値を登録する関数 (既定のパーサーを使う版)

| 型 | 項目の種類 | 範囲のない版 | 範囲付きの版 |
| --- | --- | --- | --- |
| `int` | オプション | `cplat_argparser_register_option_int` (既存) | `cplat_argparser_register_option_int_range` |
| `int` | 複数回のオプション | `cplat_argparser_register_option_int_array` (既存) | `cplat_argparser_register_option_int_array_range` |
| `int` | 位置引数 | `cplat_argparser_register_positional_int` (既存) | `cplat_argparser_register_positional_int_range` |
| `int` | 複数個の位置引数 | `cplat_argparser_register_positional_int_array` (既存) | `cplat_argparser_register_positional_int_array_range` |
| `int64_t` | オプション | `cplat_argparser_register_option_int64` | `cplat_argparser_register_option_int64_range` |
| `int64_t` | 複数回のオプション | `cplat_argparser_register_option_int64_array` | `cplat_argparser_register_option_int64_array_range` |
| `int64_t` | 位置引数 | `cplat_argparser_register_positional_int64` | `cplat_argparser_register_positional_int64_range` |
| `int64_t` | 複数個の位置引数 | `cplat_argparser_register_positional_int64_array` | `cplat_argparser_register_positional_int64_array_range` |
| `uint64_t` | オプション | `cplat_argparser_register_option_uint64` | `cplat_argparser_register_option_uint64_range` |
| `uint64_t` | 複数回のオプション | `cplat_argparser_register_option_uint64_array` | `cplat_argparser_register_option_uint64_array_range` |
| `uint64_t` | 位置引数 | `cplat_argparser_register_positional_uint64` | `cplat_argparser_register_positional_uint64_range` |
| `uint64_t` | 複数個の位置引数 | `cplat_argparser_register_positional_uint64_array` | `cplat_argparser_register_positional_uint64_array_range` |

ハンドルを渡す版は、上の 24 個の名前の `cplat_argparser_register_` を `cplat_argparser_handle_register_` に替えた 24 個です (例: `cplat_argparser_handle_register_option_uint64_array_range`)。

### シグネチャ

- 範囲のない版のシグネチャは、既存の `int` の関数と同じ形で、格納先の型だけが異なります。
- 範囲付きの版は、対応する範囲のない版の引数の末尾に、下限 `min_value` と上限 `max_value` を加えます。型は格納先と同じです。

```c
/* 値を 1 個取るオプション (int、範囲付き、既定のパーサー) */
CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int_range(const char *short_name, const char *long_name,
                                                                     const char *value_name, const char *description,
                                                                     unsigned int flags, int *storage, int min_value,
                                                                     int max_value);

/* 複数回指定できるオプション (int64_t、範囲付き、既定のパーサー) */
CPLAT_EXPORT int CPLAT_API cplat_argparser_register_option_int64_array_range(
    const char *short_name, const char *long_name, const char *value_name, const char *description, unsigned int flags,
    int64_t *storage, size_t capacity, size_t *count_out, int64_t min_value, int64_t max_value);

/* 位置引数 (uint64_t、範囲付き、ハンドルを渡す版) */
CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_register_positional_uint64_range(
    cplat_argparser *parser, const char *name, const char *description, unsigned int flags, uint64_t *storage,
    uint64_t min_value, uint64_t max_value);

/* 位置引数 (int64_t、範囲のない版、既定のパーサー) */
CPLAT_EXPORT int CPLAT_API cplat_argparser_register_positional_int64(const char *name, const char *description,
                                                                     unsigned int flags, int64_t *storage);
```

### 動作

- 範囲のない版は、型の最小値と最大値 (`INT_MIN` と `INT_MAX`、`INT64_MIN` と `INT64_MAX`、0 と `UINT64_MAX`) を範囲とする、範囲付きの版の薄いラッパーです。既存の `int` の 8 関数も、この形に実装を改めます。動作は変わりません。
- 解析では、値を、型に対応する範囲付きの整数変換 (`cplat_parse_int_range`、`cplat_parse_int64_range`、`cplat_parse_uint64_range`) で、基数 10 として変換します。
- 配列の登録では、範囲を各要素に適用します。
- 範囲は、コマンド ラインに現れた値だけを検査します。解析の前に利用側が格納先へ設定した既定値は検査しません。
- 範囲の外の値では、格納先を変更しません。
- 登録の戻り値、必須の指定 (`CPLAT_ARGPARSER_REQUIRED`)、重複の検出、出現数の上限は、既存の `int` の関数と同じです。
- 次の位置引数が整数の場合に、`-5` のような負の数を短いオプションではなく位置引数として扱う既存の動作は、3 つの型のすべてに適用します。`uint64_t` の位置引数に負の数を渡すと、未知のオプションではなく、範囲の外の値として通知されます。
- スレッド セーフの条件は、既存の登録関数と同じです。

Table: 整数の値に関する誤り

| 場面 | 条件 | 結果 |
| --- | --- | --- |
| 登録 | `min_value` が `max_value` より大きい | 登録の誤り `CPLAT_ERR_INVALID_ARGUMENT`。登録関数の戻り値として返り、登録の誤りとしても記録されます |
| 解析 | 値が整数として解釈できない、または末尾に余分な文字が残る | `CPLAT_ERR_INVALID_INTEGER` (既存の動作) |
| 解析 | 値が型の範囲を超える、または `min_value` より小さい、`max_value` より大きい。`uint64_t` に符号 `-` で始まる値を渡した場合も含みます | `CPLAT_ERR_OUT_OF_RANGE` |

### 項目が指定されたかの問い合わせ

省略できる項目が、コマンド ラインで指定されたかどうかを、登録した名前で問い合わせる関数を追加します。整数の格納先には「未指定」を表す値がないため、指定の有無が要る場合はこの関数を使います。整数に限らず、フラグ、文字列、配列を含むすべての種類の項目に使えます。

```c
/* プロセス共有の既定のパーサーに問い合わせます。 */
CPLAT_EXPORT int CPLAT_API cplat_argparser_is_specified(const char *name, int *specified_out);

/* ハンドルを渡す版です。 */
CPLAT_EXPORT int CPLAT_API cplat_argparser_handle_is_specified(const cplat_argparser *parser, const char *name,
                                                               int *specified_out);
```

Table: cplat_argparser_is_specified の引数

| 引数 | 向き | 内容 |
| --- | --- | --- |
| `parser` | 入力 | 引数パーサー ハンドルです (ハンドルを渡す版だけ)。NULL は指定できません |
| `name` | 入力 | 登録した項目の名前です。NULL は指定できません |
| `specified_out` | 出力 | 指定の有無の格納先です。NULL は指定できません。指定された場合は 1、指定されなかった場合は 0 を格納します |

Table: cplat_argparser_is_specified の戻り値

| 戻り値 | 条件 | 出力 |
| --- | --- | --- |
| `CPLAT_OK` | `name` の項目が登録されている | `*specified_out` に 1 または 0 を格納します |
| `CPLAT_ERR_INVALID_ARGUMENT` | `parser`、`name`、`specified_out` のいずれかが NULL | `*specified_out` を変更しません |
| `CPLAT_ERR_NOT_FOUND` | `name` の項目が登録されていない | 同上 |

- 名前の照合は、登録のときに渡した文字列との完全一致です。オプションは、短い名前 (`-c`) と長い名前 (`--count`) のどちらでも問い合わせでき、同じ結果になります。先頭の `-` と `--` を含めて渡します。位置引数は、登録した名前 (`service_id`) を渡します。大文字と小文字を区別します。
- 「指定された」は、直前の解析で、その項目がコマンド ラインに 1 回以上現れたことです。フラグ、複数回指定できるオプション、複数個の位置引数は、1 回以上現れていれば 1 です。
- 解析の前に呼んだ場合は、`CPLAT_OK` を返し、0 を格納します。直前の解析の誤りを返す関数 (`cplat_argparser_get_error`) が、未解析の場合に「誤りなし」を返すのと同じ扱いです。
- 解析が失敗した場合は、誤りを検出するまでに現れた項目について 1 を格納します。値の変換に失敗した項目も、現れていれば 1 です。
- 次の解析の開始で、すべての項目が 0 に戻ります。
- 結果コードと出力引数の形にするのは、登録されていない名前を誤りとして返す必要があるためです。値そのものを返す `cplat_line_is_blank` とは形が異なります。cplat の既存の関数にも、結果コードと `int` の出力引数で真偽を返すもの (`cplat_path_is_same_file`、`cplat_elevated_process_is_elevated`) があります。
- スレッド セーフの条件は、直前の解析の誤りを返す関数と同じです。ハンドルを渡す版は、異なるハンドルに対して同時に実行できます。既定のパーサーの版は、呼び出し側で直列化します。

```c
/* 省略できる 64 bit の位置引数と、指定の有無の判定 */
int64_t service_id = 0;
int service_id_specified = 0;

(void)cplat_argparser_register_positional_int64("service_id", "サービス ID。", 0, &service_id);
/* ... 登録の誤りの確認、解析、解析の誤りの処理 ... */

if (cplat_argparser_is_specified("service_id", &service_id_specified) != CPLAT_OK)
{
    /* 名前の誤り。コーディングの誤りとして扱う */
}
if (service_id_specified != 0)
{
    /* service_id を使う処理 */
}
```

### 範囲の外の値の文言

`CPLAT_ERR_OUT_OF_RANGE` の既定の文言に、登録された範囲を加えます。使用方法の表示 (`cplat_argparser_print_usage`) は変更しません。

Table: 範囲の外の値の既定の文言

| 登録された範囲 | 文言の例 |
| --- | --- |
| 下限と上限のどちらも、型の最小値と最大値ではない | `value of '--port' must be between 1 and 65535` |
| 上限が型の最大値 | `value of '--workers' must be at least 1` |
| 下限が型の最小値 | `value of '--offset' must be at most 100` |
| 型の最小値から最大値 (範囲のない版) | `value of 'arg1' is out of range` (既存の文言) |

- `cplat_argparser_set_validation_error` に `CPLAT_ERR_OUT_OF_RANGE` を渡し、説明の文を省略した場合の文言は、既存の `is out of range` のままです。利用側の検証は、登録された範囲と関係しないためです。
- `cplat_argparser_set_validation_error` は残します。ほかのオプションの指定に応じて変わる条件のように、範囲では表せない検査に使います。

### 使用例

```c
/* 書き換え前: 解析の後に、利用側が範囲を検査する */
(void)cplat_argparser_register_option_int(NULL, "--port", "port", "待ち受けポート番号。", 0, &port);
/* ... 解析 ... */
if (port < PORT_MIN || port > PORT_MAX)
{
    (void)fprintf(stderr, "エラー: --port には %d から %d を指定してください。\n\n", PORT_MIN, PORT_MAX);
    (void)cplat_argparser_print_usage(stderr);
    return EXIT_FAILURE;
}

/* 書き換え後: 登録に範囲を書く。範囲の外の値は、解析の誤りとして通知される */
(void)cplat_argparser_register_option_int_range(NULL, "--port", "port", "待ち受けポート番号。", 0, &port, PORT_MIN,
                                                PORT_MAX);
(void)cplat_argparser_register_option_int_range(NULL, "--workers", "count", "ワーカー数。", 0, &workers, 1, INT_MAX);
```

公開ヘッダーの冒頭の使用例 (`count < 1` を解析の後に検査する例) は、`cplat_argparser_register_option_int_range` に 1 と `INT_MAX` を渡す形に書き換えます。

## scanf 系の変更

### 廃止する関数

次の 4 関数を廃止します。旧名は残しません。

- `cplat_scanf`
- `cplat_vscanf`
- `cplat_fscanf`
- `cplat_vfscanf`

標準入力やファイルから読む場合は、`cplat_line_buffer_read` で 1 行を読んでから解析します。

```c
/* 書き換え前 (レガシ コード) */
if (fscanf(fp, "%4d-%2d-%2d", &year, &month, &day) != 3)

/* 書き換え後 */
if (cplat_line_buffer_read(&line, fp, 0U, NULL) != CPLAT_OK)
{
    /* EOF またはエラーの処理 */
}
/* 安全な scanf 書式: すべての変換に幅があり、4 桁以下の 10 進数は int に収まる。 */
if (cplat_sscanf(line.data, "%4d-%2d-%2d", &year, &month, &day) != 3)
```

> [!NOTE]
> 入力を読み進めながら解析する scanf は、書式と入力が合わなかったときに、行の途中まで読んだ状態で戻ります。書式の中の空白は改行も読み飛ばすため、行の境界も分からなくなります。1 行を読んでから解析すれば、どちらも起きません。

### cplat_sscanf と cplat_vsscanf の動作

シグネチャと、GCC の書式検査の属性 (`format(scanf, ...)`) は変更しません。標準の `vsscanf` を呼ぶ前に、書式を先頭から調べます。拒否する変換指定が 1 つでもあれば、標準の関数を呼ばずに `EOF` を返します。

Table: 実行時に拒否する変換指定

| 拒否する変換指定 | 例 | 理由 |
| --- | --- | --- |
| 幅のない `%s` | `%s`、`%ls` | 入力の長さだけ書き込み、格納先の境界を越えます |
| 幅のない `%[` | `%[^,]`、`%l[a-z]` | 同上 |
| 幅のない `%S` | `%S` | 同上 (ワイド文字列を格納する変換指定) |
| 割り当て修飾子 `m` を含む変換指定 | `%ms`、`%m[a-z]`、`%mc` | MSVC にない POSIX の拡張で、Linux と Windows の結果が変わります |

- 代入を抑止する `*` が付いた変換指定 (`%*s`、`%*[^,]`) は、格納しないため拒否しません。
- `%%` は変換指定として数えません。`%[` の後の文字の集合は、閉じる `]` までを読み飛ばしてから、続きを調べます。
- 拒否した場合は、入力を読まず、どの格納先も変更しません。
- 拒否しない書式の動作と戻り値は、標準の `sscanf` と同じです。
- 判定は cplat の中で行うため、Linux と Windows で同じ結果になります。
- スレッド セーフである点は変わりません。

> [!IMPORTANT]
> 実行時の拒否は、境界外への書き込みに直結する書き方だけを止める最後の手段です。規範で使わないと定める変換指定のすべてを止めるものではありません。幅のない数値や幅付きの `%s` は、拒否されずに標準どおり動作します。規範と注記の検証で防ぎます。

### Doxygen コメントの警告

標準の `sscanf` と動作が異なるため、`cplat_sscanf` と `cplat_vsscanf` の Doxygen コメントに `@warning` を置きます。`cplat_sscanf` には次の内容を記載し、`cplat_vsscanf` には同じ警告を省略せずに記載します。

```c
/**
 *  @brief          文字列から書式化データを読み取ります (`sscanf` の危険な書式を拒否する版)。
 *  @param[in]      buffer  スキャン対象の文字列。NULL を渡してはなりません。
 *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
 *  @param[out]     ...     変換結果の格納先。
 *  @return         変換した項目数を返します。最初の変換の前に入力が尽きた場合は EOF を返します。
 *  @return         拒否する変換指定を書式が含む場合は、入力を読まずに EOF を返します。
 *
 *  @warning        標準の `sscanf` と異なり、次の変換指定を含む書式を拒否します。\n
 *                  拒否した場合は、入力を読まず、格納先を変更せず、EOF を返します。\n
 *                  戻り値は、必ず期待する変換数と比べてください。\n
 *                  - 幅のない `%s`、`%[`、`%S` (`%ls`、`%l[` を含みます)\n
 *                  - 割り当て修飾子 `m` を含む変換指定 (`%ms` など)
 *
 *  @warning        拒否されない書式にも、使ってはならないものがあります。\n
 *                  使ってよい変換指定は、型に収まる幅を付けた整数 (`%2x`、`%4d` など)、
 *                  幅を省略した `%c`、`%n`、`%%`、`*` を付けた読み飛ばしだけです。\n
 *                  文字列の取り出しには @ref cplat_line_split_fields または @ref cplat_line_next_field と
 *                  @ref cplat_strcpy を、幅を決められない数値には `cplat_parse_*` を使ってください。
 */
```

## scanf 系の安全な使い方の規範

### 使ってよい変換指定

`cplat_sscanf` と `cplat_vsscanf` で使ってよい変換指定は、次のものに限ります。

Table: 使ってよい変換指定

| 変換指定 | 条件 |
| --- | --- |
| 10 進の整数 (`%d`、`%u`) | 下の表の上限以下の幅を付けます |
| 16 進の整数 (`%x`、`%X`) | 同上 |
| `%c` | 幅を省略します (1 文字を `char` 1 個に格納します) |
| `%n` | 読んだ文字数を `int` に格納します。末尾の余りの検出に使います |
| `%%` | `%` の 1 文字と照合します |
| `*` を付けた読み飛ばし | 格納しないため、どの変換指定でも使えます |
| 変換指定ではない文字 | 区切り文字 (`-`、`:` など) との照合に使えます |

Table: 整数の変換指定の幅の上限

| 格納先の大きさ | 長さ修飾子 | 16 進 (`%x`、`%X`) | 10 進 (`%d`、`%u`) |
| --- | --- | --- | --- |
| 8 bit | `hh` | 2 | 2 |
| 16 bit | `h` | 4 | 4 |
| 32 bit | なし | 8 | 9 |
| 64 bit | `ll` | 16 | 18 |

次の変換指定は使いません。

Table: 使わない変換指定と代わりの手段

| 使わない変換指定 | 理由 | 代わりの手段 |
| --- | --- | --- |
| `%s`、`%[`、`%S` (幅の有無によらない) | 幅がないと境界外へ書き込みます。幅があっても、配列の大きさと幅を 2 か所で管理することになり、項目の途中で切れた入力を成功として扱います | 項目分割と `cplat_strcpy` |
| 幅のない整数 (`%d`、`%hu` など) | 値が型の範囲を超えたときの動作が、C の規格で未定義です | `cplat_parse_*` |
| 浮動小数 (`%f`、`%lf`、`%e`、`%g`、`%a`) | 範囲の超過と末尾の余りを検出できません | `cplat_parse_double` |
| `long` を格納する変換指定 (`%ld`、`%lu`、`%lx`) | `long` は Linux で 64 bit、Windows で 32 bit のため、結果が変わります | `ll` 付きの変換指定、または `cplat_parse_*` |
| 上の表に上限のない整数の変換指定 (`%i`、`%o`) と長さ修飾子 (`j`、`z`、`t`) | 桁あふれを起こさない幅を定めていません | `cplat_parse_*` |
| 幅を付けた `%c` | 終端の NUL を書かない固定長の読み取りで、配列の大きさと幅を 2 か所で管理することになります | 文字列の一部を直接参照します |

> [!NOTE]
> 幅付きの整数は、どんな入力でも境界外へ書き込まず、桁あふれも起こしません。`%2x` は最大 2 文字を読み、2 桁の 16 進数の最大値は 0xFF です。一方、`%x` は数字の前の空白、符号、`0x` も受け付け、末尾の余りも見ません。決まった形式だけを受け付ける必要がある場合は、長さと文字の種類を先に検査します。

### 呼び出し箇所の注記

`cplat_sscanf` または `cplat_vsscanf` を呼び出す文の直前に、`安全な scanf 書式:` で始まるコメントを書き、書式が安全である理由を記載します。コメントは 3 行以内とし、接頭辞は最初の行に書きます。

```c
/* 安全な scanf 書式: すべての変換に幅があり、8 桁以下の 16 進数は unsigned int に収まる。文字列は格納しない。 */
n = cplat_sscanf(str, "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x", &d[0], &d[1], /* 省略 */ &d[10]);
```

- テスト コードの呼び出しにも書きます。実行時の拒否を確かめるテストでは、理由に「実行時に拒否される書式の確認」と記載します。
- 書式を引数で受け取って `cplat_vsscanf` へ渡す関数では、理由に「書式は呼び出し元が指定する」と記載し、その関数の呼び出し元にも注記を書きます。

注記のない呼び出しは、次のコマンドで探します。出力が 0 行であれば、すべての呼び出しに注記があります。このコマンドを、cplat のコーディング規範の検証手順に加えます。

```bash
# 注記のない cplat_sscanf / cplat_vsscanf の呼び出しの確認 (ワークスペース ルートで実行)
# cplat の宣言、実装、mock_cplat は対象外
grep -rlE '(^|[^A-Za-z0-9_])cplat_v?sscanf[[:space:]]*\(' app --include=*.c --include=*.h --include=*.cc \
  | grep -vE 'app/(lua|sqlite|cjson)/|/obj/|doxybook2_' \
  | grep -vE 'app/cplat/(prod/include/cplat/crt/string\.h|prod/libsrc/cplat/crt/string\.c|test/libsrc/mock_cplat/)' \
  | xargs awk 'FNR == 1 { noted = 0 }
      /安全な scanf 書式:/ { noted = FNR }
      { code = $0; sub(/\/\/.*$/, "", code) }
      code ~ /(^|[^A-Za-z0-9_])cplat_v?sscanf[[:space:]]*\(/ && code !~ /^[[:space:]]*\*/ \
        && (noted == 0 || FNR - noted > 3) { print FILENAME ":" FNR ": " $0 }'
```

> [!NOTE]
> このコマンドは、移行前のツリーで、注記のない呼び出し 6 か所 (GUID の解析 1 か所と、cplat のテスト 5 か所) だけを出力することを確かめています。

標準の `scanf` 系の直接呼び出しも、既存の「使用しない関数の残存確認」の `grep` に加えます。関数名の一覧に `scanf`、`fscanf`、`sscanf`、`vscanf`、`vfscanf`、`vsscanf` を加え、除外する名前に `cplat_sscanf` と `cplat_vsscanf` を加えます。

## 文書の変更

### cplat のコーディング規範

`docs/coding-guideline.md` を次のとおり改めます。

Table: cplat のコーディング規範の変更

| 箇所 | 変更 |
| --- | --- |
| 「危険な標準関数とマクロの代替」の表の `scanf` 系の行 | `scanf`、`fscanf` と各 `v*` 版の代替を「`cplat_line_buffer_read` で 1 行を読んでから解析する」に改めます。`sscanf`、`vsscanf` の代替は `cplat_sscanf`、`cplat_vsscanf` とし、危険の説明に「幅のない数値の桁あふれ」と「項目の切れ目の見落とし」を加えます |
| 同じ表の `strtok` 系の行 | 空白区切りの場合の代替として、`cplat_line_split_fields` と `cplat_line_next_field` を加えます |
| 「数値変換」の節 | 用途上の下限と上限がある場合は、範囲付きの関数を使うことと、その例を加えます |
| 「scanf 系ラッパー」の節 | 全体を書き換えます。入力の形と手段の使い分け、使ってよい変換指定、幅の上限、使わない変換指定と代わりの手段、実行時に拒否する変換指定、注記の規則を記載します。「Linux の scanf 書式と可変長引数の契約を正とする」の記載は、「実行時に拒否する変換指定を除いて」と改めます。`cplat_scanf` と `cplat_fscanf` の記載を削除します |
| 新しい節「空白区切りの項目分割」 | 空白の定義、2 関数の使い分け、結果コードの意味 (`CPLAT_ERR_EOF`、`CPLAT_ERR_MULTIPLE_LINES`、`CPLAT_ERR_TOO_MANY_ARGUMENTS`)、項目がなくなるまで取り出すループの形、一時領域へ読み込んでから反映する書き方、個数の決まった行と末尾に任意の個数が続く行の例を記載します |
| 「検証」の `grep` | 標準の `scanf` 系の残存確認と、注記のない呼び出しの確認を加えます |
| 「危険な標準関数とマクロの代替」の表と、「使用しない関数の残存確認」の `grep` | MSVC 固有の `_strtoi64`、`_strtoui64`、`_atoi64` を、`strtoll`、`strtoull`、`atoll` と同じく `cplat_parse_*` へ置き換える対象として加えます |
| 新しい節「行のコメントと空行の読み飛ばし」 | コメントの規則 (`#` に固定、行頭か空白の直後、引用符とエスケープを解釈しない)、2 関数の呼び出しの順、定義ファイルを読むループの例を記載します。定義ファイルのコメントを利用側で手書きしないことを定めます |
| 引数解析に関する記載 | 省略できる項目の指定の有無は、`cplat_argparser_is_specified` で判定し、格納先の既定値との比較で判定しないことを定めます。整数の値に用途上の範囲がある場合は、範囲付きの登録関数を使い、解析の後に利用側で範囲を検査しないことを定めます。`int` に収まらない値は、`int64_t` または `uint64_t` の登録を使い、文字列で受け取って利用側で変換しないことを定めます |
| 「共通戻り値規約」の適用対象外の表 | `cplat_sscanf` の行は残します。「値をそのまま返す関数」の行の例に、`cplat_line_is_blank` を加えます。そのほかの追加する関数は共通結果コードを返すため、表に加えません |
| 「cplat 結果コードの分類・数値・意味一覧」の表 | 入力解析の分類に、`CPLAT_ERR_MULTIPLE_LINES` (-32) の行を追加します。`CPLAT_ERR_TOO_MANY_ARGUMENTS` の意味を「引数または項目の受入数の超過」に改めます |

### 公開 API の逆引き

`docs/api-cheatsheet.md` を次のとおり改めます。

- 危険な標準関数の表の `scanf` 系の行を、コーディング規範と同じ内容に改めます。`cplat_sscanf` が拒否する変換指定と、拒否したときの戻り値を、注意として記載します。
- `strtok` 系の行に、空白区切りの場合の `cplat_line_split_fields` と `cplat_line_next_field` を加えます。
- 数値変換の説明に、範囲付きの 17 関数を加えます。
- 「空白で区切られた行を項目に分ける」の逆引きを追加します。行末で `CPLAT_ERR_EOF`、改行を含む入力で `CPLAT_ERR_MULTIPLE_LINES`、項目の超過で `CPLAT_ERR_TOO_MANY_ARGUMENTS` を返すことを記載します。
- `va_list` 版の一覧の「書式入力」を、`cplat_vsscanf` だけに改めます。
- 「行のコメントを取り除く」と「空行を判定する」の逆引きを追加します。コメントの規則を注意として記載します。
- 引数解析の表 (対象ヘッダー `cplat/argparser/argparser.h`) の登録の行に、`int64_t` と `uint64_t` の登録と、範囲付きの登録を加えます。範囲の外の値の文言に範囲が入ることを記載します。「項目が指定されたかを確認します」の行を追加し、`cplat_argparser_is_specified` と `cplat_argparser_handle_is_specified` を記載します。

### 機能仕様

`docs/functional-spec/crt.md` に、次の 3 件の要件を追加します。要件 ID は現在の連番の続きとし、UUID は実装時に新しく採番します。機能仕様には関数名を書きません。

Table: 追加する機能要件

| 要件 ID | 要件の内容 |
| --- | --- |
| `CPLAT-CRT-FUNC-013` | 空白で区切られた 1 行を項目に分割します。空白の定義はロケールの設定に依存しません。改行を含む入力は 1 行ではないものとして拒否します |
| `CPLAT-CRT-FUNC-014` | 文字列から整数へ変換する場合、利用側が指定した下限と上限の範囲に値が収まることを検査します |
| `CPLAT-CRT-FUNC-015` | 書式に従って文字列を解析する場合、格納先の容量を超えて書き込みうる書式を拒否し、拒否を通知します |

- 「解決する課題」に、書式による入力が格納先の容量を受け取らず、項目の切れ目と数値の範囲を検査しないことを加えます。
- 機能ごとの節として「行の項目分割」を追加し、空白の 5 文字、連続する空白の扱い、改行を含む入力の拒否、受け取れる個数を超えた場合の通知、項目がなくなったことの通知、残りの文字列の取り出しを記載します。
- 「境界検査を伴う処理」の節に、範囲を指定する整数変換と、書式による解析で拒否する書式を加えます。
- 「適用範囲外」に、標準入力とストリームから書式で直接読み取る操作を加えます。
- 廃止する 4 関数に対応する要件は現在の機能仕様にないため、削除する要件はありません。

コメントと空行の読み飛ばしについて、同じ `docs/functional-spec/crt.md` に、次の 2 件の要件を追加します。

Table: 追加する機能要件 (コメントと空行)

| 要件 ID | 要件の内容 |
| --- | --- |
| `CPLAT-CRT-FUNC-016` | 1 行から、行頭または空白の直後の `#` から行末までをコメントとして取り除きます。項目の途中の `#` はコメントとして扱いません。領域を広げません |
| `CPLAT-CRT-FUNC-017` | 1 行が、長さ 0 または空白だけの行であるかを判定します。空白の定義は、項目の分割と同じです |

- 機能ごとの節「行の項目分割」に続けて、「行のコメントと空行」の節を追加し、コメントの規則、引用符とエスケープを解釈しないこと、改行を含む入力の拒否を記載します。
- 「適用範囲外」に、`#` 以外のコメントの開始文字と、引用符で囲んだ項目を加えます。

`docs/functional-spec/argparser.md` を、次のとおり改めます。

Table: 引数解析の機能要件の追加と変更

| 要件 ID | 区分 | 要件の内容 |
| --- | --- | --- |
| `CPLAT-ARGPARSER-FUNC-001` | 変更 (UUID は変えません) | 「整数」を、「整数 (環境の標準の整数、64 bit の符号付き整数、64 bit の符号なし整数)」に改めます |
| `CPLAT-ARGPARSER-FUNC-012` | 追加 | 整数の項目に下限と上限を定義でき、範囲の外の値が指定された場合に解析を成功させません。複数の値を取る項目では、値ごとに検査します |
| `CPLAT-ARGPARSER-FUNC-013` | 追加 | 範囲の外の値の説明に、定義された範囲を含めます |
| `CPLAT-ARGPARSER-FUNC-014` | 追加 | 定義した項目が利用者の引数で指定されたかどうかを、項目の名前で取得できるようにします。定義されていない名前は、指定されなかった場合と区別して通知します |

- 「誤りの通知」の節に、範囲超過が型の範囲と定義された範囲の両方を指すこと、説明に範囲を含めること、下限が上限より大きい定義を定義側の誤りとして検出することを加えます。
- 利用側の独自の検証の記載は変更しません。

### 公開ヘッダーの Doxygen コメント

- `cplat/crt/string.h`: `cplat_sscanf` と `cplat_vsscanf` のコメントを前述の内容に改めます。追加する 2 関数に、引数、戻り値、スレッド セーフ、使用例を記載します。
- `cplat/crt/stdlib.h`: 追加する 17 関数に、引数、戻り値、スレッド セーフを記載します。
- `cplat/crt/stdio.h`: 廃止する 4 関数の宣言とコメントを削除します。`cplat_line_buffer_read` と `cplat_fgets` のコメントは変更しません。
- `cplat/base/result.h`: `CPLAT_ERR_MULTIPLE_LINES` に、意味を記載します。`CPLAT_ERR_TOO_MANY_ARGUMENTS` の説明を改めます。
- `cplat/crt/string.h`: `cplat_line_strip_comment` と `cplat_line_is_blank` に、引数、戻り値、コメントの規則、スレッド セーフ、使用例を記載します。`cplat_line_is_blank` には、NULL を指定できることと、そのときの戻り値を `@param` に記載します。
- `cplat/argparser/argparser.h`: 項目が指定されたかを問い合わせる 2 関数に、引数、戻り値、名前の照合の規則、解析の前と失敗の後の結果、スレッド セーフ、使用例を記載します。追加する登録の 40 関数に、既存の登録関数と同じ項目を記載します。範囲付きの版には、範囲の適用 (各要素、既定値は対象外) と、範囲の外の値の結果を記載します。範囲のない版には、型の全範囲を受け付けることを記載します。冒頭の使用例を書き換えます。`CPLAT_ERR_OUT_OF_RANGE` の文言の説明がある箇所を改めます。

## 既存コードの移行

パスは、ワークスペースの `app/` からの相対です。cplat と porter はサブモジュール、string-catalog-sample、struct-meta、process-orchestration-sample はルート リポジトリの app です。

### ア: scanf 系の呼び出し

Table: scanf 系の呼び出しの移行

| 場所 | 現在 | 移行後 |
| --- | --- | --- |
| `cplat/prod/libsrc/cplat/trace/backends/etw/trace_etw_session.c` の `parse_guid` | `cplat_sscanf` で GUID を読む。末尾の余分な文字、空白、符号、`0x` を含む入力を受け付ける | 長さと文字の種類を先に検査し、36 文字の決まった形式だけを受け付けます。書式は変えず、注記を付けます |
| `cplat/test/src/libcplatTest/crt/stringTest/stringTest.cc` の scanf 系のテスト 5 件 | `%7s %7s %7s` と `%3s` を使う | 幅付きの数値の書式を使うテストに書き換え、実行時の拒否のテストを加えます。すべての呼び出しに注記を付けます |
| `cplat/test/src/libcplatTest/crt/stdioTest/stdioScanfTest.cc` のテスト 4 件 | 廃止する 4 関数のテスト | ファイルごと削除します |

GUID の検査は、`parse_guid` の先頭に置きます。

- 長さが 36 文字であること。
- 先頭から 9、14、19、24 文字目が `-` であること。
- それ以外の 32 文字が 16 進数字 (`0` から `9`、`a` から `f`、`A` から `F`) であること。判定は文字の範囲の比較で行い、ロケールに依存する関数を使いません。

検査に合格した文字列だけを `cplat_sscanf` へ渡すため、空白、符号、`0x`、末尾の余りを含む入力は、すべて拒否されます。波括弧で囲んだ形式は、これまでどおり受け付けません。

### イ: 手書きの空白区切りの分割

Table: 手書きの分割の移行

| 場所 | 現在 | 移行後 |
| --- | --- | --- |
| `cplat/prod/src/cmd/trace-cli/trace-cli.c` の `skip_spaces`、`next_token`、`rest_argument` | `isspace` で空白を判定する。引用符で囲んだ字句も扱う | 引用符で始まらない字句の切り出しを `cplat_line_next_field` に置き換えます。引用符の処理は trace-cli に残し、その中の空白の判定は、項目分割と同じ 5 文字にそろえます |
| `cplat/prod/src/cmd/pinned-prompt/pinned-prompt.c` の `skip_spaces`、`split_command` | 半角空白とタブで、コマンド名と残りに分ける | `cplat_line_next_field` でコマンド名を取り出し、`*cursor` を残りとして使います。手書きの関数は削除します |
| `porter/prod/src/cmd/porter-test/porter-test.c` の `skip_spaces`、`next_token` | 半角空白とタブで、字句を 1 個ずつ取り出す | `next_token` の呼び出しを `cplat_line_next_field` に置き換え、手書きの関数は削除します。残りの文字列の扱いに `skip_spaces` や `trim_right` が要る箇所は、その用途に限って残します |
| `string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/string-catalog-filter-sample.c` の `skip_spaces`、`split_first_token` | 半角空白とタブで、先頭の字句と残りに分ける | `cplat_line_next_field` で先頭の項目を取り出し、`*cursor` を残りとして使います。残りが空文字列の場合は、これまでの「残りなし」と同じに扱います |
| `struct-meta/prod/src/cmd/struct-meta-sample/struct_meta_sample.c` の `match_command` | 行の先頭をコマンド名と前方一致で比べ、直後の半角空白とタブを読み飛ばす | `cplat_line_next_field` で先頭の項目を 1 回取り出し、コマンド名と `strcmp` で比べます。引数は `*cursor` を使います |

移行によって、次の動作が変わります。

- 垂直タブ、改ページ、復帰も区切りになります (半角空白とタブだけを区切りにしていた 4 か所)。
- LF を含む入力は失敗になります。各コマンドは、`CPLAT_ERR_MULTIPLE_LINES` を、その行の解析の失敗として扱います。
- struct-meta-sample は、行頭に空白があるコマンドも受け付けます。

項目がない場合は `CPLAT_ERR_EOF` が返ります。各コマンドは、これまで「字句なし」(手書きの関数が NULL を返す場合) として扱っていた経路に対応させます。項目がない場合の扱い、エラー メッセージ、コマンドの戻り値は変えません。

### ウ: strtoul などの直接呼び出し

Table: 直接呼び出しの移行

| 場所 | 現在 | 移行後 |
| --- | --- | --- |
| `string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/string-catalog-filter-sample.c` の行番号 3 か所 | `strtoul(token, NULL, 10)`。`12abc` は 12、`-1` は最大値になる | `cplat_parse_uint32_range` で、1 以上の行番号として変換します。失敗は、これまでの「行番号は 1 以上」のエラーとして扱います |
| 同じファイルのワーカー数と間隔 2 か所 | `strtoul(token, NULL, 10)` の後に範囲を検査する | ワーカー数は `cplat_parse_uint32_range` で 1 から最大数まで、間隔は `cplat_parse_uint32` で変換します。失敗は、これまでの使用方法のエラーとして扱います |
| `process-orchestration-sample/prod/src/cmd/orchestrator-ctl/main.c` の `parse_child_id_str` | `strtoul` の後に範囲を検査する。負の数を拒否しない | `cplat_parse_uint32_range` に、子プロセス番号の最小値と最大値を渡します。失敗は、これまでどおり `CPLAT_ERR_INVALID_ARGUMENT` を返します |
| `struct-meta/prod/libsrc/struct_meta/patch/patch.c` の `parse_int`、`parse_signed_integer`、`parse_unsigned_integer`、`parse_double` | `strtol`、`strtoll`、`strtoull`、`strtod` を直接呼び、検査を手書きしている | それぞれ `cplat_parse_int`、`cplat_parse_int64`、`cplat_parse_uint64`、`cplat_parse_double` に置き換えます。空文字列で `CPLAT_ERR_EOF` を返す動作と、変換の失敗で `CPLAT_ERR_INVALID_INTEGER` を返す動作は変えません |
| `cplat/prod/libsrc/cplat/console/console.c` の引き継ぎフラグの解析 | `strtoul` で PID を読み、`:` の後を `strtoull` でウィンドウ ハンドルとして読む | フラグの値を局所の領域へ複製し、`:` の位置で 2 つに分けてから、`cplat_parse_uint32` と `cplat_parse_uint64` で変換します。PID が 0 のフラグを採用しない動作と、ウィンドウ ハンドルの変換に失敗しても PID だけで受け付ける動作は変えません |
| `porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_windows.c` の `dispatch_internal_args` (`--child` のソケットのハンドル) | `_strtoui64(argv[i + 1], NULL, 10)`。変換の失敗を検査しない | `cplat_parse_uint64` で変換します。失敗した場合は、子プロセスがエラーを標準エラー出力へ表示して、`cplat_exit(1)` で異常終了します。`SOCKET` への変換は、これまでのキャストのままです |

移行によって、`12abc` のように数値の後に文字が続く入力、`-1` のような負の数、型の範囲を超える値は、すべて変換の失敗になります。

### エ: cplat_parse_* の後の範囲の検査

`cplat_parse_*` で変換した後に、利用側が値の範囲を検査している箇所と、検査なしで幅の異なる型へ代入している箇所を、範囲付きの関数へ移行します。行番号は、移行前のツリーのものです。

Table: 範囲の検査の移行

| 場所 | 現在 | 移行後 |
| --- | --- | --- |
| `porter/prod/src/cmd/porter-test/porter-test.c` 1620 行 (バーストの件数) | `cplat_parse_int64` の後に、`BURST_MIN_COUNT` 以上 `BURST_MAX_COUNT` 以下を検査し、`uint32_t` へ代入する | `cplat_parse_uint32_range` に `BURST_MIN_COUNT` と `BURST_MAX_COUNT` を渡し、`count` へ直接変換します |
| 同じファイルの 1629 行 (バーストのバイト数) | `cplat_parse_int64` の後に、`BURST_HEADER_SIZE` 以上 `POTR_MAX_MESSAGE_SIZE` 以下を検査し、`size_t` へ代入する | `cplat_parse_uint32_range` に、`uint32_t` へ変換した `BURST_HEADER_SIZE` と `POTR_MAX_MESSAGE_SIZE` を渡します。結果を `bytes` へ代入します |
| `porter/prod/libsrc/porter/protocol/config_decode.c` 574 行 (設定の数値の文字列) | `cplat_parse_uint64` の後に、項目の定義の `min_val` 以上 `max_val` 以下を検査し、`uint32_t` へ代入する | `cplat_parse_uint32_range` に `spec->min_val` と `spec->max_val` を渡します。`CPLAT_ERR_INVALID_INTEGER` を不正な値、`CPLAT_ERR_OUT_OF_RANGE` を範囲外として報告する対応は変えません |
| `porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_windows.c` 340 行 (`--conns-per-worker`) | `cplat_parse_int64` の後に、1 以上 `INT_MAX` 以下を検査し、`int` へ代入する | `cplat_parse_int_range` に 1 と `INT_MAX` を渡し、`conns_per_worker` へ直接変換します。失敗時は既定値のままです |
| `cplat/prod/src/cmd/etw-viewer/etw-viewer.c` 403 行 (プロセス ID) | `cplat_parse_uint64` の後に、`UINT32_MAX` 以下を検査し、`uint32_t` へ代入する | 「オ」の移行で `--pid` を範囲付きの `uint64_t` のオプションとして登録するため、変換の関数 `parse_process_id_arg` を、手書きの検査と「コーディング規範の例外として UINT32_MAX 上限を維持する」というコード コメントごと削除します |
| `cplat/prod/src/cmd/bench-tracer/bench-tracer.c` 112 行と 120 行 (プロセス数とメッセージ数) | `cplat_parse_int` の後に、0 以下を検査して使い方を表示する | `cplat_parse_int_range` に 1 と `INT_MAX` を渡します。変換に失敗した場合は、結果コードが `CPLAT_ERR_INVALID_INTEGER` と `CPLAT_ERR_OUT_OF_RANGE` のどちらでも、使い方を表示して 1 を返します。変換の後の 0 以下の検査は削除します |
| `cplat/prod/src/cmd/trace-cli/trace-cli.c` 603 行 (`parse_size_value`) | `cplat_parse_uint64` の後に、検査なしで `size_t` へキャストする | `cplat_parse_uint64_range` に 0 と `SIZE_MAX` を渡します。`size_t` が 64 bit より小さい環境で、値が切れる経路をなくします |
| `cplat/prod/libsrc/cplat/trace/backends/syslog/trace_syslog.c` 382 行 (テスト用の FD) | `cplat_parse_int` の後に、0 以上を検査する | `cplat_parse_int_range` に 0 と `INT_MAX` を渡し、`*fd_out` へ直接変換します。失敗時は -1 のままです |
| `cplat/prod/libsrc/cplat/test/syslog_test.c` 23 行 (テスト用の FD) | 同上 | `cplat_parse_int_range` に 0 と `INT_MAX` を渡します |
| `struct-meta/prod/src/cmd/struct-meta-sample/struct_meta_sample.c` 619 行 (構造体の番号) | `cplat_parse_int` の後に、1 以上、記述子の個数以下を検査する | `cplat_parse_uint64_range` に 1 と記述子の個数を渡します。`CPLAT_ERR_OUT_OF_RANGE` の場合は、これまでの範囲のエラーを表示します。それ以外の失敗では、これまでどおり構造体名として検索します |

移行によって、エラー メッセージとコマンドの戻り値は変えません。次の動作だけが変わります。

- struct-meta-sample は、`int` の範囲を超える番号や負の番号を、構造体名として検索せずに、範囲のエラーとして扱います。
- bench-tracer は、数値として解釈できない値と `int` の範囲を超える値でも、使い方を表示します。これまでは、何も表示せずに 1 を返していました。
- etw-viewer の動作の変化は、「オ」に記載します。
- trace-cli の `parse_size_value` は、`size_t` の範囲を超える値を拒否します。`size_t` が 64 bit の環境では、動作は変わりません。

次の箇所は、変換の後に範囲を検査していないため、移行しません。

Table: 範囲の検査に当たらない cplat_parse_* の呼び出し

| 場所 | 変換の後の処理 |
| --- | --- |
| `cplat/prod/libsrc/cplat/argparser/argparser.c` の 4 か所 | 引数解析の実装です。「引数解析の整数の値の範囲」の変更で、範囲付きの整数変換の呼び出しに置き換わります |
| `cplat/prod/src/cmd/trace-cli/trace-cli.c` の `parse_int64_value`、`parse_int_value` | 型の範囲の全体を受け付けます |
| `cplat/prod/src/cmd/bench-tracer/bench-tracer.c` 97 行 (worker モードの引数) | 範囲を検査していません |
| `porter/prod/src/cmd/porter-test/porter-test.c` 659 行と 2067 行、`porter/prod/libsrc/porter/protocol/config_decode.c` 407 行 (サービス ID) | `int64_t` の範囲の全体を受け付けます |
| `porter/prod/src/cmd/porter-trace-config/porter-trace-config.c` 594 行、`porter/prod/libsrc/porter/protocol/config_trace.c` 304 行 (サービス ID) | 範囲ではなく、表記が正規の 10 進数であることを検査します |
| `porter/prod/src/cmd/porter-trace-config/porter-trace-config.c` 1013 行 | 数値として解釈できることだけを確かめます |
| `porter/prod/libsrc/porter/protocol/config_decode.c` 561 行 | 負の数の文字列を、不正な値と範囲外のどちらで報告するかを決めるための変換です |

### オ: 引数解析の後の範囲の検査

引数解析で受け取った整数の値を、解析の後に利用側が検査している箇所を、範囲付きの登録へ移行します。行番号は、移行前のツリーのものです。

Table: 範囲の検査の移行 (引数解析)

| 登録の場所 | 値 | 現在の検査 | 移行後の登録の範囲 |
| --- | --- | --- | --- |
| `porter/prod/src/cmd/porter-test/porter-test.c` 512 行 | `--recv-delay-ms` | 562 行 | 0 から `RECV_DELAY_MAX_MS` |
| `porter/prod/src/cmd/tech-sample/tcpServer/tcpServer.c` 88 行 | `--port` | 127 行 | `PORT_MIN` から `PORT_MAX` |
| `process-orchestration-sample/prod/src/cmd/orchestrator-child/main.c` 118 行 | `--child-id` | 149 行 | `POS_ORCH_CHILD_ID_MIN` から `POS_ORCH_CHILD_ID_MAX` |
| `process-orchestration-sample/prod/src/cmd/orchestrator-bench/main.c` 131–134 行 | `--iterations`、`--payload-size`、`--connections` | 159–160 行 | 1 から `INT_MAX`、0 から `CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE`、1 から `INT_MAX` |
| `process-orchestration-sample/prod/src/cmd/orchestrator-ctl/main.c` 93–95 行 | `--timeout-ms`、`--persistent-count` | 124–125 行 | どちらも 0 から `INT_MAX` |
| `process-orchestration-sample/prod/src/cmd/orchestrator-parent/main.c` 224 行 | `--child-stop-timeout-ms` | 249 行 | 1 から `INT_MAX` |
| `cplat/prod/src/cmd/bench-hashtable/bench-hashtable.c` 650 行 | `--max-capacity` | 274 行 | `BENCH_MIN_CAPACITY` から `INT_MAX` |
| `cplat/prod/src/cmd/hashtable-required-size/hashtable-required-size.c` 180–194 行 | `--capacity`、`--value-align` | 93 行、101 行 | `--capacity` は 1 から `INT_MAX`、`--value-align` は 0 から `INT_MAX` |
| `cplat/prod/src/cmd/string-catalog-filter-required-size/string-catalog-filter-required-size.c` 129–132 行 | `--line-capacity`、`--line-width` | 80 行、87–88 行 | 1 から `CPLAT_STRING_CATALOG_FILTER_LINE_MAX`、`CPLAT_STRING_CATALOG_FILTER_LINE_WIDTH_MIN` から `CPLAT_STRING_CATALOG_FILTER_LINE_WIDTH_MAX` |
| `cplat/prod/src/cmd/bench-io/bench-io.c` 232–233 行 | `--min-ms`、`--trials` | 274 行 | 1 から `INT_MAX`、1 から `BENCH_TIMER_MAX_TRIALS` |

- 移行した箇所では、解析の後の範囲の検査と、その独自のエラーの表示を削除します。範囲の外の値は、各コマンドの解析の失敗の経路 (解析の誤りの表示と使用方法の表示) で通知されます。
- `hashtable-required-size` の `--key-size`、`--value-size`、`--key-storage-size`、`--value-storage-size` は、ほかのフラグの指定に応じて 1 以上を要求する条件付きの検査です (101–105 行)。範囲では表せないため、利用側の検査として残します。誤りの表示は、独自の出力から、`cplat_argparser_set_validation_error` による記録と `cplat_argparser_print_error_messages` による表示に替えます。 記録する結果コードは、必要な項目が省略された場合 (`cplat_argparser_is_specified` で判定) は `CPLAT_ERR_MISSING_REQUIRED`、0 以下が指定された場合は `CPLAT_ERR_OUT_OF_RANGE` とし、対象には該当のオプションの名前を渡します。
- 範囲の検査と同じ `if` で、範囲以外の検査 (バックエンドの名前の解釈など) も行っている箇所は、範囲以外の検査だけを残します。

範囲の検査が漏れている箇所にも、範囲を指定します。

Table: 範囲の検査の漏れの修正

| 登録の場所 | 値 | 現在 | 移行後の登録の範囲 |
| --- | --- | --- | --- |
| `porter/prod/src/cmd/tech-sample/tcpServer/tcpServer.c` 89 行 | `--workers` | 検査がなく、0 や負の数がサーバーの処理へ渡る | 1 から `INT_MAX` |
| 同じファイルの 90–91 行 | `--conns-per-worker` | 同上 | 1 から `INT_MAX` |

`int` に収まらない値を文字列で受け取っている箇所を、新しい型の登録へ移行します。

Table: 文字列で受け取っている整数の値の移行

| 場所 | 現在 | 移行後 |
| --- | --- | --- |
| `cplat/prod/src/cmd/etw-viewer/etw-viewer.c` 100 行の `--pid` | 文字列のオプションとして登録し、解析の後に `parse_process_id_arg` で変換する。誤りは `cplat_argparser_set_validation_error` で記録する (133–146 行付近) | `cplat_argparser_register_option_uint64_range` で、0 から `UINT32_MAX` の範囲を登録します。解析の後の変換と、誤りの記録の処理を削除します。指定の有無は、`cplat_argparser_is_specified("--pid", ...)` で判定します。指定された場合に、格納した値を `uint32_t` へ変換して使います |
| `porter/prod/src/cmd/porter-test/porter-test.c` 515 行の位置引数 `service_id` | 文字列の位置引数として登録し、解析の後に `cplat_parse_int64` で変換する (659 行) | `cplat_argparser_register_positional_int64` で登録します。解析の後の変換と、変換の失敗の表示を削除します。指定の有無は、`cplat_argparser_is_specified("service_id", ...)` で判定し、位置引数の個数の集計 (536–558 行付近) に使います |

移行によって、次の動作が変わります。

- 範囲の外の値に対する表示が、コマンドの独自の文 (日本語の文を含みます) から、引数解析の既定の文 (英語。範囲を含みます) に変わります。引数解析のほかの誤りと同じ言語、同じ書式になります。
- `orchestrator-child`、`orchestrator-ctl`、`orchestrator-bench`、`orchestrator-parent` は、範囲の外の値に対して、理由を示さない文 (`オプション値が不正です。`) ではなく、対象のオプションと範囲を示す文を表示します。
- tcpServer は、`--workers` と `--conns-per-worker` の 0 と負の数を拒否します。
- porter-test は、整数として解釈できない `service_id` を、起動時の引数解析の誤りとして通知し、失敗で終了します。これまでは、エラーを表示した後に対話コンソールへ進んでいました。対話コンソールの中の `open` コマンドの `service_id` の扱いは変わりません。
- 範囲の外の値で終わる場合の終了コードは、各コマンドの解析の失敗の経路の終了コードです。独自の検査で別の終了コードを返していたコマンドは、終了コードが変わります。`orchestrator-child`、`orchestrator-ctl`、`orchestrator-bench`、`orchestrator-parent` は、解析の失敗と独自の検査のどちらも 2 を返しているため、終了コードは変わりません。
- `hashtable-required-size` は、条件付きの検査の誤りを、引数解析の誤りと同じ書式 (`error: <説明>`) で表示します。

### 移行の対象外

Table: 移行しない箇所と理由

| 場所 | 理由 |
| --- | --- |
| `cplat/prod/libsrc/cplat/string_catalog/filter/filter_compile.c` と `filter_image.c` の `strtod` | 条件式の字句解析が、数字の並びを確かめた後に呼びます。変換位置と有限値を検査しています |
| `porter/prod/src/cmd/porter-bench/porter-bench.cc` の `std::strtoull` | C++ のコードです |
| porter の設定ファイルの読み込み、struct-meta の Doxygen コメントの解析 | 空白区切りの項目の並びではありません |
| `cplat/prod/libsrc/cplat/string_catalog/filter/filter_compile.c` の `trim_line` (条件式の一覧の行コメントと空行) | 条件式は引用符で囲んだ文字列を持つため、行末コメントを取り除く関数を使えません。入力は固定幅の領域で、NUL で終わらない行がありえます。行コメントだけを扱う規則は、機能仕様の要件で定めてあります |
| `porter` の設定ファイルの `//` と `/* */` のコメント | 行単位の形式ではなく、文字列の中を除外する別の規則です |
| 整数の値を登録していて、用途上の範囲がない箇所 (`calc` の 3 コマンドのオペランド、`argparser-sample` の `--count`) | 型の全範囲を受け付ける用途です。範囲のない登録のままにします |
| 外部由来の app (cjson、lua、openssl、sqlite、zlib) | 手動変更の対象外です |

## mock とテスト

### mock_cplat

mock_cplat の変更は、`create-mock-cplat-mock` スキルと `docs/mock-cplat-guideline.md` に従います。

Table: mock_cplat の変更

| 対象 | 変更 |
| --- | --- |
| `cplat_line_split_fields`、`cplat_line_next_field` | mock を追加します (`test/include/mock_cplat.h` の宣言、`MOCK_METHOD`、`MOCK_CPLAT_LINK_IMPL`、`test/libsrc/mock_cplat/mock_cplat.cc` の `ON_CALL`、`test/libsrc/mock_cplat/crt/` の関数ごとのファイル)。既定では実物の libcplat へ委譲します |
| 範囲付きの 17 関数 | 同じ形で mock を追加します |
| `cplat_scanf`、`cplat_vscanf`、`cplat_fscanf`、`cplat_vfscanf` | mock を削除します。`mock_cplat.h` の 4 関数分の記載、`mock_cplat.cc` の `ON_CALL`、`test/libsrc/mock_cplat/crt/` の `mock_cplat_scanf.cc`、`mock_cplat_vscanf.cc`、`mock_cplat_fscanf.cc`、`mock_cplat_vfscanf.cc` が対象です |
| `cplat_sscanf`、`cplat_vsscanf` | シグネチャが変わらないため、変更しません |
| `cplat_line_strip_comment`、`cplat_line_is_blank` | 項目分割の 2 関数と同じ形で mock を追加します |
| `cplat_argparser_is_specified`、`cplat_argparser_handle_is_specified` | 既存の引数解析の mock と同じ形で mock を追加します |
| 引数解析の追加する 40 関数 | 既存の登録関数の mock (`test/libsrc/mock_cplat/argparser/mock_cplat_argparser.cc`) と同じ形で mock を追加します。既存の 8 関数の mock は、シグネチャが変わらないため、変更しません |

> [!IMPORTANT]
> `mock_cplat.h` を変更した後は、cplat で `make` を実行してから、利用側の app のテストを実行します。古い mock のライブラリとリンクすると、定義の不一致による誤動作が起きます。

### エクスポート テスト

`test/src/libcplatTest/exportTest/exportTest.cc` の `CPLAT_EXPORT_TABLE_COMMON` から廃止する 4 関数を削除し、追加する 63 関数を、型の検査を含めて加えます。内訳は、項目分割の 2 関数、範囲付きの整数変換の 17 関数、コメントと空行の 2 関数、引数解析の登録の 40 関数、項目が指定されたかの問い合わせの 2 関数です。

### testfw の mock

`framework/testfw` には、標準の `scanf`、`vscanf`、`vfscanf` の mock があります (`include/mock_stdio.h`、`libsrc/mock_libc/` の `mock_scanf.cc`、`mock_vscanf.cc`、`mock_vfscanf.cc`)。第一者の app でこれらを使うテストは、削除する `stdioScanfTest.cc` だけです。testfw は app に依存しない汎用の層のため、これらの mock は変更しません。

標準の `sscanf` と `vsscanf` の mock は、testfw にありません。`cplat_sscanf` と `cplat_vsscanf` のテストは、これまでどおり実物の標準関数を通して確かめます。追加する 63 関数は OS の API を新しく呼ばないため、testfw に追加する mock はありません。

### cplat の単体テスト

テストの配置とエビデンスの書き方は、testfw のテスト作成手順に従います。

Table: 追加、変更、削除するテスト

| 対象 | 場所 | 内容 |
| --- | --- | --- |
| 項目分割の 2 関数 | `test/src/libcplatTest/crt/stringTest/` | 受入条件の入力を確かめるテストを追加します |
| 範囲付きの 17 関数 | `test/src/libcplatTest/crt/stdlibTest/` | 型ごとに、下限、上限、その外側、型の範囲の外側、不正な文字、引数の誤りを確かめるテストを追加します |
| `cplat_sscanf`、`cplat_vsscanf` | `test/src/libcplatTest/crt/stringTest/stringTest.cc` | 既存の 5 件を、幅付きの数値の書式に書き換えます。拒否する書式と拒否しない書式のテストを追加します |
| 廃止する 4 関数 | `test/src/libcplatTest/crt/stdioTest/stdioScanfTest.cc` | 削除します |
| GUID の解析 | `test/src/libcplatTest/trace/traceEtwSessionTest/` | 受け付ける形式と拒否する形式のテストを追加します。Windows だけで実行されます |
| コメントと空行の 2 関数 | `test/src/libcplatTest/crt/stringTest/` | 受入条件の入力を確かめるテストを追加します。定義ファイルを読む使用例のループを、テスト コードに実装して確かめます |
| 引数解析の整数の値 | `test/src/libcplatTest/argparser/argparserTest/` | 3 つの型、4 種類の項目、範囲の有無、ハンドルの有無の組み合わせで、登録、範囲の中と外の値、文言、登録の誤りを確かめるテストを追加します。既存の `int` のテストは、変更なしで成功することを確かめます |
| 項目が指定されたかの問い合わせ | `test/src/libcplatTest/argparser/argparserTest/` | 項目の種類ごとに、指定した場合としない場合、短い名前と長い名前、登録されていない名前、解析の前、解析の失敗の後、再度の解析の後を確かめるテストを追加します |
| 結果コード | `test/src/libcplatTest/base/resultTest/resultTest.cc`、`test/src/libcplatTest/base/errorMessageTest/errorMessageTest.cc` | `CPLAT_ERR_MULTIPLE_LINES` の値の検査を追加し、全エラー コードの一覧に加えます |

### 各 app のテスト

移行した処理に既存のテストがある app は、動作が変わる入力 (数値の後に文字が続く入力、負の数、空白以外の区切り) の期待を見直し、不足するテストを追加します。範囲の検査を移行した箇所 (エとオ) は、下限、上限、その外側の値のテストがなければ追加します。範囲の外の値の表示を確かめている既存のテストは、引数解析の既定の文に合わせて期待を見直します。

## 受入条件

### 項目分割

Table: cplat_line_split_fields の受入条件

| 番号 | 入力と条件 | 期待する結果 |
| --- | --- | --- |
| S-1 | `"one two three"`、容量 3 | `CPLAT_OK`、個数 3、項目は `one`、`two`、`three` |
| S-2 | `"  one \t two\v\fthree\r"`、容量 3 | `CPLAT_OK`、個数 3、項目は `one`、`two`、`three` |
| S-3 | `"one two"`、容量 3 | `CPLAT_OK`、個数 2。`fields[2]` は変更しない |
| S-4 | `""` と `" \t "`、容量 3 | `CPLAT_OK`、個数 0。行を書き換えない |
| S-5 | `"a b c d"`、容量 3 | `CPLAT_ERR_TOO_MANY_ARGUMENTS`。行、`fields`、個数を変更しない |
| S-6 | `"one\ntwo"`、容量 3 | `CPLAT_ERR_MULTIPLE_LINES`。行、`fields`、個数を変更しない |
| S-7 | 引数のいずれかが NULL、または容量 0 | `CPLAT_ERR_INVALID_ARGUMENT` |
| S-8 | `名前`、全角空白 (U+3000)、`値`、半角空白、`x` を順に並べた UTF-8 の行、容量 3 | `CPLAT_OK`、個数 2。1 個目の項目は全角空白を含み、2 個目は `x` |
| S-9 | 0x85 と 0xA0 のバイトを項目の途中に含む行、容量 3 | `CPLAT_OK`。0x85 と 0xA0 の位置で分割しない |
| S-10 | `"abcdef"`、容量 2 | `CPLAT_OK`、個数 1 |
| S-11 | `"a b c\nd"`、容量 3 (LF を含み、項目も容量を超える) | `CPLAT_ERR_MULTIPLE_LINES`。行、`fields`、個数を変更しない |

Table: cplat_line_next_field の受入条件

| 番号 | 入力と条件 | 期待する結果 |
| --- | --- | --- |
| N-1 | `"insert 12   a == b"` を 2 回取り出す | 1 回目は `insert`、2 回目は `12`。2 回目の後の `*cursor` は `a == b` を指す |
| N-2 | `"one"` を 3 回取り出す | 1 回目は `CPLAT_OK` で `one`、`*cursor` は空文字列を指す。2 回目と 3 回目は `CPLAT_ERR_EOF` で、`*field_out` が NULL |
| N-3 | `""` と `"  \t"` | `CPLAT_ERR_EOF` で `*field_out` が NULL。`*cursor` は終端の NUL を指す。行を書き換えない |
| N-4 | `"one two\nthree"` の 1 回目 | `CPLAT_ERR_MULTIPLE_LINES`。行、`*cursor`、`*field_out` を変更しない |
| N-5 | `cursor`、`*cursor`、`field_out` のいずれかが NULL | `CPLAT_ERR_INVALID_ARGUMENT` |
| N-6 | `"2 entry_no_2 200 define_2-1 define2-2"` を、項目がなくなるまで取り出す | `2`、`entry_no_2`、`200`、`define_2-1`、`define2-2` の 5 個を順に `CPLAT_OK` で取り出し、6 回目は `CPLAT_ERR_EOF` |
| N-7 | `"1 entry_no_1 100 define_1"` を、項目がなくなるまで取り出す | 4 個を順に `CPLAT_OK` で取り出し、5 回目は `CPLAT_ERR_EOF` |
| N-8 | `" \n"` (項目がなく、LF を含む) | `CPLAT_ERR_MULTIPLE_LINES`。行、`*cursor`、`*field_out` を変更しない |
| N-9 | `"a b c"` を `while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)` で取り出す | ループの本体を 3 回実行し、抜けた後の `rc` は `CPLAT_ERR_EOF` |

「末尾に任意の個数の項目が続く定義行」の使用例の関数を、テスト コードに実装して確かめます。

Table: 末尾に任意の個数の項目が続く定義行の受入条件

| 番号 | 入力 | 期待する結果 |
| --- | --- | --- |
| V-1 | `1 entry_no_1 100 define_1` | 成功。番号 1、名前 `entry_no_1`、値 100、定義名 1 個 |
| V-2 | `2 entry_no_2 200 define_2-1 define2-2` | 成功。番号 2、名前 `entry_no_2`、値 200、定義名 2 個 |
| V-3 | `3 entry_no_3 300` (定義名がない) | 失敗。出力を変更しない |
| V-4 | `4 entry_no_4 40x define_4` (値が数値でない) | `CPLAT_ERR_INVALID_INTEGER`。出力を変更しない |
| V-5 | 定義名が 9 個ある行 (上限は 8 個) | 失敗。出力を変更しない |
| V-6 | 名前が 32 文字以上の行 | `CPLAT_ERR_BUFFER_TOO_SMALL`。出力を変更しない |
| V-7 | `5 entry_no_5` (必須の項目が足りない) | 失敗 (`CPLAT_ERR_EOF` をそのまま返さず、利用側のエラーを返す)。出力を変更しない |

### 結果コード

Table: 結果コードの受入条件

| 番号 | 確認の方法 | 期待する結果 |
| --- | --- | --- |
| C-1 | `CPLAT_ERR_MULTIPLE_LINES` の値 | -32。既存の結果コードの値は変わらない |
| C-2 | `cplat_error_message` に、結果コードが `CPLAT_ERR_MULTIPLE_LINES` のエラーを渡す | 専用の文言を返す (未知の結果コードの文言にならない) |
| C-3 | 結果コードの単体テストとエラー メッセージの単体テストの、全エラー コードの一覧 | `CPLAT_ERR_MULTIPLE_LINES` を含む |
| C-4 | cplat のコーディング規範の結果コードの表 | `CPLAT_ERR_MULTIPLE_LINES` と -32 の行がある |

### コメントと空行の読み飛ばし

Table: cplat_line_strip_comment の受入条件

| 番号 | 入力 | 期待する結果 |
| --- | --- | --- |
| K-1 | `"# comment"` | `CPLAT_OK`。長さ 0 の行になる |
| K-2 | `"  \t# comment"` | `CPLAT_OK`。空白とタブだけの行になる |
| K-3 | `"1 entry_no_1 100 # note"` | `CPLAT_OK`。`"1 entry_no_1 100 "` になる (`#` の前の空白は残る) |
| K-4 | `"2 color#2 200"` | `CPLAT_OK`。行を変更しない |
| K-5 | `"3 entry_no_3 300# note"` | `CPLAT_OK`。行を変更しない |
| K-6 | `"a\v#x"`、`"a\f#x"`、`"a\r#x"` | `CPLAT_OK`。どれも `#` から後ろを取り除く (5 文字の空白のすべてが対象) |
| K-7 | `"name \"a # b\" 100"` | `CPLAT_OK`。`"name \"a "` になる (引用符を解釈しない) |
| K-8 | `"a # b # c"` | `CPLAT_OK`。`"a "` になる (最初のコメントの開始で切る) |
| K-9 | `"a \\# b"` (`#` の直前が `\`) | `CPLAT_OK`。行を変更しない (`\#` はエスケープではなく、項目の途中の `#`) |
| K-10 | `"a # b\nc"`、`"a\nb"` | `CPLAT_ERR_MULTIPLE_LINES`。行を変更しない |
| K-11 | NULL | `CPLAT_ERR_INVALID_ARGUMENT` |
| K-12 | `""`、`"abc"` | `CPLAT_OK`。行を変更しない |
| K-13 | K-3 の結果に、もう一度呼び出す | `CPLAT_OK`。行を変更しない |
| K-14 | 全角空白 (U+3000) の直後に `#` がある UTF-8 の行 | `CPLAT_OK`。行を変更しない (全角空白は空白ではない) |

Table: cplat_line_is_blank の受入条件

| 番号 | 入力 | 期待する結果 |
| --- | --- | --- |
| B-1 | `""` | 1 |
| B-2 | 5 文字の空白 (半角空白、`\t`、`\v`、`\f`、`\r`) だけを並べた行 | 1 |
| B-3 | `" a "` | 0 |
| B-4 | `"\n"`、`" \n"` | 0 (LF は空白ではない) |
| B-5 | NULL | 0 |
| B-6 | `"# comment"` (コメントを取り除く前) | 0 |
| B-7 | 全角空白 (U+3000) だけの UTF-8 の行 | 0 |
| B-8 | 1 を返す行と 0 を返す行 (LF を含まないもの) を `cplat_line_split_fields` に渡す | 1 を返す行は個数 0、0 を返す行は個数 1 以上 |

「コメントのある定義ファイル」の使用例のループを、テスト コードに実装して確かめます。

Table: コメントのある定義ファイルの受入条件

| 番号 | 入力 | 期待する結果 |
| --- | --- | --- |
| L-1 | 使用例の 4 行の定義ファイル | 2 件を読み込む。1 件目は定義名 1 個、2 件目は定義名 2 個。ループの後の結果は `CPLAT_ERR_EOF` |
| L-2 | コメントと空行だけのファイル | 0 件。ループの後の結果は `CPLAT_ERR_EOF` |
| L-3 | 3 行目に `3 entry_no_3 300# 説明` を含むファイル | 3 行目で `CPLAT_ERR_INVALID_INTEGER`。`lines_read` は 3 |
| L-4 | CRLF の改行と、先頭に BOM を持つファイル | L-1 と同じ結果 |

### 引数解析の整数の値の範囲

Table: 引数解析の受入条件

| 番号 | 入力と条件 | 期待する結果 |
| --- | --- | --- |
| A-1 | `int` のオプションを 1 から 65535 で登録し、`1`、`65535`、その間の値を指定 | 解析が成功し、値を格納する |
| A-2 | 同じ登録に `0`、`65536`、`-1`、`99999999999` を指定 | `CPLAT_ERR_OUT_OF_RANGE`。格納先を変更しない。文言は `value of '--port' must be between 1 and 65535` |
| A-3 | 同じ登録に `12x`、空文字列を指定 | `CPLAT_ERR_INVALID_INTEGER` (既存の文言) |
| A-4 | 1 から `INT_MAX` で登録し、`0` を指定 | 文言は `must be at least 1` の形 |
| A-5 | `INT_MIN` から 100 で登録し、`101` を指定 | 文言は `must be at most 100` の形 |
| A-6 | 範囲のない `int` の登録に、`int` の範囲を超える値を指定 | `CPLAT_ERR_OUT_OF_RANGE`。文言は既存の `is out of range` |
| A-7 | 下限が上限より大きい登録 | 登録関数が `CPLAT_ERR_INVALID_ARGUMENT` を返し、登録の誤りの件数が 1 増える |
| A-8 | 下限と上限が等しい登録に、その値を指定 | 解析が成功する |
| A-9 | 配列のオプションを範囲付きで登録し、範囲の中の値 2 個の後に範囲の外の値を指定 | `CPLAT_ERR_OUT_OF_RANGE`。誤りの対象と位置は、範囲の外の値のもの |
| A-10 | 格納先の既定値が範囲の外で、オプションを指定しない | 解析が成功し、既定値を変更しない |
| A-11 | `int64_t` の範囲のない登録に `9223372036854775807`、`-9223372036854775808`、`9223372036854775808` | 前の 2 つは成功、3 つ目は `CPLAT_ERR_OUT_OF_RANGE` |
| A-12 | `uint64_t` の範囲のない登録に `18446744073709551615`、`18446744073709551616`、`-1` | 1 つ目は成功、あとの 2 つは `CPLAT_ERR_OUT_OF_RANGE` |
| A-13 | `uint64_t` のオプションを 0 から `UINT32_MAX` で登録し、`4294967295` と `4294967296` を指定 | 1 つ目は成功、2 つ目は `CPLAT_ERR_OUT_OF_RANGE`。文言は `must be at most 4294967295` の形 |
| A-14 | `int64_t` と `uint64_t` の位置引数に `-5` を指定 | 未知のオプションにならない。`int64_t` は -5 を格納し、`uint64_t` は `CPLAT_ERR_OUT_OF_RANGE` |
| A-15 | 48 関数のそれぞれ | 登録と解析ができる。ハンドルを渡す版と既定のパーサーの版で、結果が同じ |
| A-16 | `cplat_argparser_set_validation_error` に `CPLAT_ERR_OUT_OF_RANGE` を渡し、説明の文を省略 | 文言は既存の `is out of range` |
| A-17 | 範囲付きで登録した項目がある場合の使用方法の表示 | 範囲のない登録の場合と同じ表示 |
| A-18 | 既存の引数解析の単体テスト | 変更なしで成功する |

Table: 項目が指定されたかの問い合わせの受入条件

| 番号 | 入力と条件 | 期待する結果 |
| --- | --- | --- |
| P-1 | 省略できるオプション `-c`、`--count` を登録し、`--count 3` を指定して解析 | `"-c"` と `"--count"` のどちらの問い合わせも、`CPLAT_OK` で 1 |
| P-2 | 同じ登録で、オプションを指定せずに解析 | `CPLAT_OK` で 0。格納先は既定値のまま |
| P-3 | 省略できる位置引数 `service_id` を `int64_t` で登録し、指定した場合と、しない場合 | `"service_id"` の問い合わせが、それぞれ 1 と 0 |
| P-4 | 登録されていない名前 (`"--nothing"`、`"count"`、`"COUNT"`、空文字列) | `CPLAT_ERR_NOT_FOUND`。`*specified_out` を変更しない |
| P-5 | `name` または `specified_out` が NULL。ハンドルの版で `parser` が NULL | `CPLAT_ERR_INVALID_ARGUMENT`。`*specified_out` を変更しない |
| P-6 | 登録の後、解析の前に問い合わせる | `CPLAT_OK` で 0 |
| P-7 | フラグ、文字列のオプション、複数回指定できるオプション、複数個の位置引数 | 1 回以上現れていれば 1、現れていなければ 0 |
| P-8 | `--count 3 --unknown` のように、項目の後ろに誤りがある引数を解析 (解析は失敗) | `"--count"` の問い合わせは 1 |
| P-9 | `--count 12x` のように、値の変換に失敗する引数を解析 | `"--count"` の問い合わせは 1。格納先は変更しない |
| P-10 | 項目を指定して解析した後、同じパーサーで、項目を指定しない引数を解析し直す | 0 に戻る |
| P-11 | ハンドルを渡す版と既定のパーサーの版 | 結果が同じ。2 つのハンドルの結果は互いに影響しない |

### 範囲を指定する整数変換

17 関数のそれぞれで、次を確かめます。

Table: 範囲付きの関数の受入条件

| 番号 | 入力と条件 | 期待する結果 |
| --- | --- | --- |
| R-1 | 値が下限と等しい、上限と等しい、その間にある | `CPLAT_OK` で値を格納 |
| R-2 | 値が下限より 1 小さい、上限より 1 大きい | `CPLAT_ERR_OUT_OF_RANGE`。出力を変更しない |
| R-3 | 値が型の範囲を超える | `CPLAT_ERR_OUT_OF_RANGE`。出力を変更しない |
| R-4 | 符号なしの型に `-1` と `-0` | `CPLAT_ERR_OUT_OF_RANGE`。出力を変更しない |
| R-5 | `""`、`"abc"`、`"12abc"` | `CPLAT_ERR_INVALID_INTEGER`。出力を変更しない |
| R-6 | 下限が上限より大きい | `CPLAT_ERR_INVALID_ARGUMENT`。出力を変更しない |
| R-7 | `value_out` または `text` が NULL、基数が 1 または 37 | `CPLAT_ERR_INVALID_ARGUMENT` |
| R-8 | 下限と上限が等しく、値がその値 | `CPLAT_OK` |
| R-9 | 下限と上限が型の最小値と最大値 | 対応する既存の関数と同じ結果 |

### scanf 系

Table: cplat_sscanf と cplat_vsscanf の受入条件

| 番号 | 入力と条件 | 期待する結果 |
| --- | --- | --- |
| F-1 | 書式 `"%s"`、`"%[^,]"`、`"%ls"`、`"%l[a-z]"`、`"%S"`、`"%ms"`、`"%m[a-z]"` | `EOF`。格納先を変更しない |
| F-2 | 書式 `"%4d %s"` (拒否する変換指定が 2 番目にある) | `EOF`。1 番目の格納先も変更しない |
| F-3 | 書式 `"%*s %4d"`、入力 `"skip 1234"` | 1。値は 1234 |
| F-4 | 書式 `"%%s %2d"`、入力 `"%s 12"` | 1。値は 12 |
| F-5 | 書式 `"%*[^]]%2d"` (集合の中に `]` を含む読み飛ばし) | 拒否しない |
| F-6 | 書式 `"%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x"`、正しい GUID | 11 |
| F-7 | 書式 `"%4u-%2u-%2u%n"`、入力 `"2026-12-15"` | 3。`%n` の値は 10 |
| F-8 | 書式 `"%2d %2d"`、入力 `"12"` | 1 (標準の `sscanf` と同じ部分的な成功) |
| F-9 | 書式 `"%7s"` (幅付きの文字列。規範では使わない) | 拒否せず、標準どおりに動作する |

Table: 廃止と注記の受入条件

| 番号 | 確認の方法 | 期待する結果 |
| --- | --- | --- |
| D-1 | `grep -rnE 'cplat_v?f?scanf[^a-z_]' app framework` (検討文書と生成物を除く) | `cplat_scanf`、`cplat_vscanf`、`cplat_fscanf`、`cplat_vfscanf` が 0 件 |
| D-2 | エクスポート テスト | 廃止する 4 関数がなく、追加する 63 関数があり、型が一致する |
| D-3 | 注記のない呼び出しを探すコマンド | 出力が 0 行 |
| D-4 | `cplat_sscanf` と `cplat_vsscanf` の Doxygen コメント | 拒否する変換指定と戻り値を記載した `@warning` がある |

### GUID の解析

Windows で確かめます。

Table: GUID の解析の受入条件

| 番号 | 入力 | 期待する結果 |
| --- | --- | --- |
| G-1 | `12345678-1234-1234-1234-123456789abc`、`ABCDEF01-2345-6789-ABCD-EF0123456789` | 受け付け、各欄の値が一致する |
| G-2 | `12345678-1234-1234-1234-123456789abcXYZ` (末尾に余分な文字) | 拒否 |
| G-3 | ` -1234567- +12- 0x1-1234-123456789abc` (空白、符号、`0x` を含む) | 拒否 |
| G-4 | `-2345678-1234-1234-1234-123456789abc` (36 文字で、先頭が符号) | 拒否 |
| G-5 | `1-2-3-45-6789abcdef01` (桁が足りない)、`{12345678-1234-1234-1234-123456789abc}` (波括弧付き)、空文字列 | 拒否 |
| G-6 | `12345678_1234-1234-1234-123456789abc` (区切りが `-` でない) | 拒否 |

### 移行

Table: 移行の受入条件

| 番号 | 確認の方法 | 期待する結果 |
| --- | --- | --- |
| M-1 | コーディング規範の「使用しない関数の残存確認」の `grep` (scanf 系を加えた版) と、`_strtoui64` の検索 | 移行の対象 (ウ) の 13 か所と、標準の scanf 系の直接呼び出しが検出されない (cplat のラッパー実装を除く) |
| M-2 | 手書きの分割の関数 (`split_command`、`split_first_token`、porter-test の `next_token`) の検索 | 0 件 |
| M-3 | string-catalog-filter-sample の `insert 12abc 式`、`insert -1 式` | 行番号のエラーになる |
| M-4 | orchestrator-ctl の子プロセス番号に `-4294967295`、`0`、`4`、`2x` | Linux と Windows の両方で拒否する |
| M-5 | struct-meta の patch の既存のテスト | 変更なしで成功する |
| M-6 | 各 app の `make` と `make test` | 成功し、内容のある `.warn` ファイルがない |
| M-7 | 移行の対象 (エ) の 11 か所 | 範囲付きの関数を呼び、変換の後の手書きの範囲の検査がない。etw-viewer は、`parse_process_id_arg` と、規範の例外に触れるコード コメントがない |
| M-8 | porter-test のバーストの件数に `0`、`1`、`1000000`、`1000001`、`-1`、`12x` | `1` と `1000000` だけを受け付け、ほかは件数のエラーになる |
| M-9 | porter の設定の数値の文字列に、下限より 1 小さい値、上限より 1 大きい値、`uint32_t` を超える値、`12x` | 前の 3 つは範囲外、`12x` は不正な値として報告する (既存のテストが変更なしで成功する) |
| M-10 | struct-meta-sample の構造体の選択に `0`、記述子の個数より 1 大きい番号、`-1` | 範囲のエラーを表示して、入力を待ち直す |
| M-11 | bench-tracer のプロセス数とメッセージ数に `0`、`-1`、`abc`、`99999999999` | どれも、使い方を表示して 1 を返す |
| M-12 | tcpServer の `--child` に `12x` と空文字列 (Windows) | 子プロセスがエラーを表示し、異常終了する |
| M-13 | 移行の対象 (オ) の範囲の検査の 10 か所 | 範囲付きの登録を呼び、解析の後の範囲の検査と独自のエラーの表示がない (`hashtable-required-size` の条件付きの検査を除く) |
| M-14 | tcpServer の `--port` に `0` と `65536`、`--workers` と `--conns-per-worker` に `0` と `-1` | 解析の誤りになり、範囲を含む文を表示して失敗で終了する |
| M-15 | orchestrator-child の `--child-id` に `0` と `4` | 解析の誤りになり、`--child-id` と範囲を含む文を表示して失敗で終了する |
| M-16 | etw-viewer の `--pid` に `4294967295`、`4294967296`、`-1`、`12x` (Windows)。`--pid` を指定しない場合と、`--pid 0` | 1 つ目だけを受け付ける。あとの 3 つは解析の誤りになる。指定しない場合は絞り込みなしで動作し、`--pid 0` は「指定あり」として扱う |
| M-17 | porter-test の位置引数 `service_id` に `12x`。3 個の位置引数を正しく指定した場合と、位置引数を指定しない場合 | `12x` は解析の誤りになり、対話コンソールへ進まずに失敗で終了する。正しく指定した場合は起動時に `open` を実行し、指定しない場合は対話コンソールへ進む |
| M-19 | `hashtable-required-size` で、固定長のキーを使う指定のまま `--key-size` を省略、または 0 を指定 | `cplat_argparser_set_validation_error` で記録した誤りを、引数解析の誤りと同じ書式で表示して失敗で終了する |
| M-20 | orchestrator の 4 コマンドに範囲の外の値を指定 | 終了コードは、これまでと同じ 2 |
| M-18 | 整数の値を文字列のオプションまたは位置引数で受け取り、解析の後に `cplat_parse_*` で変換している箇所の検索 (第一者のコマンド) | etw-viewer の `--pid` と porter-test の `service_id` が検出されない |

### 文書

- cplat のコーディング規範、公開 API の逆引き、機能仕様が、この仕様の「文書の変更」のとおりに改められていること。
- 公開 API の逆引きと公開ヘッダーの関数、シグネチャが一致していること。
- 機能仕様の要件 ID と UUID の検証コマンドが成功すること。
- 変更した Markdown が、`text_style_jp.py --dry-run` で指摘なしになること。

## 作業 WBS の案

全体管理文書の 4 番の下に置く小項目の案です。まとまりごとに段階を分けて進められます。4.1 を最初に完了させます。4.2、4.3、4.4 は 4.1 の後であれば、互いに依存しません。4.5 は、4.1 と 4.3 の後に進めます。

Table: 作業の小項目

| 番号 | まとまり | 対象 | 作業 | 確認 |
| --- | --- | --- | --- | --- |
| 4.1 | cplat の基盤 (行の解析と数値変換) | cplat (サブモジュール) | 機能仕様 (`crt.md`) の要件の追加。結果コード `CPLAT_ERR_MULTIPLE_LINES` の追加 (定義、既定の文言、テスト、規範の表)。項目分割の 2 関数、範囲付きの整数変換の 17 関数、`cplat_sscanf` の拒否、4 関数の廃止。mock_cplat、エクスポート テスト、単体テスト。コーディング規範と公開 API の逆引き | 変更を含む最も狭いディレクトリで `make` と `make test`。mock_cplat の変更後は cplat の `make` |
| 4.2 | コメントと空行の読み飛ばし | cplat (サブモジュール) | 機能仕様 (`crt.md`) の要件の追加。`cplat_line_strip_comment` と `cplat_line_is_blank`。mock_cplat、エクスポート テスト、単体テスト。コーディング規範と公開 API の逆引き | 同上 |
| 4.3 | 引数解析 | cplat (サブモジュール) | 機能仕様 (`argparser.md`) の要件の追加と変更。登録の 40 関数の追加、既存の 8 関数の実装の変更、範囲の外の値の文言。項目が指定されたかを問い合わせる 2 関数の追加。公開ヘッダーの使用例の書き換え。mock_cplat、エクスポート テスト、単体テスト。コーディング規範と公開 API の逆引き | 同上 |
| 4.4 | 各 app の移行 (行の解析と数値変換) | cplat、porter (サブモジュール)、string-catalog-sample、struct-meta、process-orchestration-sample (ルート) | 移行のア、イ、ウ、エ。cplat は GUID の解析、trace-cli、pinned-prompt、console.c、範囲の検査。porter は porter-test、config_decode.c、tcpServer_windows.c。ルートの 3 app は、手書きの分割、直接呼び出し、範囲の検査。テストの見直し。app の間は互いに依存しないため、並行して進められます | 変更したソースとテストのディレクトリで `make` と `make test` |
| 4.5 | 各 app の移行 (引数解析) | cplat、porter (サブモジュール)、process-orchestration-sample (ルート) | 移行のオ。cplat は bench-hashtable、hashtable-required-size、string-catalog-filter-required-size、bench-io、etw-viewer。porter は porter-test、tcpServer。process-orchestration-sample は orchestrator の 4 コマンド。テストの見直し | 同上 |
| 4.6 | Windows での確認 | cplat、porter、process-orchestration-sample | GUID の解析のテスト、console.c の移行、orchestrator-ctl の負の数の拒否、`cplat_sscanf` の拒否 (MSVC)、tcpServer_windows.c (範囲の検査と `_strtoui64`)、etw-viewer の `--pid`、引数解析の 64 bit の値の文言。Windows 側のセッションに依頼します | Windows での `make` と `make test` |
| 4.7 | 全体の確認 | ワークスペース全体 | 注記のない呼び出しの確認、残存確認の `grep`、機能仕様の検証コマンド、サブモジュールの参照の更新、CI | CI の成功と、警告のまとめに新しい警告がないこと |

## 永続的な知見の反映計画

Table: 知見と反映先

| 知見 | 反映先 |
| --- | --- |
| 入力の形 (空白区切り、固定幅、空白以外の区切り) と手段の使い分け | cplat のコーディング規範の「scanf 系ラッパー」と「空白区切りの項目分割」の節、公開 API の逆引き |
| scanf 系の危険の種類 (境界外への書き込み、幅と容量の二重管理、項目の切れ目の見落とし、数値の桁あふれ、末尾の余り) | cplat のコーディング規範の「scanf 系ラッパー」の節 |
| 使ってよい変換指定と、桁あふれを起こさない幅の上限 | 同上 |
| `cplat_sscanf` が標準と異なり拒否する書式と、その戻り値 | 公開ヘッダーの `@warning`、cplat のコーディング規範、公開 API の逆引き |
| 注記の接頭辞と、注記のない呼び出しを探すコマンド | cplat のコーディング規範の「検証」 |
| 空白の 5 文字と、LF を区切りに含めない理由 | 公開ヘッダーの Doxygen コメント、機能仕様の「行の項目分割」の節 |
| 項目分割の結果コードの意味 (行末は `CPLAT_ERR_EOF`、改行を含む入力は `CPLAT_ERR_MULTIPLE_LINES`、項目の超過は `CPLAT_ERR_TOO_MANY_ARGUMENTS`) と、項目がなくなるまで取り出すループの形 | 公開ヘッダーの Doxygen コメント、cplat のコーディング規範の「空白区切りの項目分割」の節と結果コードの表 |
| 行の全体が正しい場合だけ出力へ反映する書き方 (一時領域へ読み込んでから代入する) | cplat のコーディング規範の「空白区切りの項目分割」の節の例 |
| 末尾に任意の個数の項目が続く形式の読み方 | 同上、および `cplat_line_next_field` の Doxygen コメントの使用例 |
| コメントの規則 (`#` に固定、行頭か空白の直後、引用符とエスケープを解釈しない) と、項目の途中の `#` をコメントにしない理由 | 公開ヘッダーの Doxygen コメント、cplat のコーディング規範の「行のコメントと空行の読み飛ばし」の節、機能仕様の「行のコメントと空行」の節 |
| 定義ファイルを読むループの形 (行を読む、コメントを取り除く、空行を読み飛ばす、項目に分ける) と、誤りのある行の番号の求め方 | cplat のコーディング規範の「行のコメントと空行の読み飛ばし」の節の例、`cplat_line_strip_comment` の Doxygen コメントの使用例 |
| 引用符で囲んだ文字列を持つ形式 (条件式の一覧) には、行末コメントの除去を使わない | cplat のコーディング規範の「行のコメントと空行の読み飛ばし」の節 |
| 引数解析の整数の値は、用途上の範囲を登録に書く。解析の後に利用側で検査しない。`int` に収まらない値は 64 bit の登録を使う | cplat のコーディング規範の引数解析に関する記載、公開 API の逆引き、公開ヘッダーの使用例 |
| 省略できる項目の指定の有無は、名前で問い合わせる。格納先の既定値との比較で判定しない | cplat のコーディング規範の引数解析に関する記載、公開 API の逆引き、`cplat_argparser_is_specified` の Doxygen コメントの使用例 |
| 範囲では表せない検査 (ほかのオプションに応じて変わる条件) は、利用側で検査し、`cplat_argparser_set_validation_error` で記録する | cplat のコーディング規範の引数解析に関する記載 |
| 用途上の範囲は、範囲付きの関数に渡す。`cplat_parse_*` の後に範囲を手書きで検査しない | cplat のコーディング規範の「数値変換」の節 |
| GUID のような固定の形式は、長さと文字の種類を先に検査してから `cplat_sscanf` で読む | `parse_guid` のコード コメント、cplat のコーディング規範の「scanf 系ラッパー」の節の例 |
| `strtoul` は `unsigned long` の幅が Linux と Windows で異なり、負の数を折り返した値として受け付ける | cplat のコーディング規範の「数値変換」の節の警告 |
