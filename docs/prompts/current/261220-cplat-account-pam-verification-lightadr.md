<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-20 14:21:51 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-pam-verification-overview.md`、`261220-cplat-account-pam-verification-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261220 cplat の PAM によるパスワードの検証 簡易 ADR

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-資格の-api-の公開面) | 資格の API の公開面 | 2026-12-20 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い) |
| [LADR-002](#ladr-002-windows-専用ヘッダーと昇格の指定) | Windows 専用ヘッダーと昇格の指定 | 2026-12-20 | [Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名)、[Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) |
| [LADR-003](#ladr-003-起動ユーザーの指定の形) | 起動ユーザーの指定の形 | 2026-12-20 | [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形)、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) |
| [LADR-004](#ladr-004-linux-のトークンの取得時の特権) | Linux のトークンの取得時の特権 | 2026-12-20 | [Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-linux-のトークンの取得時の特権の確認) |
| [LADR-005](#ladr-005-受入確認の方法) | 受入確認の方法 | 2026-12-20 | [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) |

## LADR-001 資格の API の公開面

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

資格の API の共通面と Windows だけの機能の扱いを決める必要があります。

### 得られた事実

- 「トークン」という 1 つの語に、OS で性質の違う 2 つのものを載せています。 ([Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) の Context)
- 次の 4 つです (昇格したトークンは [Q-006](#q-006-セッションのトークンの昇格の指定) で扱います)。 ([Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い) の Context)

### 決定

- 資格の API のパッケージとしての形: 共通面はトークンに一本化し、Windows だけの機能は Windows 専用ヘッダーへ分けます。Linux に PAM は入れず、BL-001 は対策不要として閉じます。
- Windows だけの資格の機能の扱い: 4 つとも Windows 専用ヘッダーへ移して残します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い) | A | なし | 新規に決定 |

## LADR-002 Windows 専用ヘッダーと昇格の指定

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

Windows だけの機能の置き場所と、セッションのトークンの昇格の指定を決める必要があります。

### 得られた事実

- `cplat/runtime/process_priority_windows.h` は、ヘッダー名に `_windows` を付け、関数名も `cplat_process_priority_windows_set_class` のように同じ接頭辞を持ちます ([process_priority_windows.h](../../../prod/include/cplat/runtime/process_priority_windows.h) の 147 行目)。 ([Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名) の Context)
- 引数 `elevation` に LIMITED と ELEVATED を指定します。 ([Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) の Context)

### 決定

- Windows 専用ヘッダーの配置と関数名: モジュールごとの `_windows.h` に置き、関数名もヘッダー名を接頭辞にします (`cplat_account_token_windows_logon` など)。
- セッションのトークンの昇格の指定: 共通の関数から引数を外し、昇格したトークンの取得は Windows 専用ヘッダーの関数にします。`cplat_session_token_elevation` は削除します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) | A | なし | 新規に決定 |

## LADR-003 起動ユーザーの指定の形

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

起動ユーザーの指定と、資格情報による起動の関数の形を決める必要があります。

### 得られた事実

- `cplat_process_identity` は `kind`、`flags`、`token`、`name`、`password` の 5 項目で、kind ごとに使う項目の表と排他の検証があります ([process.h](../../../prod/include/cplat/runtime/process.h) の 174〜205 行目、[process.c](../../../prod/libsrc/cplat/runtime/process.c) の 1557〜1598 行目)。 ([Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形) の Context)
- 資格情報による起動は、子孫の管理とシェルへの回送と組み合わせられず ([process.c](../../../prod/libsrc/cplat/runtime/process.c) の 4231〜4235 行目、process.h の 335 行目)、継承するハンドルの一覧を渡せず、コマンド ラインは 1024 文字までです (process.h の 289〜292 行目)。 ([Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) の Context)

### 決定

- 起動ユーザーの指定の形: 構造体を残して `kind` を廃止し、`token` が NULL なら現在のユーザーとします。
- 資格情報による起動の Windows 専用の関数の形: セッション上の起動と同じく、`cplat_process_options` を埋め込んだ専用の構造体で受け取ります。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | A | なし | 新規に決定 |

## LADR-004 Linux のトークンの取得時の特権

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

Linux でトークンを取得する時点で特権を確かめるかを決める必要があります。

### 得られた事実

- Windows の `from_id` は、取得の時点で `SeTcbPrivilege` を要し、なければ `CPLAT_ERR_PERMISSION_DENIED` を返します (account_token.h の 130〜133 行目)。 ([Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-linux-のトークンの取得時の特権の確認) の Context)

### 決定

- Linux のトークンの取得時の特権の確認: 確かめません。必要な権限 (起動の時点) を `account_token.h` に記載します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-linux-のトークンの取得時の特権の確認) | A | なし | 新規に決定 |

## LADR-005 受入確認の方法

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

受入確認の方法を決める必要があります。

### 得られた事実

- - **影響範囲** ([Q-001](#q-001-資格の-api-のパッケージとしての形) で A の場合): 公開ヘッダー (account_token.h、process.h、session.h と新しい Windows 専用ヘッダー)、実装 (account、session、runtime の各ディレクトリ)、mock_cplat (`test/include/mock_cplat.h` と `test/libsrc/mock_cplat/account/`、`session/`)、exportTest、各テスト (`accountTokenLinuxTest`、`accountTokenWindowsTest`、`sessionLinuxTest`、`sessionWindowsTest`、`processTest`)、文書 (functional-spec の account.md と session.md、api-cheatsheet.md の 1159〜1250 行目、account-session-manual-verification.md)。 ([Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) の Context)

### 決定

- 受入確認の方法: Linux の局所のテスト、Windows 側のセッションでの局所のテスト、CI の 1 回の実行で確かめます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) | A | なし | 新規に決定 |
