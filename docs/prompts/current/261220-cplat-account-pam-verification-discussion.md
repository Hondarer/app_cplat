<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 18:28:07 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-pam-verification-overview.md` (削除あり)
下流文書: `261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat の資格の API の公開面の整理 検討

## 明確化のための確認項目

### Q-001 資格の API のパッケージとしての形

**Status**

解決済み

**Question**

cplat の「別ユーザーとして起動するための資格」(名前とパスワードによるログオン、トークン、別ユーザーでの起動、セッション向けのトークン) の公開 API を、どの形を最終像としますか。

**Context**

- **問題の本質**: 「トークン」という 1 つの語に、OS で性質の違う 2 つのものを載せています。Windows のトークンは、認証を経たことを示すカーネル オブジェクトです。Linux のトークンは uid、gid、補助グループの記述にすぎず ([account_token.h](../../../prod/include/cplat/account/account_token.h) の 10 行目)、起動の権限は起動する時点の呼び出し元 (root、または `CAP_SETUID` と `CAP_SETGID`) にあります。パスワードで資格を得る操作は Windows にしかありません。それを共通ヘッダーに置いたため、Linux では次の 5 か所が実行時に `CPLAT_ERR_UNSUPPORTED` を返します。
    1. `cplat_account_token_logon()` ([account_token.h](../../../prod/include/cplat/account/account_token.h) の 77〜81 行目、[account_token_linux.c](../../../prod/libsrc/cplat/account/account_token_linux.c) の 80〜94 行目)
    2. `cplat_process_start()` の `CPLAT_PROCESS_IDENTITY_CREDENTIAL` ([process.h](../../../prod/include/cplat/runtime/process.h) の 257 行目と 283 行目、[process.c](../../../prod/libsrc/cplat/runtime/process.c) の 4228〜4240 行目)
    3. `cplat_session_token_logon()` ([session_linux.c](../../../prod/libsrc/cplat/session/session_linux.c) の 329 行目)
    4. `cplat_session_token_from_id()` (同じファイルの 350 行目)
    5. `cplat_session_token_open_user()` の ELEVATED (同じファイルの 273 行目)
