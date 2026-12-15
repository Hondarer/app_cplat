<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-15 12:27:19 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261215-cplat-line-buffer-overview.md`、`261215-cplat-line-buffer-discussion.md`、`261215-cplat-line-buffer-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261215 cplat 行バッファー管理 最終仕様

## 目的と方針

1 行を読む領域の大きさが、利用箇所ごとに固定長で決まっています。行が領域に収まらない場合の扱いも、利用箇所ごとに異なります。対話の入力は、端末からの入力を利用側の固定長の領域へ黙って切り詰め、成功を返します。

この案件では、行の長さに合わせて領域を広げながら読む方式 (動的版) を主軸にします。ファイルの入力と対話の入力の両方を、同じ型の行の領域で受け取ります。行の長さの共通定数は新設しません。

固定長の `cplat_fgets` は、ヒープを使えない経路と固定長で足りる用途のために残し、2 つの欠陥を直します。

> [!NOTE]
> 動的版にも安全上限を設けます。改行のない巨大な入力で、メモリを使い切らないためです。

## 行の領域の型と関数

`cplat/crt/stdio.h` に、行の領域の型と、次の 3 つの関数を追加します。

```c
/** 1 行の安全上限の既定値 [byte] です (終端の NUL を含みます)。 */
#define CPLAT_LINE_BUFFER_MAX_BYTES_DEFAULT 4096U

typedef struct cplat_line_buffer
{
    char *data;        /**< 読んだ行です。常に NUL で終わります。未確保の場合は NULL です。 */
    size_t length;     /**< 読んだ行の長さ [byte] です。改行と終端の NUL を含みません。 */
    size_t capacity;   /**< data の確保済みの大きさ [byte] です。 */
    size_t lines_read; /**< これまでに読んだ行の数です (上限を超えて読み捨てた行を含みます)。 */
} cplat_line_buffer;

void cplat_line_buffer_init(cplat_line_buffer *buffer);
int cplat_line_buffer_read(cplat_line_buffer *buffer, FILE *stream, size_t max_bytes, cplat_error *detail_out);
void cplat_line_buffer_dispose(cplat_line_buffer *buffer);
```

- 利用側は、型の項目を読むだけにし、書き換えません。
- `cplat_line_buffer_init` は、すべての項目を 0 (NULL) にします。確保はしません。
- `cplat_line_buffer_dispose` は、確保した領域を解放し、すべての項目を 0 (NULL) に戻します。NULL を渡しても安全です。破棄の後は、再び読むことができます。
- 利用の例:

```c
cplat_line_buffer line;
int rc;

cplat_line_buffer_init(&line);
while ((rc = cplat_line_buffer_read(&line, stream, 0U, NULL)) == CPLAT_OK)
{
    /* line.data と line.length を使う */
}
cplat_line_buffer_dispose(&line);
```

### 1 行の読み込みの契約

`cplat_line_buffer_read` は、`stream` から 1 行を読み、`buffer` に格納します。

Table: cplat_line_buffer_read の契約

| 項目 | 契約 |
| --- | --- |
| 対象 | `FILE *` だけを対象にします。 |
| 領域 | 行の長さに合わせて `data` を広げます。前の呼び出しで確保した領域を使い回し、縮めません。 |
| 安全上限 | `max_bytes` は、終端の NUL を含めた 1 行の上限 [byte] です。0 の場合は `CPLAT_LINE_BUFFER_MAX_BYTES_DEFAULT` (4096) を使います。上限は呼び出しごとに指定します。 |
| 改行 | LF と CRLF を行の区切りとし、取り除きます。LF を伴わない単独の CR は、本文として残します。 |
| 最後の行 | 改行で終わらない最後の行も、1 行として返します。 |
| 先頭の BOM | `lines_read` が 0 の場合 (この領域で最初に読む行) だけ、行の先頭の UTF-8 の BOM (EF BB BF) を取り除きます。オプションはありません。2 行目以降の行の先頭の EF BB BF は、本文として残します。 |
| 行の途中の NUL | 拒否しません。`length` は、NUL を含めた実際の長さです。利用側は `strlen(data) != length` で検出できます。 |
| 文字コード | 検証しません。 |
| 上限を超えた行 | 行末 (LF、または入力の終わり) まで読み捨て、`CPLAT_ERR_LIMIT_EXCEEDED` を返します。次の呼び出しは、次の行の先頭から読みます。 |
| 失敗時の出力 | `CPLAT_OK` 以外を返す場合は、`length` を 0 にし、`data` が確保済みであれば空の文字列にします。確保済みの領域は解放しません。 |
| 行の数 | 1 行を返した場合と、上限を超えて読み捨てた場合に、`lines_read` に 1 を足します。 |
| スレッド セーフ | `cplat_fgets` と同じく、条件付きスレッド セーフです。異なるストリームと領域に対する呼び出しは同時に実行できます。 |

