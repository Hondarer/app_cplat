<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-14 11:44:57 JST
最終更新エージェント: claude code (session_01KJc53T1R1GDcwNHSVt5a4a)
稼働 OS: Linux (WSL)
上流文書: `261213-windows-long-path-cplat-overview.md` (全体管理文書)、`261213-windows-long-path-cplat-discussion.md` (検討用 Markdown)。いずれも削除されている場合があります。
下流文書: `261213-windows-long-path-cplat-design.md` (最終仕様、未作成)。削除されている場合があります。この文書は正式な ADR ではありません。正式な ADR への転記はユーザーが必要時に行います。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認します。存在しない場合は、この文書を単体の記録として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261213 Windows の長いパス 簡易 ADR

## 決定事項一覧

Table: Windows の長いパスの決定

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-ファイル識別子の構造体と比較の関数) | ファイル識別子の構造体と比較の関数 | 2026-12-13 | [Q-001](261213-windows-long-path-cplat-discussion.md#q-001-ファイル識別子の構造体の大きさの変更)、[Q-002](261213-windows-long-path-cplat-discussion.md#q-002-ファイル識別子の表現)、[Q-005](261213-windows-long-path-cplat-discussion.md#q-005-再コンパイルせずに使う利用者の想定) |
| [LADR-002](#ladr-002-ファイル識別子の照会の共通化と切り替え) | ファイル識別子の照会の共通化と切り替え | 2026-12-13 | [Q-003](261213-windows-long-path-cplat-discussion.md#q-003-ディレクトリの識別子の取得)、[Q-004](261213-windows-long-path-cplat-discussion.md#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件)、[Q-021](261213-windows-long-path-cplat-discussion.md#q-021-切り替えて得た識別子であることの通知)、[Q-022](261213-windows-long-path-cplat-discussion.md#q-022-fat-系と-refs-の実ボリュームでの確認) |
| [LADR-003](#ladr-003-長いパスに対応させる範囲) | 長いパスに対応させる範囲 | 2026-12-13 | [Q-006](261213-windows-long-path-cplat-discussion.md#q-006-長いパスに対応させる-api-の範囲)、[Q-008](261213-windows-long-path-cplat-discussion.md#q-008-拡張パスの形の入力の受け付け)、[Q-009](261213-windows-long-path-cplat-discussion.md#q-009-同一ファイルの判定の失敗の分類)、[Q-007](261213-windows-long-path-cplat-discussion.md#q-007-短いパスの扱い)、[Q-023](261213-windows-long-path-cplat-discussion.md#q-023-crt-以外にある固定長のパスの扱い)、[Q-024](261213-windows-long-path-cplat-discussion.md#q-024-長いパスを受け取る領域の大きさの契約)、[Q-025](261213-windows-long-path-cplat-discussion.md#q-025-cplat-が返す長いパスの形)、[Q-026](261213-windows-long-path-cplat-discussion.md#q-026-拡張パスの接頭辞を付ける条件)、[Q-036](261213-windows-long-path-cplat-discussion.md#q-036-拡張パスの上限のマクロの名前)、[Q-037](261213-windows-long-path-cplat-discussion.md#q-037-utf-8-のバイト数のマクロの追加) |
| [LADR-004](#ladr-004-昇格プロセスの報告先のパス) | 昇格プロセスの報告先のパス | 2026-12-13 | [Q-010](261213-windows-long-path-cplat-discussion.md#q-010-昇格プロセスの報告先のパスの保持) |
| [LADR-005](#ladr-005-porter-test-と-porter-の結合テスト) | porter-test と porter の結合テスト | 2026-12-13 | [Q-011](261213-windows-long-path-cplat-discussion.md#q-011-porter-test-の一時ファイルのパスの扱い)、[Q-012](261213-windows-long-path-cplat-discussion.md#q-012-長い一時ディレクトリでの-porter-の結合テスト) |
| [LADR-006](#ladr-006-dll-に依存する実行ファイルの起動の制約) | DLL に依存する実行ファイルの起動の制約 | 2026-12-13 | [Q-013](261213-windows-long-path-cplat-discussion.md#q-013-dll-に依存する実行ファイルの配置の制約の扱い)、[Q-014](261213-windows-long-path-cplat-discussion.md#q-014-cplat-に依存しない-dll-との比較)、[Q-027](261213-windows-long-path-cplat-discussion.md#q-027-ローダーの原因を特定する手段)、[Q-028](261213-windows-long-path-cplat-discussion.md#q-028-ローダーの原因の特定の到達点) |
| [LADR-007](#ladr-007-longpathaware-の既定での導入) | longPathAware の既定での導入 | 2026-12-13 | [Q-015](261213-windows-long-path-cplat-discussion.md#q-015-マニフェストの手順の範囲)、[Q-029](261213-windows-long-path-cplat-discussion.md#q-029-longpathaware-を既定にする方法)、[Q-034](261213-windows-long-path-cplat-discussion.md#q-034-マニフェストの既定の指定の名前)、[Q-035](261213-windows-long-path-cplat-discussion.md#q-035-従来の指定の値-utf8-の扱い) |
| [LADR-008](#ladr-008-windows-だけの成果物の長さの数え方) | Windows だけの成果物の長さの数え方 | 2026-12-13 | [Q-016](261213-windows-long-path-cplat-discussion.md#q-016-windows-だけの成果物の長さの数え方) |
| [LADR-009](#ladr-009-testfw-の-windows-api-の-mock) | testfw の Windows API の mock | 2026-12-13 | [Q-017](261213-windows-long-path-cplat-discussion.md#q-017-testfw-の-windows-api-の-mock-の追加)、[Q-031](261213-windows-long-path-cplat-discussion.md#q-031-testfw-に-mock-を加える-api-の範囲) |
| [LADR-010](#ladr-010-実機での確認) | 実機での確認 | 2026-12-13 | [Q-018](261213-windows-long-path-cplat-discussion.md#q-018-実際の昇格を含む往復の確認)、[Q-019](261213-windows-long-path-cplat-discussion.md#q-019-unc-のパスの確認)、[Q-030](261213-windows-long-path-cplat-discussion.md#q-030-longpathsenabled-の両方の値での確認)、[Q-032](261213-windows-long-path-cplat-discussion.md#q-032-unc-の共有を用意する方法)、[Q-038](261213-windows-long-path-cplat-discussion.md#q-038-検証機の-vm-の用意) |
| [LADR-011](#ladr-011-検証機を待つ間の後続の案件) | 検証機を待つ間の後続の案件 | 2026-12-13 | [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い) |
| [LADR-012](#ladr-012-内部の後始末の段) | 内部の後始末の段 | 2026-12-13 | [Q-040](261213-windows-long-path-cplat-discussion.md#q-040-内部の後始末を行う仕組み) |
| [LADR-013](#ladr-013-winsock-の後始末) | Winsock の後始末 | 2026-12-13 | [Q-041](261213-windows-long-path-cplat-discussion.md#q-041-winsock-の後始末の扱い) |
| [LADR-014](#ladr-014-マニフェストを埋め込んだ-dll-の起動の制約) | マニフェストを埋め込んだ DLL の起動の制約 | 2026-12-13 | [Q-042](261213-windows-long-path-cplat-discussion.md#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策)、[Q-043](261213-windows-long-path-cplat-discussion.md#q-043-マニフェストを埋め込んだ-dll-の制約の記載先) |
| [LADR-015](#ladr-015-長い-tmp-での一時ディレクトリの取得) | 長い TMP での一時ディレクトリの取得 | 2026-12-14 | [Q-044](261213-windows-long-path-cplat-discussion.md#q-044-長い-tmp-で一時ディレクトリの取得が戻らない問題への対策) |

## LADR-001 ファイル識別子の構造体と比較の関数

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

ReFS の 128 ビットのファイル識別子を扱えるよう、公開構造体 `cplat_file_id` の変え方を決める必要がありました (F07 BL-021)。

### 得られた事実

- `cplat_file_id` は 16 バイトで、Windows は `GetFileInformationByHandle()` の 64 ビットの識別子を入れています (`prod/include/cplat/crt/file.h:80-85`、`crt/file.c:509`、`:564`)。
- 利用は cplat の内部 (`trace_file.c:874-886`) と cplat のテストだけです。
- cplat の同種の比較の関数は `cplat_session_id_equals()` と `cplat_account_id_equals()` で、等しければ 1、それ以外と NULL の場合は 0 を返します。

### 決定

`cplat_file_id` の識別子を 16 バイトの配列 (`uint8_t index[16]`) に変え、比較の公開関数を加えます。64 ビットの値 (切り替えた場合の Windows の値と Linux の `st_ino`) は先頭の 8 バイトへ入れ、残りを 0 にします。関数の名前と戻り値は既存の `*_equals()` の形にそろえ、最終仕様で確定します。リポジトリの外で再コンパイルせずに使う利用者は想定せず、リポジトリ内の同時の再ビルドを前提にします。`mock_cplat.h` と mock の実装、`exportTest.cc`、`api-cheatsheet.md` を同じ変更で改めます。

### 経緯

- [Q-001](261213-windows-long-path-cplat-discussion.md#q-001-ファイル識別子の構造体の大きさの変更) で B (構造体を変え、比較の公開関数も加える) を選択。
- [Q-002](261213-windows-long-path-cplat-discussion.md#q-002-ファイル識別子の表現) で A (16 バイトの配列) を選択。
- [Q-005](261213-windows-long-path-cplat-discussion.md#q-005-再コンパイルせずに使う利用者の想定) で A (再コンパイルせずに使う利用者を想定しない) を選択。

## LADR-002 ファイル識別子の照会の共通化と切り替え

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

`FileIdInfo` を使えないファイル システム (FAT 系や一部の共有) での扱いと、ディレクトリの扱いを決める必要がありました。

### 得られた事実

- `cplat_path_is_same_file()` は `FileIdInfo` が失敗するとそのまま失敗を返します (`crt/path_identity.c:161-168`)。
- MSVC の標準ライブラリの `std::filesystem::equivalent` は、`FileIdInfo` が `ERROR_NOT_SUPPORTED` または `ERROR_INVALID_PARAMETER` で失敗した場合だけ `GetFileInformationByHandle()` へ切り替えます (microsoft/STL の `stl/src/filesystem.cpp`)。
- Microsoft Learn は、FAT の識別子が一部のデフラグ製品や長い名前へのリネームで変わり得るとしています (`BY_HANDLE_FILE_INFORMATION`)。

### 決定

`cplat_file_get_id()`、`cplat_file_get_path_id()`、`cplat_path_is_same_file()` の 3 つが、ハンドルから識別子を得る 1 つの内部の処理と、1 つの比較の処理を共有します。ディレクトリも対象にします (`FILE_FLAG_BACKUP_SEMANTICS`)。照会は `FileIdInfo` を先に試し、使えないファイル システムでは `GetFileInformationByHandle()` へ切り替えます。切り替える条件、切り替えたことの通知、実ボリュームでの確認は、追加の質問で決めます。

切り替えは `FileIdInfo` の照会が `ERROR_NOT_SUPPORTED` または `ERROR_INVALID_PARAMETER` で失敗した場合だけ行い、ほかのエラーはそのまま返します。切り替えて得た識別子であることは呼び出し側へ知らせず、値だけで比べ、FAT 系で識別子が変わり得ることを機能仕様の「プラットフォーム差」に記載します。FAT 系と ReFS の実ボリュームでの確認は、検証機 (Hyper-V の VM) で行います。

### 経緯

- [Q-003](261213-windows-long-path-cplat-discussion.md#q-003-ディレクトリの識別子の取得) で A (ディレクトリも対象にする) を選択。
- [Q-004](261213-windows-long-path-cplat-discussion.md#q-004-fileidinfo-が失敗するファイル-システムでの扱い) で B (`GetFileInformationByHandle()` へ切り替える) を選択。補足は「`cplat_path_is_same_file()` も変えて、より高機能にすべきと考えた。技術的に実現/統一不可能であればユーザーに指摘してください」。Linux と Windows で公開 API の形を変えずに統一できることを確かめました。FAT 系では識別子が時間で変わり得るため、トレースのファイル出力が作り直されたと誤って判定し得ることを、Assessment で指摘しました。
- [Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) で A を選択。`ERROR_NOT_SUPPORTED` と `ERROR_INVALID_PARAMETER` の場合だけ切り替えます。
- [Q-021](261213-windows-long-path-cplat-discussion.md#q-021-切り替えて得た識別子であることの通知) で A を選択。知らせず、値だけで比べ、違いは文書に記載します。
- [Q-022](261213-windows-long-path-cplat-discussion.md#q-022-fat-系と-refs-の実ボリュームでの確認) で A を選択。FAT 系と ReFS の両方を検証機で確かめます。補足: Hyper-V の VM でよければ、検証可能だと思う。

## LADR-003 長いパスに対応させる範囲

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

長いパスを扱えない API の範囲と、拡張パスの入力、同一ファイルの判定の失敗の分類を決める必要がありました。

### 得られた事実

- 長いパスを拒否する `crt_check_wpath_length()` が `crt/crt.h:57-68` にあり、5 か所から呼ばれています。
- `cplat_fopen_temp()` は `//?/C:/...` の形を返します (`stdio_temp.c:216`、`stdio.h:529-530`)。
- `ERROR_FILENAME_EXCED_RANGE` は既存の対応表で長さの超過に分類されています (`base/error.c:939-940`)。

### 決定

crt 全体 (記録にない API を含む) を長いパスに対応させ、`crt_check_wpath_length()` を廃止します。拡張パスの形 (`\\?\`、`//?/`) の入力も受け付けます。`cplat_path_is_same_file()` は長いパスも照会し、長さの失敗は `CPLAT_ERR_BUFFER_TOO_SMALL` にします。crt の外の固定長の領域、利用側の領域の大きさの契約、cplat が返す長いパスの形は、追加の質問で決めます。

crt の外も含め、cplat の製品コード全体とほかの app (`app/porter`、`app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample`) の固定長のパスの領域を長いパスに対応させます。既存の `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` は変えず、拡張パスの上限を表す公開マクロを加えます。cplat が返すパスは接頭辞のない通常の形にし、接頭辞は OS を呼び出す直前に内部でだけ付けます。接頭辞はパスが長い場合だけ付け、しきい値はファイルとディレクトリで一律に 248 文字にします (一時ファイルの作成の規則も同じ)。

拡張パスの上限を表す公開マクロは `PLATFORM_LONG_PATH_MAX` (Windows は 32768、Linux は `PATH_MAX`) と、UTF-8 のバイト数の `PLATFORM_LONG_PATH_UTF8_MAX` (Windows は 98304、Linux は `PATH_MAX`) の 2 つです。

### 経緯

- [Q-006](261213-windows-long-path-cplat-discussion.md#q-006-長いパスに対応させる-api-の範囲) で B (crt 全体) を選択。補足は「やりきって」。
- [Q-008](261213-windows-long-path-cplat-discussion.md#q-008-拡張パスの形の入力の受け付け) で A (受け付ける) を選択。補足は「抽象化層として理想の選択が A であれば、A」。入力の受け付けとしては A が抽象化層の理想に合うことを確かめ、A で確定しました。
- [Q-009](261213-windows-long-path-cplat-discussion.md#q-009-同一ファイルの判定の失敗の分類) で A (長いパスも照会し、長さの失敗は `CPLAT_ERR_BUFFER_TOO_SMALL`) を選択。
- [Q-007](261213-windows-long-path-cplat-discussion.md#q-007-短いパスの扱い) で C を選択。補足: 既存の実装との一貫性 (API としてのシンプルさ、最終実装の世間一般への適合性、プラットフォーム抽象化を行う) を優先した場合でも A かどうか再考してください。再考の結果を Q-026 で確かめました。
- [Q-023](261213-windows-long-path-cplat-discussion.md#q-023-crt-以外にある固定長のパスの扱い) で C を選択。cplat の製品コード全体と、ほかの app の固定長の領域を対象にします。補足: 変更量ではなく、最終理想形にすることを第一目標に置くこと。
- [Q-024](261213-windows-long-path-cplat-discussion.md#q-024-長いパスを受け取る領域の大きさの契約) で A を選択。既存のマクロは変えず、拡張パスの上限を表す公開マクロを加えます。補足: B は、ファイル パスを利用している箇所は多く、Windows の拡張パスの上限とすると、サイズが大きくなりすぎる懸念がある。
- [Q-025](261213-windows-long-path-cplat-discussion.md#q-025-cplat-が返す長いパスの形) で A を選択。接頭辞のない通常の形で返します。
- [Q-026](261213-windows-long-path-cplat-discussion.md#q-026-拡張パスの接頭辞を付ける条件) で A を選択。長い場合だけ付け、しきい値を一律に 248 文字にします。
- [Q-036](261213-windows-long-path-cplat-discussion.md#q-036-拡張パスの上限のマクロの名前) で A を選択。名前を `PLATFORM_LONG_PATH_MAX` にします。
- [Q-037](261213-windows-long-path-cplat-discussion.md#q-037-utf-8-のバイト数のマクロの追加) で A を選択。UTF-8 のバイト数のマクロも設けます。

## LADR-004 昇格プロセスの報告先のパス

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

昇格プロセス側の結果のファイルのパスが 780 バイト以上だと受け取れません (F07 BL-019)。

### 得られた事実

- 報告先のパスは固定長の領域に保持されています (`runtime/elevated_process.c`)。

### 決定

報告先のパスを動的に確保し、cplat の内部の終了処理で解放します。

### 経緯

- [Q-010](261213-windows-long-path-cplat-discussion.md#q-010-昇格プロセスの報告先のパスの保持) で A (動的に確保し、内部の終了処理で解放する) を選択。

## LADR-005 porter-test と porter の結合テスト

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

porter-test の一時ファイルのパスの配列が固定長で、一時ディレクトリが長いと保存に失敗します (F07 BL-020)。

### 得られた事実

- porter-test の領域は `prod/src/cmd/porter-test/porter-test.c:1073` にあります。`porter_test_helper.h:156`、`:158` は `GetTempPathA()` と `GetTempFileNameA()` を使っています。

### 決定

porter-test の領域を拡張パスの上限まで広げ、詳細エラーの出力と `cplat_remove()` による削除に改めます。長い一時ディレクトリでの porter の結合テストを加え、`porter_test_helper.h` を長いパスを扱える方法へ改めます。上限の値のマクロは、利用側の領域の大きさの契約の追加の質問で決めます。

### 経緯

- [Q-011](261213-windows-long-path-cplat-discussion.md#q-011-porter-test-の一時ファイルのパスの扱い) で B (領域を拡張パスの上限まで広げ、詳細エラーの出力と `cplat_remove()` による削除に改める) を選択。
- [Q-012](261213-windows-long-path-cplat-discussion.md#q-012-長い一時ディレクトリでの-porter-の結合テスト) で A (結合テストを加える) を選択。

## LADR-006 DLL に依存する実行ファイルの起動の制約

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

cplat の DLL に依存する実行ファイルを、`MAX_PATH` を超えるディレクトリから `\\?\` なしで起動できません (F07 BL-024)。

### 得られた事実

- 対策元の記録は、観測の時点 (2026-11-26、10.0.26100、`LongPathsEnabled=1`) で「マニフェストの `longPathAware` の有無で変わりません」としています。

### 決定

ローダーの原因の特定まで行い、原因が分からないまま放置しません。現環境での観測と、回避策の `prerequisites.md` への記載も行います。比べる対象に cplat に依存しない DLL を加えます。特定の手段と到達点は追加の質問で決め、原因が cplat の側で回避できると分かった場合の対策は、特定の後に改めて質問します。

原因の特定は、比較の実験の拡張とデバッガーによるローダーの記録など一般ユーザーでできる手段から始め、特定できなければ検証機で Process Monitor を使います。失敗する操作 (対象、パス、状態コード) を記録で示し、cplat に固有か、回避できるかを判断できるところまでを到達点にします。

### 経緯

- [Q-013](261213-windows-long-path-cplat-discussion.md#q-013-dll-に依存する実行ファイルの配置の制約の扱い) で C (ローダーの原因の特定まで行う) を選択。補足は「原因がわからないまま放置しない」。
- [Q-014](261213-windows-long-path-cplat-discussion.md#q-014-cplat-に依存しない-dll-との比較) で A (cplat に依存しない DLL を比べる対象に加える) を選択。
- [Q-027](261213-windows-long-path-cplat-discussion.md#q-027-ローダーの原因を特定する手段) で A を選択。一般ユーザーでできる手段から始め、特定できなければ検証機で Process Monitor を使います。
- [Q-028](261213-windows-long-path-cplat-discussion.md#q-028-ローダーの原因の特定の到達点) で A を選択。失敗する操作を記録で示し、cplat に固有か、回避できるかを判断できるまでを到達点にします。

## LADR-007 longPathAware の既定での導入

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

マニフェストの手順の範囲を決める必要がありました (F07 BL-025)。

### 得られた事実

- makefw は `WIN32_MANIFEST` が定義されている場合だけマニフェストを埋め込み、指定は `app/makepart.mk:32` の 1 か所です (`framework/makefw/makefiles/_flags.mk:155-178`)。
- 長いパスの動作は、レジストリの `LongPathsEnabled` が 1 で、かつマニフェストに `longPathAware` がある場合に有効になります (Microsoft Learn)。

### 決定

`longPathAware` を既定で導入します。調査では導入を見送るべき問題は見つかりませんでした。`framework/makefw/docs/windows-utf8-console.md` を改め、取り出した XML に `activeCodePage` と `longPathAware` の両方が残ることを確かめます。既定にする方法と範囲、レジストリの両方の値での確認は、追加の質問で決めます。問題が見つかった場合はユーザーに報告します。

`longPathAware` は、makefw の既定のマニフェストに加える方式で導入します。既定のマニフェストの指定は `WIN32_MANIFEST = standard`、ファイル名は `standard.manifest` に改め、従来の `utf8` の指定は受け付けません。リポジトリ内の指定 (`app/makepart.mk`) は同じ変更で書き換えます。

### 経緯

- [Q-015](261213-windows-long-path-cplat-discussion.md#q-015-マニフェストの手順の範囲) で B (`longPathAware` を既定で導入する) を選択。補足は「全実行ファイルの動作の変更ではあるが、特別の注意は不要という認識。問題が予想される場合は A もありうる。問題があったらユーザーに報告すること」。調査の結果、導入を見送るべき問題はなく、BL-024 はこの導入で解消しない見込みであることを Assessment に記録しました。
- [Q-029](261213-windows-long-path-cplat-discussion.md#q-029-longpathaware-を既定にする方法) で A を選択。既存の `utf8` のマニフェストに `longPathAware` を加えます。補足: マニフェスト名 `utf8` は、今後も想定した適切な名称に変更すべきでは。
- [Q-034](261213-windows-long-path-cplat-discussion.md#q-034-マニフェストの既定の指定の名前) で B を選択。指定の名前を `standard` にします。
- [Q-035](261213-windows-long-path-cplat-discussion.md#q-035-従来の指定の値-utf8-の扱い) で A を選択。従来の `utf8` は受け付けず、リポジトリ内の指定を同じ変更で書き換えます。

## LADR-008 Windows だけの成果物の長さの数え方

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

パスの長さの上限の検査が、Windows だけにある obj の成果物を短く数えます (F16 BL-001)。

### 得られた事実

- 対策元の残課題の記録のとおりです。

### 決定

上限の検査に、Windows だけの成果物の最長の差分を一律に加えます。

### 経緯

- [Q-016](261213-windows-long-path-cplat-discussion.md#q-016-windows-だけの成果物の長さの数え方) で B (最長の差分を一律に加える) を選択。

## LADR-009 testfw の Windows API の mock

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

長いパスの経路を単体テストで確かめるには、testfw に Windows API の mock が必要です。

### 得られた事実

- testfw に `GetFullPathNameW`、`GetFileInformationByHandle`、`MoveFileExW`、`DeleteFileW`、`_wremove`、`_wsopen_s`、`_waccess`、`_wstat64`、`_wmkdir`、`_wrmdir`、`GetFileAttributesExW` の mock はありません (`framework/testfw/include/`)。

### 決定

P04 の範囲に testfw の mock の追加を含めます。ランタイムの API を利用する場合は testfw を拡張する運用に従い、`GetFileInformationByHandle()` への切り替えにも適用します。推進計画の P04 の変更するリポジトリに `framework/testfw` を加えます。mock を加える API の範囲は追加の質問で決めます。

mock を加える範囲は、この案件で変更する関数が呼ぶ Windows API のうち、testfw に mock がないものすべてにします。

### 経緯

- [Q-017](261213-windows-long-path-cplat-discussion.md#q-017-testfw-の-windows-api-の-mock-の追加) で B (含め、testfw に mock を加える) を選択。補足は「ランタイムの API を利用する場合は、testfw の拡張を必ず行う運用である」。
- [Q-031](261213-windows-long-path-cplat-discussion.md#q-031-testfw-に-mock-を加える-api-の範囲) で B を選択。この案件で変更する関数が呼ぶ API のうち、mock がないものすべてにします。

## LADR-010 実機での確認

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

実際の昇格を含む往復と、UNC のパスを確かめる方法を決める必要がありました。

### 得られた事実

- c-mod-sub-win は一般ユーザーで、Process Monitor や共有の作成など管理者権限が要る操作はできない見込みです。

### 決定

実際の昇格を含む往復の確認と、UNC のパスの確認を P04 に含め、検証機に依頼します。共有を用意して P04 の中で確かめます。依頼は 1 回にまとめます。共有の用意の方法と、検証機を待つ間の後続の案件の扱いは、追加の質問で決めます。

検証機は確認の条件を満たすマシン (Hyper-V の VM または test-bed マシン) とします。レジストリの `LongPathsEnabled` は 0 と 1 の両方で確かめ、UNC の共有も検証機で作ります。FAT 系と ReFS の確認を含め、依頼は 1 回にまとめます。

検証機は、利用できる test-bed マシンとし、その中の確認の作業はエージェントが行います。test-bed マシンの条件は c-mod-sub-win に確認を依頼します。

### 経緯

- [Q-018](261213-windows-long-path-cplat-discussion.md#q-018-実際の昇格を含む往復の確認) で B (含め、P04 の中で検証機に依頼する) を選択。
- [Q-019](261213-windows-long-path-cplat-discussion.md#q-019-unc-のパスの確認) で B (含め、共有を用意して P04 の中で確かめる) を選択。
- [Q-030](261213-windows-long-path-cplat-discussion.md#q-030-longpathsenabled-の両方の値での確認) で A を選択。両方の値で確かめ、検証機への依頼にまとめます。
- [Q-032](261213-windows-long-path-cplat-discussion.md#q-032-unc-の共有を用意する方法) で A を選択。検証機で共有を作り、Q-018 の確認と同じ依頼にまとめます。
- [Q-038](261213-windows-long-path-cplat-discussion.md#q-038-検証機の-vm-の用意) で B を選択。ユーザーが VM を用意し、その中の作業はエージェントが行う。補足: test-bed マシンが利用できる。c-mod-sub-win に確認を依頼してください。
- [4 台の検証機での残件消化](../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md) の Q-008 で A を選択 (2026-12-20)。段階 11 の検証機を、test-bed マシンから、ユーザーが Hyper-V に用意した Windows の VM の cmk-lab3 に変える。UNC は、cmk-lab3 自身の共有と、もう 1 台の Windows の VM の cmk-lab4 の共有の両方で確かめる。段階 11 の確認の作業は、その案件で行い、結果はこの案件の全体管理文書の「反映と検証の記録」に書く。決定の本文は書き換えず、経緯として記録する。

## LADR-011 検証機を待つ間の後続の案件

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

実機での確認 (LADR-010) は検証機を要します。推進計画では P06 が P04 に、P07 が P06 に依存するため、検証機を待つ間に後続の案件が止まります。

### 得られた事実

- 推進計画の依存は `261211-remaining-backlog-plan-design.md` の 178〜180 行のとおりです。検証機の用意の時期は資料にありません。

### 決定

一般ユーザーの環境での確認と CI が済んだ時点で、P06 など依存する案件を始めてよいことにします。P04 は、検証機での確認が済むまで完了にしません。

### 経緯

- [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い) で A を選択。一般ユーザーの環境での確認と CI が済んだ時点で依存する案件を始めてよく、P04 は検証機での確認が済むまで完了にしません。

## LADR-012 内部の後始末の段

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

昇格プロセスの報告先の領域を動的な確保に改めたため、解放する時点が要ります。cplat には、正常な終了とアンロードのときに内部の資源を解放する共通の仕組みがありません。

### 得られた事実

- `prod/include/cplat/base/shared_lib_lifecycle.h` は利用者のライブラリ向けの補助で、11 行目に「`cplat` 本体はこの仕組みを使用しません」とあります。cplat 本体はコミット `6acc71cb` でこの仕組みから `runtime/shutdown.c` へ移しています。
- 内部の後始末は公開 API の `cplat_shutdown_register()` に登録しており (`console.c`、`tracer.c`、`argparser.c`)、正常な終了とシグナルなどの経路の両方で呼ばれます。
- 共有ライブラリの中の atexit の処理は、Linux と Windows の両方でアンロード時にも実行されます。Windows ではローダー ロックの中で動きます。

### 決定

`runtime/shutdown.c` に、正常な終了とアンロードのときだけ動く内部の後始末の段を設けます。内部の関数で登録し、利用者の終了処理の後に登録の逆順で実行します。シグナルの経路では実行せず、シグナルの経路で利用者の終了処理を実行済みでも、この段は実行します。登録簿は固定長にし、後始末の処理は何度呼んでも安全にします。後始末では、排他ロックの取得、スレッドの待ち合わせ、DLL のロードを伴う処理を避けます。

昇格プロセスの報告先の領域と、既定の引数パーサーの破棄をこの段へ移します。プロセスの終了まで保持している cplat の内部の資源 (once で作る排他ロックなど) も同じ変更で調べ、正常な終了のときに解放してよい資源はこの段へ移します。シグナルの経路でも使う資源と、後始末の段そのものが使う資源は残し、理由をコードのコメントに残します。実態と合わない記載 (`shared_lib_lifecycle.h`、`console/README.md`、`runtime/README.md`) を直します。

### 経緯

- [Q-039](261213-windows-long-path-cplat-discussion.md#q-039-昇格プロセスの報告先の領域を解放する時点) で、昇格プロセスの報告先の領域を解放する時点を質問しました。ユーザーから、アンロード時の後始末の基盤と atexit の側の汎用化を比べるよう指示を受け、汎用の仕組みの案がないため取り下げました。
- [Q-040](261213-windows-long-path-cplat-discussion.md#q-040-内部の後始末を行う仕組み) で A を選択。shutdown.c に正常な終了とアンロードのときだけ動く内部の後始末の段を新設し、昇格プロセスの報告先の領域と既定の引数パーサーの破棄を移します。補足: 関連機能も最終形に移行すること。

## LADR-013 Winsock の後始末

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

`cplat_internal_socket_cleanup()` は、宣言と規範が「共有ライブラリのアンロード時に呼び出します」としていますが、製品コードから呼ばれていません。

### 得られた事実

- 呼び出し元は単体テスト (`socketTest.cc:239`) だけです。
- `WSAStartup` は `DllMain` から呼べません (補助の DLL のロードによるデッドロック)。

### 決定

Winsock の後始末は行わず、プロセスの終了時に OS の回収に任せます。`cplat_internal_socket_cleanup()` を削除し、`socket_internal.h` の宣言と `docs/coding-guideline.md` の記載を実態に合わせます。

### 経緯

- [Q-041](261213-windows-long-path-cplat-discussion.md#q-041-winsock-の後始末の扱い) で B を選択。呼ばないことにして、関数を削除し、宣言と規範の記載を実態に合わせます。

## LADR-014 マニフェストを埋め込んだ DLL の起動の制約

決定者: Tetsuo Honda  
最終更新日: 2026-12-13

### 背景と課題

cplat の DLL に依存する実行ファイルを、`MAX_PATH` を超えるディレクトリから `\\?\` なしで起動すると、子プロセスが `0xC0000106` で終了します (BL-024)。原因を特定した後の対策と、制約の記載先が決まっていませんでした。

### 得られた事実

- 段階 9 の調査 (c-mod-sub-win、2026-12-13、build 26300、`LongPathsEnabled=1`) で、ローダーが DLL に埋め込まれたマニフェストのアクティベーション コンテキストを作る段 (`BasepCreateActCtx`) で `0xC0000106` を受けることを、ローダーの記録で確かめました。
- 失敗の境界は DLL の完全なパスの長さで、250 文字以下は成功、251 文字以上は失敗です。
- cplat と無関係の DLL でも、マニフェストを埋め込むと同じく失敗し、埋め込まなければ成功します。cplat の DLL からマニフェストを取り除くと起動できました。
- cplat の DLL にマニフェストが入るのは、`framework/makefw/makefiles/_flags.mk` が `WIN32_MANIFEST` の指定で `/MANIFEST:EMBED` を DLL のリンクにも付けているためです。

### 決定

makefw は、マニフェストを EXE のリンクだけに埋め込み、DLL のリンクには埋め込みません。制約と回避策は `framework/makefw/docs/path-restrictions.md` に記載し、`framework/makefw/docs/windows-utf8-console.md` のマニフェストの説明から参照します。`app/cplat/docs/prerequisites.md` には、この制約を記載しません。

### 経緯

- [Q-042](261213-windows-long-path-cplat-discussion.md#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策) で A を選択。makefw で、マニフェストを EXE だけに埋め込み、DLL には埋め込みません。
- [Q-043](261213-windows-long-path-cplat-discussion.md#q-043-マニフェストを埋め込んだ-dll-の制約の記載先) で A を選択。`path-restrictions.md` に制約と回避策を記載し、`windows-utf8-console.md` から参照します。

## LADR-015 長い TMP での一時ディレクトリの取得

決定者: Tetsuo Honda  
最終更新日: 2026-12-14

### 背景と課題

段階 10 の確認で、長いパスを宣言したプロセスでは TMP が長いと一時ディレクトリの取得が戻らないことが分かりました。cplat での対処が決まっていませんでした。

### 得られた事実

- 段階 10 の確認 (c-mod-sub-win、2026-12-14、Windows 10.0.26300、`LongPathsEnabled=1`、一般ユーザー) で、`longPathAware` を宣言したプロセスでは、TMP が 261 文字以上 (末尾の `\` を含む結果が 262 文字以上) のとき、`GetTempPath2W()` と `GetTempPathW()` が戻らず CPU を使い続けました。TMP が 259 文字と 260 文字では正常に戻りました。
- 宣言のないプロセスでは、同じ TMP で 16 文字 (`C:\WINDOWS\TEMP\` にあたる長さ) を返しました。
- Microsoft の文書は、両関数の戻り値の最大を `MAX_PATH + 1` (261) としています。
- makefw は既定で実行ファイルに `longPathAware` を含むマニフェストを埋め込むため、TMP が長い環境では `cplat_fopen_temp()` と `cplat_path_get_temp_dir()` が戻りません。

### 決定

cplat は、OS が使う環境変数 (TMP、定義がなければ TEMP) の値を先に調べます。値を完全なパスにし、末尾の区切りを含めた長さが 261 文字以下なら、従来どおり OS の関数を呼びます。262 文字以上なら、OS の関数を呼ばずに、その完全なパスに末尾の区切りを付けたものを一時ディレクトリとします。SYSTEM として動くプロセスで TMP が長い場合は `SystemTemp` ではなく TMP を返す違いを、関数の説明に記載します。

### 経緯

- [Q-044](261213-windows-long-path-cplat-discussion.md#q-044-長い-tmp-で一時ディレクトリの取得が戻らない問題への対策) で A を選択 (補足なし)。長い TMP を cplat で扱い、OS の関数が動く範囲は OS に任せます。
