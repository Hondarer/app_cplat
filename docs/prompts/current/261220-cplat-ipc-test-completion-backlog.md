<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-20 17:25:20 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-ipc-test-completion-overview.md`、`261220-cplat-ipc-test-completion-design.md`、`261220-cplat-ipc-test-completion-discussion.md`、`261220-cplat-ipc-test-completion-lightadr.md` (削除あり)
下流文書: 未作成 (継続作業の開始時に追記。削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261220 cplat_ipc テストの補完 残課題一覧

## 案件の識別

案件名: cplat_ipc テストの補完  
作成日: 2026-12-20  
整理状態: 随時追記中

## 残課題一覧

Table: 継続案件の対象と着手状況

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | Windows 専用ソースの条件網羅の規範制定と全 app への適用 | 過去 backlog からの転記 | 低 (転記元の BL-017) | 未着手 |
| BL-002 | mock_cplat と exportTest の API 表の共通化 | 検討時見送り | 未設定 | 未着手 |

## BL-001 Windows 専用ソースの条件網羅の規範制定と全 app への適用

### 概要と問題点

Windows の OpenCppCoverage で確認できるのは行網羅です。  
Windows 専用ソースの条件網羅 (C2) をどう判定するか、全 app に共通の規範がありません。  
IPC では `ipc_transport_unix_windows.c`、`ipc_transport_pipe_windows.c`、`ipc_win_security.c` の条件網羅が未確認です。

### 経緯と見送り理由

[転記元の残課題一覧](../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md) の BL-017 を引き継ぎます。  
接続相手と所有者の確認方法が変わるため、`261220-cplat-account-of-peer-and-owner-security` の実装完了後に新しい案件を開始します。  
その時点で残るソースを対象に、規範の制定と全 app の移行を同じ案件で行います。

### 影響範囲とリスク

全 app の Windows 専用ソースと、OS の API を差し替える testfw の mock が対象です。  
IPC では `app/cplat/test/src/libcplat_ipcTest/` 配下の `ipcTransportUnixWindowsTest`、`ipcTransportPipeTest`、`ipcWinSecurityTest` が該当します。  
行網羅だけでは、複合条件の一部や OS の API が失敗したときの処理を検証し損ねるおそれがあります。

### 推奨される対応策

`framework/testfw/docs/how-to-test.md` の「計測は Linux を正本とする」に判定方法を定め、全 app に適用します。  
状態遷移、再試行、期限の計算、引数の検査を OS に依存しないソースへ移し、Linux の gcov で C2 を計測します。

OS 専用ファイルには API の呼び出しと結果コードへの変換を残します。  
Windows では行網羅を確認し、mock で API の失敗を注入してエラー処理を検証します。  
複合条件が残る場合は、各条件が真と偽になるテストをコメントに記録します。  
不足する Windows API の mock は、先行案件の実装後の呼び出し箇所から対象を確定し、testfw に追加します。

## BL-002 mock_cplat と exportTest の API 表の共通化

### 概要と問題点

`mock_cplat` では、関数の宣言、Windows のリンク指定、既定動作と関数ラッパーを個別に管理しています。  
`libcplatTest/exportTest` にも公開関数の一覧があり、公開 API を変更するたびに複数の一覧を更新する必要があります。

### 経緯と見送り理由

`mock_cplat_ipc` と構成をそろえる際に、先行する 2 案件がともに `mock_cplat` を変更するため、移行を分けました。  
`261220-cplat-test-placement-exceptions` と `261220-cplat-account-of-peer-and-owner-security` の両方が完了した後に、新しい案件として開始します。  
mock ライブラリごとに恒久テストを 1 つ置き、特定の関数だけを確かめるテストは削除する規範を、この案件で定めます。  
この案件は `mock_cplat` を除く mock ライブラリに恒久テストを置きます。  
`mock_cplat` は、表の方式への移行で定義が作り替わり、手書きの形で恒久テストを書くと書き直しになるため、恒久テストの追加と関数ごとのテストの削除を移行の案件へ送りました。

### 影響範囲とリスク

`app/cplat/test/` 配下の `include/mock_cplat.h`、`libsrc/mock_cplat/`、`src/libcplatTest/exportTest/exportTest.cc` と、`mock_cplat` をリンクするテストに影響します。  
関数名の誤りや `MOCK_CPLAT_LINK_IMPL` の登録漏れがあると、実関数への委譲や Windows でのリンクに失敗します。

移行までの間、`mock_cplat` にはライブラリ単位の恒久テストがなく、mock ライブラリごとの恒久テストの規範に合わない次の関数ごとのテストが残ります。

- `app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` (`delegates_to_library`、`overrides_both_functions`)
- `app/cplat/test/src/libcplatTest/crt/stdioTest/stdioFgetsTest.cc` の `delegates_line_buffer_operations`
- `app/cplat/test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc` の `RealDelegateRejectsNullInfo`、`RealDelegateRejectsNullTable`

### 推奨される対応策

公開関数の API 表から mock の各定義と Windows のリンク指定を生成します。  
`exportTest` では同じ表を使い、公開ヘッダーの宣言と実ライブラリの公開シンボルを照合します。  
実関数に委譲しない内部関数、呼び出し元の情報を渡す `_caller` 関数、可変長引数を `va_list` 版へ渡す関数の扱いは、`app/cplat/docs/mock-cplat-guideline.md` の規則を維持します。

同じ案件で、`app/cplat/test/src/libcplatTest/mockCplatTest/` を追加します。  
`framework/testfw/docs/how-to-mock.md` の規範に従い、表から生成した呼び出し経路 (未登録時の実委譲、既定の `ON_CALL` からの委譲、`EXPECT_CALL` による差し替え) を少数のケースで確かめます。  
`mockCplatTest` の成功を確認した後に、上記の `mock_cplat` を対象とする関数ごとのテストを削除します。  
`mockKeyAndAddressTest` はディレクトリごと削除し、`stdioFgetsTest.cc` と `serviceApiTest.cc` は該当ケースだけを削除して、残りのケースの成功を確認します。