Table: cplat_line_buffer_read の戻り値

| 戻り値 | 条件 |
| --- | --- |
| `CPLAT_OK` | 1 行を読みました。 |
| `CPLAT_ERR_EOF` | 読む行がありません。 |
| `CPLAT_ERR_LIMIT_EXCEEDED` | 行が安全上限を超えました (行は読み捨てます)。 |
| `CPLAT_ERR_OUT_OF_MEMORY` | 領域を広げられませんでした。 |
| `CPLAT_ERR_INVALID_ARGUMENT` | `buffer` または `stream` が NULL です。または、`max_bytes` が 1 です (本文を 1 バイトも格納できません)。 |
| `errno` に対応する共通結果コード | ストリームの読み取りに失敗しました。`detail_out` に詳細を格納します。`errno` が 0 の場合は `EIO` として扱います (`cplat_fgets` と同じ)。 |

> [!IMPORTANT]
> BOM を取り除くのは、この領域で最初に読む行だけです。API はファイルの先頭かどうかを知らないため、途中まで読んだストリームで新しい領域を使い始めると、その最初の行の先頭の EF BB BF も取り除きます。この性質を公開ヘッダーの Doxygen と機能仕様に明記します。

### ファイルの開き方

行を読むファイルは、バイナリ モード (`"rb"`) で開きます。改行は `cplat_line_buffer_read` が扱います。Windows のテキスト モードは CRLF を LF へ変換するため、OS によって改行の扱いが変わるのを避けます。

## cplat_fgets の欠陥の修正

`cplat_fgets` の引数と戻り値は変えず、次の 2 つの欠陥を直し、収まらない行の扱いを変えます。

1. **容量ちょうどの最後の行**: 改行で終わらない最後の行が `dest` をちょうど満たす場合に、`CPLAT_ERR_BUFFER_TOO_SMALL` ではなく `CPLAT_OK` を返します。行の本文が収まり、続く改行 (LF または CRLF) だけが収まらない場合も、改行を読み進めて `CPLAT_OK` を返します。
2. **行の途中の NUL**: 行が `dest` に収まったかどうかを、`strlen` ではなく実際に読んだバイト数で判定します。行の途中に NUL があっても、収まらない行に `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。
3. **収まらない行**: `dest` を空にし、行末 (LF、または入力の終わり) まで読み捨てて `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。次の呼び出しは、次の行の先頭から読みます (`cplat_line_buffer_read` の上限超過と同じ考え方です)。

`dest` をちょうど満たした後は、次の 1 バイトで判定します。

Table: cplat_fgets で dest をちょうど満たした後の判定

| 次のバイト | 判定 |
| --- | --- |
| LF、または入力の終わり | 行が収まったものとして `CPLAT_OK` を返します。 |
| CR | さらに次の 1 バイトを読みます。LF なら `CPLAT_OK` を返します。LF 以外なら、行末まで読み捨てて `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。入力の終わりなら、CR は本文の 1 バイトで収まらないため、`CPLAT_ERR_BUFFER_TOO_SMALL` を返します。 |
| そのほか | 行末まで読み捨てて `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。 |

> [!NOTE]
> 収まらない行の残りを次の呼び出しで読めるようにすると、`dest` をちょうど満たした直後の CR に LF 以外が続く場合に、2 バイトの押し戻しが要ります。C の規格が保証する押し戻しは 1 バイトだけです。行末まで読み捨てる扱いは、押し戻しを使いません。

次の契約は変えません。

- BOM は取り除きません (行の数を持たないためです)。
- 行の途中に NUL がある行は、C の文字列としては短く見えます。NUL を検出する必要がある場合は、`cplat_line_buffer_read` を使います。

公開ヘッダーの改行の記載を「LF、CR、CRLF は除去」から「LF と CRLF を除去し、単独の CR は残す」に直します (実際の振る舞いに合わせます)。

## 対話の入力の受け取り口

通常プロンプトと固定プロンプトの入力関数は、固定長の `(char *buf, size_t buf_size)` の代わりに `cplat_line_buffer *line` を受け取ります。固定長の受け取り口は廃止します。

Table: 対話の入力の関数の引数の変更

