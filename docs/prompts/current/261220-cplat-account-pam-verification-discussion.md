<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 12:45:00 JST
最終更新エージェント: claude code (Opus)
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-pam-verification-overview.md` (削除あり)
下流文書: `261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat の PAM によるパスワードの検証 検討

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

[Q-002](#q-002-windows-だけの資格の機能の扱い)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](#q-004-起動ユーザーの指定の形)、[Q-006](#q-006-セッションのトークンの昇格の指定)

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

[Q-002](#q-002-windows-だけの資格の機能の扱い)、[Q-003](#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](#q-004-起動ユーザーの指定の形)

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
