<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-01 20:05:00 JST
最終更新エージェント: claude code (Fable。主セッション session_01KJc53SJRB158pcoMsVAZVz から起動したサブエージェント)
稼働 OS: Linux (WSL)
上流文書: `261130-cplat-account-session-overview.md` (全体管理文書)、`261130-cplat-account-session-discussion.md` (検討用 Markdown)、`261130-cplat-account-session-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261130 cplat アカウントとセッション 最終仕様

ファイル名: `261130-cplat-account-session-design.md`

## 概要

cplat に、次の 4 つの機能を追加します。

Table: 追加する機能

| 機能 | 内容 | 段階 |
| --- | --- | --- |
| アカウントの識別 | ユーザーとグループの識別子の取得、名前との相互変換、文字列との相互変換、比較 | 1 |
| 起動用のトークンと起動ユーザーの指定 | 別ユーザーとして子プロセスを起動するための資格 (トークン) の取得と、`cplat_process_start()` での起動ユーザーの指定 | 1 |
| ログイン セッション | セッションの列挙、セッションのユーザーのトークン (昇格版を含む) の取得、セッション上での GUI プロセスの起動 | 2 |
| サービスへのセッション変化の通知 | サービスの OS イベントへの接続、切断、ロック、ロック解除の追加と、ユーザーのアカウント識別子の配送 | 3 |

用語は次のとおりです。

- **アカウント**: ユーザーとグループの総称です。
- **トークン**: 別ユーザーとしてプロセスを起動するための資格です。Windows ではアクセス トークン、Linux では uid、gid、補助グループの組です。
- **ログイン セッション**: Windows の Remote Desktop Services のセッション、Linux の systemd-logind のセッションです。
- **セッション 0**: Windows のサービスが動く専用のセッションです。ユーザーの画面は別のセッションになります。
- **ログオン SID**: Windows でログオンのたびに作られる一時的な SID です。デスクトップは、ログイン中のユーザーのログオン SID に描画を許可しています。
- **S4U ログオン**: Windows で、サービスがパスワードなしでユーザーのトークンを得る仕組み (Service for User) です。

この文書の行番号は、2026-12-01 の `main` (ワークスペースのルート `d9201f97`、`app/cplat` `8a6caad2`、`framework/testfw` `5778b41`) のものです。実装の時点で行がずれている場合は、関数名、型名、項目名で位置を特定してください。  
パスは、特記がない限りワークスペースのルートからの相対パスです。

## 共通の方針

### 互換性と範囲

- 公開の構造体 `cplat_process_options` (末尾への追加) と `cplat_service_event_info` (項目の置き換え) を変更します。旧い項目 (`const char *session_id`、`pad`) は残しません。
- ゼロ初期化した `cplat_process_options` は、変更の前と同じく現在のユーザーで起動します。既存の呼び出し元 (`app/cplat/prod/src/cmd/bench-tracer/bench-tracer.c`、`app/cplat/prod/libsrc/cplat/service/service_linux.c`、`app/process-orchestration-sample/prod/src/cmd/orchestrator-parent/main.c`) は、ソースを変更せず再コンパイルだけを行います。
- 結果コードは追加しません。既存の `CPLAT_ERR_*` だけを使います。
- 待機時間と時刻の値を持つ API は追加しません。

### 結果コードとエラーの詳細

- OS の呼び出しで失敗する関数は、末尾に `cplat_error *detail_out` (NULL 可) を持ちます。失敗時は `prod/include_internal/cplat/base/error_internal.h` の `cplat_internal_error_report_errno()`、`cplat_internal_error_report_windows_error()`、および結果コードを指定する `*_as()` を使い、出力引数とスレッドの直前値へ同じ詳細を記録します。成功時は `cplat_internal_error_report_success()` でクリアします。
- OS の呼び出しに由来しない失敗 (引数の検証、種別の不一致、対象外の OS) は、`cplat_internal_error_record_success(detail_out)` で詳細をクリアしてから結果コードを返します。
- 引数の検証は OS の呼び出しより前に行い、`CPLAT_ERR_INVALID_ARGUMENT` を返します。出力引数は、成功した場合だけ書き換えます (ハンドルの出力引数は、検証の後に NULL を格納してから処理を始めます)。
- 既定の対応 (`cplat_internal_result_from_errno()`、`cplat_internal_result_from_windows_error()`) と異なる結果コードを返す OS のエラーは、次の表のとおり `*_as()` で指定します。表にないエラーは既定の対応に従います。

Table: 既定の対応と異なる結果コード

| OS のエラー | 発生箇所 | 結果コード |
| --- | --- | --- |
| `ERROR_NONE_MAPPED` (1332) | `LookupAccountNameW`、`LookupAccountSidW` | `CPLAT_ERR_NOT_FOUND` |
| `ERROR_NO_SUCH_USER` (1317) | `LsaLogonUser` の変換後のエラー | `CPLAT_ERR_NOT_FOUND` |
| `ERROR_LOGON_FAILURE` (1326) | `LogonUserW`、`LsaLogonUser` の変換後のエラー、`CreateProcessWithLogonW` | `CPLAT_ERR_PERMISSION_DENIED` |
| `ERROR_NO_TOKEN` (1008) | `WTSQueryUserToken` | `CPLAT_ERR_NOT_FOUND` |
| `ERROR_CTX_WINSTATION_NOT_FOUND` (7022) | `WTSQueryUserToken`、`WTSQuerySessionInformationW` | `CPLAT_ERR_NOT_FOUND` |
| `LsaRegisterLogonProcess` の失敗 (NTSTATUS を `LsaNtStatusToWinError` で変換した値) | `LsaRegisterLogonProcess` | `CPLAT_ERR_PERMISSION_DENIED` |
| `-ENXIO`、`-ENODATA` (libsystemd の戻り値。符号を反転して errno として記録) | sd-login の関数 | `CPLAT_ERR_NOT_FOUND` |

### 命名と配置

- 型と関数の接頭辞は、アカウントが `cplat_account_`、セッションが `cplat_session_` です。略語は使いません。
- 公開ヘッダーは `app/cplat/prod/include/cplat/account/` と `app/cplat/prod/include/cplat/session/`、実装は `app/cplat/prod/libsrc/cplat/account/` と `app/cplat/prod/libsrc/cplat/session/` に置きます。新しいサブディレクトリには、`app/cplat/prod/libsrc/cplat/service/makefile` と同じ内容の `makefile` を置きます (サブディレクトリ走査方式。`makepart.mk` で `ADD_SRCS` に列挙しません)。
- OS ごとの実装ファイル (`*_linux.c`、`*_windows.c`) は、既存の `service_linux_events.c` と同じ形にします (ファイル全体を `#if defined(PLATFORM_LINUX)` などで囲み、対象外の OS での空の翻訳単位の扱いも同じにします)。対象外の OS で `CPLAT_ERR_UNSUPPORTED` を返す関数の本体は、OS に依存しないファイルではなく、各 OS の実装ファイルに置きます。
- Doxygen コメントは宣言側に書き、定義の直前には既存と同じ誘導マーカー (`/* Doxygen コメントは、宣言に記載 */`) を置きます。公開関数には、スレッド セーフ、必要な権限、OS の差を書きます。
- 非自明な OS の仕様をコードへ反映する箇所には、`see: <URL>` を残します。URL は [参照する公開資料](#参照する公開資料) の表から選びます。
- `app/cplat/prod/libsrc/cplat/runtime/process.c` では、前処理の分岐の中の関数定義の並びに、マクロと変数を加えません。マクロはファイルの先頭のマクロの並び (65 行目から 84 行目) へ、型は `struct cplat_process` の近くへ置きます。

### テストの注意

- `mock_cplat` をリンクするテストでは、cplat の公開関数も mock になります。gmock のマッチャー (`Truly`、`ResultOf` など) の判定の中から cplat の関数 (`cplat_account_id_equals()`、`cplat_session_id_equals()` を含む) を呼ぶと、gmock が保持している排他を取り直そうとして止まります。比較する値は `EXPECT_CALL` の前に変数へ作り、マッチャーの中では構造体のメンバーを `memcmp` や `strcmp` で直接比べます。
- テストのディレクトリにある製品ソースと同名のファイル (`processTest/process.c`、`serviceLinuxTest/service_linux_events.c` など) は、ビルドが取り込んだ複製または記号リンクです。編集せず、`prod/` の正本を変更します。`*.inject.c` と `*.inject.h` はテストの資産であり、編集の対象です。
- `test/**/results/` と `docs/doxybook2*/` は生成物です。手作業で変更しません。
- テストは、既存のテストと同じ書き方 (Arrange、Pre-Assert、Act、Assert と、手順・確認のコメント) で書きます。`framework/testfw/docs/how-to-test.md` と `framework/testfw/docs/about-test-phase.md` に従います。Mock オブジェクトの変数名は、型名を小文字にした名前 (`mock_windows`、`mock_cplat` など) にします。
- `mock_cplat` をリンクするテストの翻訳単位は、`mock_cplat.h` をインクルードします。
- 単体テストから呼べないライブラリ内部の関数 (ほかのモジュールの `cplat_internal_*`) は、テストの `.cc` に `extern "C"` の代役を定義し、受け取った引数を記録して検証します。代役が必要な関数は、各単位のテストの表に示します。
- override ヘッダーを新設した後は、影響するテストの `obj/` を、そのテストのディレクトリの `obj` だけ削除してから再ビルドします (`make clean` は実行しません)。

### ビルドの順序

- 同時に実行する `make` は 1 本だけです。`make clean` は実行しません。
- testfw を変更した後は `make -C framework/testfw` を、cplat の公開ヘッダーまたは `mock_cplat` を変更した後は `make -C app/cplat` を先に実行してから、個別のテストと利用側 (`app/service-sample`、`app/process-orchestration-sample`) をビルドします。古いライブラリとリンクすると、定義の不一致で異常な動作になります。

### 共通の確認

各作業の単位の受入条件にある「共通の確認」は、次のすべてを指します。コマンドはワークスペースのルートで実行します。

```bash
git clang-format --diff -- <変更した C と C++ のファイル>
python3 app/general/bin/check_c_topdown.py <変更した prod の .c と .h>
python3 app/general/bin/check_c_doxygen_marker.py <変更した prod の .c と .h>
python3 app/general/bin/check_c_blank_lines.py <変更した prod の .c と .h>
find app/cplat app/service-sample framework/testfw -name '*.warn' -size +0 -newer <単位の開始時に作った空ファイル> -print || true
```

- `git clang-format --diff` の出力が「変更なし」であること。差分が出た場合は `git clang-format -- <ファイル>` で整形します (作業ツリーだけを書き換え、インデックスは変更しません)。サブモジュール (`app/cplat`、`framework/testfw`) のファイルは、そのサブモジュールのディレクトリで実行します。
- 3 つの検査の指摘が、その単位の開始時より増えていないこと (新規のファイルは指摘 0 件)。
- 内容のある `.warn` が新しくできていないこと。
- Markdown を変更した場合は、ファイルごとに `python3 framework/docsfw/bin/text_style_jp.py --dry-run <ファイル>` を実行し、問題がなければ `--in-place` を実行すること。
- Git の書き込み操作 (`add`、`add -N`、`commit`、`stash`、`rm`、`mv`) を行わないこと。ファイルの削除は `rm` で行います。

### Windows での検証

Windows の実機が必要なビルドとテストは、Windows 側の Claude Code のセッション (Remote Control) へ依頼します。依頼には、この文書のパスと対象の単位を示し、テストの結果の要約、内容のある `.warn` の有無、`git status` を報告するよう求めます。検証はテストのディレクトリを指定した `make test` にし、`app/cplat` の全体のテスト (約 2 時間) は W15 だけで依頼します。  
Windows 専用のテストのソースは Linux 側で作成し、実行を Windows 側へ依頼します。Linux 側では、Windows 専用のテストがビルドの対象外 (`SKIP_BUILD = LINUX`) になることだけを確かめます。

## 公開 API

### アカウントの識別 (account.h)

新規ファイル: `app/cplat/prod/include/cplat/account/account.h` (Doxygen のグループは `CPLAT_ACCOUNT`)

```c
/** アカウント識別子の値の最大長 [byte]。Windows の SECURITY_MAX_SID_SIZE に合わせる。 */
#define CPLAT_ACCOUNT_ID_VALUE_SIZE 68U
/** アカウント識別子の文字列表現を収める配列の大きさ [byte]。SID の文字列の最大 183 文字と終端を収める。 */
#define CPLAT_ACCOUNT_ID_TEXT_SIZE 192U
/** アカウントの名前を収める配列の大きさ [byte]。Windows の「ドメイン\名前」(各 256 文字) の UTF-8 と終端を収める。 */
#define CPLAT_ACCOUNT_NAME_SIZE 1540U

typedef enum cplat_account_kind
{
    CPLAT_ACCOUNT_KIND_NONE = 0, /**< 識別子が未設定。 */
    CPLAT_ACCOUNT_KIND_USER = 1, /**< ユーザー。 */
    CPLAT_ACCOUNT_KIND_GROUP = 2 /**< グループ。 */
} cplat_account_kind;

typedef enum cplat_account_current
{
    CPLAT_ACCOUNT_CURRENT_REAL = 1,     /**< Linux: 実 ID / Windows: プロセスのトークン。 */
    CPLAT_ACCOUNT_CURRENT_EFFECTIVE = 2 /**< Linux: 実効 ID / Windows: 偽装中はスレッドのトークン、それ以外はプロセスのトークン。 */
} cplat_account_current;

typedef struct cplat_account_id
{
    uint32_t kind;                              /**< cplat_account_kind の値。 */
    uint32_t size;                              /**< value の有効な長さ [byte]。 */
    uint8_t value[CPLAT_ACCOUNT_ID_VALUE_SIZE]; /**< Linux: uid または gid (4 [byte]、ホストのバイト順) / Windows: SID。 */
} cplat_account_id;

CPLAT_EXPORT int CPLAT_API cplat_account_get_current(cplat_account_kind kind, cplat_account_current which,
                                                     cplat_account_id *id_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_account_lookup_name(const char *name, cplat_account_kind kind,
                                                     cplat_account_id *id_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_account_get_name(char *name_out, size_t name_size, cplat_error *detail_out,
                                                  const cplat_account_id *id);
CPLAT_EXPORT int CPLAT_API cplat_account_id_to_string(char *text_out, size_t text_size, const cplat_account_id *id);
CPLAT_EXPORT int CPLAT_API cplat_account_id_from_string(cplat_account_id *id_out, const char *text,
                                                        cplat_account_kind kind);
CPLAT_EXPORT int CPLAT_API cplat_account_id_equals(const cplat_account_id *left, const cplat_account_id *right);
```

共通の規則:

- `cplat_account_id` は値型です。代入でコピーでき、確保と解放は不要です。`sizeof(cplat_account_id)` は 76 で、`static_assert` で固定します。
- 有効な識別子は、`kind` が USER または GROUP、`size` が 1 以上 68 以下で、`value` の `size` より後ろがすべて 0 です。cplat が返す識別子は、この形を満たします。ゼロ初期化した値 (`kind` が NONE) は「未設定」を表します。
- 識別子を受け取る関数は、`kind` が USER と GROUP 以外、`size` が 0 または 68 超、Linux で `size` が 4 以外、Windows で `IsValidSid()` が偽または `GetLengthSid()` が `size` と異なる場合に、`CPLAT_ERR_INVALID_ARGUMENT` を返します。
- 文字列表現は OS 固有の書式です。Linux は 10 進の数値 (`"1000"`)、Windows は SID の文字列 (`"S-1-5-21-..."`) です。OS 間で互換性はありません。Doxygen コメントに明記します。
- UAC で昇格してもユーザーの識別子は変わりません。管理者権限の判定には `cplat_elevated_process_is_elevated()` を使うことを、Doxygen コメントに書きます。

Table: アカウントの識別の関数の仕様

| 関数 | Linux | Windows | 主な結果コード |
| --- | --- | --- | --- |
| `cplat_account_get_current` | USER は `getuid()` (REAL) と `geteuid()` (EFFECTIVE)、GROUP は `getgid()` と `getegid()` | REAL は `OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY)`。EFFECTIVE は `OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE)` を試し、`ERROR_NO_TOKEN` の場合はプロセスのトークン。USER は `GetTokenInformation(TokenUser)`、GROUP は `GetTokenInformation(TokenPrimaryGroup)`。トークンのハンドルは `CloseHandle` で閉じる | `kind` が USER と GROUP 以外、`which` が未定義、`id_out` が NULL は `CPLAT_ERR_INVALID_ARGUMENT` |
| `cplat_account_lookup_name` | USER は `getpwnam_r()`、GROUP は `getgrnam_r()`。作業用の領域は 1024 [byte] から始め、`ERANGE` のたびに 2 倍にして 65536 [byte] まで試す (超えたら `CPLAT_ERR_LIMIT_EXCEEDED`)。戻り値が 0 で結果が NULL の場合は `CPLAT_ERR_NOT_FOUND` | 名前を UTF-16 へ変換し、`LookupAccountNameW(NULL, ...)` を呼ぶ。SID は 68 [byte]、ドメイン名は 257 文字の配列で受ける。種別が `SidTypeUser` なら USER、`SidTypeGroup`、`SidTypeAlias`、`SidTypeWellKnownGroup` なら GROUP。求めた `kind` と異なる場合と、それ以外の種別の場合は、詳細に `ERROR_NONE_MAPPED` を記録して `CPLAT_ERR_NOT_FOUND` | `name` が NULL または空、`kind` が USER と GROUP 以外、`id_out` が NULL は `CPLAT_ERR_INVALID_ARGUMENT`。不正な UTF-8 は `CPLAT_ERR_INVALID_ENCODING` (Windows) |
| `cplat_account_get_name` | USER は `getpwuid_r()`、GROUP は `getgrgid_r()`。作業用の領域の扱いは上と同じ。名前だけを返す | `LookupAccountSidW(NULL, ...)` を呼び、`ドメイン\名前` を UTF-8 で返す (ドメイン名が空の場合は名前だけ) | 収まらない場合は `CPLAT_ERR_BUFFER_TOO_SMALL` (出力の先頭は空文字列にする)。該当なしは `CPLAT_ERR_NOT_FOUND` |
| `cplat_account_id_to_string` | 符号なし 10 進 | `S-<版>-<権限>-<副権限>...`。権限は 2^32 未満なら 10 進、以上なら `0x` と 12 桁の 16 進。OS の関数を使わず、SID のバイト列から組み立てる | 収まらない場合は `CPLAT_ERR_BUFFER_TOO_SMALL` |
| `cplat_account_id_from_string` | 符号、空白、桁以外の文字を含まない 10 進。`UINT32_MAX` を超える場合は `CPLAT_ERR_OUT_OF_RANGE` | `S-1-` で始まる SID の文字列を、OS の関数を使わず解析する。副権限は 1 個以上 15 個以下。`BA` などの別名は受け付けない | 書式の不正は `CPLAT_ERR_INVALID_ARGUMENT` |
| `cplat_account_id_equals` | `kind`、`size`、`value` の先頭 `size` バイトが等しければ 1、それ以外は 0。どちらかが NULL なら 0 | 同左 | 戻り値は 1 または 0 |

### 起動用のトークン (account_token.h)

新規ファイル: `app/cplat/prod/include/cplat/account/account_token.h` (グループは `CPLAT_ACCOUNT`)

```c
typedef struct cplat_account_token cplat_account_token; /**< 起動用のトークン。 */

CPLAT_EXPORT int CPLAT_API cplat_account_token_logon(const char *name, const char *password,
                                                     cplat_account_token **token_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_account_token_from_id(const cplat_account_id *id, cplat_account_token **token_out,
                                                       cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_account_token_get_id(const cplat_account_token *token, cplat_account_id *id_out,
                                                      cplat_error *detail_out);
CPLAT_EXPORT void CPLAT_API cplat_account_token_dispose(cplat_account_token *token);
```

Table: 起動用のトークンの関数の仕様

| 関数 | Linux | Windows |
| --- | --- | --- |
| `cplat_account_token_logon` | 提供しません。引数の検証の後、`CPLAT_ERR_UNSUPPORTED` を返します | `name` を [名前の分解](#名前の分解-windows) の規則でユーザー名とドメイン名に分け、`LogonUserW(user, domain, password, LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT, &handle)` を呼びます。特権は要りません。UTF-16 へ変換したパスワードは、使用後に `cplat_secure_zero()` で消去してから解放します |
| `cplat_account_token_from_id` | `id` の `kind` が USER でなければ `CPLAT_ERR_INVALID_ARGUMENT`。`getpwuid_r()` で名前、主グループ、ホーム ディレクトリ、シェルを得て、`getgrouplist()` で補助グループを得ます (要素数 32 から始め、-1 が返ったら返された要素数で確保し直して 1 回だけ再試行)。得た値をトークンへ複製します。この時点では特権は要りません (起動の時点で要ります) | S4U ログオンでトークンを得ます ([Windows の LSA によるログオン](#windows-の-lsa-によるログオン))。呼び出し元に `SeTcbPrivilege` が要ります (LocalSystem のサービス) |
| `cplat_account_token_get_id` | トークンの uid を USER の識別子で返します | `GetTokenInformation(TokenUser)` の SID を USER の識別子で返します |
| `cplat_account_token_dispose` | 複製した領域とトークンを解放します。NULL は何もしません | トークンのハンドルを `CloseHandle` で閉じ、トークンを解放します。NULL は何もしません |

- トークンは、`cplat_process_start()` などへ渡した後も呼び出し側が所有し、不要になった時点で破棄します。同じトークンを複数の起動に使えます。同じトークンに対する破棄とほかの操作は、呼び出し側で直列化します。
- S4U ログオンで得たトークンはパスワードを持たないため、ネットワーク資源、ユーザーごとの暗号化 (DPAPI)、暗号化ファイル システム (EFS) へのアクセスに制約があります。Doxygen コメントと機能仕様の「前提と制約」に書きます (制約の範囲は W0 の確認結果で具体化します)。
- スレッド単位の偽装、現在のプロセスのトークンの複製、ログオンの種別 (バッチ、サービス) の指定は提供しません。

#### 名前の分解 (Windows)

資格情報の名前 (`cplat_account_token_logon()`、`cplat_session_token_logon()`、`cplat_process_identity.name`) は、次の順で分解します。

1. `\` を含む場合は、最初の `\` より前をドメイン名、後ろをユーザー名にします。どちらかが空なら `CPLAT_ERR_INVALID_ARGUMENT`。
2. `@` を含む場合は、全体をユーザー名 (UPN) とし、ドメイン名は NULL にします。
3. どちらも含まない場合は、ユーザー名とし、ドメイン名を `.` (ローカルのアカウント データベース) にします。

### 起動ユーザーの指定 (process.h)

変更ファイル: `app/cplat/prod/include/cplat/runtime/process.h`。`#include <cplat/account/account_token.h>` を加え、`cplat_process_stdio` の定義の後、`cplat_process_options` の前に次を追加します。`cplat_process_options` (130 行目から 138 行目) は、末尾に `identity` を加えます。

```c
/** @brief 子プロセスを動かすユーザーの指定方法。 */
typedef enum cplat_process_identity_kind
{
    CPLAT_PROCESS_IDENTITY_CURRENT = 0,   /**< 現在のユーザー (既定)。 */
    CPLAT_PROCESS_IDENTITY_TOKEN = 1,     /**< token で指定したユーザー。 */
    CPLAT_PROCESS_IDENTITY_CREDENTIAL = 2 /**< name と password で指定したユーザー。 */
} cplat_process_identity_kind;

/** @brief 起動先のユーザーのプロファイルと環境変数を用意する。 */
#define CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT 0x00000001U

/** @brief 子プロセスを動かすユーザーの指定。ゼロ初期化は現在のユーザーを表す。 */
typedef struct cplat_process_identity
{
    cplat_process_identity_kind kind; /**< 指定方法。 */
    unsigned int flags;               /**< CPLAT_PROCESS_IDENTITY_FLAG_* の論理和。 */
    const cplat_account_token *token; /**< TOKEN の場合のトークン。所有権は移動しない。 */
    const char *name;                 /**< CREDENTIAL の場合のユーザー名 (UTF-8)。 */
    const char *password;             /**< CREDENTIAL の場合のパスワード (UTF-8)。 */
} cplat_process_identity;

/* cplat_process_options の末尾に追加するメンバー */
cplat_process_identity identity; /**< 子プロセスを動かすユーザーの指定。 */
```

Table: cplat_process_start の起動ユーザーの指定の仕様

| 指定 | Linux | Windows |
| --- | --- | --- |
| CURRENT | 変更の前と同じ。`flags`、`token`、`name`、`password` は 0 と NULL でなければ `CPLAT_ERR_INVALID_ARGUMENT` | 同左 |
| TOKEN | 子プロセスが、`setgroups()`、`setresgid()`、`setresuid()` の順に ID を切り替えてから、作業ディレクトリの変更、標準入出力の設定、`execve()` を行う。切り替えに失敗した子プロセスは、標準エラー出力へ errno を含む診断を書き、終了コード 127 で終了する (`execve()` の失敗と同じ扱い)。親は root、または `CAP_SETUID` と `CAP_SETGID` を持つ必要がある | `CreateProcessAsUserW` で起動する。`ERROR_PRIVILEGE_NOT_HELD` で失敗した場合だけ、`CreateProcessWithTokenW` で起動し直す |
| CREDENTIAL | `CPLAT_ERR_UNSUPPORTED` | `CreateProcessWithLogonW` で起動する。LocalSystem からは使えない (OS のエラーを既定の対応で返す) |
| フラグ LOAD_USER_ENVIRONMENT (TOKEN) | 環境変数 `HOME`、`USER`、`LOGNAME`、`SHELL` を、トークンのユーザーの値にする | `LoadUserProfileW` でプロファイルを読み込み、`CreateEnvironmentBlock` でユーザーの環境変数を作る。`CreateProcessWithTokenW` へ切り替えた場合は、`LOGON_WITH_PROFILE` を指定する |
| フラグ LOAD_USER_ENVIRONMENT (CREDENTIAL) | (対象外) | `LOGON_WITH_PROFILE` を指定する |

- 検証: `kind` が未定義、`flags` に未定義のビット、TOKEN で `token` が NULL、CREDENTIAL で `name` が NULL または空、`password` が NULL、指定方法に対応しない項目が NULL でない場合は、`CPLAT_ERR_INVALID_ARGUMENT`。
- 環境変数の優先順は、基になる環境 (フラグありはユーザーの環境、なしは親の環境)、[セッション上の起動](#セッション-session_idhsessionh) が加える変数、`env_overrides` の順に後のものが勝ちます。
- Windows の `CreateProcessWithTokenW` と `CreateProcessWithLogonW` は、コマンド ラインが 1024 文字までです。これらを呼ぶ前に、組み立てたコマンド ラインが 1024 文字 (終端を除く) を超える場合は `CPLAT_ERR_LIMIT_EXCEEDED` を返します。
- Windows の `CreateProcessWithLogonW` は、継承するハンドルの一覧 (`STARTUPINFOEXW`) を受け取りません。この経路では `STARTUPINFOW` と `STARTF_USESTDHANDLES` だけを渡します。
- `cplat_process_run_sync()` も同じ指定を使えます。`cplat_process_start()` のシグネチャは変えません (`detail_out` は加えません)。
- `cplat_process_dispose()` は、Windows でプロファイルを読み込んだ場合に `UnloadUserProfile` を呼びます。子プロセスの終了を待ってから破棄することを、Doxygen コメントで勧めます。

### セッション (session_id.h、session.h)

新規ファイル: `app/cplat/prod/include/cplat/session/session_id.h` (グループは `CPLAT_SESSION`)

```c
/** セッション識別子の文字列を収める配列の大きさ [byte]。 */
#define CPLAT_SESSION_ID_TEXT_SIZE 64U

typedef struct cplat_session_id
{
    char text[CPLAT_SESSION_ID_TEXT_SIZE]; /**< NUL 終端の識別子。Windows は 10 進のセッション番号、Linux は logind のセッション ID。 */
} cplat_session_id;

CPLAT_EXPORT int CPLAT_API cplat_session_id_from_string(cplat_session_id *id_out, const char *text);
CPLAT_EXPORT int CPLAT_API cplat_session_id_equals(const cplat_session_id *left, const cplat_session_id *right);
```

- `cplat_session_id_from_string` は、空でない英数字 (`0-9A-Za-z`) だけの文字列を受け付け、残りを 0 で埋めます。NULL、空、ほかの文字は `CPLAT_ERR_INVALID_ARGUMENT`、63 文字を超える場合は `CPLAT_ERR_OUT_OF_RANGE` です。
- `cplat_session_id_equals` は、`text` が文字列として等しければ 1、それ以外と NULL は 0 を返します。
- 文字列への変換関数は設けません (`text` をそのまま読めます)。

> [!NOTE]
> logind はセッション ID の長さに上限を設けていません (空でない英数字であることだけを検査します)。64 [byte] に収まらない ID のセッションは、列挙では結果に含めず、サービスのイベントでは配送せずに警告のトレースを出します。

新規ファイル: `app/cplat/prod/include/cplat/session/session.h`。`account.h`、`account_token.h`、`session_id.h`、`runtime/process.h` をインクルードします。

```c
typedef enum cplat_session_state
{
    CPLAT_SESSION_STATE_ACTIVE = 1,       /**< ユーザーがいて、画面が前面にある。 */
    CPLAT_SESSION_STATE_DISCONNECTED = 2, /**< ユーザーがいて、画面が前面にない (切断中、ほかのセッションが前面)。 */
    CPLAT_SESSION_STATE_NO_USER = 3,      /**< ユーザーがいない (ログオン前の画面など)。 */
    CPLAT_SESSION_STATE_OTHER = 4         /**< 上記以外 (接続中、終了処理中など)。 */
} cplat_session_state;

/** @brief リモートからのセッション。 */
#define CPLAT_SESSION_FLAG_REMOTE 0x00000001U

typedef struct cplat_session_info
{
    cplat_session_id session_id; /**< セッション識別子。 */
    uint32_t state;              /**< cplat_session_state の値。 */
    uint32_t flags;              /**< CPLAT_SESSION_FLAG_* の論理和。 */
    cplat_account_id user;       /**< ログイン中のユーザー。いない場合は kind が NONE。 */
} cplat_session_info;

typedef enum cplat_session_token_elevation
{
    CPLAT_SESSION_TOKEN_ELEVATION_LIMITED = 1, /**< セッションのユーザーの通常のトークン。 */
    CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED = 2 /**< 管理者権限へ昇格したトークン (Windows の UAC)。 */
} cplat_session_token_elevation;

/** @brief 起動先のユーザーのプロファイルと環境変数を用意しない。 */
#define CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT 0x00000001U

typedef struct cplat_session_process_options
{
    cplat_session_id session_id;      /**< 起動先のセッション。 */
    unsigned int flags;               /**< CPLAT_SESSION_PROCESS_FLAG_* の論理和。 */
    unsigned int pad;                 /**< アラインメントを明示するパディング。0 を指定する。 */
    const cplat_account_token *token; /**< 起動するユーザーのトークン。cplat_session_token_* で同じセッション向けに得たもの。 */
    const char *desktop;              /**< Windows: デスクトップ名。NULL は "winsta0\\default"。Linux: NULL を指定する。 */
    cplat_process_options process;    /**< 引数、環境変数、作業ディレクトリ、標準入出力。identity はゼロのままにする。 */
} cplat_session_process_options;

CPLAT_EXPORT int CPLAT_API cplat_session_enumerate(cplat_session_info *sessions_out, size_t capacity,
                                                   size_t *count_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_get_active_console(cplat_session_id *session_id_out,
                                                            cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_token_open_user(const cplat_session_id *session_id,
                                                         cplat_session_token_elevation elevation,
                                                         cplat_account_token **token_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_token_logon(const cplat_session_id *session_id, const char *name,
                                                     const char *password, cplat_account_token **token_out,
                                                     cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_token_from_id(const cplat_session_id *session_id,
                                                       const cplat_account_id *id, cplat_account_token **token_out,
                                                       cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_process_start(const cplat_session_process_options *options,
                                                       cplat_process **process_out, cplat_error *detail_out);
```

Table: セッションの関数の仕様

| 関数 | Linux | Windows |
| --- | --- | --- |
| `cplat_session_enumerate` | `sd_get_sessions()` の各 ID について、`sd_session_get_class()` が `user` のものを対象にする (`greeter` は `NO_USER` として含め、ほかは含めない)。ユーザーは `sd_session_get_uid()`、状態は `sd_session_get_state()` (`active` は ACTIVE、`online` は DISCONNECTED、ほかは OTHER)、リモートは `sd_session_is_remote()` | `WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, ...)` の各セッションのうち、状態が `WTSListen` でないものを対象にする。ユーザーは `WTSQuerySessionInformationW` の `WTSUserName` と `WTSDomainName` を得て、`cplat_account_lookup_name()` で識別子にする。ユーザー名が空なら `NO_USER`。状態は `WTSActive` が ACTIVE、`WTSDisconnected` が DISCONNECTED、ほかは OTHER。リモートは `WTSClientProtocolType` が 0 以外。OS が確保した領域は `WTSFreeMemory` で解放する |
| `cplat_session_get_active_console` | `sd_seat_get_active("seat0", &session, NULL)` | `WTSGetActiveConsoleSessionId()`。`0xFFFFFFFF` は `CPLAT_ERR_NOT_FOUND` |
| `cplat_session_token_open_user` | LIMITED は、`sd_session_get_uid()` のユーザーで `cplat_account_token_from_id()` と同じトークンを作り、セッションの環境変数 ([Linux のセッションの環境変数](#linux-のセッションの環境変数)) を持たせる。ELEVATED は `CPLAT_ERR_UNSUPPORTED` | `WTSQueryUserToken()` でトークンを得る (`SeTcbPrivilege` が要る)。ELEVATED は [昇格したトークン](#昇格したトークン-windows) の手順に従う |
| `cplat_session_token_logon` | `CPLAT_ERR_UNSUPPORTED` | 対象のセッションのログオン SID を加えたトークンを、パスワードによるログオンで得る ([Windows の LSA によるログオン](#windows-の-lsa-によるログオン)) |
| `cplat_session_token_from_id` | `CPLAT_ERR_UNSUPPORTED` | 対象のセッションのログオン SID を加えたトークンを、S4U ログオンで得る |
| `cplat_session_process_start` | トークンのユーザーへ ID を切り替え、セッションの環境変数を加えて起動する | `CreateProcessAsUserW` だけで起動する (`CreateProcessWithTokenW` は、呼び出し元のセッションで起動するため使わない)。`STARTUPINFO` の `lpDesktop` に `desktop` (NULL は `winsta0\default`) を指定する |

- `cplat_session_enumerate`: `count_out` には対象のセッションの総数を格納します。`capacity` が総数より小さい場合は、`capacity` 件を格納して `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。`capacity` が 0 の場合に限り、`sessions_out` は NULL でかまいません。ユーザーの識別子を得られないセッション (名前の検索の失敗など) は、`user` の `kind` を NONE にして含めます。
- セッション識別子が OS の形式でない場合 (Windows で 10 進の数字以外、10 桁超、`UINT32_MAX` 超) は `CPLAT_ERR_INVALID_ARGUMENT`、該当するセッションがない場合と、ユーザーがいないセッション (ログオン前) の場合は `CPLAT_ERR_NOT_FOUND` です。
- `cplat_session_token_*` が返すトークンは、対象のセッション向けの印 (セッション番号) を持ちます。`cplat_session_process_start` は、トークンが NULL の場合に `CPLAT_ERR_INVALID_ARGUMENT`、対象のセッション向けでないトークン (`cplat_account_token_*` で得たもの、別のセッション向けのもの) の場合に `CPLAT_ERR_PERMISSION_DENIED` を返します。
- `cplat_session_process_start` は、`process.identity` がゼロでない場合、`pad` が 0 でない場合、`flags` に未定義のビットがある場合、Linux で `desktop` が NULL でない場合に `CPLAT_ERR_INVALID_ARGUMENT` を返します。`process.argv` の検証は `cplat_process_start()` と同じです。
- 既定では、起動先のユーザーのプロファイルと環境変数を用意します (`cplat_process_start()` の `CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT` と同じ処理)。`CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT` で無効にできます。
- 別ユーザーのプロセスがデスクトップに描画している間、同じデスクトップのプロセスの間の分離は弱くなります (ウィンドウ メッセージやクリップボードで互いに操作できます)。昇格したトークンでの起動は、UAC の確認画面を出さずに管理者権限の GUI を起動します。どちらも、Doxygen コメントと機能仕様の「前提と制約」に、必要な特権と悪用された場合の影響を書きます。
- 自プロセスの昇格 (`cplat_elevated_process_*`。呼び出し元は対話中のユーザーで、UAC の確認画面を経る) とは目的が異なります。使い分けを `api-cheatsheet.md` と機能仕様の「選択の指針」に書きます。

#### 昇格したトークン (Windows)

`cplat_session_token_open_user` は、`WTSQueryUserToken()` で得たトークンの `GetTokenInformation(TokenElevationType)` で分岐します。

Table: 昇格の指定とトークンの種類の対応

| トークンの種類 | LIMITED の指定 | ELEVATED の指定 |
| --- | --- | --- |
| `TokenElevationTypeLimited` (UAC で権限を絞ったトークン) | そのまま返す | `GetTokenInformation(TokenLinkedToken)` で昇格版を得て、`DuplicateTokenEx(..., SecurityImpersonation, TokenPrimary, ...)` で主トークンにして返す。元のトークンと昇格版のハンドルは閉じる |
| `TokenElevationTypeFull` (すでに昇格している) | そのまま返す | そのまま返す |
| `TokenElevationTypeDefault` (昇格版を持たない) | そのまま返す | `CPLAT_ERR_NOT_FOUND` (ハンドルを閉じる。制限付きのトークンを黙って返さない) |

#### Linux のセッションの環境変数

`cplat_session_token_open_user` (Linux) は、次の変数を `KEY=VALUE` の配列でトークンに持たせます。`cplat_session_process_start` は、`CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT` の指定がない場合に、これらと `HOME`、`USER`、`LOGNAME`、`SHELL` を子プロセスの環境へ加えます。

Table: Linux のセッション上の起動で加える環境変数

| 変数 | 値 |
| --- | --- |
| `XDG_SESSION_ID` | セッション ID |
| `XDG_RUNTIME_DIR` | `/run/user/<uid>` |
| `DBUS_SESSION_BUS_ADDRESS` | `unix:path=/run/user/<uid>/bus` |
| `DISPLAY` | `sd_session_get_display()` が成功した場合の値 (失敗した場合は加えない) |

`WAYLAND_DISPLAY` と `XAUTHORITY` は、logind から得られないため加えません。必要な場合は、利用側が `env_overrides` で指定します。この制約を Doxygen コメントと機能仕様に書きます。

### サービスの OS イベント (service.h)

変更ファイル: `app/cplat/prod/include/cplat/service/service.h`。`#include <cplat/account/account.h>` と `#include <cplat/session/session_id.h>` を加えます。

`cplat_service_event_type` (137 行目から 149 行目) に、次の 4 つを追加します。

```c
CPLAT_SERVICE_EVENT_SESSION_CONNECT = 6,    /**< セッションの接続。Windows: WTS_CONSOLE_CONNECT, WTS_REMOTE_CONNECT / Linux: Active が真になる変化。 */
CPLAT_SERVICE_EVENT_SESSION_DISCONNECT = 7, /**< セッションの切断。Windows: WTS_CONSOLE_DISCONNECT, WTS_REMOTE_DISCONNECT / Linux: Active が偽になる変化。 */
CPLAT_SERVICE_EVENT_SESSION_LOCK = 8,       /**< 画面のロック。Windows: WTS_SESSION_LOCK / Linux: LockedHint が真になる変化。 */
CPLAT_SERVICE_EVENT_SESSION_UNLOCK = 9      /**< ロックの解除。Windows: WTS_SESSION_UNLOCK / Linux: LockedHint が偽になる変化。 */
```

`cplat_service_event_info` (154 行目から 161 行目) を、次の定義に置き換えます。

```c
typedef struct cplat_service_event_info
{
    cplat_service_event_type type; /**< イベント種別。 */
    unsigned int flags;            /**< セッションのイベントの場合の CPLAT_SERVICE_EVENT_FLAG_*。ほかは 0。 */
    cplat_session_id session_id;   /**< セッションのイベントの場合のセッション識別子。ほかは空文字列。 */
    cplat_account_id user;         /**< セッションのイベントの場合のユーザー。不明な場合とほかのイベントは kind が NONE。 */
} cplat_service_event_info;
```

構造体の前に、`#define CPLAT_SERVICE_EVENT_FLAG_REMOTE 0x00000001U` (リモートからのセッション) を追加します。

- 付加情報は値型になり、コールバックから戻った後もコピーして保持できます。
- ログオフのイベントのユーザーは、ログオンの時点 (またはサービスの開始の時点) に記録した値です。記録がない場合は、`kind` が NONE です。
- Linux のロックとロック解除は、デスクトップ環境が logind へロックの状態を伝えた場合だけ届きます。環境によっては届きません。Doxygen コメント、`service-events.md`、機能仕様に書きます。
- サービス以外のプロセスへのセッション変化の通知は提供しません。

## 内部の設計

### ライブラリ内部の共有 (account_internal.h)

新規ファイル: `app/cplat/prod/include_internal/cplat/account/account_internal.h`

```c
struct cplat_account_token
{
#if defined(PLATFORM_LINUX)
    uid_t uid;
    gid_t gid;
    gid_t *groups;      /* 補助グループ。確保した配列 */
    size_t group_count;
    char *name;         /* USER と LOGNAME の値 */
    char *home;         /* HOME の値 */
    char *shell;        /* SHELL の値 */
    char **session_env; /* セッションの環境変数 (KEY=VALUE、NULL 終端)。なければ NULL */
#elif defined(PLATFORM_WINDOWS)
    HANDLE handle; /* 主トークン */
#endif /* PLATFORM_ */
    int session_bound;               /* 0 以外: セッション向けのトークン */
    cplat_session_id bound_session;  /* session_bound が 0 以外の場合の対象のセッション */
};

/* OS に依存しない変換 (account_id.c) */
int cplat_internal_account_id_from_number(uint32_t number, cplat_account_kind kind, cplat_account_id *id_out);
int cplat_internal_account_id_to_number(const cplat_account_id *id, uint32_t *number_out);
int cplat_internal_account_id_from_sid_bytes(const void *sid, size_t sid_size, cplat_account_kind kind,
                                             cplat_account_id *id_out);

#if defined(PLATFORM_LINUX)
/* uid からトークンを作る (account_token_linux.c)。cplat_account_token_from_id の本体 */
int cplat_internal_account_token_create_from_uid(uid_t uid, cplat_account_token **token_out, cplat_error *detail_out);
#elif defined(PLATFORM_WINDOWS)
/* 主トークンのハンドルを所有するトークンを作る (account_token_windows.c)。失敗時はハンドルを閉じない */
int cplat_internal_account_token_adopt(HANDLE handle, cplat_account_token **token_out);
/* LSA によるログオン (account_lsa_windows.c)。logon_sid が NULL でなければトークンのグループへ加える */
int cplat_internal_account_lsa_logon_password(const char *name, const char *password, PSID logon_sid,
                                              HANDLE *handle_out, cplat_error *detail_out);
int cplat_internal_account_lsa_logon_s4u(const cplat_account_id *id, PSID logon_sid, HANDLE *handle_out,
                                         cplat_error *detail_out);
#endif /* PLATFORM_ */
```

`account_id.c` は OS の関数を呼びません (`cplat_account_id_to_string`、`cplat_account_id_from_string`、`cplat_account_id_equals`、上の 3 つの変換、識別子の形の検査)。Windows の SID の形の検査は、OS の関数 (`IsValidSid`) を使わず、版が 1、副権限の数が 1 以上 15 以下、長さが `8 + 4 * 副権限の数` であることを確かめます。これにより、ほかのモジュールの単体テストが `account_id.c` を `ADD_SRCS` で取り込めます。

### Windows の LSA によるログオン

実装ファイル: `app/cplat/prod/libsrc/cplat/account/account_lsa_windows.c`。`#include <ntsecapi.h>` と `#pragma comment(lib, "Secur32.lib")` を置きます。

共通の手順:

1. `LsaRegisterLogonProcess` (プロセス名は `cplat`) で LSA へ接続します。
2. `LsaLookupAuthenticationPackage` で認証パッケージの番号を得ます。
3. 認証情報を、構造体と文字列が連続する 1 つの領域 (`cplat_calloc`) に組み立てます。`UNICODE_STRING` の `Length` と `MaximumLength` は、終端を含まないバイト数にします。
4. `TOKEN_SOURCE` の `SourceName` を `cplat` (残りは 0)、`SourceIdentifier` を `AllocateLocallyUniqueId` の値にします。
5. `logon_sid` が NULL でなければ、要素が 1 個の `TOKEN_GROUPS` を作ります。属性は `SE_GROUP_MANDATORY | SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_LOGON_ID` です。
6. `LsaLogonUser` (発信元の名前は `cplat`) を呼びます。
7. 返されたプロファイルの領域を `LsaFreeReturnBuffer` で解放し、`LsaDeregisterLogonProcess` で接続を閉じます。パスワードを含む領域は、`cplat_secure_zero()` で消去してから解放します。
8. 失敗した NTSTATUS は `LsaNtStatusToWinError` で変換し、[結果コードとエラーの詳細](#結果コードとエラーの詳細) の表に従って報告します。
9. 得たトークンが偽装トークン (`GetTokenInformation(TokenType)` が `TokenImpersonation`) の場合は、`DuplicateTokenEx(handle, MAXIMUM_ALLOWED, NULL, SecurityImpersonation, TokenPrimary, &primary)` で主トークンに変え、元のハンドルを閉じます。

Table: ログオンの方式ごとの指定

| 方式 | 認証パッケージ | 認証情報 | ログオンの種別 |
| --- | --- | --- | --- |
| パスワード | `Negotiate` | `KERB_INTERACTIVE_LOGON` (`MessageType` は `KerbInteractiveLogon`、`LogonDomainName`、`UserName`、`Password`)。名前は [名前の分解](#名前の分解-windows) に従う (ドメイン名が NULL の場合は長さ 0) | `Interactive` |
| S4U (ローカルのアカウント) | `MSV1_0_PACKAGE_NAME` | `MSV1_0_S4U_LOGON` (`MessageType` は `MsV1_0S4ULogon`、`Flags` は 0、`UserPrincipalName` はユーザー名、`DomainName` はドメイン名) | `Network` |
| S4U (ドメインのアカウント) | `MICROSOFT_KERBEROS_NAME_A` | `KERB_S4U_LOGON` (`MessageType` は `KerbS4ULogon`、`Flags` は 0、`ClientUpn` はユーザー名、`ClientRealm` はドメイン名) | `Network` |

S4U では、`id` (USER でなければ `CPLAT_ERR_INVALID_ARGUMENT`) の SID から `LookupAccountSidW` でユーザー名とドメイン名を得ます。ドメイン名が `GetComputerNameExW(ComputerNameNetBIOS)` の値と大文字小文字を区別せずに等しい (`CompareStringOrdinal` の第 5 引数が TRUE) 場合をローカルのアカウント、それ以外をドメインのアカウントとします。

セッション向けのトークン (`cplat_session_token_logon`、`cplat_session_token_from_id`) は、`session_windows.c` が次の順で作ります。

1. `WTSQueryUserToken()` で対象のセッションのユーザーのトークンを得て、`GetTokenInformation(TokenLogonSid)` でログオン SID を取り出します。トークンは閉じます。
2. ログオン SID を `logon_sid` に指定して、上の LSA のログオンを呼びます。
3. 得たトークンに `SetTokenInformation(TokenSessionId)` で対象のセッション番号を設定します。
4. `cplat_internal_account_token_adopt()` でトークンにし、`session_bound` と `bound_session` を設定します。

> [!IMPORTANT]
> この節の指定 (認証パッケージ、S4U のログオンの種別、ログオン SID の属性、得たトークンでの描画) は、Microsoft Learn の記述だけでは確かめられません。W0 で実機の確認を行い、その結果に従って実装します。W0 が許す変更の範囲は、W0 の表に示します。

### 子プロセスの起動の内部関数

変更ファイル: `app/cplat/prod/include_internal/cplat/runtime/process_internal.h`、`app/cplat/prod/libsrc/cplat/runtime/process.c`

```c
typedef struct cplat_internal_process_launch
{
    const cplat_account_token *token; /* NULL: 現在のユーザー */
    int load_user_environment;        /* 0 以外: 起動先のユーザーのプロファイルと環境変数を用意する */
    int allow_token_fallback;         /* Windows: 0 以外なら特権不足のときに CreateProcessWithTokenW へ切り替える */
    const char *desktop;              /* Windows: STARTUPINFO の lpDesktop (UTF-8)。NULL は指定しない */
    char *const *session_env;         /* Linux: 加える環境変数 (KEY=VALUE、NULL 終端)。NULL 可 */
} cplat_internal_process_launch;

int cplat_internal_process_start_launch(const cplat_process_options *options,
                                        const cplat_internal_process_launch *launch, cplat_process **process_out,
                                        cplat_error *detail_out);
```

- `cplat_process_start()` (585 行目から 765 行目) の OS ごとの本体を、`cplat_internal_process_start_launch()` へ移します。`cplat_process_start()` は、引数と `identity` を検証し、CURRENT と TOKEN では `launch` を組み立てて内部関数を呼び (`allow_token_fallback` は 1、`detail_out` は NULL)、CREDENTIAL では Windows の専用の静的関数 (`CreateProcessWithLogonW` の経路) を呼びます。
- `cplat_session_process_start()` は、`launch` (`allow_token_fallback` は 0、`desktop`、`session_env`) を組み立てて内部関数を呼びます。
- 既存の失敗の結果コード (`CPLAT_ERR_UNKNOWN` など) は変えません。新しい経路の OS の呼び出しの失敗だけ、[結果コードとエラーの詳細](#結果コードとエラーの詳細) に従って報告します。
- Linux: `build_environment()` に、基になる環境へ加える配列 (ユーザーの環境の 4 変数、`session_env`) を渡せるようにします。4 変数の文字列 (`HOME=...` など) は、`fork()` の前に親で組み立てます。`run_child_process()` (1484 行目から 1507 行目) の先頭に ID の切り替えを加えます。子プロセスの側で呼ぶのは、`setgroups()`、`setresgid()`、`setresuid()` と既存の関数だけです (`fork()` の後は非同期シグナル安全な関数だけを呼べるため、名前の解決は親で済ませます)。
- Windows: `struct cplat_process` (96 行目から 107 行目) に `HANDLE profile_token` と `HANDLE profile` を加えます。プロファイルを読み込む場合は、`GetTokenInformation(TokenUser)` と `LookupAccountSidW` で得たユーザー名を `PROFILEINFOW` の `lpUserName` に指定して `LoadUserProfileW` を呼び、`DuplicateHandle` で複製したトークンとプロファイルのハンドルを `cplat_process` に保持します。環境は `CreateEnvironmentBlock(&block, token, FALSE)` で作り、`env_overrides` を重ねてから `DestroyEnvironmentBlock` で解放します。`build_environment_block()` に、基になる環境のブロックを渡せるようにします。起動に失敗した場合は、読み込んだプロファイルを `UnloadUserProfile` で解放します。`cplat_process_dispose()` (864 行目から 878 行目) は、`profile` が NULL でなければ `UnloadUserProfile(profile_token, profile)` と `CloseHandle(profile_token)` を呼びます。
- Windows の新しい API のヘッダーとライブラリ: `process.c` に `#include <userenv.h>` と `#pragma comment(lib, "Userenv.lib")` を加えます。

### サービスのセッションのユーザーの記録

新規ファイル: `app/cplat/prod/include_internal/cplat/service/service_session_users.h`、`app/cplat/prod/libsrc/cplat/service/service_session_users.c` (OS に依存しません)

```c
int cplat_internal_service_session_users_put(const cplat_session_id *session_id, const cplat_account_id *user,
                                             unsigned int flags);
int cplat_internal_service_session_users_get(const cplat_session_id *session_id, cplat_account_id *user_out,
                                             unsigned int *flags_out);
void cplat_internal_service_session_users_remove(const cplat_session_id *session_id);
void cplat_internal_service_session_users_clear(void);
```

- セッション識別子をキーに、ユーザーの識別子とフラグを保持します。要素の配列は 16 件から始め、不足したら 2 倍に確保し直します。検索は線形です。`put` は、同じキーがあれば上書きします。確保に失敗した場合は `CPLAT_ERR_OUT_OF_MEMORY` を返し、既存の記録は保ちます。`get` は、記録がなければ `CPLAT_ERR_NOT_FOUND` を返します。
- 呼び出すのは、Windows では制御ハンドラーのスレッドとサービスの開始の処理、Linux ではイベント監視スレッドだけです。排他は設けません。この前提をヘッダーのコメントに書きます。`clear` は、サービスの常駐実行の終了時 (Windows は `on_stop` の後、Linux はイベント監視スレッドの後始末) に呼びます。

Table: セッションのイベントの処理

| 契機 | Windows (`service_windows.c` の `handle_session_change()`) | Linux (`service_linux_events.c`) |
| --- | --- | --- |
| サービスの開始 | `on_event` が登録されている場合に、`WTSEnumerateSessionsW` でユーザーのいるセッションを記録する (失敗しても開始は続け、警告のトレースを出す) | `setup_bus_monitoring()` でバスに接続した後、`sd_get_sessions()` と `sd_session_get_uid()` でセッションを記録する (失敗しても続け、警告のトレースを出す) |
| ログオン | `WTS_SESSION_LOGON`。ユーザーを OS へ問い合わせて記録し、配送する | `SessionNew`。`sd_session_get_uid()` と `sd_session_is_remote()` で記録し、配送する |
| 接続、切断、ロック、ロック解除 | `WTS_CONSOLE_CONNECT`、`WTS_REMOTE_CONNECT`、`WTS_CONSOLE_DISCONNECT`、`WTS_REMOTE_DISCONNECT`、`WTS_SESSION_LOCK`、`WTS_SESSION_UNLOCK`。ユーザーを OS へ問い合わせ、成功したら記録を更新する。失敗したら記録の値を使う。リモートの接続と切断は `CPLAT_SERVICE_EVENT_FLAG_REMOTE` を付ける | `org.freedesktop.DBus.Properties` の `PropertiesChanged` (送信元 `org.freedesktop.login1`、パスの指定なし) を購読する。パスが `/org/freedesktop/login1/session/` で始まり、インターフェイス名が `org.freedesktop.login1.Session` の通知について、`Active` と `LockedHint` の値を読む。ユーザーとフラグは記録の値を使う |
| ログオフ | `WTS_SESSION_LOGOFF`。記録の値を使い (なければ OS へ問い合わせる)、配送した後に記録を除く | `SessionRemoved`。記録の値を使い、配送した後に記録を除く |
| 上記以外の通知 | 配送しない | 配送しない |

- Windows のユーザーの問い合わせは、`WTSQuerySessionInformationW` の `WTSUserName` と `WTSDomainName` を UTF-8 の `ドメイン\名前` にし、`cplat_account_lookup_name()` で識別子にします。セッション識別子は、セッション番号を 10 進にして `cplat_session_id_from_string()` で作ります。`SVC_SESSION_ID_TEXT_SIZE` (49 行目) と対応する `static_assert` (63 行目) は、作業用の配列の大きさとして残します。`service_windows.c` に `#include <wtsapi32.h>` と `#pragma comment(lib, "Wtsapi32.lib")` を加えます (`session_windows.c` も同じ)。
- Linux のセッション ID は、`PropertiesChanged` では `sd_bus_message_get_path()` のパスを `sd_bus_path_decode(path, "/org/freedesktop/login1/session", &id)` で復元し、`free()` で解放します。プロパティの辞書は、`sd_bus_message_enter_container()`、`sd_bus_message_read_basic()`、`sd_bus_message_skip()`、`sd_bus_message_exit_container()` で読みます。
- `service_linux_events.c` の `sd_bus_message_read()` の 3 か所 (703、719、734 行目) を、`sd_bus_message_read_basic()` の呼び出しに置き換えます (可変長引数の関数は mock にできないためです)。
- 64 [byte] に収まらないセッション ID の通知は配送せず、警告のトレースを出します。

## 参照する公開資料

Table: ソースの see: に使う公開資料

| 内容 | URL |
| --- | --- |
| ウィンドウ ステーションは呼び出し元のセッションのものだけを開ける | https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-openwindowstationw |
| `CreateProcessWithTokenW` は呼び出し元のセッションで起動する。コマンド ラインは 1024 文字まで | https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithtokenw |
| `CreateProcessWithLogonW` は LocalSystem から呼べない。コマンド ラインは 1024 文字まで | https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw |
| `LsaLogonUser` の `LocalGroups`、必要な特権、ログオンの種別とトークンの種類 | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsalogonuser |
| `LsaRegisterLogonProcess` に必要な特権 | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaregisterlogonprocess |
| `KERB_S4U_LOGON` の構造 | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/ns-ntsecapi-kerb_s4u_logon |
| `MsV1_0S4ULogon` の対応 OS | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/ne-ntsecapi-msv1_0_logon_submit_type |
| logind の D-Bus API (セッションのプロパティと変化の通知) | https://www.freedesktop.org/software/systemd/man/latest/org.freedesktop.login1.html |
| sd-login の関数 | https://www.freedesktop.org/software/systemd/man/latest/sd-login.html |
| ID の切り替えの順序 (補助グループ、gid、uid) | https://man7.org/linux/man-pages/man2/setresuid.2.html |

## testfw の mock

`framework/testfw/docs/how-to-mock.md` と、同じライブラリの既存の mock (`mock_GetTokenInformation.cc`、`mock_geteuid.cc`、`mock_sd_bus.cc`) の形に従います。すべての mock は、呼び出し元のファイル名、行番号、関数名を受け取り、既定では差し替え前の関数へ委譲します。`WEAK_ATR` は付けません。

Table: 追加する testfw の mock

| 単位 | ヘッダー (override と mock) | 関数 | ライブラリ |
| --- | --- | --- | --- |
| W1 | `include_override/unistd.h`、`include/mock_unistd.h` (既存に追加) | `getuid`、`getgid`、`getegid`、`setresuid`、`setresgid` | `mock_libc` |
| W1 | `include_override/pwd.h`、`include/mock_pwd.h` (新設) | `getpwnam_r`、`getpwuid_r` | `mock_libc` |
| W1 | `include_override/grp.h`、`include/mock_grp.h` (新設) | `getgrnam_r`、`getgrgid_r`、`getgrouplist`、`setgroups` | `mock_libc` |
| W1 | `include_override/windows.h`、`include/mock_windows.h` (既存に追加) | `OpenProcessToken`、`OpenThreadToken`、`DuplicateTokenEx`、`SetTokenInformation`、`LookupAccountNameW`、`LookupAccountSidW`、`LogonUserW`、`CreateProcessAsUserW`、`CreateProcessWithTokenW`、`CreateProcessWithLogonW`、`AllocateLocallyUniqueId` | `mock_libc` |
| W1 | `include_override/userenv.h`、`include/mock_userenv.h` (新設) | `LoadUserProfileW`、`UnloadUserProfile`、`CreateEnvironmentBlock`、`DestroyEnvironmentBlock` | `mock_libc` |
| W1 | `include_override/ntsecapi.h`、`include/mock_ntsecapi.h` (新設) | `LsaRegisterLogonProcess`、`LsaDeregisterLogonProcess`、`LsaLookupAuthenticationPackage`、`LsaLogonUser`、`LsaFreeReturnBuffer`、`LsaNtStatusToWinError` | `mock_libc` |
| W6 | `include_override/wtsapi32.h`、`include/mock_wtsapi32.h` (新設) | `WTSEnumerateSessionsW`、`WTSQuerySessionInformationW`、`WTSQueryUserToken`、`WTSFreeMemory` | `mock_libc` |
| W6 | `include/mock_windows.h` (既存に追加) | `WTSGetActiveConsoleSessionId` | `mock_libc` |
| W6 | `include_override/systemd/sd-login.h` (新設)、`include/mock_systemd.h` (既存に追加) | `sd_get_sessions`、`sd_session_get_uid`、`sd_session_get_state`、`sd_session_get_class`、`sd_session_is_remote`、`sd_session_get_display`、`sd_seat_get_active` | `mock_systemd` |
| W11 | `include/mock_systemd.h` (既存に追加) | `sd_bus_open_system`、`sd_bus_match_signal`、`sd_bus_attach_event`、`sd_bus_flush_close_unref`、`sd_bus_message_get_path`、`sd_bus_path_decode`、`sd_bus_message_enter_container`、`sd_bus_message_exit_container`、`sd_bus_message_skip` | `mock_systemd` |

- Windows の新しい override ヘッダーは、`include_override/shellapi.h` と `include/mock_shellapi.h` の形に従います。モック ヘッダーをテスト コードから取り込む場合は、`winsock2.h`、`ws2tcpip.h`、`windows.h` の順に取り込んでから対象のヘッダーを取り込みます。必要なライブラリ (`Userenv.lib`、`Secur32.lib`、`Wtsapi32.lib`) は、mock の実装ファイルの `#pragma comment(lib, ...)` で指定します。
- `mock_systemd.h` は、`sd-login.h` を既存の 3 つのヘッダーと同じ扱いで取り込み、どの override から先に取り込まれても置換マクロをまとめて定義します。
- メモリの上だけで働く関数 (`GetLengthSid`、`IsValidSid`、`CopySid`、`EqualSid`、`GetCurrentThread`) は mock にしません。
- 各単位で、新しく置換の対象にした関数を呼ぶソースを持ち、対応する mock ライブラリをリンクしていない既存のテストを、`grep -rln "<関数名>" app/*/prod --include=*.c` と各テストの `makepart.mk` の `TEST_SRCS`、`LIBS` で洗い出します。該当したテストには `LIBS += <mock ライブラリ>` と理由のコメントを加えます (2026-12-01 の時点で、W1 の Linux の関数を呼ぶ製品のソースはありません)。
- testfw の mock 自体のテストは追加しません。委譲の確認が必要な場合は、作業用に作って確認の後に削除します。

## mock_cplat とエクスポートの確認

- 追加する公開関数 18 個 (account.h の 6、account_token.h の 4、session_id.h の 2、session.h の 6) のすべてに、`create-mock-cplat-mock` スキルの手順で mock を追加します。対象は、`app/cplat/test/include/mock_cplat.h` (宣言、`MOCK_METHOD`、`MOCK_CPLAT_LINK_IMPL`)、`app/cplat/test/libsrc/mock_cplat/mock_cplat.cc` (`ON_CALL` の既定の委譲)、`app/cplat/test/libsrc/mock_cplat/account/` と `session/` (関数ごとの `mock_cplat_<関数名>.cc`。新しいディレクトリには `app/cplat/test/libsrc/mock_cplat/service/makefile` と同じ内容の `makefile` を置く) です。関数ごとのファイルは、`app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_start.cc` の形に従います。
- `app/cplat/test/src/libcplatTest/exportTest/exportTest.cc` の `CPLAT_EXPORT_TABLE_COMMON` に、18 個の関数を、ヘッダーごとにまとめて型つきで追加します。`mock_cplat.h` の `MOCK_CPLAT_LINK_IMPL` の並びは、この表の順に合わせます。
- シグネチャが変わる既存の関数はありません (`cplat_process_start` と `cplat_service_*` の mock は変更しません)。

## 機能仕様と文書

機能仕様には、関数名、型名、引数、公開ヘッダー、実装方式を書きません。要件の UUID は、`python3 -c "import uuid; print(uuid.uuid4())"` で要件ごとに新しく作ります。既存の要件の UUID は変えません。

Table: 機能仕様の変更

| 単位 | ファイル (`app/cplat/docs/` から) | 変更 |
| --- | --- | --- |
| W5 | `functional-spec/account.md` (新設) | 既存の `service.md` と同じ章立て (概要、解決する課題、機能要件、機能ごとの節、選択の指針、前提と制約、適用範囲外、関連する機能仕様と外部仕様) で作る。要件は下の表 |
| W5 | `functional-spec/README.md`、`functional-spec-guideline.md` | 文書一覧に「アカウント (account)」(役割: ユーザーとグループの識別、名前との相互変換、別ユーザーとして起動するための資格) を、主語の表に `ACCOUNT` (cplat のアカウント機能) を追加 |
| W5 | `functional-spec/runtime.md` | `CPLAT-RUNTIME-FUNC-004` の要件文を「cplat の実行時支援機能は、子プロセスの起動、起動するユーザーの指定、完了待ち、終了状態の取得、強制終了を提供します。」に改める。「プロセスと権限昇格」の節に、起動するユーザーの指定 (資格による指定、名前とパスワードによる指定、ユーザーの環境の用意、OS の差) を加える。「前提と制約」に必要な権限を加える |
| W10 | `functional-spec/session.md` (新設) | 同じ章立てで作る。要件は下の表 |
| W10 | `functional-spec/README.md`、`functional-spec-guideline.md` | 文書一覧に「セッション (session)」(役割: ログイン セッションの列挙、セッションのユーザーの資格の取得、セッション上での GUI の起動) を、主語の表に `SESSION` (cplat のセッション機能) を追加 |
| W13 | `functional-spec/service.md` | `CPLAT-SERVICE-FUNC-006` の要件文を「cplat のサービス機能は、電源のサスペンド・復帰、ユーザー セッションのログオン・ログオフ・接続・切断・ロック・ロック解除、およびシステム シャットダウン前の猶予通知を、共通の OS イベントとして利用側へ配送します。」に改める。「OS イベント、設定再読込、および生存監視」の節に、セッションのイベントが識別子とユーザーを伴うこと、ログオフのユーザーは記録した値であること、Linux のロックは環境によって届かないことを加える。「適用範囲外」に、サービス以外のプロセスへのセッション変化の通知を加える |

Table: 追加する要件

| 要件 ID | 要件文 |
| --- | --- |
| `CPLAT-ACCOUNT-FUNC-001` | cplat のアカウント機能は、現在のプロセスの実ユーザーと実効ユーザー、および実グループと実効グループを、OS に依存しない識別子として取得します。 |
| `CPLAT-ACCOUNT-FUNC-002` | cplat のアカウント機能は、ユーザーとグループの識別子と名前を相互に変換します。 |
| `CPLAT-ACCOUNT-FUNC-003` | cplat のアカウント機能は、識別子を OS 固有の書式の文字列と相互に変換し、識別子同士を比較します。 |
| `CPLAT-ACCOUNT-FUNC-004` | cplat のアカウント機能は、別のユーザーとしてプロセスを起動するための資格を、Windows では名前とパスワード、または識別子だけから取得し、Linux では識別子から取得します。 |
| `CPLAT-ACCOUNT-QUAL-001` | cplat のアカウント機能は、資格の取得に必要な権限が不足する場合、自動的に権限昇格を行わず、権限不足を示す結果コードを返します。 |
| `CPLAT-SESSION-FUNC-001` | cplat のセッション機能は、ログイン セッションを列挙し、各セッションの状態、リモートかどうか、ログイン中のユーザーを返します。 |
| `CPLAT-SESSION-FUNC-002` | cplat のセッション機能は、物理コンソールで前面にあるセッションを返します。 |
| `CPLAT-SESSION-FUNC-003` | cplat のセッション機能は、セッションにログイン中のユーザーの資格を取得し、Windows では管理者権限へ昇格した資格も取得します。 |
| `CPLAT-SESSION-FUNC-004` | cplat のセッション機能は、Windows で、ログイン中のユーザーとは別のユーザーが対象のセッションの画面を使うための資格を取得します。 |
| `CPLAT-SESSION-FUNC-005` | cplat のセッション機能は、取得した資格のユーザーとして、対象のセッションの画面上でプロセスを起動します。 |
| `CPLAT-SESSION-QUAL-001` | cplat のセッション機能は、対象のセッション向けに取得した資格以外による画面上の起動を拒否します。 |

- `account.md` の「適用範囲外」: スレッド単位の偽装、Linux でのパスワードによる資格の取得、識別子からの管理者権限の判定。「前提と制約」: 識別子の文字列は OS の間で互換性がないこと、識別子だけから得た資格 (Windows) の制約、必要な権限。
- `session.md` の「適用範囲外」: サインイン画面 (ログオン前) への表示、Linux で別のユーザーとして画面上に起動すること、サービス以外のプロセスへのセッション変化の通知。「前提と制約」: サービス (Windows は LocalSystem、Linux は root) から使うこと、別ユーザーの起動で画面上の分離が弱くなること、昇格した資格は確認画面を経ずに管理者権限の GUI を起動すること、Linux の画面の接続先の環境変数の制約。「選択の指針」: 自プロセスの昇格 (実行時支援) との使い分け。

Table: そのほかの文書の変更

| 単位 | ファイル | 変更 |
| --- | --- | --- |
| W2 | `app/cplat/prod/include/cplat.h` | `@defgroup CPLAT_ACCOUNT アカウント (account)` (概要: ユーザーとグループの識別、起動用のトークンの API です。) を、グループの定義の並びへ名前順に追加。`#include <cplat/account/account.h>` を追加 (W3 で `account_token.h` も追加) |
| W7 | `app/cplat/prod/include/cplat.h` | `@defgroup CPLAT_SESSION セッション (session)` (概要: ログイン セッションの列挙とセッション上の起動の API です。) と、2 つのヘッダーの `#include` を追加 |
| W5、W10、W13 | `app/cplat/docs/api-cheatsheet.md` | 「独自機能 API」の章に「アカウントと起動用のトークン (account)」(W5) と「ログイン セッション (session)」(W10) の節を、「サービス (service)」の節の前に追加する。対象ヘッダー、目的と関数の表、主な型と定数、OS の差、自プロセスの昇格との使い分けを書く。「モジュール / プロセス情報」の `cplat_process_start` の行 (461 行目) に起動ユーザーの指定を加える (W5)。「サービス (service)」の主な型と定数 (1019 行目) にイベントの 4 種別と付加情報を加える (W13) |
| W5、W10、W13 | `app/cplat/docs/link-policy.md` | Windows の OS のライブラリ (Userenv、Secur32 は W5、Wtsapi32 は W10) をソースの `#pragma comment(lib, ...)` で指定することを加える |
| W13 | `app/cplat/docs/service-events.md` | 「`cplat` サービス機能の OS イベント抽象」の表に 4 種別と OS ごとの契機を加え、付加情報、ログオフのユーザーの扱い、Linux のロックの制約を書く |
| W14 | `app/cplat/docs/account-session-manual-verification.md` (新設)、`app/cplat/docs/README.md` | 実機での手動の検証手順。`README.md` の文書一覧に加える |

## 作業の単位

### 一覧と依存

Table: 作業の単位

| 単位 | 段階 | 内容 | 主な対象 | 規模 | 検証する OS | 依存 |
| --- | --- | --- | --- | --- | --- | --- |
| W0 | 事前 | 実機での事前の確認 | 作業用のプログラム (リポジトリに加えない)、全体管理文書 | 中 | Windows と Linux の実機 | なし |
| W1 | 1 | testfw の mock (段階 1) | `framework/testfw` | 中 | Linux と Windows | なし |
| W2 | 1 | アカウントの識別 | cplat の `account.h`、`account/` の実装、テスト、`mock_cplat`、`exportTest` | 中 | Linux と Windows | W1 |
| W3 | 1 | 起動用のトークン | cplat の `account_token.h`、内部ヘッダー、実装、テスト、`mock_cplat`、`exportTest` | 大 | Linux と Windows | W2。LSA の部分は W0 |
| W4 | 1 | 起動ユーザーの指定 | cplat の `process.h`、`process_internal.h`、`process.c`、`processTest` | 大 | Linux と Windows | W3、[並行案件との順序](#並行案件との順序) |
| W5 | 1 | 段階 1 の文書と確認 | 機能仕様、`api-cheatsheet.md`、`link-policy.md` | 小 | Linux | W4 |
| W6 | 2 | testfw の mock (段階 2) | `framework/testfw` | 小 | Linux と Windows | W1 |
| W7 | 2 | セッション識別子、列挙 | cplat の `session_id.h`、`session.h`、`session/` の実装、テスト、`mock_cplat`、`exportTest` | 中 | Linux と Windows | W5、W6 |
| W8 | 2 | セッションのトークン | cplat の `session/` の実装、テスト | 中 | Linux と Windows | W7、W0 |
| W9 | 2 | セッション上の起動 | cplat の `session/` の実装、テスト | 中 | Linux と Windows | W8 |
| W10 | 2 | 段階 2 の文書と確認 | 機能仕様、`api-cheatsheet.md`、`link-policy.md` | 小 | Linux | W9 |
| W11 | 3 | testfw の mock (段階 3) | `framework/testfw` | 小 | Linux | W6 |
| W12 | 3 | サービスの OS イベントの拡張と移行 | cplat の `service.h`、`service/` の実装、サービスのテスト、`app/service-sample` | 大 | Linux と Windows | W10、W11、[並行案件との順序](#並行案件との順序) |
| W13 | 3 | 段階 3 の文書と確認 | 機能仕様、`service-events.md`、`api-cheatsheet.md` | 小 | Linux | W12 |
| W14 | 仕上げ | 実機での手動の検証 | 手順書、全体管理文書 | 中 | Windows と Linux の実機 | W13 |
| W15 | 仕上げ | 全体の確認 | cplat、testfw、service-sample | 小 | Linux と Windows | すべて |

- 段階ごとにコミットを分けます (コミットはユーザーの指示で行います)。
- 単位は番号の順に進めます。規模が「大」の単位 (W3、W4、W12) は、難易度の高い実装を担当するエージェントへ割り当てます。
- どの単位でも、この文書の指定と実際のソースや OS の振る舞いが食い違い、指定のとおりに実装できない場合は、推測で補わずに作業を止め、変更済みの範囲と食い違いを報告します。

### W0 実機での事前の確認

- 目的: 公開資料で確かめられない OS の振る舞いを、実装の前に確かめます。
- 対象: セッションの一時ディレクトリに作る作業用のプログラム (リポジトリに加えません)。結果は全体管理文書の「反映と検証の記録」に記録します。
- 環境: Windows 10 または 11 (ドメインに参加していない PC と、可能ならドメインに参加した PC)。LocalSystem で動かす手段 (サービスとして登録する、または管理者が用意する LocalSystem の実行手段) と、ログイン中のユーザーのセッション、別のローカル ユーザーが必要です。Linux は、systemd が動き、GNOME のセッションにログインできる環境です。実機の操作はユーザーまたは Windows 側のセッションへ依頼します。
- 手順:
    1. 下の表の項目ごとに、[Windows の LSA によるログオン](#windows-の-lsa-によるログオン) と [起動ユーザーの指定 (process.h)](#起動ユーザーの指定-processh) の指定どおりに OS の関数を呼ぶ最小のプログラムを作り、実行します。
    2. 結果を、項目、環境 (OS の版、ドメインの参加の有無)、呼び出しと戻り値、判定の形で記録します。
    3. 「許す変更」に当てはまる結果の場合は、採用した指定を記録し、以降の単位はその指定で実装します。当てはまらない結果の場合は、該当する単位に着手せず、質問として報告します。
- 検証コマンド: なし (実機での実行と記録)。
- 受入条件: 表のすべての項目に、判定と採用した指定が記録されていること。確認できない環境がある項目は、その旨と扱いの確認をユーザーへ求めていること。

Table: 事前に確認する項目

| 項目 | 確認する内容 | 期待 | 許す変更 | 前提にする単位 |
| --- | --- | --- | --- | --- |
| P1 | LocalSystem から、`Negotiate` と `KERB_INTERACTIVE_LOGON` のパスワードによるログオンに、対象のセッションのログオン SID を `LocalGroups` で加え、`TokenSessionId` を設定したトークンで、`CreateProcessAsUserW` (`lpDesktop` は `winsta0\default`) によりメモ帳を起動する | ログイン中のユーザーの画面にメモ帳が表示され、所有者が別ユーザーである | ログオン SID の属性から `SE_GROUP_LOGON_ID` を除いた場合だけ成功するなら、その属性にする。認証パッケージを、ローカルのアカウントは `MSV1_0_PACKAGE_NAME` と `MSV1_0_INTERACTIVE_LOGON`、ドメインのアカウントは `MICROSOFT_KERBEROS_NAME_A` と `KERB_INTERACTIVE_LOGON` にした場合だけ成功するなら、その指定にする | W8、W9 |
| P2 | LocalSystem から、ローカルのアカウントの S4U ログオン (種別は `Network`) で得たトークンを主トークンに変え、`CreateProcessAsUserW` でコンソールのプログラムを起動する | 起動でき、プロセスの所有者が対象のユーザーである | ログオンの種別を `Batch` にした場合だけ成功するなら `Batch` にする (対象のアカウントにバッチ ジョブとしてのログオンの権利が要る場合は、その条件を Doxygen コメントと機能仕様に書く) | W3 の LSA の部分 |
| P3 | ドメインに参加した PC で、ドメインのアカウントの S4U ログオンについて P2 と同じ確認をする | P2 と同じ | P2 と同じ。ドメインに参加した PC を用意できない場合は、未確認として記録し、扱いをユーザーに確認する | W3 の LSA の部分 |
| P4 | P2 のログオンに、P1 と同じ `LocalGroups` と `TokenSessionId` を加え、メモ帳を起動する | P1 と同じ | P1 と同じ | W8、W9 |
| P5 | P2 のトークンで起動したプロセスから、ネットワーク共有、DPAPI (`CryptProtectData` で保護したデータの復号)、EFS で暗号化したファイルへアクセスする | 結果をそのまま記録する (失敗が想定) | なし (記録した制約を Doxygen コメントと機能仕様に書く) | W5 |
| P6 | 昇格した管理者 (サービスではない) から、`CreateProcessWithTokenW` に `STARTF_USESTDHANDLES` と継承できるパイプを渡して起動し、子の出力を読む。一般ユーザーから、`CreateProcessWithLogonW` で同じ確認をする | 子の出力を読める | 読めない経路がある場合は、その経路で `CPLAT_PROCESS_STDIO_NATIVE_HANDLE` と `CPLAT_PROCESS_STDIO_INHERIT` の指定を `CPLAT_ERR_UNSUPPORTED` で拒否し (`CPLAT_PROCESS_STDIO_NULL_DEVICE` だけを受け付ける)、Doxygen コメントに書く | W4 |
| P7 | サービスの制御ハンドラーで `WTS_SESSION_LOGOFF` を受けた時点に、`WTSQuerySessionInformationW` でユーザー名を得られるか | 結果をそのまま記録する | なし (どちらの結果でも、記録した値を先に使う仕様で動く) | W12 |
| P8 | Linux で、`busctl monitor org.freedesktop.login1` を動かし、ログイン、仮想端末の切り替え、画面のロックと解除、ログアウトを行う | `SessionNew`、`Active` と `LockedHint` の `PropertiesChanged`、`SessionRemoved` が出る。`SessionRemoved` の時点の `sd_session_get_uid()` の結果を記録する | `LockedHint` が出ない環境は、制約として記録する。`Active` の通知が出ない場合は質問として報告する | W12 |
| P9 | Linux で、root から、GNOME (Wayland と X11) のセッションのユーザーへ ID を切り替え、[Linux のセッションの環境変数](#linux-のセッションの環境変数) の変数だけで GUI のプログラム (`gnome-calculator` など) を起動する | 結果をそのまま記録する。足りない変数を特定する | なし (足りない変数は、利用側が指定する制約として Doxygen コメントと機能仕様に書く) | W9、W10 |

### W1 testfw の mock (段階 1)

- 対象ファイル: [testfw の mock](#testfw-の-mock) の表の W1 の行。`framework/testfw/include_override/` と `framework/testfw/include/` のヘッダー、`framework/testfw/libsrc/mock_libc/` の関数ごとの `.cc` と、Mock クラスの `.cc` (`mock_unistd.cc`、`mock_windows.cc`、新設の `mock_pwd.cc`、`mock_grp.cc`、`mock_userenv.cc`、`mock_ntsecapi.cc`)。
- 手順:
    1. `create-testfw-mock` スキルを読み込みます。
    2. Linux の関数を追加します。既存の `geteuid` (`include/mock_unistd.h` の 32、78、149、180 行目、`libsrc/mock_libc/mock_geteuid.cc`、`mock_unistd.cc` の 26 行目) と同じ 5 か所 (宣言、置換マクロ、real delegate の宣言、`MOCK_METHOD`、`ON_CALL`) を、関数ごとに追加します。`pwd.h` と `grp.h` は、`include_override/unistd.h` と `include/mock_unistd.h` の形で新設します。
    3. Windows の関数を追加します。既存の `GetTokenInformation` (`include/mock_windows.h` の 102、258、384、496 行目、`libsrc/mock_libc/mock_GetTokenInformation.cc`、`mock_windows.cc` の 88 行目) と同じ形にします。`userenv.h` と `ntsecapi.h` は、`shellapi.h` の形で新設します。
    4. [testfw の mock](#testfw-の-mock) の洗い出しを行います。
    5. `make -C framework/testfw` を実行します。
- 受入条件: Linux と Windows で testfw がビルドでき、内容のある `.warn` が新しくできないこと。`framework/testfw` と `app/cplat` の既存のテストのうち、`app/cplat/test/src/libcplatTest/runtime` と `service` のテストが合格すること (置換マクロの追加による影響の確認)。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C framework/testfw
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/runtime test
    make -C app/cplat/test/src/libcplatTest/service test
    ```

### W2 アカウントの識別

- 対象ファイル (`app/cplat/` から):
    - 新設: `prod/include/cplat/account/account.h`、`prod/include_internal/cplat/account/account_internal.h` (この単位では OS に依存しない 3 つの変換の宣言だけ)、`prod/libsrc/cplat/account/makefile`、`account_id.c`、`account_linux.c`、`account_windows.c`
    - 新設 (テスト): `test/src/libcplatTest/account/makefile`、`accountIdTest/`、`accountLinuxTest/`、`accountWindowsTest/` (各ディレクトリに `makefile`、`makepart.mk`、テストの `.cc`)
    - 変更: `prod/include/cplat.h`、`test/include/mock_cplat.h`、`test/libsrc/mock_cplat/mock_cplat.cc`、`test/libsrc/mock_cplat/account/` (新設)、`test/src/libcplatTest/exportTest/exportTest.cc`
- 手順:
    1. [アカウントの識別 (account.h)](#アカウントの識別-accounth) のとおりにヘッダーを作ります。ファイルの先頭のコメント、インクルード ガード、`extern "C"`、グループの指定は、`prod/include/cplat/service/service.h` の形に従います。
    2. `account_id.c`、`account_linux.c`、`account_windows.c` を実装します。`makefile` は `prod/libsrc/cplat/service/makefile` を複製します。
    3. `cplat.h` を [機能仕様と文書](#機能仕様と文書) の表のとおりに変更します。
    4. [mock_cplat とエクスポートの確認](#mock_cplat-とエクスポートの確認) のとおり、6 つの関数の mock と `exportTest` の行を追加します。
    5. 下の表のテストを実装します。テストの `makefile` は既存のテストのものを複製し、`makepart.mk` は `test/src/libcplatTest/service/serviceLinuxTest/makepart.mk` の形にします (`accountIdTest` は `TEST_SRCS` が `account_id.c`、`LIBS += mock_libc mock_cplat`。`accountLinuxTest` は `SKIP_BUILD = WINDOWS`、`TEST_SRCS` が `account_linux.c`、`ADD_SRCS` が `account_id.c`、`base/error.c`、`base/result.c`。`accountWindowsTest` は `SKIP_BUILD = LINUX` で同じ構成)。
    6. `make -C app/cplat` の後、テストを実行します。
- 受入条件: 下の表のテストと `exportTest` が合格すること (Windows 専用のテストは Windows で)。`sizeof(cplat_account_id)` の `static_assert` があること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/account test
    make -C app/cplat/test/src/libcplatTest/exportTest test
    ```

Table: W2 のテスト

| テスト | 内容 (条件と期待) |
| --- | --- |
| `accountIdTest` | `to_string` と `from_string` の往復 (Linux: `0`、`1000`、`4294967295`。Windows: `S-1-5-18`、`S-1-5-21-1-2-3-1001`、権限が 2^32 以上の SID、副権限 15 個の SID)。`from_string` の拒否 (NULL、空、符号つき、空白つき、`4294967296` は `CPLAT_ERR_OUT_OF_RANGE`、`S-2-...`、副権限 0 個と 16 個、`BA`)。`to_string` の `CPLAT_ERR_BUFFER_TOO_SMALL` (必要な長さより 1 小さい大きさ)。`equals` (同じ値は 1、`kind` だけ異なる値は 0、`size` が異なる値は 0、NULL は 0)。不正な識別子 (`kind` が NONE、`size` が 0 と 69、`size` より後ろが 0 でない値は受理、Linux で `size` が 8) の `CPLAT_ERR_INVALID_ARGUMENT` |
| `accountLinuxTest` | `get_current` の 4 通り (`getuid`、`geteuid`、`getgid`、`getegid` の mock が返す値が識別子になる) と、引数の不正。`lookup_name` の成功 (USER と GROUP)、該当なし (戻り値 0 で結果 NULL)、`ERANGE` を 1 回返した後の成功 (2 回目の領域が 2048 [byte])、`ERANGE` が続く場合の `CPLAT_ERR_LIMIT_EXCEEDED`、`EIO` の場合の既定の対応と詳細の記録、確保の失敗 (`calloc` の mock) の `CPLAT_ERR_OUT_OF_MEMORY`。`get_name` の成功、該当なし、`CPLAT_ERR_BUFFER_TOO_SMALL`、引数の不正 |
| `accountWindowsTest` | `get_current` の REAL (プロセスのトークン)、EFFECTIVE (スレッドのトークンあり、`ERROR_NO_TOKEN` でプロセスのトークンへ切り替え、ほかのエラーは失敗)、GROUP (`TokenPrimaryGroup`)、`GetTokenInformation` の失敗、どの経路でもハンドルを閉じること。`lookup_name` の成功 (USER、エイリアスは GROUP)、種別の不一致 (詳細が `ERROR_NONE_MAPPED`、結果が `CPLAT_ERR_NOT_FOUND`)、`ERROR_NONE_MAPPED`、不正な UTF-8。`get_name` の成功 (`ドメイン\名前`、ドメイン名が空)、`ERROR_NONE_MAPPED`、`CPLAT_ERR_BUFFER_TOO_SMALL` |

### W3 起動用のトークン

- 対象ファイル (`app/cplat/` から):
    - 新設: `prod/include/cplat/account/account_token.h`、`prod/libsrc/cplat/account/account_token_linux.c`、`account_token_windows.c`、`account_lsa_windows.c`
    - 新設 (テスト): `test/src/libcplatTest/account/accountTokenLinuxTest/`、`accountTokenWindowsTest/`、`accountLsaWindowsTest/`
    - 変更: `prod/include_internal/cplat/account/account_internal.h`、`prod/include/cplat.h`、`mock_cplat` の 3 か所と `test/libsrc/mock_cplat/account/`、`exportTest.cc`
- 着手の条件: `account_lsa_windows.c` と `cplat_account_token_from_id` の Windows の実装は、W0 の P2 と P3 の結果が記録されていること。ほかの部分は W0 を待たずに進めます。
- 手順:
    1. [起動用のトークン (account_token.h)](#起動用のトークン-account_tokenh) と [ライブラリ内部の共有 (account_internal.h)](#ライブラリ内部の共有-account_internalh) のとおりにヘッダーを作ります。この単位では、`session_bound` と `bound_session` を除くメンバーを定義します (この 2 つは W7 で加えます)。
    2. Linux の実装を作ります。`cplat_account_token_from_id` は、識別子を uid に変えて `cplat_internal_account_token_create_from_uid()` を呼びます。
    3. Windows の実装を作ります。`cplat_account_token_from_id` は `cplat_internal_account_lsa_logon_s4u(id, NULL, &handle, detail_out)` と `cplat_internal_account_token_adopt()` を呼びます。`adopt` に失敗した場合はハンドルを閉じます。
    4. `account_lsa_windows.c` を、[Windows の LSA によるログオン](#windows-の-lsa-によるログオン) と W0 で採用した指定のとおりに実装します。
    5. 4 つの関数の mock と `exportTest` の行を追加します。
    6. 下の表のテストを実装し、`make -C app/cplat` の後に実行します。
- 受入条件: 下の表のテストと `exportTest` が合格すること。どの失敗の経路でも、確保した領域、OS のハンドル、LSA の接続が解放されること (テストで `CloseHandle`、`LsaDeregisterLogonProcess`、`LsaFreeReturnBuffer` の呼び出し回数を確認)。パスワードを含む領域が解放の前に消去されること (`cplat_secure_zero` の呼び出しを確認)。共通の確認を満たすこと。
- 検証コマンド: W2 と同じ。

Table: W3 のテスト

| テスト | 構成 | 内容 (条件と期待) |
| --- | --- | --- |
| `accountTokenLinuxTest` | `TEST_SRCS` は `account_token_linux.c`、`ADD_SRCS` は `account_id.c`、`base/error.c`、`base/result.c` | `logon` は引数の不正と `CPLAT_ERR_UNSUPPORTED`。`from_id` の成功 (uid、主グループ、補助グループ 3 個、名前、ホーム、シェルを保持)、`getgrouplist` が 1 回目に -1 と要素数 40 を返した後の成功、GROUP の識別子の拒否、該当なし、`getpwuid_r` の失敗、各確保の失敗。`get_id` の成功と引数の不正。`dispose` の NULL |
| `accountTokenWindowsTest` | `TEST_SRCS` は `account_token_windows.c`。`cplat_internal_account_lsa_logon_s4u` はテストの代役 | `logon` の名前の分解 3 通り (`LogonUserW` へ渡るユーザー名とドメイン名)、`ドメイン\` と `\名前` の拒否、`ERROR_LOGON_FAILURE` は `CPLAT_ERR_PERMISSION_DENIED`、不正な UTF-8、パスワードの消去。`from_id` の成功 (代役が返すハンドルを保持)、代役の失敗の伝達、`adopt` の確保の失敗でハンドルを閉じること。`get_id` の成功と `GetTokenInformation` の失敗。`dispose` がハンドルを 1 回閉じること |
| `accountLsaWindowsTest` | `TEST_SRCS` は `account_lsa_windows.c`、`ADD_SRCS` は `account_id.c`、`base/error.c`、`base/result.c` | パスワードのログオンの成功 (`LsaLogonUser` へ渡る認証パッケージの番号、ログオンの種別、認証情報の各文字列の長さと内容、`LocalGroups` が NULL)。`logon_sid` を指定した場合の `TOKEN_GROUPS` (要素 1 個、属性)。S4U のローカルとドメインの分岐 (コンピューター名と一致する場合と一致しない場合の認証パッケージ名と構造体)。偽装トークンが返った場合の `DuplicateTokenEx`。`LsaRegisterLogonProcess` の失敗は `CPLAT_ERR_PERMISSION_DENIED`、`LsaLookupAuthenticationPackage` の失敗、`LsaLogonUser` の失敗 3 通り (`ERROR_LOGON_FAILURE`、`ERROR_NO_SUCH_USER`、そのほか)、`LookupAccountSidW` の `ERROR_NONE_MAPPED`、確保の失敗。認証情報の内容の確認は、`LsaLogonUser` の mock の動作 (`Invoke`) の中で値を変数へ複製し、呼び出しの後に比べる |

### W4 起動ユーザーの指定

- 対象ファイル (`app/cplat/` から): `prod/include/cplat/runtime/process.h`、`prod/include_internal/cplat/runtime/process_internal.h`、`prod/libsrc/cplat/runtime/process.c`、`test/src/libcplatTest/runtime/processTest/processTest.cc`、`process.inject.c`、`process.inject.h`、`makepart.mk`
- 着手の条件: W0 の P6 の結果が記録されていること。[並行案件との順序](#並行案件との順序) の条件を満たしていること。
- 手順:
    1. `process.h` を [起動ユーザーの指定 (process.h)](#起動ユーザーの指定-processh) のとおりに変更します。`cplat_process_start` と `cplat_process_dispose` の Doxygen コメントに、指定方法ごとの動作、必要な権限、OS の差、結果コード (`CPLAT_ERR_UNSUPPORTED`、`CPLAT_ERR_LIMIT_EXCEEDED` を含む) を加えます。
    2. `process_internal.h` と `process.c` を [子プロセスの起動の内部関数](#子プロセスの起動の内部関数) のとおりに変更します。既存の静的関数の説明は前方宣言の側にあるため、新しい静的関数も同じ形 (説明つきの前方宣言と、誘導マーカーつきの定義) にし、定義は呼び出す関数より後ろへ置きます。
    3. Windows の経路を実装します。TOKEN は、`CreateProcessAsUserW` を既存の `CreateProcessW` (738 行目) と同じ引数に、トークンを加えて呼びます。失敗して `GetLastError()` が `ERROR_PRIVILEGE_NOT_HELD` で、`allow_token_fallback` が 0 以外の場合は、コマンド ラインの長さを検査してから `CreateProcessWithTokenW` を呼びます (プロファイルは `LOGON_WITH_PROFILE` に任せ、`LoadUserProfileW` で読み込み済みの場合は先に解放します)。CREDENTIAL は、名前を分解し、コマンド ラインの長さを検査してから `CreateProcessWithLogonW` を呼びます。`env_overrides` が NULL の場合は環境に NULL を渡します。
    4. W0 の P6 で「許す変更」を採用した場合は、該当する経路の標準入出力の検査を加えます。
    5. `processTest` に下の表のテストを追加します。`makepart.mk` の `ADD_SRCS` に `account/account_id.c` を加えます。トークンは、テストが `account_internal.h` の構造体を直接組み立てて渡します。Linux の子プロセス側の処理は、`process.inject.c` に `run_child_process()` を呼ぶ既存の入口 (`test_process_run_child`) があるため、`setgroups`、`setresgid`、`setresuid` の mock で順序と引数を確認します。
    6. `make -C app/cplat` の後、`processTest` と、`cplat_process_options` を使う利用側 (`app/process-orchestration-sample`) のビルドとテストを実行します。
- 受入条件: `processTest` の既存のテストが期待値を変えずに合格し、追加したテストが合格すること (Windows の経路は Windows で)。`app/process-orchestration-sample` がソースの変更なしでビルドでき、テストが合格すること。`python3 app/general/bin/check_c_topdown.py app/cplat/prod/libsrc/cplat/runtime/process.c` の指摘が増えていないこと。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    git -C app/cplat status --short -- prod/libsrc/cplat/runtime/process.c prod/include/cplat/runtime/process.h
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/runtime/processTest test
    make -C app/process-orchestration-sample
    make -C app/process-orchestration-sample test
    ```

Table: W4 のテスト (processTest への追加)

| OS | 内容 (条件と期待) |
| --- | --- |
| 共通 | `identity` の検証 (未定義の `kind`、未定義のフラグ、TOKEN で `token` が NULL、CURRENT で `token` が NULL でない、CREDENTIAL で `name` が空、`password` が NULL) がいずれも `CPLAT_ERR_INVALID_ARGUMENT` で、OS の起動の関数を呼ばないこと。ゼロ初期化の `identity` が既存の経路 (Linux は ID の切り替えなし、Windows は `CreateProcessW`) を通ること |
| Linux | TOKEN の子プロセス側が `setgroups` (要素数と配列)、`setresgid`、`setresuid` をこの順に 1 回ずつ呼ぶこと。それぞれが失敗した場合に 127 を返し、後続の関数と `execve` を呼ばないこと。フラグありの場合に、子の環境へ `HOME`、`USER`、`LOGNAME`、`SHELL` が入り、`env_overrides` の同名の変数が勝つこと。CREDENTIAL が `CPLAT_ERR_UNSUPPORTED` で `fork` を呼ばないこと |
| Windows | TOKEN が `CreateProcessAsUserW` へトークンのハンドルを渡すこと。`ERROR_PRIVILEGE_NOT_HELD` で `CreateProcessWithTokenW` を呼ぶこと、ほかのエラーでは呼ばないこと。切り替えの前のコマンド ラインが 1025 文字で `CPLAT_ERR_LIMIT_EXCEEDED`、1024 文字で起動すること。フラグありの場合の `LoadUserProfileW`、`CreateEnvironmentBlock`、`DestroyEnvironmentBlock` の呼び出しと、`cplat_process_dispose` の `UnloadUserProfile`。起動の失敗でプロファイルを解放すること。CREDENTIAL の名前の分解、`LOGON_WITH_PROFILE` の有無、`STARTUPINFOW` の大きさ、`ERROR_LOGON_FAILURE` は `CPLAT_ERR_PERMISSION_DENIED`、パスワードの消去 |

### W5 段階 1 の文書と確認

- 対象ファイル: [機能仕様と文書](#機能仕様と文書) の表の W5 の行。
- 手順:
    1. `account.md` を新設し、`README.md`、`functional-spec-guideline.md`、`runtime.md` を変更します。W0 の P5 の結果を「前提と制約」に反映します。
    2. `api-cheatsheet.md` と `link-policy.md` を変更します。
    3. 段階 1 の全体を確認します (下のコマンド)。
- 受入条件: `python3 app/general/bin/check_functional_spec.py` が指摘を出さないこと。`api-cheatsheet.md` に、段階 1 で追加した公開関数 10 個と型がすべて載っていること (`grep -c` で関数名ごとに確認)。Linux で `app/cplat/test/src/libcplatTest/account` と `runtime` のテスト、`exportTest` が合格し、Windows で同じ範囲が合格すること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    python3 app/general/bin/check_functional_spec.py
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/account test
    make -C app/cplat/test/src/libcplatTest/runtime test
    make -C app/cplat/test/src/libcplatTest/exportTest test
    ```

### W6 testfw の mock (段階 2)

- 対象ファイル: [testfw の mock](#testfw-の-mock) の表の W6 の行。`framework/testfw/libsrc/mock_systemd/` に `mock_sd_login.cc` を新設し、`mock_systemd.cc` の Mock クラスへ `ON_CALL` を加えます。
- 手順: W1 と同じ進め方です。`sd-login.h` の override は、`include_override/systemd/sd-bus.h` の形に従います。`mock_systemd.h` の先頭のコメントと、インクルード ガードの説明を 4 種類のヘッダーに合わせて直します。
- 受入条件: Linux と Windows で testfw がビルドでき、`app/cplat/test/src/libcplatTest/service` のテストが合格すること。共通の確認を満たすこと。
- 検証コマンド: W1 と同じ。

### W7 セッション識別子と列挙

- 対象ファイル (`app/cplat/` から):
    - 新設: `prod/include/cplat/session/session_id.h`、`session.h`、`prod/libsrc/cplat/session/makefile`、`session_id.c`、`session_linux.c`、`session_windows.c`
    - 新設 (テスト): `test/src/libcplatTest/session/makefile`、`sessionIdTest/`、`sessionLinuxTest/`、`sessionWindowsTest/`
    - 変更: `prod/include_internal/cplat/account/account_internal.h` (`session_bound`、`bound_session` の追加)、`prod/include/cplat.h`、`mock_cplat` の 3 か所と `test/libsrc/mock_cplat/session/` (新設)、`exportTest.cc`
- 手順:
    1. [セッション (session_id.h、session.h)](#セッション-session_idhsessionh) のとおりにヘッダーを作ります。`session.h` の 6 つの関数は、この単位ですべて宣言します。
    2. `session_id.c` (2 つの関数)、`cplat_session_enumerate`、`cplat_session_get_active_console` を実装します。残りの 4 つの関数は、この単位では引数の検証の後に `CPLAT_ERR_UNSUPPORTED` を返す本体にし、W8 と W9 で置き換えます。
    3. Linux の `sd_get_sessions()` などが確保した文字列と配列は、`free()` で解放します。
    4. 8 つの関数の mock と `exportTest` の行を追加します。
    5. 下の表のテストを実装し、`make -C app/cplat` の後に実行します。`sessionLinuxTest` は `LIBS += mock_libc mock_cplat mock_systemd systemd`、`ADD_SRCS` に `account/account_id.c`、`base/error.c`、`base/result.c` を指定します。`sessionWindowsTest` は `LIBS += mock_libc mock_cplat` です。
- 受入条件: 下の表のテストと `exportTest` が合格すること。`sizeof(cplat_session_id)` が 64、`sizeof(cplat_session_info)` が 148 であることの `static_assert` があること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/session test
    make -C app/cplat/test/src/libcplatTest/exportTest test
    ```

Table: W7 のテスト

| テスト | 内容 (条件と期待) |
| --- | --- |
| `sessionIdTest` (`TEST_SRCS` は `session_id.c`) | `from_string` の成功 (`2`、`c1`、63 文字) と残りが 0 であること。NULL、空、`a-b`、空白つきは `CPLAT_ERR_INVALID_ARGUMENT`、64 文字は `CPLAT_ERR_OUT_OF_RANGE`。`equals` の 1 と 0、NULL |
| `sessionLinuxTest` | 列挙の成功 (セッション 3 個: `user` で `active`、`user` で `online` かつリモート、`greeter`) の状態、フラグ、ユーザー。`manager` のクラスを含めないこと。64 文字の ID を含めないこと。`capacity` が不足する場合の `CPLAT_ERR_BUFFER_TOO_SMALL` と `count_out`。`capacity` が 0 で `sessions_out` が NULL。`sd_get_sessions` の失敗 (`-ENOENT`) の報告。`sd_session_get_uid` が失敗したセッションの `user` が NONE。`get_active_console` の成功と `-ENXIO` の `CPLAT_ERR_NOT_FOUND` |
| `sessionWindowsTest` | 列挙の成功 (セッション 3 個: `WTSActive` でユーザーあり、`WTSDisconnected` でリモート、ユーザー名が空) と、`WTSListen` を含めないこと。`cplat_account_lookup_name` (mock_cplat) へ渡る名前が `ドメイン\名前` であること、失敗した場合の `user` が NONE。`WTSFreeMemory` の呼び出し回数。`WTSEnumerateSessionsW` の失敗。`capacity` の不足。`get_active_console` の成功と `0xFFFFFFFF` |

### W8 セッションのトークン

- 対象ファイル (`app/cplat/` から): `prod/libsrc/cplat/session/session_linux.c`、`session_windows.c`、`test/src/libcplatTest/session/sessionLinuxTest/`、`sessionWindowsTest/`
- 着手の条件: W0 の P1 と P4 の結果が記録されていること。
- 手順:
    1. `cplat_session_token_open_user`、`cplat_session_token_logon`、`cplat_session_token_from_id` を、[セッション (session_id.h、session.h)](#セッション-session_idhsessionh)、[昇格したトークン (Windows)](#昇格したトークン-windows)、[Linux のセッションの環境変数](#linux-のセッションの環境変数)、[Windows の LSA によるログオン](#windows-の-lsa-によるログオン) のとおりに実装します。
    2. Windows のセッション番号は、セッション識別子の 10 進の数字を検査して `DWORD` に変える静的関数で得ます。
    3. 下の表のテストを追加します。ほかのモジュールの内部関数 (`cplat_internal_account_token_adopt`、`cplat_internal_account_lsa_logon_password`、`cplat_internal_account_lsa_logon_s4u`、Linux の `cplat_internal_account_token_create_from_uid`) は、テストの `.cc` に代役を定義します。代役の `adopt` と `create_from_uid` は、テストが用意した構造体を返します。
- 受入条件: 下の表のテストが合格すること。どの失敗の経路でも OS のハンドルを閉じること。共通の確認を満たすこと。
- 検証コマンド: W7 と同じ。

Table: W8 のテスト

| テスト | 内容 (条件と期待) |
| --- | --- |
| `sessionLinuxTest` | `open_user` の LIMITED の成功 (代役へ渡る uid、トークンの `session_env` の 4 変数、`sd_session_get_display` が失敗した場合は `DISPLAY` なしの 3 変数、`session_bound` と `bound_session`)。ELEVATED は `CPLAT_ERR_UNSUPPORTED`。`sd_session_get_uid` の `-ENXIO` は `CPLAT_ERR_NOT_FOUND`。`logon` と `from_id` は引数の不正と `CPLAT_ERR_UNSUPPORTED` |
| `sessionWindowsTest` | `open_user` の [昇格したトークン (Windows)](#昇格したトークン-windows) の表の 6 通り (返るハンドル、閉じるハンドル、`CPLAT_ERR_NOT_FOUND`)。`WTSQueryUserToken` の `ERROR_NO_TOKEN`、`ERROR_CTX_WINSTATION_NOT_FOUND`、`ERROR_PRIVILEGE_NOT_HELD`。セッション識別子の不正 (`c1`、11 桁、`4294967296`)。`logon` と `from_id` の成功 (代役へ渡るログオン SID が `TokenLogonSid` の SID であること、`SetTokenInformation` へ渡るセッション番号、`session_bound`)、`TokenLogonSid` の取得の失敗、代役の失敗の伝達、`SetTokenInformation` の失敗でハンドルを閉じること |

### W9 セッション上の起動

- 対象ファイル (`app/cplat/` から): `prod/libsrc/cplat/session/session_linux.c`、`session_windows.c`、`test/src/libcplatTest/session/sessionLinuxTest/`、`sessionWindowsTest/`
- 着手の条件: W0 の P9 の結果が記録されていること (Linux の制約の記載のため)。
- 手順:
    1. `cplat_session_process_start` を実装します。検証の後、`cplat_internal_process_launch` を組み立てて `cplat_internal_process_start_launch()` を呼びます。`token` はオプションのトークン、`load_user_environment` はフラグの指定がなければ 1、`allow_token_fallback` は 0、`desktop` は Windows で NULL なら `winsta0\default`、`session_env` は Linux でフラグの指定がなければトークンの `session_env` です。
    2. 下の表のテストを追加します。`cplat_internal_process_start_launch` は、テストの `.cc` に代役を定義し、受け取った `launch` の内容を記録します。
- 受入条件: 下の表のテストが合格すること。共通の確認を満たすこと。
- 検証コマンド: W7 と同じ。

Table: W9 のテスト

| OS | 内容 (条件と期待) |
| --- | --- |
| 共通 | 成功 (代役へ渡る `launch` の各項目と `options->process`、代役が返すプロセスと結果コードの伝達)。`CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT` で `load_user_environment` が 0。`options`、`process_out`、`token` が NULL、`pad` が 0 でない、未定義のフラグ、`process.identity` がゼロでない場合の `CPLAT_ERR_INVALID_ARGUMENT`。セッション向けでないトークンと、別のセッション向けのトークンの `CPLAT_ERR_PERMISSION_DENIED`。いずれの失敗でも代役を呼ばないこと |
| Linux | `desktop` が NULL でない場合の `CPLAT_ERR_INVALID_ARGUMENT`。`session_env` がトークンの配列であること、フラグで NULL になること |
| Windows | `desktop` が NULL の場合に `winsta0\default`、指定した場合にその値が渡ること |

### W10 段階 2 の文書と確認

- 対象ファイル: [機能仕様と文書](#機能仕様と文書) の表の W10 の行。
- 手順: `session.md` を新設し、`README.md`、`functional-spec-guideline.md`、`api-cheatsheet.md`、`link-policy.md` を変更します。W0 の P9 の結果を `session.md` の「前提と制約」と `session.h` の Doxygen コメントに反映します。
- 受入条件: `python3 app/general/bin/check_functional_spec.py` が指摘を出さないこと。`api-cheatsheet.md` に、段階 2 で追加した公開関数 8 個と型がすべて載っていること。Linux と Windows で `app/cplat/test/src/libcplatTest/session`、`account`、`runtime` のテストと `exportTest` が合格すること。共通の確認を満たすこと。
- 検証コマンド: W5 のコマンドに `make -C app/cplat/test/src/libcplatTest/session test` を加えたもの。

### W11 testfw の mock (段階 3)

- 対象ファイル: [testfw の mock](#testfw-の-mock) の表の W11 の行 (`framework/testfw/include/mock_systemd.h`、`libsrc/mock_systemd/mock_sd_bus.cc`、`mock_systemd.cc`)。
- 手順: W1 と同じ進め方です。`sd_bus_flush_close_unref` と `sd_bus_message_get_path` は、戻り値の型を差し替え前の関数に合わせます。
- 受入条件: testfw がビルドでき、`app/cplat/test/src/libcplatTest/service/serviceLinuxTest` の既存のテストが合格すること (バスへの接続が mock の既定の委譲で従来どおり動くこと)。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    make -C framework/testfw
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/service test
    ```

### W12 サービスの OS イベントの拡張と移行

- 対象ファイル:
    - `app/cplat/prod/include/cplat/service/service.h`
    - `app/cplat/prod/include_internal/cplat/service/service_session_users.h` (新設)、`app/cplat/prod/libsrc/cplat/service/service_session_users.c` (新設)
    - `app/cplat/prod/libsrc/cplat/service/service_windows.c`、`service_linux_events.c`、`service_linux.c` (付加情報を組み立てている箇所がある場合)
    - `app/cplat/test/src/libcplatTest/service/serviceCommonTest/serviceCommonTest.cc`、`serviceLinuxTest/` (テスト、`service_linux_events.inject.c`、`.inject.h`、`makepart.mk`)、`serviceWindowsTest/` (テスト、`service_windows.inject.c`、`.inject.h`、`makepart.mk`)、`serviceSessionUsersTest/` (新設)
    - `app/service-sample/prod/src/cmd/service-sample/service-sample-impl.c` (116 行目から 122 行目) と、`app/service-sample` の該当するテスト
- 着手の条件: W0 の P7 と P8 の結果が記録されていること。[並行案件との順序](#並行案件との順序) の条件を満たしていること。
- 手順:
    1. `service.h` を [サービスの OS イベント (service.h)](#サービスの-os-イベント-serviceh) のとおりに変更します。`cplat_service_on_event_fn` の説明に、セッションのイベントの付加情報を加えます。
    2. `service_session_users.c` とヘッダーを作ります。
    3. `grep -rn "session_id\|info.pad\|\.pad = " app/cplat/prod/libsrc/cplat/service app/service-sample/prod` で、付加情報を組み立てている箇所と読んでいる箇所をすべて挙げ、新しい定義に合わせます。セッション以外のイベントは、付加情報を `memset` で 0 にしてから `type` を設定します。
    4. `service_windows.c` を [サービスのセッションのユーザーの記録](#サービスのセッションのユーザーの記録) のとおりに変更します。`handle_session_change()` (715 行目から 738 行目) は、通知の種別からイベントの種別とフラグを決める静的関数、ユーザーを問い合わせる静的関数、配送の 3 つに分けます。サービスの開始時の記録は、`accepted_controls()` (663 行目から 678 行目) と同じ条件 (`on_event` が登録されている) で行います。
    5. `service_linux_events.c` を変更します。`dispatch_session_signal()` (728 行目から 744 行目) を、ログオンとログオフの処理に分けます。`setup_bus_monitoring()` (929 行目から 995 行目) に、開始時の記録と `PropertiesChanged` の購読を加えます (購読の失敗は、既存の購読と同じく警告のトレースを出して続けます)。`sd_bus_message_read()` の 3 か所を置き換えます。
    6. テストの入口を加えます。`service_linux_events.inject.c` に、`on_session_new`、`on_session_removed`、`PropertiesChanged` のハンドラーを呼ぶ関数を、`service_windows.inject.c` に `handle_session_change()` を呼ぶ関数と開始時の記録を呼ぶ関数を加えます。
    7. 下の表のテストを実装します。`serviceLinuxTest` と `serviceWindowsTest` の `makepart.mk` の `ADD_SRCS` に、`service/service_session_users.c` と `account/account_id.c` を加えます。`serviceSessionUsersTest` は、`TEST_SRCS` が `service_session_users.c`、`LIBS += mock_libc mock_cplat` です。
    8. `service-sample-impl.c` を移行します。ログの出力を `info->session_id.text` に改め、追加した 4 種別も同じ形 (種別ごとの日本語の文言とセッション ID) でログへ出します。ユーザーは、`info->user.kind` が NONE でなければ `cplat_account_id_to_string()` の文字列を加えます。
    9. `make -C app/cplat` の後、サービスのテストと `app/service-sample` のビルドとテストを実行します。
- 受入条件: 下の表のテストが合格すること (Windows 専用のテストは Windows で)。電源とシャットダウン前のイベントの既存のテストが、付加情報の比較の書き換えだけで合格すること。`grep -rn "const char \*session_id" app/cplat/prod app/service-sample/prod` の該当がないこと。`sizeof(cplat_service_event_info)` が 148 であることの `static_assert` があること。`app/service-sample` のテストが合格すること。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    git -C app/cplat status --short -- prod/include/cplat/service/service.h prod/libsrc/cplat/service test/src/libcplatTest/service
    make -C app/cplat
    make -C app/cplat/test/src/libcplatTest/service test
    make -C app/service-sample
    make -C app/service-sample test
    ```

Table: W12 のテスト

| テスト | 内容 (条件と期待) |
| --- | --- |
| `serviceSessionUsersTest` | `put` と `get` (ユーザーとフラグ)、上書き、`remove` の後の `CPLAT_ERR_NOT_FOUND`、17 件目の `put` で領域が広がり 17 件すべてを `get` できること、確保の失敗で `CPLAT_ERR_OUT_OF_MEMORY` になり既存の 16 件が残ること、`clear` の後に 0 件になること、NULL の引数 |
| `serviceCommonTest` | 既存のセッションのイベントのテスト (685 行目と 723 行目の付近) を新しい付加情報に合わせる (`session_id.text` の比較、`user` と `flags` が渡ること) |
| `serviceLinuxTest` | `SessionNew` で、ユーザー (`sd_session_get_uid` の mock) とリモートのフラグを伴うログオンが配送され、記録されること。`sd_session_get_uid` が失敗した場合は `user` が NONE で配送されること。`SessionRemoved` で、記録したユーザーを伴うログオフが配送され、記録が除かれること (2 回目は `user` が NONE)。`PropertiesChanged` の `Active` の真と偽、`LockedHint` の真と偽が 4 種別になること。ほかのインターフェイス名、セッション以外のパス、ほかのプロパティだけの通知を配送しないこと。1 つの通知に `Active` と `LockedHint` の両方がある場合に 2 件を配送すること。64 文字の ID を配送しないこと。メッセージの読み取りの失敗で配送しないこと。開始時の記録 (セッション 2 個)。動作中でない段階では配送しないこと (既存の規則) |
| `serviceWindowsTest` | 8 種類の通知 (`WTS_SESSION_LOGON`、`WTS_SESSION_LOGOFF`、`WTS_CONSOLE_CONNECT`、`WTS_REMOTE_CONNECT`、`WTS_CONSOLE_DISCONNECT`、`WTS_REMOTE_DISCONNECT`、`WTS_SESSION_LOCK`、`WTS_SESSION_UNLOCK`) の種別、フラグ、セッション識別子 (`dwSessionId` の 10 進)。対象外の通知 (`WTS_SESSION_REMOTE_CONTROL`) と `ev_data` が NULL の場合に配送しないこと。ログオンでユーザーを問い合わせて記録すること。ログオフで、OS の問い合わせが失敗しても記録したユーザーを伴うこと、配送の後に記録が除かれること。ロックで問い合わせが失敗した場合に記録の値を使うこと。記録がなく問い合わせも失敗した場合は `user` が NONE。開始時の記録が `on_event` の登録がある場合だけ行われること。`cplat_account_lookup_name` (mock_cplat) へ渡る名前の確認は、`EXPECT_CALL` の `StrEq` で行う |

### W13 段階 3 の文書と確認

- 対象ファイル: [機能仕様と文書](#機能仕様と文書) の表の W13 の行。
- 手順: `service.md`、`service-events.md`、`api-cheatsheet.md` を変更します。W0 の P7 と P8 の結果 (ログオフの時点のユーザーの取得、Linux のロックの通知が届く環境) を、`service-events.md` に反映します。
- 受入条件: `python3 app/general/bin/check_functional_spec.py` が指摘を出さないこと。`CPLAT-SERVICE-FUNC-006` の UUID が変わっていないこと。共通の確認を満たすこと。
- 検証コマンド:

    ```bash
    python3 app/general/bin/check_functional_spec.py
    git -C app/cplat diff -- docs/functional-spec/service.md
    ```

### W14 実機での手動の検証

- 対象ファイル: `app/cplat/docs/account-session-manual-verification.md` (新設)、`app/cplat/docs/README.md`、全体管理文書の「反映と検証の記録」。
- 手順:
    1. 手順書を作ります。章立ては、目的、必要な環境、準備 (検証用のサービスの登録の方法)、項目ごとの手順と期待する結果、後始末です。検証用のプログラムは、`app/service-sample` に検証用のサブコマンドを加えず、手順書に載せる最小のソースをセッションの一時ディレクトリでビルドして使います (リポジトリに加えません)。
    2. 下の表の項目を実機で実施し、結果 (実施日、環境、項目ごとの合否と観察した値) を全体管理文書に記録します。実機の操作は、ユーザーまたは Windows 側のセッションへ依頼します。
- 受入条件: 手順書が、手順どおりに操作すれば結果を判定できる具体性 (コマンド、期待する表示) を持つこと。下の表のすべての項目に結果が記録されていること。不合格の項目は、原因と扱い (修正、残課題、質問) が記録されていること。
- 検証コマンド: `python3 framework/docsfw/bin/text_style_jp.py --dry-run app/cplat/docs/account-session-manual-verification.md`

Table: 実機で検証する項目

| 項目 | 環境 | 内容と期待する結果 |
| --- | --- | --- |
| M1 | Windows、Linux | 現在のユーザーの識別子と名前が、OS のツール (`whoami /user`、`id -u`) の表示と一致する。名前から識別子、識別子から名前の変換が往復する |
| M2 | Windows の LocalSystem のサービス | パスワードによるログオンのトークン、および S4U のトークンで `cplat_process_start()` によりコンソールのプログラムを起動し、所有者が対象のユーザーである。フラグありの場合に `USERPROFILE` が対象のユーザーの値である |
| M3 | Windows の一般ユーザー | 名前とパスワードの指定で起動でき、所有者が対象のユーザーである。誤ったパスワードで `CPLAT_ERR_PERMISSION_DENIED` になる |
| M4 | Linux の root | 識別子から得たトークンで起動したプロセスの uid、gid、補助グループが、`id <ユーザー>` の表示と一致する。root 以外から起動した場合に子プロセスが 127 で終了する |
| M5 | Windows のサービスとログイン中のユーザー | セッションの列挙が `query session` の表示と一致する。ログイン中のユーザーのトークンで、そのユーザーの画面にメモ帳が表示される |
| M6 | Windows、UAC が有効な管理者のセッション | LIMITED のトークンで起動したプロセスの整合性レベルが Medium、ELEVATED が High である。確認画面は出ない。管理者でないユーザーのセッションでは ELEVATED が `CPLAT_ERR_NOT_FOUND` になる |
| M7 | Windows のサービスと、別のローカル ユーザー | パスワードによるログオンと S4U の両方で、別ユーザーのメモ帳がログイン中のユーザーの画面に表示される。`cplat_account_token_logon()` で得たトークンを渡した場合は `CPLAT_ERR_PERMISSION_DENIED` になる |
| M8 | Linux の root のサービスと GNOME のセッション | セッションの列挙が `loginctl list-sessions` の表示と一致する。ログイン中のユーザーとして GUI のプログラムを起動できる (W0 の P9 で特定した変数を `env_overrides` で補う) |
| M9 | Windows と Linux のサービス (`service-sample`) | ログオン、ログオフ、切断と再接続 (Linux は仮想端末の切り替え)、ロックとロック解除で、対応するイベントがセッション識別子とユーザーを伴ってログに出る。ログオフのイベントにユーザーが入っている |

### W15 全体の確認

- 手順:
    1. Linux で、下のコマンドを順に実行します。
    2. Windows 側のセッションへ、`app/cplat` の全体のテスト (約 2 時間)、`app/service-sample` と `app/process-orchestration-sample` のテストを依頼します。全体のテストの所要時間を、依頼の前にユーザーへ説明して確認します。
    3. [受入条件](#受入条件) の各項目を確認し、結果を全体管理文書に記録します。
- 受入条件: Linux と Windows で、挙げたテストがすべて合格すること。内容のある `.warn` が新しくできていないこと。
- 検証コマンド:

    ```bash
    make -C framework/testfw
    make -C app/cplat
    make -C app/cplat test
    make -C app/service-sample
    make -C app/service-sample test
    make -C app/process-orchestration-sample
    make -C app/process-orchestration-sample test
    python3 app/general/bin/check_functional_spec.py
    find app/cplat app/service-sample app/process-orchestration-sample framework/testfw -name '*.warn' -size +0 -print || true
    ```

## 並行案件との順序

同じファイルを変更する案件が 2 つあります。どちらも変更する箇所は重ならず、この案件は相手の変更に依存しません。

Table: 並行案件と重なるファイル

| 並行案件 | 並行案件の変更 | この案件で重なる単位 | 重なるファイル |
| --- | --- | --- | --- |
| `app/cplat/docs/prompts/current/261201-clock-time-types-followup-*` (単位 U1、U2) | `cplat_service_install_options` の時間の項目の型と、その解決、テスト、文書 | W12、W13 (および `api-cheatsheet.md` を変更する W5、W10) | `service.h`、`service_windows.c`、`serviceWindowsTest`、`serviceCommonTest`、`serviceLinuxTest`、`api-cheatsheet.md`、`service-events.md`、`functional-spec/service.md` |
| `app/general/docs/prompts/current/261128-reorder-topdown-conditional-blocks-*` (単位 W7) | `process.c` の `#define NAME_MAX 255` の、分岐の外への 4 行の移動 | W4 | `process.c` |

- 2 つの案件は、同じファイルを同時に編集しません。一方の案件の該当する作業が、検証とコミットまで終わってから、他方が同じファイルの作業に着手します。先に着手した側を先に終えます。どちらを先にしても、成果物は変わりません。
- W4、W12、W13、および `api-cheatsheet.md` を変更する単位は、着手の直前に、対象のファイルについて `git -C app/cplat status --short -- <対象のファイル>` を実行し、出力が空であること (相手の未コミットの変更がないこと) を確かめます。空でない場合は着手せずに報告します。
- 後から着手する側は、着手の時点のソースを読み、行番号ではなく、関数名、型名、項目名で位置を特定します。この文書の受入条件は、ファイル全体の差分の行数を使いません。
- `261201-clock-time-types-followup` が先に終わっている場合、`cplat_service_install_options` と `app/service-sample` の登録設定は新しい形になっています。この案件は、その部分を変更しません。
- `261128-reorder-topdown-conditional-blocks` が先に終わっている場合、`check_c_topdown.py` は分岐の区間ごとに検査します。この案件が `process.c` へ加える関数は、[命名と配置](#命名と配置) の規則に従うため、検査の指摘を増やしません。

## 作業対象 (更新予定の成果物)

Table: 更新する成果物

| 区分 | ファイル |
| --- | --- |
| cplat の公開ヘッダー | `prod/include/cplat/account/account.h`、`account_token.h`、`prod/include/cplat/session/session_id.h`、`session.h` (以上は新設)、`prod/include/cplat/runtime/process.h`、`prod/include/cplat/service/service.h`、`prod/include/cplat.h` |
| cplat の内部ヘッダー | `prod/include_internal/cplat/account/account_internal.h`、`prod/include_internal/cplat/service/service_session_users.h` (以上は新設)、`prod/include_internal/cplat/runtime/process_internal.h` |
| cplat の実装 | `prod/libsrc/cplat/account/` (新設。`makefile`、`account_id.c`、`account_linux.c`、`account_windows.c`、`account_token_linux.c`、`account_token_windows.c`、`account_lsa_windows.c`)、`prod/libsrc/cplat/session/` (新設。`makefile`、`session_id.c`、`session_linux.c`、`session_windows.c`)、`prod/libsrc/cplat/runtime/process.c`、`prod/libsrc/cplat/service/service_session_users.c` (新設)、`service_windows.c`、`service_linux_events.c` |
| cplat のテスト | `test/include/mock_cplat.h`、`test/libsrc/mock_cplat/mock_cplat.cc`、`test/libsrc/mock_cplat/account/` と `session/` (新設)、`test/src/libcplatTest/account/` と `session/` (新設)、`runtime/processTest/`、`service/` の 3 つのテストと `serviceSessionUsersTest/` (新設)、`exportTest/exportTest.cc` |
| cplat の文書 | `docs/functional-spec/account.md`、`session.md` (以上は新設)、`README.md`、`runtime.md`、`service.md`、`docs/functional-spec-guideline.md`、`docs/api-cheatsheet.md`、`docs/link-policy.md`、`docs/service-events.md`、`docs/account-session-manual-verification.md` (新設)、`docs/README.md` |
| testfw | `include_override/` の `unistd.h`、`windows.h`、`pwd.h`、`grp.h`、`userenv.h`、`ntsecapi.h`、`wtsapi32.h`、`systemd/sd-login.h`、`include/` の対応するモック ヘッダー、`libsrc/mock_libc/` と `libsrc/mock_systemd/` の実装 |
| service-sample | `prod/src/cmd/service-sample/service-sample-impl.c` と、該当するテスト |
| 検討文書 | 全体管理文書 (事前の確認と実機での検証の記録)、残課題一覧 |

`app/cplat/docs/coding-guideline.md` の結果コードの表と `test/src/libcplatTest/base/resultTest/` は、結果コードを追加しないため変更しません。Linux のリンクするライブラリ (`prod/libsrc/cplat/makepart.mk`) は、libsystemd をすでにリンクしているため変更しません。

## 知見の反映計画

Table: 知見と反映先

| 知見 | 反映先 |
| --- | --- |
| 識別子の文字列は OS 固有の書式で、OS の間で互換性がない。昇格の有無は識別子から判定できない | `account.h` の Doxygen コメント、`functional-spec/account.md` の「前提と制約」、`api-cheatsheet.md` |
| Linux の `fork()` の後は非同期シグナル安全な関数だけを呼べるため、名前と補助グループの解決は親で済ませ、子は補助グループ、gid、uid の順に切り替える | `process.c` と `account_token_linux.c` の `see:` つきのコメント |
| Windows のサービスは対象のセッションのウィンドウ ステーションを開けないため、デスクトップの ACL を変更せず、ログオンの時点でセッションのログオン SID をトークンへ加える | `account_lsa_windows.c` と `session_windows.c` の `see:` つきのコメント、`session.h` の Doxygen コメント |
| `CreateProcessWithTokenW` は呼び出し元のセッションで起動するため、セッション上の起動には使わない。コマンド ラインは 1024 文字まで | `process.c` の `see:` つきのコメント、`process.h` の Doxygen コメント |
| セッション向けに得たトークン以外では画面上に起動できない。別ユーザーの起動で画面上の分離が弱くなる。昇格したトークンは確認画面を経ない | `session.h` の Doxygen コメント、`functional-spec/session.md` の「前提と制約」、`api-cheatsheet.md` |
| S4U ログオンのトークンの制約と、必要な特権 | `account_token.h` と `session.h` の Doxygen コメント、`functional-spec/account.md` の「前提と制約」 |
| ログオフの通知の時点ではユーザーを得られない場合があるため、ログオンの時点の値を記録して使う。Linux のロックの通知はデスクトップ環境に依存する | `service.h` の Doxygen コメント、`service_session_users.h` のコメント、`docs/service-events.md`、`functional-spec/service.md` |
| 自プロセスの昇格 (UAC の確認画面を経る) と、セッションのユーザーの昇格したトークンの使い分け | `api-cheatsheet.md`、`functional-spec/session.md` の「選択の指針」 |
| 実機での検証の手順 | `docs/account-session-manual-verification.md` |

事前の確認の経過、作業の経緯、並行案件との調整は、正本文書へ反映しません。

## 受入条件

- [作業の単位](#作業の単位) の各単位の受入条件を満たしていること。
- ゼロ初期化の `cplat_process_options` による起動が、変更の前と同じ結果になること (`processTest` の既存のテストと、利用側のテストが、期待値を変えずに合格すること)。
- 追加した公開関数 18 個のすべてに、`mock_cplat` の mock、`exportTest` の行、`api-cheatsheet.md` の記載、Doxygen コメント (スレッド セーフ、必要な権限、OS の差) があること。
- 新しく使う OS の関数のうち、OS の状態を参照または変更するものすべてに、testfw の mock があること。
- Linux と Windows の両方で、各単位に挙げたテストが合格していること。
- 機能仕様に ACCOUNT と SESSION の 2 つのカテゴリがあり、RUNTIME と SERVICE の該当する要件が改められ、`check_functional_spec.py` が指摘を出さないこと。
- サービスの OS イベントの付加情報に旧い項目が残っておらず、`app/service-sample` が新しい型で動くこと。
- 内容のある `.warn` が新しくできていないこと。`clang-format`、トップ ダウンの順、Doxygen の誘導マーカー、空行の規則の指摘が増えていないこと。
- 事前の確認 (W0) と実機での手動の検証 (W14) の結果が、全体管理文書に記録されていること。
- 残課題一覧に、Linux でのパスワードによる資格の取得 (PAM) と、作業中に見送った事項が、起票できる具体性で記録されていること。

## 対象外

- サインイン画面 (ログオン前) への表示。
- スレッド単位の偽装。
- Linux でのパスワードによるログオンと、資格情報の指定による起動 (残課題)。
- Linux で、ログイン中のユーザーとは別のユーザーとしてセッションの画面上に起動すること。
- サービス以外のプロセスへのセッション変化の通知。
- 現在のプロセスのトークンの複製、ログオンの種別 (バッチ、サービス) の指定、ウィンドウ ステーションとデスクトップの ACL の変更。
- ログオンの時刻など、セッションの時刻の情報。