| 関数 (マクロを含む) | 変更前 | 変更後 |
| --- | --- | --- |
| `cplat_prompt_readline`、`cplat_prompt_readline_at` | `char *buf, size_t buf_size` | `cplat_line_buffer *line` |
| `cplat_prompt_readline_with_initial`、`cplat_prompt_readline_with_initial_at` | 同上 | 同上 |
| `cplat_prompt_readline_fmt`、`cplat_prompt_readline_fmt_at` | 同上 | 同上 |
| `cplat_pinned_prompt_readline`、`cplat_pinned_prompt_readline_at` | 同上 | 同上 |
| `cplat_pinned_prompt_readline_with_initial`、`cplat_pinned_prompt_readline_with_initial_at` | 同上 | 同上 |
| `cplat_pinned_prompt_readline_fmt`、`cplat_pinned_prompt_readline_fmt_at` | 同上 | 同上 |

- **上限**: 入力の上限は、これまでどおりプロンプトの作成時の `input_max_bytes` (終端の NUL を含む。0 の場合は `CPLAT_PROMPT_INPUT_BYTES_DEFAULT`) です。端末の入力欄は、上限を超える入力を受け付けません。確定した入力は、切り詰めずに `line` へ格納します。
- **端末でない入力**: 上限を超える行は、行末まで読み捨てて `CPLAT_ERR_LIMIT_EXCEEDED` を返します (`CPLAT_ERR_BUFFER_TOO_SMALL` は返さなくなります)。次の呼び出しは、次の行の先頭から読みます。
- **BOM**: 対話の入力では BOM を取り除きません。`line` の `lines_read` は変えません。
- **失敗時の出力**: `cplat_line_buffer_read` と同じく、`length` を 0 にし、確保済みの `data` を空の文字列にします。
- **戻り値**: `CPLAT_ERR_BUFFER_TOO_SMALL` を、`CPLAT_ERR_LIMIT_EXCEEDED` (端末でない入力の上限超過) と `CPLAT_ERR_OUT_OF_MEMORY` (`line` を広げられない場合) に置き換えます。そのほかの戻り値は変えません。
- **Windows の端末でない入力**: 内部で使っていた `cplat_fgets` (`prompt_windows.c`) を、BOM を取り除かない内部の行の読み込みに置き換えます。Linux の端末でない入力は、これまでどおり 1 バイトずつ読みます。

## 既存のコードの移行

第一者のすべての app の、次の利用箇所を同じ変更で移行します。

Table: 移行する利用箇所

| app | 利用箇所 | 移行の内容 |
| --- | --- | --- |
| cplat | `trace-cli` | 対話の入力を `cplat_line_buffer` で受け取ります。入力行を分ける作業用の固定長の配列 (`trace_cli_process_line` の `TRACE_CLI_LINE_MAX`) を、行の複製 (`cplat_strdup`) に置き換えます。 |
| cplat | `pinned-prompt` | 対話の入力を `cplat_line_buffer` で受け取ります。 |
| cplat | `bench-io` の `bench_report.c` | 生の `fgets` を `cplat_line_buffer_read` に置き換え、`"rb"` で開きます。 |
| cplat | `prompt_windows.c` (内部) | 前節のとおりです。 |
| string-catalog-sample | `string-catalog-filter-sample.c` | 対話の入力を `cplat_line_buffer` で受け取ります。次の入力欄の初期値の固定長の配列 (`s_next_input`) を、確保した文字列に置き換えます。 |
| string-catalog-sample | `sample_filter_file.c` | `cplat_fgets` と読み捨てのループと自前の BOM の除去を、`cplat_line_buffer_read` に置き換えます。フィルターの行の幅の検査は、読み込んだ後の長さの検査として残します。 |
| struct-meta | `struct_meta_sample.c`、`patch.c` | 対話の入力を `cplat_line_buffer` で受け取ります。 |
| porter | `porter-test` | 対話の入力を `cplat_line_buffer` で受け取り、65537 バイトの配列を廃止します。プロンプトの `input_max_bytes` を、メッセージの上限 (`POTR_MAX_MESSAGE_SIZE`) にコマンドと選択肢と空白のための余裕 (1024 バイト) を加えた値にし、端末からも最長のメッセージを入力できるようにします。`send` の本文の長さは入力行を解析した後に確かめ、メッセージの上限を超える場合は上限を示すエラーを表示します。 |
| porter | `porter-bench.cc` | 生の `std::fgets` を `cplat_line_buffer_read` に置き換え、`"rb"` で開きます。 |

各 app の単体テストと mock (mock_cplat の対話の入力の mock を含む) を、新しい引数に合わせて直します。

