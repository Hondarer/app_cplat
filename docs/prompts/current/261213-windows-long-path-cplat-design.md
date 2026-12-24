<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-24 19:17:34 JST
最終更新エージェント: claude code (session_01KJc53T1R1GDcwNHSVt5a4a)
稼働 OS: Linux (WSL)
前提合意版: 9 (検討用 Markdown の版)
上流文書: `261213-windows-long-path-cplat-overview.md` (全体管理文書)、`261213-windows-long-path-cplat-discussion.md` (検討用 Markdown)、`261213-windows-long-path-cplat-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261213 Windows の長いパス 最終仕様

ファイル名: `261213-windows-long-path-cplat-design.md`

この文書は、Windows の長いパス (完全なパスが `MAX_PATH` 以上のパス) に関する 8 件の残課題の対策の仕様です。  
対象のリポジトリは、`app/cplat`、`app/porter`、`framework/makefw`、`framework/testfw` と、ルートのリポジトリ (`app/makepart.mk`、`app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample`) です。

## 目的と到達する状態

cplat を使うプログラムが、Windows でも、パスの長さを意識せずにファイルを扱える状態にします。到達する状態は次のとおりです。

- cplat のパスを受け取る API は、Windows の拡張パスの上限までのパスを扱えます。利用者は `\\?\` の接頭辞を付ける必要がありません。
- cplat が返すパスは、長さによらず同じ形 (接頭辞のない、`/` 区切りの形) です。
- cplat の製品コードと、cplat を使うほかの app に、`MAX_PATH` に縛られる固定長のパスの領域が残りません。
- ファイルの識別子は、ReFS の 128 ビットの識別子を切り詰めずに保持します。
- makefw でビルドする実行ファイルは、UTF-8 と長いパスの両方を宣言するマニフェストを既定で持ちます。
- パスの長さの上限の検査は、Windows だけにある成果物を短く数えません。

## 対象の残課題と対策の対応

Table: 対象の残課題と対策

| 対策元 | 課題 | 題名 | 対策の節 |
| --- | --- | --- | --- |
| F07 | BL-018 | `cplat_remove()` が Windows で `MAX_PATH` 以上の長いパスを削除できない | [長いパスの扱い](#長いパスの扱い) |
| F07 | BL-019 | 昇格プロセス側の結果のファイルのパスが 780 バイト以上だと受け取れない | [昇格プロセスの報告先のパス](#昇格プロセスの報告先のパス) |
| F07 | BL-020 | porter-test の一時ファイルのパスの配列が固定長で、一時ディレクトリが長いと保存に失敗する | [porter の変更](#porter-の変更) |
| F07 | BL-021 | `cplat_file_get_path_id()` と `cplat_file_get_id()` が、Windows で 64 ビットのファイル識別子を使い、ReFS で一意とは限らない | [ファイルの識別子](#ファイルの識別子) |
| F07 | BL-022 | `cplat_path_is_same_file()` が、絶対化すると `MAX_PATH` を超える相対パスを「存在しない」と判定する | [長いパスの扱い](#長いパスの扱い)、[ファイルの識別子](#ファイルの識別子) |
| F07 | BL-024 | cplat の DLL に依存する実行ファイルを、`MAX_PATH` を超えるディレクトリから `\\?\` なしで起動できない | [DLL に依存する実行ファイルの起動の制約の調査](#dll-に依存する実行ファイルの起動の制約の調査) |
| F07 | BL-025 | `mt -outputresource` の単独指定が、既存のマニフェストの `activeCodePage` を消す | [既定のマニフェスト](#既定のマニフェスト) |
| F16 | BL-001 | 上限の検査が、Windows だけにある obj の成果物を短く数える | [パスの長さの上限の検査](#パスの長さの上限の検査) |

## 未確定の事項

次の事項は、実機の確認や調査の結果が出るまで決まりません。結果が出た時点で確定します。

Table: 未確定の事項

| 番号 | 事項 | 決まっていること | 決まっていないこと |
| --- | --- | --- | --- |
| U-4 | 接頭辞を付けても長さの制限を外せない操作の扱い | 該当の操作が見つかった場合は、制約として文書に記載すること | 該当の操作の有無 (子プロセスの作業ディレクトリの指定など)。[実装の最初に実機で確かめる事項](#実装の最初に実機で確かめる事項) の結果で確定します |

## 公開 API の変更

### ファイルの識別子の構造体

`cplat_file_id` (`app/cplat/prod/include/cplat/crt/file.h`) を、次の形に改めます。大きさは 16 バイトから 24 バイトになります。

```c
typedef struct cplat_file_id
{
    uint64_t volume;   /* ボリュームの識別子 */
    uint8_t index[16]; /* ファイルの識別子 */
} cplat_file_id;
```

Table: cplat_file_id のメンバーへ格納する値

| OS と照会の方法 | `volume` | `index` |
| --- | --- | --- |
| Linux (`stat()`、`fstat()`) | `st_dev` | `st_ino` を `uint64_t` にした値を先頭の 8 バイトへ格納し、残りの 8 バイトは 0 |
| Windows (`FileIdInfo`) | `FILE_ID_INFO.VolumeSerialNumber` | `FILE_ID_INFO.FileId.Identifier` の 16 バイト |
| Windows (従来の照会へ切り替えた場合) | `dwVolumeSerialNumber` | `nFileIndexHigh` と `nFileIndexLow` を連結した `uint64_t` の値を先頭の 8 バイトへ格納し、残りの 8 バイトは 0 |

- 64 ビットの値は、その機械のバイトの並びのまま格納します。値は同じ機械の中で比べるためだけに使い、保存や通信には使いません。
- 構造体の大きさが変わるため、利用側は再コンパイルが要ります。リポジトリ内の同時の再ビルドを前提にし、再コンパイルせずに使う利用者は想定しません。
- 切り替えて得た識別子であることを表すメンバーは設けません。

### 識別子を比べる関数

次の公開関数を加えます。形は、既存の `cplat_session_id_equals()` と `cplat_account_id_equals()` にそろえます。

```c
CPLAT_EXPORT int CPLAT_API cplat_file_id_equals(const cplat_file_id *left, const cplat_file_id *right);
```

- `volume` が等しく、`index` の 16 バイトがすべて等しい場合に 1 を返します。
- それ以外の場合と、どちらかが NULL の場合は 0 を返します。
- スレッド セーフです。

### 拡張パスの上限のマクロ

`app/cplat/prod/include/cplat/crt/path.h` に、拡張パスの上限を表す次の 2 つの公開マクロを加えます。

Table: 拡張パスの上限のマクロ

| マクロ | 意味 | Windows の値 | Linux の値 |
| --- | --- | --- | --- |
| `PLATFORM_LONG_PATH_MAX` | 長いパスを受け取る領域の要素数 (終端 NUL を含む) | 32768 (UTF-16 の要素数) | `PATH_MAX` |
| `PLATFORM_LONG_PATH_UTF8_MAX` | 長いパスを UTF-8 で受け取る領域の大きさ [byte] (終端 NUL を含む) | 98304 (`PLATFORM_LONG_PATH_MAX` の 3 倍) | `PATH_MAX` |

- 公開 API はパスを UTF-8 で受け渡すため、利用側が領域の大きさに使うのは `PLATFORM_LONG_PATH_UTF8_MAX` です。既存の `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` の組と同じ使い分けにします。

- `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` の値と意味は変えません。意味は「Windows の従来の短いパスの上限」です。
- 長いパスを受け取る利用側は、新しいマクロの大きさの領域をヒープに確保します。スタックには置きません。
- 領域が足りない場合、パスを返す API は今と同じく `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。
- cplat の内部に 2 か所ある長いパス用の上限の定義 (`win32/file_api.c` と `runtime/process.c` の 32768 要素) は、`PLATFORM_LONG_PATH_MAX` へまとめます。

