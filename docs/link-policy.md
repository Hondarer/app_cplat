# リンク方式の規約

## 概要

`cplat` は動的ライブラリだけを生成します。

Table: プラットフォームごとの cplat 動的ライブラリ成果物

| プラットフォーム | 成果物 |
|---|---|
| Linux | `libcplat.so` |
| Windows | `libcplat.dll` / `libcplat.lib` (import library) |

静的ライブラリ `libcplat_static.a` / `libcplat_static.lib` は生成しません。

`cplat` はプロセス グローバルな状態を持つため、すべての利用者を同じ動的ライブラリへ接続します。

## 利用側の記述

利用側は `makepart.mk` で次のように指定します。

```make
LIBS += cplat
```

Windows の利用側で `CPLAT_STATIC` を定義しないでください。

`CPLAT_STATIC` は、製品ソースやモックの関数をテスト実行ファイルへ直接定義する場合に `dllimport` を抑止する目的でのみ使用します。

`libcplat` は、両 OS で cJSON と zlib を動的に利用します。  
ワークスペースの `app/cjson` と `app/zlib` で生成したライブラリを使用します。

実行時は `libcplat`、`libcjson_app`、`libzlib_app` に加え、Linux では `libcrypto_app.so.3` も解決できるようにします。

Linux の暗号処理と乱数生成は、ワークスペースの `app/openssl` で生成した共有ライブラリ `libcrypto_app.so.3` を使います。  
リンク指定は `LIBS += crypto_app` とし、配布時は `libcplat.so` と同じディレクトリへ同梱します。  
OpenSSL の `shlib_variant` に `_app` を指定し、共有ライブラリ名とシンボル バージョン (`OPENSSL_APP_*`) を OS の OpenSSL と区別します。  
Windows の暗号処理と乱数生成は CNG を使い、OpenSSL をリンクしません。  
ただし、ビルド順序をそろえるため、両 OS で `app/openssl` に依存します (`appdeps.mk`)。  
OpenSSL の配布条件は `app/openssl/README.md` を参照してください。

Linux のサービス機能 (`service` カテゴリ) は、OS 標準の `libsystemd` (`LIBS += systemd`、`DT_NEEDED: libsystemd.so.0`) を `libcplat.so` へ直接リンクします。  
ビルド時には `systemd-devel` (RHEL / Oracle Linux 系) または `libsystemd-dev` (Debian / Ubuntu 系) の開発パッケージが必要です。  
`libsystemd.so.0` は各 Linux マシンの OS 標準ライブラリとして実行時に解決するため、`prod/cbin` への同梱対象には含めません。  
また、`libcplat.so` は `-fvisibility=hidden` と `exports.map` で公開シンボルを制限するため、`sd_*` シンボルは一切エクスポートしません。

Windows の OS のライブラリは、`libcplat` のソースの `#pragma comment(lib, ...)` で指定します。  
利用側の `makepart.mk` や IDE の設定で追加する必要はありません。  
アカウント機能と起動ユーザーの指定で使う `Userenv.lib` (プロファイルと環境変数) と `Secur32.lib` (LSA によるログオン) に加え、セッション機能で使う `Wtsapi32.lib` (セッションの列挙とユーザーのトークンの取得) も、この方式で指定します。

単調時刻の取得で使う `QueryUnbiasedInterruptTimePrecise` は、`mincore.lib` でリンクします。  
この関数は `kernel32.lib` にないためです。リンクすると、呼び出しごとに DLL を読み込み、関数を検索する必要がなくなります。  
根拠は [QueryUnbiasedInterruptTimePrecise](https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttimeprecise) です。