> [!NOTE]
> 次のものは、この案件の対象外です。
>
> - テスト コードの生の `fgets` (`testPortTest.cc`、`traceSyslogTest.cc`)。
> - 出力の行の組み立て (`console.c` の `CONSOLE_DIAG_LINE_BYTES`、`trace_file.c` の `TRACE_FILE_LINE_BUF`)。行を読むのではなく、書く行を組み立てる領域です。
> - 固定長の小さな領域での走査 (`potr_auth.c` の `POTR_AUTH_PEM_LINE_CAP`、`service_linux.c` の `SYSTEMCTL_VERSION_LINE_SIZE`)。`FILE *` から行を読む処理ではありません。
> - 仕様やプロトコルで決まる上限 (フィルターの行の幅、PEM、メッセージ長など)。読み込んだ後の長さの検査として利用側に残します。

## 対象と変更点

Table: 更新する成果物

| 成果物 | 変更 |
| --- | --- |
| `app/cplat/prod/include/cplat/crt/stdio.h` と実装 | `cplat_line_buffer` と 3 つの関数の追加、`cplat_fgets` の修正と Doxygen の訂正 |
| `app/cplat/prod/include/cplat/prompt/prompt.h`、`pinned_prompt.h` と実装 | 入力関数の受け取り口の変更 |
| `app/cplat/test/` | mock_cplat (3 つの関数の追加と対話の入力の mock の変更)、exportTest、単体テスト |
| `app/cplat/docs/functional-spec/crt.md`、`prompt.md` | 要件の追加と変更 |
| `app/cplat/docs/coding-guideline.md`、`api-cheatsheet.md` | 行入力の使い分けの改定 |
| 移行する各 app のコードとテスト | 前節のとおり |

## 正本ドキュメントへの反映

- **コーディング規範** (`app/cplat/docs/coding-guideline.md` の行入力と危険な標準関数の表): 1 行の読み込みは `cplat_line_buffer_read` を既定とし、`cplat_fgets` はヒープを使えない経路と固定長で足りる用途に使うことを書きます。行を読むファイルを `"rb"` で開くことを書きます。生の `fgets` は、規範にある既存の検出の手順 (`grep`) の対象のままです。生の `fgets` を検出するほかの機械的な仕組みはリポジトリにないため、新しい検査は加えません。
- **api-cheatsheet** (`app/cplat/docs/api-cheatsheet.md`): `gets` と `fgets` の代替に `cplat_line_buffer_read` を加え、使い分けを書きます。
- **機能仕様** (`app/cplat/docs/functional-spec/crt.md`): 行の長さに合わせて読む機能の要件 (安全上限、上限を超えた行の読み捨て、LF と CRLF、最初の行の BOM の除去、行の途中の NUL を含む長さ) を追加します。
- **機能仕様** (`app/cplat/docs/functional-spec/prompt.md`): 確定した入力を切り詰めずに返すことと、端末でない入力の上限超過の扱いを追加します。
- **公開ヘッダーの Doxygen**: 前述の契約 (特に BOM の対象が最初に読む行だけであること) を書きます。

## 受入条件

1. `cplat_line_buffer_read` の単体テストで、次を確かめます。
    - LF、CRLF、単独の CR、改行で終わらない最後の行、空の行。
    - 上限ちょうどの行と、上限を 1 バイト超える行。上限を超えた後の呼び出しが次の行を読むこと。`max_bytes` が 0 の場合に 4096 を使うこと。
    - 最初の行の BOM を取り除き、2 行目の行頭の EF BB BF を残すこと。
    - 行の途中の NUL を含む長さ。
    - 読む行がない場合、ストリームの失敗、領域を広げられない場合 (mock による失敗) の戻り値と出力 (長さ 0、空の文字列、領域を残すこと)。
    - 引数の誤り。
2. `cplat_fgets` の単体テストで、2 つの欠陥が直ったこと (容量ちょうどの最後の行、行の途中の NUL を含む収まらない行)、ちょうど満たした後の判定の表の各行、収まらない行を読み捨てて次の呼び出しが次の行を読むこと、変えない契約を確かめます。
3. 対話の入力の単体テストで、端末の入力を切り詰めずに返すこと、端末でない入力の上限超過で行を読み捨てて `CPLAT_ERR_LIMIT_EXCEEDED` を返すこと、BOM を取り除かないこと、領域を広げられない場合の戻り値を確かめます。
4. 移行した各 app の単体テストが成功し、porter-test が 65535 バイトの本文を `send` で受け付け、65536 バイトの本文をエラーにすることを確かめます。
5. exportTest が新しい関数の公開を確かめます。機能仕様の検査 (`check_functional_spec`) が成功します。
6. Linux の局所テスト、Windows 側のセッションでの局所テスト、CI が成功し、内容のある `.warn` と CI の警告のまとめがありません。