- **規範と前例との食い違い**: [プラットフォーム抽象化ガイドライン](../../platform-abstraction-guideline.md) の 292〜306 行目は「公開面そのものが片側専用である場合は、ヘッダー全体を `PLATFORM_*` で囲う」としています。cplat には、この形の前例 `cplat/runtime/process_priority_windows.h` と `process_priority_linux.h` があり、mock_cplat ([mock_cplat.h](../../../test/include/mock_cplat.h) の 762〜821 行目) と exportTest ([exportTest.cc](../../../test/src/libcplatTest/exportTest/exportTest.cc) の 66〜68 行目と 1285〜1304 行目) も `#if defined(PLATFORM_WINDOWS)` で分けています。上の 5 か所は、片側専用の機能を共通ヘッダーに置き、実行時の失敗で表しています。
- **両 OS に共通する実体**: 「トークンを渡す起動」は、両 OS とも特権を要します。Linux は root、または `CAP_SETUID` と `CAP_SETGID` です (process.h の 282 行目)。Windows の `CreateProcessAsUserW` は、通常は `SeAssignPrimaryTokenPrivilege` を、`CreateProcessWithTokenW` は `SeImpersonatePrivilege` を要します (see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessasuserw、see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithtokenw)。したがって `cplat_account_token_logon()` の「特別な権限は不要」(account_token.h の 92〜93 行目) は取得についてだけ正しく、一般ユーザーは得たトークンで起動できません。両 OS に共通する実体は「特権を持つ呼び出し元 (サービスや root) が、識別子またはセッションで指定したユーザーとして起動する」の 1 つです。特権のない一般ユーザーから別ユーザーとして起動する経路は、Windows の CREDENTIAL (`CreateProcessWithLogonW`。Secondary Logon サービスが仲介) だけで、Linux に相当する OS の API はありません。
- **PAM を入れても変わらないこと** (前版の調査): PAM でパスワードを検証しても、ID の切り替えには root が要るため、root 以外から別ユーザーとして起動する手段は生まれません。標準の `pam_unix` は、root 以外からは自分以外のパスワードを検証できません (setuid のヘルパー `unix_chkpwd` が実 uid と異なるユーザーを拒否。see: https://raw.githubusercontent.com/linux-pam/linux-pam/v1.3.1/modules/pam_unix/unix_chkpwd.c)。root のサービスは、パスワードなしの `cplat_account_token_from_id()` でトークンを得られます。PAM が加えるのは「起動の前にパスワードを確かめる」という認証だけです。
- **PAM を共通面に入れる場合に必要になるもの** (前版の Q-004〜Q-022 で確かめた事実の要約): libpam への直接のリンク (`libcplat.so` を使うすべての利用側が `libpam.so.0` に依存)、CI のコンテナー (`/home/user/oracle-linux-container/src/Dockerfile`) と WSL への `pam-devel` の導入 (Oracle Linux 8 と 9 の `pam-devel` には `pam.pc` がなく、検出は pkg-config 以外の方法が要る)、testfw の新しい mock (`libmock_pam.a`)、配布する側が置く `/etc/pam.d/cplat` (置かないと RHEL 系は `other` の `pam_deny` で必ず失敗)、会話関数、2 要素認証の非対応、失敗時の 1〜3 秒の遅延と `pam_faillock` の回数への計上、モジュールのスレッド セーフの保証がないことによる直列化、PAM の結果の対応表と詳細エラーのドメインの追加。
- **世間の事例** (調査役 (Fable) の見立て。記憶による部分を含み、各文書での確認はしていません): Go の `syscall.SysProcAttr` は Unix で `Credential{Uid, Gid, Groups}`、Windows で `Token` を別の定義に持ちます。Rust の `std::os::unix::process::CommandExt` の `uid()` と `gid()`、Python の `subprocess` の `user` と `group` は POSIX 限定です。libuv は `uid` と `gid` を持ち、Windows では `UV_ENOTSUP` です。.NET の `ProcessStartInfo` の `Password` と `Domain` は Windows 限定です。パスワードによる起動を両 OS の共通面に置く例、PAM を実行時の基盤ライブラリに含める例は、いずれも見つかっていません。cplat の `elevated_process.h` も、Linux では root かどうかを確かめるだけで、`sudo` などの仲介は行いません (96〜97 行目)。
- **利用者**: 2026-12-20 の作業ツリーで、資格関係の API (`cplat_account_token_*`、`cplat_session_token_*`、`cplat_session_process_start`、`identity`) を使うのは cplat の実装、テスト、mock、文書だけです。porter、process-orchestration-sample、service-sample などのほかの app からの呼び出しは 0 件です。`cplat_process_options` を使う app は、すべてゼロ初期化しています (元の案件の [LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式) の「得られた事実」)。
- **各案の最終像**:

```text
案 A: 共通面はトークンに一本化し、Windows だけの機能は Windows 専用ヘッダーへ分ける (PAM は入れない)

共通 (両 OS で同じ意味。実行時の UNSUPPORTED なし)
  cplat/account/account_token.h  cplat_account_token_from_id / get_id / dispose
  cplat/runtime/process.h        identity はトークンだけ (NULL は現在のユーザー。Q-004)
  cplat/session/session.h        cplat_session_token_open_user (昇格の指定なし。Q-006) / cplat_session_process_start
Windows 専用 (ヘッダー全体を PLATFORM_WINDOWS で囲う。Q-002、Q-003、Q-005)
  パスワードによるログオン、セッション向けのログオンと S4U、昇格したトークン、CreateProcessWithLogonW による起動
Linux の追加の依存: なし。BL-001 は「対策不要 (共通面に置かないと決定)」で閉じる
```

```c
/* 案 A: 利用側 (root や LocalSystem のサービス)。両 OS で同じコード */
cplat_account_token *token = NULL;
int ret = cplat_account_token_from_id(&user_id, &token, &detail);
if (ret == CPLAT_OK)
{
    options.identity.token = token;
    ret = cplat_process_start(&options, &process);
}

/* 案 A: パスワードが要る機能は、利用側が OS を明示して使う */
#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/account_token_windows.h>
ret = cplat_account_token_windows_logon(name, password, &token, &detail);
#endif /* PLATFORM_WINDOWS */
```

```text
案 B: 共通面に、認証を含むログオンを置き、Linux は PAM で実装する
  共通: from_id / logon (Windows は LogonUserW、Linux は PAM の pam_authenticate と pam_acct_mgmt) / get_id / dispose
  CREDENTIAL (特権のない起動) は Windows 専用ヘッダーへ分ける (Linux に相当する OS の API がないため)
  Linux の追加の依存: libpam、pam-devel、libmock_pam、/etc/pam.d/cplat。前版の Q-004〜Q-022 の論点を改めて確かめる
```

```text
案 C: 現在の形を保ち、Linux の logon と CREDENTIAL を PAM で埋める (前版の推奨)
  Linux の CREDENTIAL は root だけが成功し、Windows の CREDENTIAL の目的 (特権のない起動) とは意味が異なる
  session_token_logon、session_token_from_id、ELEVATED は UNSUPPORTED のまま残る
```

```text
案 D: 現状のまま。5 か所の UNSUPPORTED を残し、BL-001 を未着手で残す
```

- **調査役 (Fable) の見立て**: 独立の調査で、案 A と同じ形 (共通はトークンだけ、Windows だけの機能は Windows 専用ヘッダー、PAM は入れない) を推奨しました。反対の立場の最も強い論拠として、次の 3 点を挙げました。(1) 入口が 2 つになり、利用側に `#if` が現れる。(2) kind による指定は、将来 Linux に PAM を足す場合にも ABI を保って拡張しやすい。(3) 利用者がいないなら、Windows だけの機能も移さず削除するのが最も簡素 ([Q-002](#q-002-windows-だけの資格の機能の扱い) で扱います)。調査役も、root のデーモンが受け取った資格情報を検証してから起動する用途 (sshd の型) は実在するとし、その場合は起動用のトークンの取得へ混ぜず、独立した認証のモジュール (`cplat_account_authenticate` などの名前) として必要になった時点で足すべきとしています。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 共通面はトークンに一本化し、Windows だけの機能は Windows 専用ヘッダーへ分けます。Linux に PAM は入れず、BL-001 は対策不要として閉じます。
- ➖ B: 共通面に、認証を含むログオンを置き、Linux は PAM で実装します。特権のない起動 (CREDENTIAL) は Windows 専用ヘッダーへ分けます。
- ➖ C: 現在の形を保ち、Linux の logon と CREDENTIAL を PAM で埋めます。
- ➖ D: 現状のままにします。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全、両 OS で同じ意味の共通面 (規範「単一プラットフォーム専用 API はヘッダー全体で限定する」)、最終像の簡潔さを、変更量の抑制より優先しました。  
理由: 両 OS に共通する実体は「特権を持つ呼び出し元が、指定したユーザーとして起動する」だけで、案 A の共通面はそれと一致します。共通の関数は両 OS で必ず実装され、「呼べるが必ず失敗する API」がなくなります。パスワードを受け取る関数が共通面から消え、Linux へのパスワードの経路と libpam の依存が生まれないため、安全の面でも有利です。PAM は Linux に新しい起動の能力を加えず (root のサービスは `from_id` で足ります)、加えるのは認証だけです。認証は起動用のトークンの取得とは別の責務で、世間の基盤ライブラリにも前例がありません。利用者がいないため、破壊的な変更の影響は cplat の中に閉じます。  
重要な制約: Windows でパスワードによるログオンを使う利用側は、`#if defined(PLATFORM_WINDOWS)` と Windows 専用ヘッダーを使います。これは OS の能力の差をそのまま表すもので、利用側が実行時の UNSUPPORTED で分岐する現状より明確です。将来 Linux でパスワードの検証が要る利用者が現れた場合は、起動用のトークンとは別の認証の API として新しい案件で検討します (前版の PAM の調査は、そのときの資料に使えます)。B を選ぶ場合は、PAM の細部 (サービス名、会話関数、呼び出しの段階、結果の対応、リンク、mock、CI) の Q を次の版で追加します。案件名 (PAM によるパスワードの検証) は、A を選ぶ場合に実態と合わなくなります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-002](#q-002-windows-だけの資格の機能の扱い)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](#q-004-起動ユーザーの指定の形)、[Q-006](#q-006-セッションのトークンの昇格の指定)、[Q-009](#q-009-案件名と-h1-の扱い)

### Q-002 Windows だけの資格の機能の扱い

**Status**

解決済み

**Question**

[Q-001](#q-001-資格の-api-のパッケージとしての形) で A を選ぶ場合、Windows だけが持つ資格の機能 (パスワードによるログオン、セッション向けのログオンと S4U、資格情報による起動) を、どの範囲で残しますか。

**Context**

- **対象の機能**: 次の 4 つです (昇格したトークンは [Q-006](#q-006-セッションのトークンの昇格の指定) で扱います)。
    1. パスワードによるログオン (`LogonUserW`。[account_token_windows.c](../../../prod/libsrc/cplat/account/account_token_windows.c) の 125 行目)
    2. セッション向けのパスワードによるログオン (LSA でログオン SID を加える。[session_windows.c](../../../prod/libsrc/cplat/session/session_windows.c) の 344 行目、[account_lsa_windows.c](../../../prod/libsrc/cplat/account/account_lsa_windows.c) の 190 行目)
    3. セッション向けの S4U ログオン (`cplat_session_token_from_id`)
    4. 資格情報による起動 (`CreateProcessWithLogonW`。[process.c](../../../prod/libsrc/cplat/runtime/process.c) の 3727〜3800 行目)
- **ユーザーの過去の決定**: 元の案件で、ユーザーは資格情報による起動を「提供します (一般ユーザーのプロセスからの起動にも対応します)」と回答しました ([元の案件の Q-009](261130-cplat-account-session-discussion.md#q-009-資格情報を指定する起動の提供))。セッション向けの S4U ログオンも、推奨ではない A (含める) を選んでいます ([LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式) の経緯の [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得))。機能仕様の `CPLAT-SESSION-FUNC-004` は、Windows の機能として要件にしています ([session.md](../../functional-spec/session.md) の 27 行目)。
- **残す理由になる事実**: Windows の `from_id` (S4U) のトークンは、ネットワーク資源、DPAPI、EFS へのアクセスに制約があり (account_token.h の 21〜24 行目)、この制約を避ける手段はパスワードによるログオンだけです。特権のない一般ユーザーから別ユーザーとして起動する手段は、資格情報による起動だけです。Windows の実装とテストはすでにあります。
- **Linux で実装しない理由**: 3 は、Windows ではログオン SID を加えることで他のユーザーのウィンドウ ステーションへの描画を OS が許します。Linux には相当する仕組みがなく、Wayland のソケットは `/run/user/<uid>` (所有者だけが読める) にあり、X11 は所有者の xauth のクッキーを要します (調査役 (Fable) の見立て。実機では確かめていません)。root がこれを迂回すると、セッションの分離を壊す独自の仕様になります。
- **機能仕様への影響**: B と C は要件の削除を伴います (`CPLAT-ACCOUNT-FUNC-004` の Windows の名前とパスワード、`CPLAT-SESSION-FUNC-004`)。A は要件の内容を変えず、[account.md](../../functional-spec/account.md) の 70 行目と [session.md](../../functional-spec/session.md) の 76〜77 行目の Linux の列を「非対応を返します」から「提供しません (Windows 専用の API)」へ直すだけです。
- **調査役 (Fable) の見立て**: 1 と 4 は移設を推奨し、2 と 3 は「削除でも筋は通る」としました。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 4 つとも Windows 専用ヘッダーへ移して残します。
- ➖ B: パスワードによるログオンと資格情報による起動 (1 と 4) だけを残し、セッション向けのログオンと S4U (2 と 3) は削除します。
- ➖ C: 4 つとも削除します (必要になった時点で、新しい案件で追加します)。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: ユーザーが示した要求 (元の案件の Q-009 と Q-023 の回答) を保つことを、公開面の最小化より優先しました。  
理由: 4 つとも、Windows で別の手段では代えられない能力 (S4U の制約のないトークン、特権のない起動、他のユーザーへのセッションの描画の許可) で、ユーザーが明示して範囲に含めたものです。Windows 専用ヘッダーへ移せば、共通面の簡潔さ ([Q-001](#q-001-資格の-api-のパッケージとしての形) の A) と両立します。  
重要な制約: パスワードを受け取る公開関数は Windows に残ります。利用者がいない機能を保守し続けることになるため、公開面を最小にしたい場合は C を選んでください。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)、[Q-005](#q-005-資格情報による起動の-windows-専用の関数の形)

### Q-003 Windows 専用ヘッダーの配置と関数名

**Status**

解決済み

**Question**

Windows 専用の資格の機能を、どのヘッダーと関数名で公開しますか。

**Context**

- **前例**: `cplat/runtime/process_priority_windows.h` は、ヘッダー名に `_windows` を付け、関数名も `cplat_process_priority_windows_set_class` のように同じ接頭辞を持ちます ([process_priority_windows.h](../../../prod/include/cplat/runtime/process_priority_windows.h) の 147 行目)。mock_cplat と exportTest は、このヘッダーの関数を `#if defined(PLATFORM_WINDOWS)` の中で扱います (Q-001 の Context)。
- **各案の具体例**:

```c
/* 案 A: モジュールごとの _windows.h。関数名もヘッダー名を接頭辞にする (前例と同じ) */
/* cplat/account/account_token_windows.h */
int cplat_account_token_windows_logon(const char *name, const char *password,
                                      cplat_account_token **token_out, cplat_error *detail_out);
/* cplat/session/session_windows.h */
int cplat_session_windows_token_open_elevated(const cplat_session_id *session_id,
                                              cplat_account_token **token_out, cplat_error *detail_out);
int cplat_session_windows_token_logon(const cplat_session_id *session_id, const char *name, const char *password,
                                      cplat_account_token **token_out, cplat_error *detail_out);
int cplat_session_windows_token_from_id(const cplat_session_id *session_id, const cplat_account_id *id,
                                        cplat_account_token **token_out, cplat_error *detail_out);
/* cplat/runtime/process_windows.h (Q-005) */
int cplat_process_windows_start_with_logon(const cplat_process_windows_logon_options *options,
                                           cplat_process **process_out, cplat_error *detail_out);
```

```c
/* 案 B: ヘッダーだけを分け、関数名は現在のまま (調査役 (Fable) の案) */
/* cplat/account/account_token_windows.h */
int cplat_account_token_logon(const char *name, const char *password,
                              cplat_account_token **token_out, cplat_error *detail_out);
/* cplat/session/session_windows.h */
int cplat_session_token_open_user_elevated(...);
int cplat_session_token_logon(...);
int cplat_session_token_from_id(...);
/* cplat/runtime/process_logon_windows.h */
int cplat_process_start_with_logon(...);
```

- **ソースの配置**: 実装はすでに `*_windows.c` に分かれており (account_token_windows.c、session_windows.c、process.c の Windows の部分)、ファイルの構成は変わりません。Linux の UNSUPPORTED を返す 4 つの関数 (account_token_linux.c の 80〜94 行目、session_linux.c の 329〜368 行目) と、その mock、テストを削除します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) モジュールごとの `_windows.h` に置き、関数名もヘッダー名を接頭辞にします (`cplat_account_token_windows_logon` など)。
- ➖ B: ヘッダーだけを分け、関数名は現在の名前を保ちます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 既存の前例 (process_priority_windows.h) との統一と、呼び出し箇所で片側専用と分かることを優先しました。  
理由: 関数名だけで Windows 専用と分かり、利用側の `#if` の外へ誤って書いた場合も、名前から誤りに気付けます。前例と同じ規則なら、mock_cplat と exportTest の書き方もそのまま使えます。  
重要な制約: 名前が長くなります。B は既存の名前を保てますが、共通の `cplat_session_token_open_user` と Windows 専用の `cplat_session_token_logon` が同じ接頭辞になり、名前から区別できません。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-002](#q-002-windows-だけの資格の機能の扱い)、[Q-005](#q-005-資格情報による起動の-windows-専用の関数の形)

### Q-004 起動ユーザーの指定の形

**Status**

解決済み

**Question**

[Q-001](#q-001-資格の-api-のパッケージとしての形) で A を選び、CREDENTIAL を共通の `cplat_process_options` から外す場合、起動ユーザーの指定 (`identity`) をどの形にしますか。

**Context**

- **現状**: `cplat_process_identity` は `kind`、`flags`、`token`、`name`、`password` の 5 項目で、kind ごとに使う項目の表と排他の検証があります ([process.h](../../../prod/include/cplat/runtime/process.h) の 174〜205 行目、[process.c](../../../prod/libsrc/cplat/runtime/process.c) の 1557〜1598 行目)。CREDENTIAL を外すと、残るのは「現在のユーザー」と「トークン」の 2 つで、`token` が NULL かどうかで区別できます。
- **セッション上の起動との関係**: `cplat_session_process_options` は `cplat_process_options` を埋め込み、`process.identity` がゼロであることを `memcmp` で確かめています ([session_linux.c](../../../prod/libsrc/cplat/session/session_linux.c) の 375〜385 行目)。
- **各案の具体例**:

```c
/* 案 A: 構造体を残して kind を廃止する。token が NULL なら現在のユーザー */
typedef struct cplat_process_identity
{
    const cplat_account_token *token; /**< NULL は現在のユーザー。所有権は移動しません。 */
    unsigned int flags;               /**< CPLAT_PROCESS_IDENTITY_FLAG_*。token が NULL なら 0。 */
    unsigned int pad;                 /**< 0 を指定する。 */
} cplat_process_identity;
options.identity.token = token;
```

```c
/* 案 B: 構造体を廃止し、cplat_process_options の直下に置く (調査役 (Fable) の案) */
const cplat_account_token *user_token; /**< NULL は現在のユーザー。 */
unsigned int user_flags;               /**< CPLAT_PROCESS_USER_FLAG_LOAD_ENVIRONMENT。 */
options.user_token = token;
```

```c
/* 案 C: kind を残し、CURRENT と TOKEN の 2 値にする */
options.identity.kind  = CPLAT_PROCESS_IDENTITY_TOKEN;
options.identity.token = token;
```

- **調査役 (Fable) の見立て**: 簡素化を推奨し、形は B を示しました。kind を残す C の論拠として「将来 Linux に PAM などを足す場合も ABI を保って拡張しやすい」を挙げつつ、退けています。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 構造体を残して `kind` を廃止し、`token` が NULL なら現在のユーザーとします。
- ➖ B: 構造体を廃止し、`cplat_process_options` の直下に `user_token` と `user_flags` を置きます。
- ➖ C: `kind` を残し、CURRENT と TOKEN の 2 値にします。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 指定の誤りを起こせない形 (安全) と、セッション上の起動の検証の簡潔さを優先しました。  
理由: kind と項目の排他がなくなり、「kind と token の食い違い」という誤りの種類が消えます。構造体を残すと、起動ユーザーに関する項目がまとまり、セッション上の起動は今までどおり `identity` 全体がゼロかを確かめるだけで済みます。B も同じ簡素さですが、セッション上の起動で 2 項目を個別に確かめる必要があります。C は、2 値のために kind と token の整合の検証を残します。  
重要な制約: 構造体の大きさと項目が変わるため、利用側は再コンパイルが要ります (process.h の 223 行目の既存の注記のとおり)。利用者はゼロ初期化だけで、ソースの変更は要りません。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-005](#q-005-資格情報による起動の-windows-専用の関数の形)

### Q-005 資格情報による起動の Windows 専用の関数の形

**Status**

解決済み

**Question**

[Q-002](#q-002-windows-だけの資格の機能の扱い) で資格情報による起動 (`CreateProcessWithLogonW`) を残す場合、Windows 専用の起動の関数を、どの引数の形にしますか。

**Context**

- **現状の制約**: 資格情報による起動は、子孫の管理とシェルへの回送と組み合わせられず ([process.c](../../../prod/libsrc/cplat/runtime/process.c) の 4231〜4235 行目、process.h の 335 行目)、継承するハンドルの一覧を渡せず、コマンド ラインは 1024 文字までです (process.h の 289〜292 行目)。フラグ LOAD_USER_ENVIRONMENT は `LOGON_WITH_PROFILE` になります (process.h の 285 行目)。
- **前例**: セッション上の起動は、専用の構造体に `cplat_process_options` を埋め込み、`identity` がゼロであることを求めます (session.h の 94〜104 行目)。
- **各案の具体例**:

```c
/* 案 A: セッション上の起動と同じく、専用の構造体に埋め込む */
typedef struct cplat_process_windows_logon_options
{
    const char *name;              /**< ユーザー名 (UTF-8)。書式は cplat_account_token_windows_logon と同じ。 */
    const char *password;          /**< パスワード (UTF-8)。空文字列は可。 */
    unsigned int flags;            /**< CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE。 */
    unsigned int pad;              /**< 0 を指定する。 */
    cplat_process_options process; /**< identity はゼロ、termination_scope は直接の子だけにする。 */
} cplat_process_windows_logon_options;
int cplat_process_windows_start_with_logon(const cplat_process_windows_logon_options *options,
                                           cplat_process **process_out, cplat_error *detail_out);
```

```c
/* 案 B: 共通の options と、資格情報を引数で受け取る (調査役 (Fable) の案) */
int cplat_process_windows_start_with_logon(const cplat_process_options *options, const char *name,
                                           const char *password, unsigned int flags,
                                           cplat_process **process_out, cplat_error *detail_out);
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) セッション上の起動と同じく、`cplat_process_options` を埋め込んだ専用の構造体で受け取ります。
- ➖ B: 共通の `cplat_process_options` と、名前、パスワード、フラグを引数で受け取ります。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 同じパッケージの中の前例 (セッション上の起動) との統一を優先しました。  
理由: 「共通の起動の指定に、経路に固有の指定を加える」という同じ構造を、セッション上の起動と同じ形で表せます。項目を増やす場合も引数の並びが変わりません。  
重要な制約: B は呼び出しが短くなりますが、引数が 6 つになり、セッション上の起動と形が異なります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-002](#q-002-windows-だけの資格の機能の扱い)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](#q-004-起動ユーザーの指定の形)、[Q-010](#q-010-資格情報による起動でのシェルへの回送の扱い)

### Q-006 セッションのトークンの昇格の指定

**Status**

解決済み

**Question**

`cplat_session_token_open_user()` の昇格の指定 (`cplat_session_token_elevation`) を、どう扱いますか。

**Context**

- **現状**: 引数 `elevation` に LIMITED と ELEVATED を指定します。Linux の ELEVATED は `CPLAT_ERR_UNSUPPORTED` です ([session.h](../../../prod/include/cplat/session/session.h) の 82〜86 行目と 186〜191 行目、[session_linux.c](../../../prod/libsrc/cplat/session/session_linux.c) の 272〜278 行目)。UAC の分割されたトークンは、Linux に概念がありません。
- **安全の面**: 昇格したトークンで起動すると、UAC の確認画面を経ずに管理者権限の GUI が起動します (session.h の 20 行目)。
- **各案の具体例**:

```c
/* 案 A: 共通の関数から引数を外し、昇格版は Windows 専用ヘッダーの関数にする */
int cplat_session_token_open_user(const cplat_session_id *session_id,
                                  cplat_account_token **token_out, cplat_error *detail_out);
#if defined(PLATFORM_WINDOWS)
int cplat_session_windows_token_open_elevated(const cplat_session_id *session_id,
                                              cplat_account_token **token_out, cplat_error *detail_out);
#endif /* PLATFORM_WINDOWS */
```

```c
/* 案 B: 現在のまま。Linux の ELEVATED は UNSUPPORTED */
cplat_session_token_open_user(&session_id, CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED, &token, &detail);
```

- **調査役 (Fable) の見立て**: A を推奨しました。危険な操作を名前で目立たせられる点も挙げています。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 共通の関数から引数を外し、昇格したトークンの取得は Windows 専用ヘッダーの関数にします。`cplat_session_token_elevation` は削除します。
- ➖ B: 現在のまま、引数で指定し、Linux の ELEVATED は `CPLAT_ERR_UNSUPPORTED` を返します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: [Q-001](#q-001-資格の-api-のパッケージとしての形) と同じ原則 (共通面に実行時の UNSUPPORTED を置かない) と、安全 (確認画面を経ない昇格を名前で明示) を優先しました。  
理由: 共通の関数は両 OS で必ず成功しうる形になり、昇格という危険な操作は呼び出し箇所で目立ちます。  
重要な制約: Q-001 で A 以外を選ぶ場合は、この Q も B に合わせるのが自然です。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)

### Q-007 Linux のトークンの取得時の特権の確認

**Status**

解決済み

**Question**

Linux の `cplat_account_token_from_id()` で、起動に要る特権を、取得の時点で確かめますか。

**Context**

- **現状の差**: Windows の `from_id` は、取得の時点で `SeTcbPrivilege` を要し、なければ `CPLAT_ERR_PERMISSION_DENIED` を返します (account_token.h の 130〜133 行目)。Linux の `from_id` は特権なしで成功し (同じファイルの 125 行目と 131 行目)、特権の不足は起動の時点で初めて分かります。
- **起動の時点の失敗の報告**: Linux で ID の切り替えに失敗した子プロセスは、標準エラー出力へ診断を書き、終了コード 127 で終わります ([process.c](../../../prod/libsrc/cplat/runtime/process.c) の 2255〜2280 行目、process.h の 282 行目)。`cplat_process_start()` は成功を返します。これは `execve()` の失敗 (同じファイルの 2355〜2380 行目) と同じ報告の方式で、資格の機能に限らない起動全体の契約です。
- **各案の具体例**:

```c
/* 案 A: 確かめない。起動の時点の判定を正本とし、必要な権限を文書に記載する */
```

```c
/* 案 B: 取得の時点で確かめる。root でなく、CAP_SETUID と CAP_SETGID もなければ PERMISSION_DENIED */
if (geteuid() != 0 && !has_effective_capability(CAP_SETUID, CAP_SETGID)) return CPLAT_ERR_PERMISSION_DENIED;
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 確かめません。必要な権限 (起動の時点) を `account_token.h` に記載します。
- ➖ B: 取得の時点で確かめ、特権がなければ `CPLAT_ERR_PERMISSION_DENIED` を返します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: OS の判定に任せること (判定の食い違いの回避) を優先しました。  
理由: 特権は取得の後に変わりえます (ケーパビリティの放棄、トークンを別のスレッドで使うなど)。取得の時点の確認は、起動の時点の失敗をなくせず、判定を 2 か所に持つことになります。  
重要な制約: 起動の時点の失敗が終了コード 127 でしか分からない点は、起動全体の契約の問題です。この案件では扱わず、親へ errno を返す方式 (CLOEXEC のパイプなど) の検討を残課題として記録することを提案します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-004](#q-004-起動ユーザーの指定の形)

### Q-008 受入確認の方法

**Status**

解決済み

**Question**

公開 API の移設と削除の受入を、どの範囲の確認で行いますか。

**Context**

- **影響範囲** ([Q-001](#q-001-資格の-api-のパッケージとしての形) で A の場合): 公開ヘッダー (account_token.h、process.h、session.h と新しい Windows 専用ヘッダー)、実装 (account、session、runtime の各ディレクトリ)、mock_cplat (`test/include/mock_cplat.h` と `test/libsrc/mock_cplat/account/`、`session/`)、exportTest、各テスト (`accountTokenLinuxTest`、`accountTokenWindowsTest`、`sessionLinuxTest`、`sessionWindowsTest`、`processTest`)、文書 (functional-spec の account.md と session.md、api-cheatsheet.md の 1159〜1250 行目、account-session-manual-verification.md)。ほかの app は資格の API を使わず、`cplat_process_options` もゼロ初期化だけのため、再コンパイル以外の変更は要りません。
- **Windows の確認**: 移設する機能の大半は Windows の実装です。Windows の cplat の全体のテストは約 3 時間かかります。
- **各案の具体例**:

```text
案 A: Linux は変更を含む最も狭いディレクトリで make と make test (prod/libsrc/cplat、test/libsrc/mock_cplat、上記の各テストと exportTest)。
      Windows は Windows 側のセッションへ、同じディレクトリの局所のビルドとテストを依頼する。最後に CI を 1 回実行する
案 B: Linux の局所のテストと CI だけで確かめる
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) Linux の局所のテスト、Windows 側のセッションでの局所のテスト、CI の 1 回の実行で確かめます。
- ➖ B: Linux の局所のテストと CI だけで確かめます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 変更の主体 (Windows の実装の移設) を直接確かめることを優先しました。  
理由: Windows 専用ヘッダーの `#if` の誤りや mock_cplat の Windows の部分の誤りは、Linux のビルドでは検出できません。局所のテストなら、全体のテスト (約 3 時間) を避けられます。  
重要な制約: 実機での手動の検証 (元の案件の BL-002) は、この案件の範囲に含めません。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)

### Q-009 案件名と H1 の扱い

**Status**

解決済み

**Question**

この案件の文書の H1 の案件名「cplat の PAM によるパスワードの検証」を、決定の内容 (PAM を導入しない) に合わせて改めますか。

**Context**

- **経緯と背景**: 最終仕様の点検で、H1 の案件名が決定の内容と食い違って見えることが分かりました。[Q-001](#q-001-資格の-api-のパッケージとしての形) の回答により、Linux に PAM は導入せず、資格の API の公開面を整理する案件になりました。最終仕様は第 1 章で「Linux に PAM は導入せず」「BL-001 は対策不要として閉じます」と明記しています (`261220-cplat-account-pam-verification-design.md` の 13〜19 行目)。
- **用語**: H1 は、文書の先頭のレベル 1 の見出し (`# ...`) です。文書の発行ツールのナビゲーションと目次、全文検索の題名に使われます。
- **案件名の由来**: 対策元の残課題の題名 (`261130-cplat-account-session-backlog.md` の BL-001「Linux での PAM によるパスワードの検証」) と、推進計画の案件 P13 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` の 185 行目「Linux の PAM によるパスワードの検証」) に合わせています。
- **スキルの規則**: agree-before-implement スキルは、同じ案件の生成物で共通の短い案件名を使うことと、更新の際に H1 の日付とファイル名の日付を変えないことを求めます。案件名そのものの変更は禁止していません。
- **各案の具体例**:

```text
案 A (推奨): 現在のまま
  # 261220 cplat の PAM によるパスワードの検証 全体管理 (検討、簡易 ADR、最終仕様も同じ案件名)
  ファイル名: 261220-cplat-account-pam-verification-*.md
```

```text
案 B: 作成済みの 4 文書と、これから作る残課題一覧の H1 の案件名を改める (日付とファイル名は維持)
  # 261220 cplat の資格の API の公開面の整理 全体管理 (例)
  ファイル名: 261220-cplat-account-pam-verification-*.md (変えない)
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 確立した案件名を保ちます。
- ✅ B: 作成済みの 4 文書と、これから作る残課題一覧の H1 の案件名を改めます (日付とファイル名は維持します)。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 最終像に照らしてより良い実装にするにあたり、案件名が変わったのであれば追従させる。

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:52:13 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 対策元と推進計画からの追跡のしやすさと、ファイル名との一致を優先しました。  
理由: 案件名は、対策元の BL-001 と推進計画の P13 の題名に対応しており、同じ語で検索して辿れます。ファイル名 (`pam-verification`) は案件の識別子として変えないため、B では H1 とファイル名の語が食い違います。PAM を導入しない決定は、最終仕様の第 1 章が冒頭で明記しています。  
重要な制約: B を選ぶと、H1 だけを見た読み手は内容を誤解しにくくなります。B の場合の新しい案件名は、回答の補足で指定してください。

**Assessment**

B を選択しました (推奨の案ではありません)。補足は「最終像に照らしてより良い実装にするにあたり、案件名が変わったのであれば追従させる」で、H1 の案件名を最終像に合わせて改め、ファイル名と日付は維持する趣旨と読みました。ほかの回答と矛盾しません。  
ただし、新しい案件名は補足に指定がありません。B の具体例の「cplat の資格の API の公開面の整理」には「(例)」と付けており、確定した名前ではありません。このため、新しい案件名を [Q-012](#q-012-最終像に合わせた新しい案件名) で確かめます。Q-012 の回答の後に解決済みにします。反映先は LADR-007 です。

**History**

- 2026-12-20 18:28:07 JST: [Q-012](#q-012-最終像に合わせた新しい案件名) の回答 (A) で新しい案件名が「cplat の資格の API の公開面の整理」に決まったため、未解決から解決済みにしました。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-012](#q-012-最終像に合わせた新しい案件名)

### Q-010 資格情報による起動でのシェルへの回送の扱い

**Status**

解決済み

**Question**

Windows 専用の `cplat_process_windows_start_with_logon()` で、`process.shell_route` (シェルへの回送) の指定を受け付けますか。

**Context**

- **経緯と背景**: 最終仕様の点検で、[Q-005](#q-005-資格情報による起動の-windows-専用の関数の形) の Context の記述が実装と食い違っていることが分かりました。Q-005 は「資格情報による起動は、子孫の管理とシェルへの回送と組み合わせられず (process.c の 4231〜4235 行目、process.h の 335 行目)」と書いています。最終仕様は、現行の実装に合わせて「`process.shell_route` は `cplat_process_start` と同じに扱います」としています (`261220-cplat-account-pam-verification-design.md` の 170〜173 行目)。どちらに従うかを確かめます。
- **用語**:
    - **シェルへの回送**: `cplat_process_options` の `shell_route` に `CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE` を指定すると、OS が直接実行できないファイルだけをシェル経由で実行します。Windows では、`argv[0]` がバッチ ファイル (`.bat`、`.cmd`) の場合に、システム ディレクトリの `cmd.exe` で実行します ([process.h](../../../prod/include/cplat/runtime/process.h) の 311〜326 行目)。
    - **コマンド文字列をシェルへ渡す入口**: `cplat_process_run_shell_sync()` のように、1 つの文字列をシェルに解釈させて実行する関数です。`shell_route` とは別の機能です。
- **確かめた事実**:
    - [process.c](../../../prod/libsrc/cplat/runtime/process.c) の 4231〜4235 行目が拒否するのは、子孫まで終了させる指定 (`CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS`) と、コマンド文字列をシェルへ渡す入口 (`shell_command != NULL`) の 2 つだけです。
    - 資格情報による起動の `start_with_credential()` (同じファイルの 3727 行目) は、3752 行目で `build_launch_command_line(options, NULL, &res)` を呼びます。この関数は、`cplat_process_start()` の経路と同じく、バッチ ファイルを `shell_route` が NON_EXECUTABLE_FILE のときだけ固定の `cmd.exe` 経由のコマンド ラインにし、NEVER のときは `CPLAT_ERR_UNSUPPORTED` を返します (同じファイルの 2577〜2613 行目)。拒否する文字を含む引数は `CPLAT_ERR_INVALID_ARGUMENT` です。
    - process.h の 335 行目は、子孫の管理の節の制約で、シェルへの回送には触れていません。
    - したがって、Q-005 の「シェルへの回送と組み合わせられず」は、「コマンド文字列をシェルへ渡す入口と組み合わせられず」の誤りです。Q-005 の回答 (専用の構造体に `cplat_process_options` を埋め込む) は、この誤りに左右されません。
- **制約**: `cmd.exe` 経由の場合も、組み立てた後のコマンド ラインが 1024 文字 (終端を除く) を超えると `CPLAT_ERR_LIMIT_EXCEEDED` です (同じファイルの 3758〜3762 行目)。
- **各案の具体例**:

```c
/* 案 A (推奨): 受け付ける (現行の動作のまま)。cplat_process_start と同じ規則 */
options.process.argv = argv;                      /* argv[0] = "C:\\tools\\job.cmd" */
options.process.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE;
ret = cplat_process_windows_start_with_logon(&options, &process, &detail);
/* → システム ディレクトリの cmd.exe /d /s /c で、指定したユーザーとして起動する */
/* shell_route が NEVER なら CPLAT_ERR_UNSUPPORTED */
```

```c
/* 案 B: 拒否する。shell_route が NEVER 以外なら起動しない */
options.process.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE;
ret = cplat_process_windows_start_with_logon(&options, &process, &detail);
/* → CPLAT_ERR_INVALID_ARGUMENT (または CPLAT_ERR_UNSUPPORTED)。バッチ ファイルは起動できない */
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 受け付けます (現行の動作のまま)。バッチ ファイルは `shell_route` が NON_EXECUTABLE_FILE のときだけ固定の `cmd.exe` 経由で起動し、NEVER のときは `CPLAT_ERR_UNSUPPORTED` を返します。
- ➖ B: 拒否します。`shell_route` が NEVER 以外の場合は起動しません。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:52:13 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 埋め込んだ `cplat_process_options` の各項目を、`cplat_process_start` と同じ規則で扱うこと (Q-005 の回答の趣旨) と、現行の動作の維持を優先しました。  
理由: 現行の実装は、資格情報による起動でも `cplat_process_start` と同じ組み立ての関数を通り、固定の `cmd.exe` と拒否する文字の検査という安全策がそのまま働きます。B は、同じ構造体の項目に経路ごとの例外を 1 つ増やし、現在は起動できるバッチ ファイルを起動できなくします。  
重要な制約: B を選ぶ場合は、最終仕様の 170〜173 行目と、processTest の期待結果 (同じ文書の 308〜309 行目) を改めます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-005](#q-005-資格情報による起動の-windows-専用の関数の形) の回答 (`cplat_process_options` を埋め込んだ専用の構造体) と、最終仕様の現在の記載 (`process.shell_route` は `cplat_process_start` と同じに扱う) に一致し、最終仕様の変更は要りません。Q-005 の Context の「シェルへの回送と組み合わせられず」は「コマンド文字列をシェルへ渡す入口と組み合わせられず」の誤りとして扱い、簡易 ADR の LADR-003 の得られた事実を訂正します。反映先は LADR-003 です。

**Related**

[Q-005](#q-005-資格情報による起動の-windows-専用の関数の形)

### Q-011 fork の契約の案件との実装の順序

**Status**

解決済み

**Question**

同じファイルを変える案件 `261220-cplat-fork-child-contract` (fork の子の契約) と、この案件の実装を、どの順で行いますか。

**Context**

- **経緯と背景**: 3 案件の実装の順序 (IPC のテストの補完、この案件、接続相手のアカウントの案件) は、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序) で決まりました。fork の契約の案件は、その順序に含まれていません。fork の契約の案件の最終仕様は 2026-12-20 17:37 に承認済みで、IPC のテストの補完の案件の後に着手する予定です。この案件の最終仕様は「着手の直前に、fork の契約の案件が変更する 5 ファイルの反映状況を確かめ、反映済みの内容に重ねて変更します」と書き、どちらが先かを決めていません (`261220-cplat-account-pam-verification-design.md` の 353〜354 行目)。
- **重なる 5 ファイル** (`app/cplat/` 以下) と、各案件の変更:

| ファイル | fork の契約の案件 | この案件 |
| --- | --- | --- |
| `prod/include/cplat/runtime/process.h` | `cplat_process_run_sync()` と `cplat_process_run_shell_sync()` の戻り値に `CPLAT_ERR_UNSUPPORTED` を追加 | 起動ユーザーの指定から `kind`、`name`、`password` を外し、Windows 専用の機能を `process_windows.h` へ移す |
| `test/src/libcplatTest/runtime/processTest/processTest.cc` | 中継の 4 シナリオの役の表と本体を両 OS で共通にし、Linux の `EXPECT_EXIT` の 4 テストを廃止 | 起動経路と入力検査のテストを新しい指定に合わせる |
| `docs/functional-spec/runtime.md` | 終了処理の状態を子プロセスへ引き継がない前提を追記 | 起動ユーザーの指定の記載を改める |
| `docs/api-cheatsheet.md` | fork の子での振る舞いを追記 | 資格の API の逆引きを改める |
| `docs/account-session-manual-verification.md` | 付録の `cplatverify` に `service-events` を追加し、`service-sample` の参照を除く | 掲載コードを新しい API に合わせる |

- **各案の順序**:

```text
案 A (推奨): IPC のテストの補完 → fork の契約 → この案件 → 接続相手のアカウント
案 B: IPC のテストの補完の後、fork の契約とこの案件を並行して進める。
      重なる 5 ファイルは、着手の直前に相手の反映状況を確かめて重ねる (同時には変えない)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) fork の契約の案件の完了の後に、この案件の実装を始めます。
- ➖ B: 並行して進め、重なる 5 ファイルは着手の直前に反映状況を確かめて重ねます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:52:13 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 同じファイルを 2 つの案件で同時に変えないこと (この案件の最終仕様の 355 行目) と、承認済みで先に予定した案件を先に終えることを優先しました。  
理由: `processTest.cc` は、fork の契約の案件で役の表と本体の構成が大きく変わります。その後にこの案件の起動経路のテストを重ねれば、構成の変わったファイルを一度だけ読み直せば済みます。B は、5 ファイルのどれかで相手の作業を待つ区間が生じ、待ちと重ね直しの確認が増えます。  
重要な制約: A では、接続相手のアカウントの案件の着手も、fork の契約の案件の完了まで待ちます。

**Related**

[261220-cplat-account-of-peer-and-owner-security-discussion.md の Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序)、`261220-cplat-fork-child-contract-design.md`

**Assessment**

A を選択しました (推奨の案です)。補足はありません。実装の順序は、IPC のテストの補完、fork の契約、この案件、接続相手のアカウントの順になります。`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-016 で決まった 3 案件の順序 (IPC のテストの補完、この案件、接続相手のアカウント) と矛盾せず、その間に fork の契約の案件が入ります。最終仕様の「作業の順序と受入条件」の節の、どちらが先かを決めていない記載を改めます。反映先は LADR-006 です。

### Q-012 最終像に合わせた新しい案件名

**Status**

解決済み

**Question**

[Q-009](#q-009-案件名と-h1-の扱い) の回答で改める H1 の案件名を、どの名前にしますか。

**Context**

- **経緯と背景**: Q-009 の回答は B (H1 の案件名を改め、ファイル名と日付は維持する) で、補足は「最終像に照らしてより良い実装にするにあたり、案件名が変わったのであれば追従させる」でした。新しい案件名の指定はなく、Q-009 の B の具体例の名前には「(例)」と付けていたため、名前を確かめます。
- **変える範囲**: 作成済みの 4 文書 (全体管理、検討、簡易 ADR、最終仕様) と、これから作る残課題一覧の H1 の案件名です。ファイル名 (`261220-cplat-account-pam-verification-*.md`)、H1 の先頭の日付、検討 ID は変えません。
- **最終像の要点** (簡易 ADR の LADR-001 から LADR-004): 両 OS の共通面は起動ユーザーの指定をトークンに一本化し (`kind` を廃止)、名前とパスワードによるログオンと起動、セッション向けの別ユーザーの資格、昇格したトークンの取得は、モジュールごとの Windows 専用ヘッダー (`account_token_windows.h`、`session_windows.h`、`process_windows.h`) へ移します。Linux に PAM は導入しません。
- **スキルの規則**: H1 は `# yymmdd 簡潔な案件名 <文書種別>` の形で、日付と文書種別を含めておおむね 30〜35 文字以内に収め、5 種類の生成物で同じ案件名を使います。
- **各案の具体例** (括弧内は、日付と文書種別を含めた文字数):

```text
案 A (推奨): # 261220 cplat の資格の API の公開面の整理 全体管理 (34 文字。残課題一覧は 35 文字)
案 B:        # 261220 cplat の起動ユーザーの指定のトークンへの統一 全体管理 (37 文字。残課題一覧は 38 文字)
案 C:        # 261220 cplat の Windows 専用の資格の API の分離 全体管理 (42 文字。残課題一覧は 43 文字)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 「cplat の資格の API の公開面の整理」にします。
- ➖ B: 「cplat の起動ユーザーの指定のトークンへの統一」にします。
- ➖ C: 「cplat の Windows 専用の資格の API の分離」にします。
- ➖ D: その他 (補足に案件名を記入してください)
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 18:22:19 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 最終像の全体 (共通面と Windows 専用面の両方) を 1 つの名前で表すことと、H1 の長さの基準を優先しました。  
理由: A は、共通面のトークンへの一本化と Windows 専用ヘッダーへの分離の両方を「公開面の整理」で表し、決定の中心の LADR-001 の題名 (資格の API の公開面) と同じ語です。B は共通面の変更だけを表し、Windows 専用ヘッダーへの移設が名前から読めません。C は移設だけを表し、`kind` の廃止が読めないうえ、文字数の基準を超えます。  
重要な制約: どの案でも、ファイル名の `pam-verification` と H1 の語は一致しません。対策元の BL-001 と推進計画の P13 からは、ファイル名で辿れます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-009](#q-009-案件名と-h1-の扱い) の B (H1 の案件名を改め、ファイル名と日付は維持する) の新しい案件名が「cplat の資格の API の公開面の整理」に決まり、Q-009 も解決済みにします。H1 は「# 261220 cplat の資格の API の公開面の整理 全体管理」の形で、全体管理、検討、簡易 ADR、最終仕様の 4 文書を改め、これから作る残課題一覧にも同じ案件名を使います。ファイル名 (`261220-cplat-account-pam-verification-*.md`)、H1 の先頭の日付、検討 ID は変えません。決定の中心の LADR-001 の題名 (資格の API の公開面) と同じ語で、ほかの決定とも矛盾しません。反映先は LADR-007 です。

**Related**

[Q-001](#q-001-資格の-api-のパッケージとしての形)、[Q-009](#q-009-案件名と-h1-の扱い)