> [!IMPORTANT]
> `mincore.lib` は、`CreateFileW` など `kernel32.lib` と同じ名前の関数も多く持ち、参照先の DLL (`api-ms-win-core-*.dll`) が異なります。  
> リンカーは指定の順にライブラリを探すため、`mincore.lib` を先に探すと、無関係な関数の参照先まで変わります。  
> `mincore.lib` を指定するソースでは、その直前に `kernel32.lib` を指定してください。  
> OS のライブラリの指定を変えた場合は、[確認方法](#確認方法) の手順で、参照する DLL を確かめてください。

## 実行ファイルへの同梱

単体配布する CLI や OS のサービスとして起動する実行ファイルには、`libcplat`、`libcjson_app`、`libzlib_app` を同じディレクトリへ同梱します。

Linux では、OpenSSL の `libcrypto_app.so.3` も同梱します。

このリポジトリでは、対象 app の製品ビルドが次の成果物を `prod/cbin` へコピーします。

Table: 実行ファイル同梱対象の共有ライブラリ一覧

| プラットフォーム | 同梱するファイル |
|---|---|
| Linux | `libcplat.so` / `libcjson_app.so` / `libzlib_app.so` / `libcrypto_app.so.3` |
| Windows | `libcplat.dll` / `libcjson_app.dll` / `libzlib_app.dll` |

プロセス間通信を使用する `process-orchestration-sample` と `service-sample` は、`libcplat_ipc.so` または `libcplat_ipc.dll` も同梱します。  
app の `prod/makelocal.mk` で、`runtime-bundle.mk` を取り込む前に `CPLAT_RUNTIME_BUNDLE_IPC := 1` を設定します。

Linux の対象実行ファイルと `libcplat.so` は、`$ORIGIN` の実行時探索パス (RPATH または RUNPATH) で同じディレクトリを探索します。

Windows は実行ファイルと同じディレクトリの DLL を標準の探索順序で解決します。

この配置により、systemd や Windows SCM から起動する `service-sample` も、開発者の `LD_LIBRARY_PATH` や `PATH` に依存しません。

`libzlib_app` の配布条件は `app/zlib/README.md` を参照してください。

`libcjson_app` を配布物に含める場合は、`app/cjson/README.md` に記載された MIT License の条件に従います。

## 内部 API はエクスポートしない

`libcplat` がエクスポートするのは、`prod/include/` の公開 API だけです。

Linux では `-fvisibility=hidden` でビルドし、`CPLAT_EXPORT` を付けた関数と変数だけが visibility default になります。`prod/libsrc/cplat/exports.map` の `global: cplat_*` は、コンパイル時に hidden となった記号を再公開しません。`exports.map` は、`makepart.mk` の `LINK_VERSION_SCRIPT` で指定します。Windows も同様に、`CPLAT_EXPORT` を付けた記号だけが `libcplat.lib` に現れます。

したがって `prod/include_internal/` で宣言する内部 API (`cplat_internal_result_from_errno`、`cplat_internal_error_report_errno` など) は、ライブラリの利用者からリンクできません。

テストが内部 API に依存する場合は、定義元の `.c` を `makepart.mk` の `ADD_SRCS` へ追加します。テスト対象のソースが間接的に呼び出す場合も同様です。

```make
# テスト対象が依存するソース ファイル
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c
```

`ADD_SRCS` へ追加したソースは、ビルド ディレクトリへシンボリック リンク (Windows ではコピー) として取り込まれます。ビルドがテスト ディレクトリに `.gitignore` を作るため、取り込まれたソースも `.gitignore` も `git status` に出ません。この `.gitignore` は Git に登録しません。

エクスポートの有無は `nm` で確認できます。大文字の `T` が公開 API、小文字の `t` が内部 API です。

```bash
nm prod/lib/libcplat.so | grep ' [Tt] cplat_'
```

## 確認方法

Linux では `readelf` と `ldd` を使い、動的リンクと実行時の解決先を確認できます。

```bash
readelf -d <利用側>/prod/cbin/<実行ファイル> | grep -E 'NEEDED|RPATH|RUNPATH'
env -u LD_LIBRARY_PATH ldd <利用側>/prod/cbin/<実行ファイル> | grep -E 'cplat|cjson|zlib|crypto'
```

`libcplat.so`、`libcjson_app.so`、`libzlib_app.so`、`libcrypto_app.so.3` の解決先が、実行ファイルと同じ `prod/cbin` になることを確認します。

OpenSSL の共有ライブラリへの依存と、OpenSSL の関数をエクスポートしていないことは、次のコマンドで確認できます。  
1 行目は `libcrypto_app.so.3`、2 行目は 0、3 行目は `OPENSSL_APP_` 付きの参照を表示します。

```bash
readelf -d prod/lib/libcplat.so | grep -E 'NEEDED.*(libcrypto|libssl)'
nm -D --defined-only prod/lib/libcplat.so | grep -cE ' (EVP|RAND|OPENSSL|CRYPTO)_'
nm -D -u prod/lib/libcplat.so | grep 'OPENSSL_APP_'
```

Linux で `libsystemd.so.0` への依存と `sd_*` シンボル非エクスポートは、次のコマンドで確認できます。

```bash
readelf -d prod/lib/libcplat.so | grep -E 'NEEDED.*libsystemd'
nm -D --defined-only prod/lib/libcplat.so | grep -c ' sd_'
```

Windows では `dumpbin /dependents` を使い、実行ファイルが `libcplat.dll` を参照することを確認します。

`mincore.lib` によって参照する DLL が増えるのは、`api-ms-win-core-realtime-l1-1-1.dll` だけです。  
次のコマンドで `libcplat.dll` が参照する DLL を表示し、ほかの `api-ms-win-core-*.dll` と `SspiCli.dll` が現れないことを確認します。

```bat
dumpbin /dependents prod\lib\libcplat.dll
```

参照する関数まで確かめる場合は、変更の前と後の `dumpbin /imports` の結果を比べます。

## 関連ドキュメント

- [cplat API チート シート](api-cheatsheet.md)
- [コーディング規範 (特化事項)](coding-guideline.md)
- [プラットフォーム抽象化ガイドライン](platform-abstraction-guideline.md)
- [makepart.mk の記述](../../../framework/makefw/docs/makeparts.md)