### 既存の公開 API の契約の変更

Table: 既存の公開 API の契約の変更

| API | 変更する契約 |
| --- | --- |
| crt のパスを受け取る API (`cplat_fopen()`、`cplat_freopen()`、`cplat_remove()`、`cplat_rename()`、`cplat_open()`、`cplat_access()`、`cplat_rmdir()`、`cplat_stat()`、`cplat_mkdir()`、`cplat_makedirs()`、`cplat_file_open()`、ファイルの日時の取得と設定、`cplat_file_get_path_id()`) | Windows でも拡張パスの上限までのパスを扱います。`PLATFORM_PATH_MAX` を超える場合に失敗する記載を削除します |
| `cplat_path_get_full()`、`cplat_path_equal()` | Windows で、入力または結果が `PLATFORM_PATH_MAX` を超える場合に失敗する契約を廃止します。結果が `path_size` に収まらない場合だけ `CPLAT_ERR_BUFFER_TOO_SMALL` を返します |
| `cplat_path_is_same_file()` | 長いパスも照会します。OS が長さで失敗した場合は `CPLAT_ERR_BUFFER_TOO_SMALL` を返し、「存在しない」と区別します。`FileIdInfo` を扱えないファイル システムでも判定します |
| `cplat_file_get_id()`、`cplat_file_get_path_id()` | Windows で `FileIdInfo` の 128 ビットの識別子を返します。`cplat_file_get_path_id()` はディレクトリの識別子も返します |
| `cplat_fopen_temp()` | `path_out` に、接頭辞のない通常の形のパスを返します。返したパスは、`cplat_remove()` などの cplat の API へそのまま渡せます。`DeleteFileW()` で削除するよう求める記載を削除します |
| `cplat_path_get_temp_dir()`、`cplat_fopen_temp()` | Windows で、TMP (定義がなければ TEMP) が長い場合も一時ディレクトリを返します。規則は [一時ディレクトリの取得](#一時ディレクトリの取得) のとおりです |
| `cplat_elevated_process` の報告先の設定 | 報告先のパスの長さの上限 (780 バイト) を廃止します。領域の確保に失敗した場合は `CPLAT_ERR_OUT_OF_MEMORY` を返します |

### 公開 API の変更に伴う同期

- `app/cplat/test/include/mock_cplat.h` と `test/libsrc/mock_cplat/` に、`cplat_file_id_equals()` の mock を加えます。既定の動作は、実際の `libcplat` への委譲です。
- `app/cplat/test/src/libcplatTest/exportTest/exportTest.cc` のエクスポートの表に、`cplat_file_id_equals()` を加えます。
- `app/cplat/docs/api-cheatsheet.md` を、上の変更に合わせて改めます。対象は、`cplat_file_id_equals()` の追加、`PLATFORM_LONG_PATH_MAX` と `PLATFORM_LONG_PATH_UTF8_MAX` の追加、`cplat_fopen_temp()` の削除の制限の記載の削除です。

## 長いパスの扱い

### 共通の変換

Windows で、UTF-8 のパスを Win32 の API へ渡す形へ変える内部の処理を 1 つ設け、cplat のパスを扱う箇所はすべてこの処理を使います。配置は `app/cplat/prod/include_internal/cplat/crt/` の内部ヘッダーと、`prod/libsrc/cplat/crt/` のソースです。

処理の内容は次のとおりです。

1. UTF-8 を、必要な長さを動的に確保して UTF-16 へ変えます。不正な UTF-8 は置換せず、失敗を返します。
2. 入力が拡張パスまたはデバイスのパス (先頭が `\\?\`、`\\.\`、`//?/`、`//./`。区切りはどちらでもよい) の場合は、区切りを `\` へそろえ、絶対パスにせずにそのまま使います。
3. それ以外の場合は、`GetFullPathNameW()` で必要な長さを照会して絶対パスにします。
4. 絶対パスの長さ (終端を含まない文字数) が 248 文字未満の場合は、入力を変えずに渡します。
5. 248 文字以上の場合は、絶対パスに接頭辞を付けます。ドライブのパスは `\\?\C:\...`、共有のパスは `\\?\UNC\server\share\...` にします。

Table: 接頭辞を付ける条件

| 絶対パスの長さ | OS へ渡すパス |
| --- | --- |
| 247 文字以下 | 入力のまま |
| 248 文字以上 | `\\?\` または `\\?\UNC\` を付けた絶対パス |

- しきい値は、ファイルとディレクトリで同じ 248 文字です。操作の種類で分けません。
- 一時ファイルの作成 (`crt/temp_file_windows.c`) も、この処理と同じ規則 (248 文字) にそろえます。
- プロセスが長いパスを使えるか (マニフェストとレジストリの値) によって、経路を変えません。
- 長いパスを拒否する `crt_check_wpath_length()` (`crt/crt.h`) は廃止します。

> [!NOTE]
> 248 文字は、Windows がディレクトリの作成で課す上限 (`MAX_PATH` から 12 を引いた値) です。この値を一律に使うと、ディレクトリの作成の上限を満たしたうえで、長さの境界が 1 つになります。  
> see: <https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation>

### 一時ディレクトリの取得

Windows で一時ディレクトリを得る処理 (`crt/temp_dir_windows.c`) は、OS の関数を呼ぶ前に、OS が使う環境変数の長さを調べます。長いパスを宣言したプロセスでは、OS の関数 (`GetTempPath2W()`、`GetTempPathW()`) が 262 文字以上の結果を返せず、戻らなくなるためです。

1. 環境変数 TMP を調べ、定義がなければ TEMP を調べます。どちらも定義がなければ、OS の関数を呼びます。
2. 値を、共通の変換と同じ方法で完全なパスにします。
3. 末尾の区切りを含めた長さが 261 文字以下なら、OS の関数を呼び、その結果を返します。
4. 262 文字以上なら、OS の関数を呼ばずに、完全なパスに末尾の区切りを付けたものを返します。

Table: 一時ディレクトリの取得の経路

| TMP (または TEMP) の完全なパスの長さ (末尾の区切りを含む) | 経路 |
| --- | --- |
| 261 文字以下、または環境変数の定義なし | OS の関数 |
| 262 文字以上 | 環境変数の値 |

- 返す形は、ほかのパスを返す API と同じです ([返すパスの形](#返すパスの形))。
- SYSTEM として動くプロセスで TMP が長い場合は、`GetTempPath2W()` の返す `C:\Windows\SystemTemp` ではなく TMP を返します。この違いを `cplat_path_get_temp_dir()` と `cplat_fopen_temp()` の説明に記載します。
- 経路の選択は、環境変数の値と OS の関数を mock で差し替えて、長い値で OS の関数を呼ばないことをテストで確かめます。

> [!NOTE]
> Microsoft の文書は、両関数の戻り値の最大を `MAX_PATH + 1` (261) としています。長い TMP で関数が戻らない動作は、文書にありません。  
> see: <https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppath2w>

### 返すパスの形

cplat のパスを返す API は、Windows の長いパスを、短いパスと同じ形で返します。

```text
短いパス: C:/work/a.txt
長いパス: C:/work/<長いディレクトリ>/a.txt
共有    : //server/share/<長いディレクトリ>/a.txt
```

- 接頭辞 (`\\?\`、`\\?\UNC\`) は、OS を呼び出す直前に内部でだけ付けます。OS から受け取ったパスに接頭辞が付いている場合は、返す前に通常の形へ戻します。
- 区切りは、今と同じく `/` へそろえます。
- 入力としては、接頭辞付きの形も受け付けます (共通の変換の手順 2)。
- cplat の内部だけで受け渡すパス (昇格プロセスへ渡す報告先のパス) は、この規則の対象外です。

### 対象の範囲

cplat の製品コード全体を対象にします。固定長の領域 (`PLATFORM_PATH_MAX` 要素または `PLATFORM_PATH_UTF8_MAX` バイト) でパスを受ける箇所は、動的な確保へ改めます。

Table: cplat の製品コードの対象

| 区分 | 対象 |
| --- | --- |
| crt | `stdio.c`、`fcntl.c`、`unistd.c`、`sys_stat.c`、`file.c`、`file_timestamp.c`、`path.c`、`path_identity.c`、`stdio_temp.c`、`temp_file_windows.c`、`temp_dir_windows.c` と、表示用の領域を持つ `stdio_format.c`、`sys_stat_format.c`、`unistd_format.c`、`fcntl_format.c` |
| win32 | `win32/file_api.c` (`GetVolumePathNameU()` の領域、長いパス用の上限の定義) |
| runtime | `runtime/elevated_process.c` (報告先のパスと、自分の実行ファイルのパス)、`runtime/process.c` (長いパス用の上限の定義)、`runtime/module.c` |
| trace | `trace/tracer.c`、`trace/backends/file/trace_file.c`、`trace/backends/eventlog/trace_eventlog.c` |
| console | `console/console.c` |
| コマンド | `prod/src/cmd/compress-cli/`、`prod/src/cmd/eventlog-register/`、`prod/src/cmd/bench-io/` |

- 作業の最初に、`PLATFORM_PATH_MAX`、`PLATFORM_PATH_UTF8_MAX`、`MAX_PATH` の利用箇所を検索し直し、上の表にない箇所も対象に加えます。
- Linux の動作は変えません。Linux のパスの上限は、今と同じく `PATH_MAX` です。
- OS の仕様で長さが `MAX_PATH` に限られる値 (ボリュームの名前、ファイル システムの名前、システム ディレクトリ) を受ける領域は、対象外です。
- 接頭辞を付けても長さの制限を外せない操作が見つかった場合は、その操作を制約として文書に記載します (未確定の事項 U-4)。

### ほかの app の対象

cplat を使うほかの app の固定長のパスの領域も、同じ変更の中で改めます。

Table: ほかの app の対象

| app | 対象 |
| --- | --- |
| `app/porter` | [porter の変更](#porter-の変更) のとおり |
| `app/override-sample` | `prod/libsrc/base/sym_loader_libbase.h`、`prod/libsrc/base/libbase_lifecycle.c`、`prod/src/cmd/override-sample/override-sample.c` |
| `app/process-orchestration-sample` | `prod/src/cmd/orchestrator-parent/main.c` |
| `app/string-catalog-sample` | `prod/src/cmd/string-catalog-filter-sample/string-catalog-filter-sample.c` |

## ファイルの識別子

### 照会の共通化

`cplat_file_get_id()`、`cplat_file_get_path_id()`、`cplat_path_is_same_file()` の 3 つは、次の 2 つの内部の処理を共有します。

- ハンドルから識別子を得る処理
- 2 つの識別子を比べる処理 (`cplat_file_id_equals()` と同じ比較)

パスから照会する 2 つの関数 (`cplat_file_get_path_id()`、`cplat_path_is_same_file()`) は、次の条件でファイルを開きます。

- パスは [共通の変換](#共通の変換) を通します。
- `FILE_FLAG_BACKUP_SEMANTICS` を指定し、ディレクトリも開けるようにします。
- 共有モードはすべて許可し、ほかのプロセスが開いているファイルも照会できるようにします。

### 照会の方法と切り替え

Windows の照会は、次の順で行います。

1. `GetFileInformationByHandleEx(FileIdInfo)` で、128 ビットの識別子を照会します。
2. 手順 1 が `ERROR_NOT_SUPPORTED` または `ERROR_INVALID_PARAMETER` で失敗した場合だけ、`GetFileInformationByHandle()` へ切り替えます。
3. 手順 1 がそれ以外のエラーで失敗した場合は、そのエラーを失敗として返します。
4. 手順 2 の照会も失敗した場合は、そのエラーを失敗として返します。

> [!NOTE]
> 切り替えを 2 つのエラーに限る理由は、ReFS で一時的な失敗が起きたときに 64 ビットの識別子へ落ちないようにするためです。ReFS の 64 ビットの識別子は一意とは限りません。MSVC の標準ライブラリの `std::filesystem::equivalent` と同じ条件です。  
> see: <https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information>

### プラットフォーム差

切り替えて得た識別子は、`FileIdInfo` の識別子より弱い値です。

- FAT 系のファイル システムでは、識別子が時間の経過で変わる場合があります (一部のデフラグ製品、長い名前へのリネーム)。
- その場で 2 つのパスを比べる `cplat_path_is_same_file()` には影響しません。
- 識別子を保持して後で比べる処理 (トレースのファイル出力による、作り直しの検出) は、FAT 系のボリュームで、作り直していないファイルを「作り直された」と判定する場合があります。別のファイルを同じと判定する方向の誤りは起きません。

### 利用側の変更

- `trace/backends/file/trace_file.c` の比較を、`cplat_file_id_equals()` と同じ比較へ改めます。
- cplat のテストのうち、`cplat_file_id` のメンバーを直接に代入または比較している箇所 (`traceFileTest`、`fileTest` など) を改めます。

## 昇格プロセスの報告先のパス

`app/cplat/prod/libsrc/cplat/runtime/elevated_process.c` の報告先のパスを、固定長の静的な領域から、動的に確保する領域へ改めます。

- 受け取ったパスの長さに 1 を足した大きさを確保します。
- 報告先を再び設定した場合は、前の領域を解放して置き換えます。
- 解放は、[内部の後始末の段](#内部の後始末の段) で行います。解放のための公開 API は加えません。
- 確保の失敗は `CPLAT_ERR_OUT_OF_MEMORY` で返します。`elevated_process.h` の戻り値の記載を改めます。
- 同じファイルにある、自分の実行ファイルのパスを受ける固定長の領域も、[対象の範囲](#対象の範囲) のとおり動的な確保へ改めます。

## 内部の後始末の段

`app/cplat/prod/libsrc/cplat/runtime/shutdown.c` に、cplat の内部の資源を、正常な終了とライブラリのアンロードのときに解放する段を設けます。

- 内部の関数 (内部ヘッダーで宣言する) で後始末の処理を登録します。登録は、資源を初めて確保した時点で 1 回だけ行います。
- 正常な終了 (`atexit`) のとき、利用者が `cplat_shutdown_register()` で登録した終了処理の後に、登録の逆順で実行します。共有ライブラリの中の `atexit` の処理はアンロード時にも実行されるため、`dlclose` と `FreeLibrary` でも実行されます。
- シグナルやコンソールを閉じる操作の経路では実行しません。シグナルの経路で利用者の終了処理を実行済みでも、正常な終了の時点でこの段は実行します。
- 登録簿は固定長の配列にし、登録簿自体を動的に確保しません。上限を超える登録は、開発時に検出できるよう失敗として扱います。
- 後始末の処理は、何度呼んでも安全にし、解放した後はポインターを `NULL` に戻します。
- Windows でプロセスが終了するときは、ローダー ロックの中で、ほかのスレッドが終了した後に動きます。後始末では、排他ロックの取得、スレッドの待ち合わせ、DLL のロードとアンロードを伴う処理を行いません。

> [!NOTE]
> cplat 本体は、`shared_lib_lifecycle.h` (`DllMain` と destructor) を使いません。`DllMain` で後始末を行うと、Windows だけ、内部の資源の解放が利用者の終了処理より先になります。

Table: 内部の後始末の段へ移す資源

| 資源 | 現在の扱い | 変更 |
| --- | --- | --- |
| 昇格プロセスの報告先の領域 (`runtime/elevated_process.c`) | 解放しない | この段で解放します |
| 既定の引数パーサー (`argparser/argparser.c`) | `cplat_shutdown_register()` に登録し、正常な終了のときだけ破棄 | この段へ移します |
| プロセスの終了まで保持する内部の資源 (once で作る排他ロックなど。`runtime/shutdown.c`、`trace/tracer.c`、`trace/backends/file/trace_file.c`、`trace/backends/eventlog/trace_eventlog.c`、`memory_lock.c`、`sync_linux.c`、`sync_windows.c`、`crt/temp_dir_windows.c`、`cplat_ipc` の `ipc_transport_unix_windows.c`) | 解放しない | 1 件ずつ調べ、正常な終了のときに解放してよい資源はこの段へ移します。シグナルの経路でも使う資源と、この段そのものが使う資源は残し、理由をコードのコメントに残します |

コンソールとトレースの終了処理は、シグナルの経路でも必要なため、`cplat_shutdown_register()` の登録のまま残します。

### Winsock の後始末

Winsock の後始末は行わず、プロセスの終了時に OS の回収に任せます。

- `cplat_internal_socket_cleanup()` (`net/socket_windows.c`) を削除し、`net/socket_internal.h` の宣言を除きます。この関数を呼ぶ単体テスト (`socketTest.cc`) も改めます。
- `docs/coding-guideline.md` の Winsock の記載を、プロセスの終了時に OS が回収する実態に合わせます。

> [!NOTE]
> `WSAStartup` と `WSACleanup` は補助の DLL のロードとアンロードを伴うため、ローダー ロックの中で呼ぶとデッドロックのおそれがあります。see: https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-wsastartup

### 実態と合わない記載の修正

- `prod/include/cplat/base/shared_lib_lifecycle.h` の、cplat 本体との関係の記載
- `prod/libsrc/cplat/console/README.md` の「ライブラリ アンロード時の自動解放」
- `prod/libsrc/cplat/runtime/README.md` の終了処理の節 (内部の後始末の段を加える)

## porter の変更

### porter-test

`app/porter/prod/src/cmd/porter-test/porter-test.c` の、受信データを保存する一時ファイルの扱いを改めます。

- パスの領域は、`PLATFORM_LONG_PATH_UTF8_MAX` の大きさをヒープに確保します。
- `cplat_fopen_temp()` の詳細エラーを受け取り、保存に失敗した場合は原因を出力します。
- 失敗時の削除を、CRT の `remove()` から `cplat_remove()` へ改めます。

### 結合テストとテストの補助

- `app/porter/test/include/porter_test_helper.h` の、設定ファイルを作る処理 (`GetTempPathA()` と `GetTempFileNameA()`) を、長いパスを扱える方法 (cplat の一時ファイルの API) へ改めます。
- `app/porter/test/src/integration/porterSendRecvTest` に、長い一時ディレクトリ (`TMP`) で porter-test が受信データを保存できることを確かめるテストを加えます。
- porter の変更は、porter の送受信トレースの案件 (`261212-porter-packet-trace`) と、変更するファイルが重ならない時点で行います。

## 既定のマニフェスト

### マニフェストの内容と指定

makefw の既定のマニフェストに、`longPathAware` を加えます。1 つのマニフェストに、UTF-8 と長いパスの 2 つの宣言を書きます。

```xml
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
      <longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>
    </windowsSettings>
  </application>
</assembly>
```

Table: マニフェストの指定の変更

| 項目 | 変更前 | 変更後 |
| --- | --- | --- |
| 指定の値 | `WIN32_MANIFEST = utf8` | `WIN32_MANIFEST = standard` |
| マニフェストのファイル | `framework/makefw/makefiles/utf8_manifest.manifest` | `framework/makefw/makefiles/standard.manifest` |
| 従来の値 `utf8` | 既定のマニフェストを選ぶ | 受け付けません。別名も設けません |
| リポジトリ内の指定 | `app/makepart.mk` の `WIN32_MANIFEST = utf8` | 同じ変更で `WIN32_MANIFEST = standard` へ書き換えます |

- `standard` 以外の値を、利用者が用意したマニフェストのパスとして扱う規則は変えません。
- マニフェストを埋め込む対象は、今と同じく `WIN32_MANIFEST` を指定した実行ファイルです。`app/makepart.mk` の指定により、`app/` 配下のすべての実行ファイル (テストを含む) が対象になります。
- makefw と `app/makepart.mk` (ルートのリポジトリ) の変更は、古い値が残る時間を作らないよう、続けて反映します。

### 動作への影響

- `longPathAware` は、レジストリの `LongPathsEnabled` が 1 の場合だけ効きます。0 の環境では、動作は変わりません。
- cplat のパスを扱う API は、[共通の変換](#共通の変換) が接頭辞を付けるため、レジストリの値によらず同じ動作になります。
- 問題が見つかった場合は、ユーザーに報告します。

### 文書に記載する手順

`framework/makefw/docs/windows-utf8-console.md` に、次の内容を記載します。

- 既定のマニフェストの内容と、指定の値 `standard`
- 独自のマニフェストを使う場合に、`activeCodePage` と `longPathAware` の両方を書くこと
- `mt -outputresource` を単独で使うと、既存のマニフェストが置き換わること。結合する場合は、元のマニフェストと合わせて指定すること
- `mt.exe` を、長いパスにあるファイルに対して使わないこと
- 組み込んだ後のマニフェストを取り出して、両方の要素が残ることを確かめる方法

## パスの長さの上限の検査

`framework/makefw/bin/check_windows_path_budget.py` の見積もりに、Windows だけにある成果物の長さを加えます。

- `obj/` の配下の `*.link.mk` に、Windows での最長の差分 (`.exe` と `.output` の 11 文字) を一律に加えます。
- 成果物の種類ごとの規則の一覧は作りません。DLL などでは実際より長く数えますが、実際より短く数えることはありません。
- `framework/makefw/bin_test/test_windows_long_path.py` に、この加算を確かめるテストを加えます。
- `framework/makefw/docs/path-restrictions.md` の、見積もりの方法の記載を改めます。

## testfw の mock の追加

この案件で変更する関数が呼ぶ Windows と CRT の API のうち、testfw に mock がないものすべてに、mock を加えます。既定の動作は、実際の API への委譲です。

Table: mock を加える API (現時点で分かっているもの)

| ヘッダーの区分 | API |
| --- | --- |
| Win32 | `GetFullPathNameW`、`GetFileInformationByHandle`、`MoveFileExW`、`DeleteFileW`、`GetFileAttributesExW` |
| CRT | `_wremove`、`_wsopen_s`、`_waccess`、`_wstat64`、`_wmkdir`、`_wrmdir` |

- [対象の範囲](#対象の範囲) の各関数を変更するときに、その関数が呼ぶ API を確かめ、mock がないものを上の表に加えます。CRT の関数を Win32 の API の直接の呼び出しへ置き換えた場合は、その API も加えます。
- 加えた mock を使って、変更する各関数の失敗の経路 (変換の失敗、OS の呼び出しの失敗、確保の失敗) を確かめるテストを作ります。
- testfw を変更している間は、テストを実行するほかの案件と並行させません。

## DLL に依存する実行ファイルの起動の制約の調査

### 調査の手順

1. 現在の環境 (c-mod-sub-win、一般ユーザー) で、過去の観測 (起動した子プロセスが `0xC0000106` で終了する) を再び観測します。Windows の版と、`LongPathsEnabled` の値を記録します。
2. 比較の実験を行います。次の条件を組み合わせ、子プロセスの終了コードを比べます。

    Table: 比較の実験の条件

    | 条件 | 値 |
    | --- | --- |
    | 実行ファイルの配置 | `MAX_PATH` 未満のディレクトリ、`MAX_PATH` を超えるディレクトリ |
    | 依存する DLL | cplat の DLL、cplat に依存しない自作の DLL、依存なし |
    | 起動の方法 | 接頭辞なし、`lpApplicationName` に `\\?\` 付きのパス |
    | マニフェスト | `longPathAware` あり、なし |
    | DLL の置き場所 | 実行ファイルと同じディレクトリ、`MAX_PATH` 未満の別のディレクトリ |

3. デバッガーの下で起動し、ローダーの記録から、失敗する操作を読み取ります。デバッガーを使えない場合は、ユーザーに報告します。
4. 手順 1 から 3 で到達点に届かない場合は、検証機で Process Monitor を使い、ファイルの操作の記録を取ります。

### 調査の到達点

次の 3 点を示せた時点で、原因を特定したとします。

- ローダーが、どの対象を、どのパスで開こうとして、どの状態コードで失敗するか (記録で示す)
- 制約が cplat に固有か、DLL への依存の一般の制約か
- cplat の側で回避できるか

Windows の内部の処理の説明までは求めません。

### 調査の結果と対策

調査で、次のことが分かりました (Windows 10 26H2、build 26300、`LongPathsEnabled=1`、一般ユーザー)。

- 失敗する操作: ローダーは DLL の探索とマップに成功した後、DLL に埋め込まれたマニフェスト (`RT_MANIFEST`) のアクティベーション コンテキストを作る段で、`0xC0000106` (`STATUS_NAME_TOO_LONG`) を受けて失敗します (ローダーの記録 `SXS: BasepCreateActCtx() Calling csrss server failed`)。
- 失敗の条件: マニフェストを埋め込んだ DLL の完全なパスが 251 文字以上で、実行ファイルを `lpApplicationName` に接頭辞なしのパスで起動した場合です。実行ファイルのパスの長さと、実行ファイルのマニフェストの有無は、結果を変えません。
- 制約の範囲: cplat に固有ではなく、マニフェストを埋め込んだ DLL に一般の制約です。マニフェストを埋め込まない DLL は、同じ置き場所で起動できます。

対策として、makefw はマニフェストを EXE のリンクだけに埋め込み、DLL のリンク (`LIB_TYPE` が `shared` または `both`) には埋め込みません。`activeCodePage` と `longPathAware` はプロセス全体の設定であり、EXE のマニフェストだけが効きます。

- `framework/makefw/makefiles/_flags.mk` で、`/MANIFEST:EMBED` と `/MANIFESTINPUT` を EXE のリンクだけに付けます。
- `framework/makefw` の単体テストで、DLL のリンクにマニフェストの指定が付かないこと、EXE のリンクには付くことを確かめます。
- Windows で、cplat の DLL にマニフェストが埋め込まれていないことと、DLL の完全なパスが 251 文字以上の配置から接頭辞なしで起動できることを確かめます。
- 制約と回避策 (DLL にマニフェストを埋め込まない、`lpApplicationName` に `\\?\` 付きのパスを渡す、DLL を短いパスに置いて `PATH` か `SetDllDirectory` で解決させる) を `framework/makefw/docs/path-restrictions.md` に記載し、`framework/makefw/docs/windows-utf8-console.md` のマニフェストの説明から参照します。

> [!NOTE]
> 第三者が配布する DLL にマニフェストが埋め込まれている場合、この制約は残ります。その場合の回避策も同じ文書に記載します。

## 成果物

Table: リポジトリごとの成果物

| リポジトリ | 種別 | 成果物 |
| --- | --- | --- |
| `app/cplat` | 公開ヘッダー | `prod/include/cplat/crt/file.h` (`cplat_file_id`、`cplat_file_id_equals()`)、`crt/path.h` (拡張パスの上限のマクロ、契約の記載)、`crt/stdio.h` (`cplat_fopen_temp()` と `cplat_remove()` の記載)、`runtime/elevated_process.h` (戻り値の記載)、契約が変わるそのほかの crt のヘッダー |
| `app/cplat` | 内部ヘッダーとソース | 共通の変換の内部ヘッダーとソース (新規)、識別子の照会の共通の処理、[対象の範囲](#対象の範囲) の各ソース、`crt/crt.h` (`crt_check_wpath_length()` の削除) |
| `app/cplat` | テストと mock | `test/include/mock_cplat.h`、`test/libsrc/mock_cplat/` (`cplat_file_id_equals()`)、`exportTest.cc`、共通の変換の単体テスト (新規)、変更する関数の単体テスト (長いパス、境界、失敗の経路)、`stdioTempLongPathTest` (削除を `cplat_remove()` へ)、新しいソースを引き込むテストの `makepart.mk` |
| `app/cplat` | 文書 | `docs/api-cheatsheet.md`、`docs/functional-spec/crt.md`、`docs/functional-spec/trace.md`、`docs/prerequisites.md`、`docs/coding-guideline.md`、`docs/proposals/file-copy-design.md` |
| `app/porter` | 製品コード | `prod/src/cmd/porter-test/porter-test.c` |
| `app/porter` | テスト | `test/include/porter_test_helper.h`、`test/src/integration/porterSendRecvTest` |
| `framework/makefw` | 製品 | `makefiles/standard.manifest` (`utf8_manifest.manifest` から改名し、`longPathAware` を追加)、`makefiles/_flags.mk` (DLL へのマニフェストの埋め込みの停止を含む)、`bin/check_windows_path_budget.py` |
| `framework/makefw` | テスト | `bin_test/test_windows_long_path.py`、`bin_test/test_build_signature.py` (マニフェストのファイル名) |
| `framework/makefw` | 文書 | `docs/windows-utf8-console.md`、`docs/path-restrictions.md`、`docs/build-configurations.md` (マニフェストのファイル名) |
| `framework/testfw` | mock | `include/mock_windows.h` などの mock のヘッダーと、対応する `libsrc/` の実装 ([testfw の mock の追加](#testfw-の-mock-の追加) の API) |
| `framework/testfw` | 文書 | mock の一覧を持つ文書がある場合は、その一覧 |
| ルート | 設定 | `app/makepart.mk` (`WIN32_MANIFEST = standard`) |
| ルート | `app/override-sample` | [ほかの app の対象](#ほかの-app-の対象) のソースと、関係するテスト |
| ルート | `app/process-orchestration-sample` | 同上 |
| ルート | `app/string-catalog-sample` | 同上 |

## 作業の段階と順序

Table: 作業の段階

| 段階 | 内容 | リポジトリ | 前提 |
| --- | --- | --- | --- |
| 0 | [実装の最初に実機で確かめる事項](#実装の最初に実機で確かめる事項) の確認 | なし (c-mod-sub-win での確認) | なし |
| 1 | パスの長さの上限の検査、既定のマニフェスト、`app/makepart.mk` の書き換え | `framework/makefw`、ルート | なし |
| 2 | testfw の mock の追加 | `framework/testfw` | 段階 0 |
| 3 | 拡張パスの上限のマクロ、共通の変換、crt の全体の対応、返すパスの形の変更 | `app/cplat` | 段階 0、段階 2 |
| 4 | ファイルの識別子 (構造体、比較の関数、照会の共通化と切り替え、トレースのファイル出力) | `app/cplat` | 段階 3 |
| 5 | 昇格プロセスの報告先のパス、[内部の後始末の段](#内部の後始末の段) と資源の移行、Winsock の後始末の削除 | `app/cplat` | 段階 3 |
| 6 | crt の外の cplat の製品コード (win32、runtime、trace、console、コマンド) | `app/cplat` | 段階 3 |
| 7 | ほかの app (`app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample`) | ルート | 段階 3、段階 6 |
| 8 | porter-test、テストの補助、結合テスト | `app/porter` | 段階 3。porter の送受信トレースの案件と、変更するファイルが重ならない時点 |
| 9 | DLL に依存する実行ファイルの起動の制約の調査、makefw の DLL へのマニフェストの埋め込みの停止、文書化 | `framework/makefw`、ルート | 段階 1 |
| 10 | Windows の一般ユーザーの環境での確認と CI | 全体 | 段階 1 から 8 |
| 11 | 検証機での確認 | 全体 | 段階 10、検証機の条件の確認 |

- 段階 1 は、cplat の段階と並行できます。
- 段階 2 の間は、テストを実行するほかの案件と並行させません。段階 3 以降で mock の追加が要ると分かった場合も、同じ扱いにします。
- 段階 3 から 6 は、同じ cplat を変更するため直列にします。
- 段階 9 の比較の実験と、デバッガーによる記録は、段階 1 の後から始められます。Process Monitor が要る場合は、段階 11 に含めます。
- 各段階の終わりに、変更を含む最も狭いディレクトリで、Linux の `make` と `make test` を実行します。

## 実装の最初に実機で確かめる事項

次の事項は、Windows の実機で確かめていません。段階 0 で c-mod-sub-win (一般ユーザー) により確かめ、結果によって実装の方法を決めます。

Table: 実機で確かめる事項

| 番号 | 確かめる事項 | 結果による扱い |
| --- | --- | --- |
| V-1 | CRT のワイド文字の関数 (`_wfsopen`、`_wsopen_s`、`_waccess`、`_wstat64`、`_wmkdir`、`_wrmdir`、`_wremove`) が、`\\?\` 付きのパスを受け付けるか | 受け付けない関数は、Win32 の API の直接の呼び出しへ置き換え、その API の mock を加えます |
| V-2 | `GetFullPathNameW()` が、長いパスを宣言していないプロセスで 260 文字以上の結果を返すか。末尾のドットと空白、`..`、`/` をどう扱うか。`//?/` で始まる入力をどう扱うか | 共通の変換の手順 2 と手順 3 の細部を決めます。長い結果を返さない場合は、ユーザーに報告します |
| V-3 | `FileIdInfo` を扱えないファイル システムが返すエラーの値 | c-mod-sub-win に FAT 系のボリュームがある場合に確かめます。ない場合は、検証機での確認に含めます。2 つのエラー以外の値だった場合は、ユーザーに報告します |
| V-4 | 絶対パスが 248 文字から 259 文字のディレクトリの作成が、接頭辞なしで失敗し、接頭辞付きで成功するか | しきい値 248 文字の根拠として記録します。動作が異なる場合は、ユーザーに報告します |
| V-5 | 接頭辞を付けても長さの制限を外せない操作があるか (子プロセスの作業ディレクトリの指定など) | 未確定の事項 U-4 を確定します |
| V-6 | `ShellExecuteExW` で渡せる引数全体の長さの上限 | 昇格プロセスの報告先のパスの長さの実際の上限として、文書に記載します |

## 検証

### 検証の環境と内容

Table: 検証の環境と内容

| 環境 | 権限 | 検証の内容 |
| --- | --- | --- |
| Linux (WSL) | 一般ユーザー | 変更を含む最も狭いディレクトリでの `make` と `make test`。`cplat_file_id` の変更の後も、同一性、リネームでの不変、作り直しの検出が保たれること。変更した API の既存の動作とエラーの伝達が変わらないこと。porter-test が長い `TMPDIR` で保存でき、失敗時に原因を出力すること。makefw の `bin_test` のテスト (`test_windows_long_path`、`test_build_signature`) と、`check_windows_path_budget.py` の実行。内容がある `.warn` の確認。Markdown の `text_style_jp.py` |
| Windows (c-mod-sub-win) | 一般ユーザー | 同じディレクトリでの `make` と `make test`。次の表の実機の確認。BL-024 の調査の手順 1 から 3 |
| CI | なし | Linux と Windows のジョブの成功。警告のまとめと、警告のアーティファクトの確認。ランナーの `LongPathsEnabled` の値の記録 |
| 検証機 (test-bed マシン) | 管理者 | 次の「検証機での確認」の表 |

Table: Windows の一般ユーザーの環境での実機の確認

| 対象 | 確かめる内容 |
| --- | --- |
| 共通の変換 | 絶対パスが 247、248、249 文字と、259、260、261 文字の境界。相対パス。非 ASCII のパス。接頭辞付きの入力 (`\\?\`、`//?/`)。共有の形のパスから `\\?\UNC\` への変換 (文字列の変換として) |
| 長いパスの操作 | 長いパスでの、作成、開く、読み書き、改名、削除、属性の照会、ディレクトリの作成と削除、中間のディレクトリを含む作成、日時の取得と設定 |
| 一時ファイル | 長い一時ディレクトリで、`cplat_fopen_temp()` が返したパスが通常の形であること。そのパスを `cplat_remove()`、`cplat_fopen()`、`cplat_rename()` へ渡せること。TMP が 261 文字以上でも、`cplat_path_get_temp_dir()` と `cplat_fopen_temp()` が戻り、TMP の下に一時ファイルを作れること |
| 同一ファイルの判定 | カレント ディレクトリと相対パスを合わせた長さが 260 文字を超える場合に、同一、別の実体、不存在を判定すること。`compress-cli` が同じ入出力を拒否すること |
| ファイルの識別子 | NTFS での同一性、リネーム、置換。ディレクトリの識別子。`cplat_file_get_id()` と `cplat_file_get_path_id()` の値の一致。上位の 8 バイトだけが異なる識別子の比較と、切り替えの経路 (mock) |
| 昇格プロセスの報告先 | UTF-8 で 779、780、781 バイトの報告先 (非 ASCII を含む)。再設定。確保の失敗 (mock)。昇格せずに呼べる、抽出と書き込みの経路 |
| 内部の後始末の段 | 登録した順の逆順で実行すること。正常な終了で実行し、シグナルの経路では実行しないこと。シグナルの経路の後の正常な終了でも実行すること。登録簿の上限。後始末を 2 回呼んでも安全なこと。移した資源 (報告先の領域、既定の引数パーサーなど) が解放されること |
| cplat の製品コードの全体 | 長いディレクトリに置いた実行ファイルからの、トレースの既定の出力先の組み立て。長い出力先へのトレースのファイル出力 |
| porter | 長い `TMP` での porter-test の受信と保存、保存先の表示、失敗後の削除。`porterSendRecvTest` の成功 |
| マニフェスト | 実行ファイルから取り出した XML に、`activeCodePage` と `longPathAware` の両方が残ること。`WIN32_MANIFEST = utf8` の指定がビルドで失敗すること |
| パスの長さの上限の検査 | Windows のビルドの後に、`obj/` の配下の最長の相対パスを測り、検査の見積もり以下であること |

Table: 検証機での確認

| 対象 | 確かめる内容 |
| --- | --- |
| FAT 系のボリューム | `FileIdInfo` の照会が返すエラーの値。切り替えの経路で、3 つの関数が識別子を返し、同一と別の実体を判定すること |
| ReFS のボリューム | 128 ビットの識別子を取得できること。同一と別の実体を判定すること。ボリュームを作れない場合は、ユーザーに報告します |
| `LongPathsEnabled` | 値が 0 の場合と 1 の場合のそれぞれで、長いパスの単体テストと、BL-024 の比較の実験を行うこと。cplat の API の結果が、値によらず同じであること |
| 共有 (UNC) | 検証機のフォルダーを共有にし、`\\<機械名>\<共有名>\...` の長いパスで、作成、照会、改名、削除を行えること |
| 昇格 | 実際に管理者へ昇格し、長い報告先のパスで、結果を返す往復が成功すること |
| Process Monitor | BL-024 の調査が、一般ユーザーの手段で到達点に届かなかった場合に、ファイルの操作の記録を取ること |

- 検証機は、利用できる test-bed マシンとし、その中の確認の作業はエージェントが行います。
- test-bed マシンが次の条件を満たすかを、c-mod-sub-win に確認します。満たさない条件がある場合は、その条件で確かめる項目と代わりの手段をユーザーに確認します。
    - 管理者権限を使えること
    - FAT 系のボリュームと ReFS のボリュームを用意できること (ReFS は Windows のエディションで作成が制限されます)
    - フォルダーを共有にし、UNC のパスで開けること
    - `LongPathsEnabled` の値を 0 と 1 に切り替えられること
    - Process Monitor を使えること
- 検証機への依頼は、上の表の内容を 1 回にまとめます。
- 共有の場所や機械の名前は、文書とコードに残しません。

## 受入条件

- 対象の 8 件の残課題のそれぞれについて、この文書の対策が反映されていること。
- [公開 API の変更](#公開-api-の変更) のとおりに、公開ヘッダー、mock、エクスポートのテスト、`api-cheatsheet.md` が一致していること。
- cplat の製品コードと、対象のほかの app に、パスを `PLATFORM_PATH_MAX` または `PLATFORM_PATH_UTF8_MAX` の固定長の領域で受ける箇所が残っていないこと。残す箇所がある場合は、理由が文書に記載されていること。
- `crt_check_wpath_length()` が残っていないこと。
- [検証の環境と内容](#検証の環境と内容) の、Linux、Windows の一般ユーザーの環境、CI の検証が成功していること。
- 検証機での確認が成功していること。
- BL-024 の調査が [調査の到達点](#調査の到達点) に届き、[調査の結果と対策](#調査の結果と対策) の対策と文書の記載が済んでいること。
- [知見の反映の計画](#知見の反映の計画) の文書とコメントが、変更と同じ変更の中で改められていること。
- 対象の Markdown に、`text_style_jp.py` の指摘が残っていないこと。

完了の扱いは、次のとおりです。

- この案件は、検証機での確認が成功するまで完了にしません。
- Windows の一般ユーザーの環境での確認と、CI が成功した時点で、この案件に依存する案件を始められます。
- 検証機での確認で不具合が見つかった場合は、この案件として修正します。その時点で同じリポジトリを変更している後続の案件がある場合は、順序を調整します。

## 知見の反映の計画

### 正本の文書

Table: 正本の文書への反映

| 文書 | 反映する内容 |
| --- | --- |
| `app/cplat/docs/functional-spec/crt.md` | 「前提と制約」のパスの長さの上限 (Windows でも拡張パスの上限まで扱えること)。返すパスの形。ファイルの識別子の「プラットフォーム差」(FAT 系で識別子が変わり得ること)。デバイスの名前空間のパスに関する制約の見直し |
| `app/cplat/docs/functional-spec/trace.md` | FAT 系のボリュームで、作り直しの検出が誤って働く場合があること |
| `app/cplat/docs/api-cheatsheet.md` | `cplat_file_id_equals()`、拡張パスの上限のマクロ、長いパスを受け取る領域の用意の方法、`cplat_fopen_temp()` の削除の記載 |
| `app/cplat/docs/coding-guideline.md` | パスを受け取る領域の規則 (短いパスで足りる場合と、長いパスを扱う場合のマクロの使い分け。長いパスの領域はヒープに確保すること)。Windows のパスを OS へ渡す場合に、共通の変換を使うこと |
| `app/cplat/docs/prerequisites.md` | `longPathAware` と `LongPathsEnabled` の関係。接頭辞を付けても長さの制限を外せない操作 (見つかった場合) |
| `app/cplat/docs/proposals/file-copy-design.md` | `cplat_file_id` の説明 (`volume` と `index` の形) |
| `framework/makefw/docs/windows-utf8-console.md` | [文書に記載する手順](#文書に記載する手順) の内容。マニフェストを EXE だけに埋め込むことと、その理由 (`path-restrictions.md` を参照) |
| `framework/makefw/docs/path-restrictions.md` | Windows だけにある成果物の数え方。マニフェストを埋め込んだ DLL の起動の制約と回避策 |
| `framework/makefw/docs/build-configurations.md` | マニフェストのファイル名 |

- 機能仕様には、関数名、型名、実装の方式を記載しません。利用側から見た振る舞いと制約だけを記載します。

### コードのコメント

Table: コードのコメントへの反映

| 箇所 | 反映する内容 |
| --- | --- |
| 共通の変換の内部ヘッダー | 変換の規則 (受け付ける入力の形、しきい値、接頭辞の種類) と、しきい値の根拠の URL (`see:` の形式) |
| 識別子の照会の共通の処理 | 切り替える条件と、その理由。根拠の URL (`see:` の形式) |
| `prod/include/cplat/crt/file.h` | `cplat_file_id` のメンバーへ格納する値。値を保存や通信に使わないこと。FAT 系での制約 |
| `prod/include/cplat/crt/path.h` | 2 種類のマクロの意味と使い分け。返すパスの形 |
| `prod/include/cplat/crt/stdio.h` | `cplat_fopen_temp()` が返すパスの形と、削除の方法 |
| `framework/makefw/makefiles/_flags.mk` | `WIN32_MANIFEST` の値 `standard` と、マニフェストが宣言する内容 |
| `framework/makefw/bin/check_windows_path_budget.py` | 一律に加える文字数と、その内訳 |

- 公開ヘッダーの Doxygen のコメントは、宣言の側に契約を記載します。
- 変更の経緯や、採らなかった案は、コメントと正本の文書に記載しません。
