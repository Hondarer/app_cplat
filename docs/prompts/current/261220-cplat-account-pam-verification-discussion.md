<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 12:18:13 JST
最終更新エージェント: claude code (Opus)
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-pam-verification-overview.md` (削除あり)
下流文書: `261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat の PAM によるパスワードの検証 検討

## 明確化のための確認項目

### Q-001 利用の要求と想定する呼び出し元

**Status**

未回答

**Question**

Linux の PAM によるパスワードの検証を、どの利用の要求に基づいて提供しますか。

**Context**

- **経緯と背景**: 対策元の BL-001 (`261130-cplat-account-session-backlog.md`) は、本来あるべき姿を「Linux でも PAM でパスワードを検証してトークンを得られ、Windows と同じ呼び出しで別ユーザーとして起動できること」としています。どの app がこの機能を必要とするかは、BL-001 にも推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` の 185 行目、案件 P13) にも書かれていません。元の案件で見送った理由は「ユーザーが示した要求は Windows を対象としたもの」でした ([元の案件の Q-006](261130-cplat-account-session-discussion.md#q-006-linux-でのパスワードによるログオン))。
- **利用者の調査結果** (2026-12-20 の作業ツリー): `cplat_account_token_logon` と `CPLAT_PROCESS_IDENTITY_CREDENTIAL` を使うのは、cplat の実装、テスト、mock、文書だけです。ほかの app (porter、process-orchestration-sample など) からの呼び出しはありません。
- **BL-001 の記載と異なる点**: BL-001 は放置した場合のリスクを「Linux で、root 以外のプロセスから別ユーザーとして起動する手段がありません」としています。PAM でパスワードを検証できても、Linux で別ユーザーへ ID を切り替えるには、起動する側が root か `CAP_SETUID` と `CAP_SETGID` を持つ必要があります ([process.h](../../../prod/include/cplat/runtime/process.h) の 282 行目の TOKEN の行)。したがって PAM を入れても、root 以外のプロセスから別ユーザーとして起動する手段は生まれません。さらに、標準の `pam_unix` は、root 以外のプロセスからは呼び出し元自身のパスワードしか検証できません ([Q-010](#q-010-root-以外からの呼び出しの扱い))。
- **PAM を入れて得られること**: root で動くサービスが、受け取った名前とパスワードを OS の認証の設定 (`/etc/pam.d/`、LDAP や SSSD を含む) で検証し、検証できた場合だけそのユーザーとして子プロセスを起動できます。いまの Linux では、root のサービスは `cplat_account_token_from_id` でパスワードなしにトークンを得られますが、パスワードが正しいかを cplat で確かめる手段がありません。
- **各案の具体例**:

```c
/* 案 A、案 B: root のサービスが、受け取った資格情報を検証してから起動する (両 OS で同じ呼び出し) */
cplat_account_token *token = NULL;
int ret = cplat_account_token_logon(name, password, &token, &detail);
if (ret == CPLAT_OK)
{
    options.identity.kind  = CPLAT_PROCESS_IDENTITY_TOKEN;
    options.identity.token = token;
    ret = cplat_process_start(&options, &process);
}
```

```c
/* 案 C: 現状のまま。Linux の利用側は OS ごとに分岐する */
#if defined(PLATFORM_LINUX)
    /* 利用側が独自に PAM を呼び出すか、パスワードを検証せずに from_id を使う */
#endif
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 具体的な利用者はまだありません。両 OS の契約をそろえる最終形として提供し、想定する呼び出し元は root で動くサービスとします。
- [ ] B: 具体的な利用者があります (app と、呼び出し元の権限を補足に記入してください)。
- [ ] C: 利用の要求が出るまで着手しません。BL-001 は未着手のまま残します。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: cplat の理想の最終形を保つことと、両 OS で同じ呼び出しにすることを優先しました。  
理由: BL-001 の本来あるべき姿は、両 OS で同じ呼び出しで別ユーザーとして起動できることです。いまの Linux は、root のサービスでもパスワードを検証できず、利用側が OS ごとに分岐する必要があります。cplat は製造中の段階で、利用者が出る前に契約をそろえておくほうが、後から利用側を直すより変更が少なくなります。  
重要な制約: 想定する呼び出し元を root のサービスに限るのは、上の Context のとおり、Linux では ID の切り替えと他のユーザーのパスワードの検証がどちらも root を要するためです。一般ユーザーのプロセスから別ユーザーとして起動する用途 (Windows の `CreateProcessWithLogonW` に当たる用途) は、PAM を入れても Linux では実現できません。この用途が必要であれば、B を選んで補足に記入してください。

**Related**

[Q-002](#q-002-pam-で提供する公開関数の範囲)、[Q-010](#q-010-root-以外からの呼び出しの扱い)

### Q-002 PAM で提供する公開関数の範囲

**Status**

未回答

**Question**

Linux で PAM による検証を使う公開関数を、どの範囲にしますか。

**Context**

- **経緯と背景**: Linux でパスワードを受け取る公開 API は、次の 3 つで、いずれも `CPLAT_ERR_UNSUPPORTED` を返します。BL-001 の恒久対応案は、このうち 1 と 2 を対象にしています。
    1. `cplat_account_token_logon()` ([account_token.h](../../../prod/include/cplat/account/account_token.h) の 77〜81 行目、[account_token_linux.c](../../../prod/libsrc/cplat/account/account_token_linux.c) の 80〜94 行目)
    2. `cplat_process_start()` の `identity.kind` が CREDENTIAL の指定 ([process.h](../../../prod/include/cplat/runtime/process.h) の 257 行目と 283 行目、[process.c](../../../prod/libsrc/cplat/runtime/process.c) の 4228〜4240 行目)
    3. `cplat_session_token_logon()` ([Q-003](#q-003-cplat_session_token_logon-の扱い) で扱います)
- **Windows の CREDENTIAL の意味**: Windows の CREDENTIAL は `CreateProcessWithLogonW` で起動し、特権のない一般ユーザーのプロセスから別ユーザーとして起動するための経路です ([元の案件の Q-009](261130-cplat-account-session-discussion.md#q-009-資格情報を指定する起動の提供))。Linux で CREDENTIAL を提供する場合は、内部で 1 の検証を行ってから TOKEN と同じ経路で起動します。この経路も root か `CAP_SETUID` と `CAP_SETGID` を要するため、Windows の CREDENTIAL の目的 (一般ユーザーからの起動) は Linux では満たせません。
- **各案の具体例**:

```c
/* 案 A: 両方を提供する。Linux の CREDENTIAL は、内部で logon と同じ検証をしてから TOKEN の経路で起動する */
options.identity.kind     = CPLAT_PROCESS_IDENTITY_CREDENTIAL;
options.identity.name     = "alice";
options.identity.password = password;
ret = cplat_process_start(&options, &process); /* Linux: root なら起動。root でなければ PAM か ID の切り替えで失敗 */
```

```c
/* 案 B: cplat_account_token_logon だけを提供する。Linux の CREDENTIAL は UNSUPPORTED のまま */
ret = cplat_process_start(&options, &process); /* Linux: CPLAT_ERR_UNSUPPORTED */
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `cplat_account_token_logon()` と、`cplat_process_start()` の CREDENTIAL の指定の両方で、Linux でも PAM で検証します。
- [ ] B: `cplat_account_token_logon()` だけで提供し、CREDENTIAL の指定は Linux で `CPLAT_ERR_UNSUPPORTED` のままにします。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 両 OS で同じ呼び出しにすることを優先しました。  
理由: CREDENTIAL を UNSUPPORTED のまま残すと、利用側は Linux だけ `cplat_account_token_logon()` と TOKEN の組み合わせへ書き分ける必要があります。Linux の CREDENTIAL は、内部の検証と TOKEN の経路の組み合わせで実装でき、新しい OS の機能を要しません。  
重要な制約: Linux の CREDENTIAL は、起動する側が root か `CAP_SETUID` と `CAP_SETGID` を持つ場合だけ成功します。この差は `process.h` の表の CREDENTIAL の行に書き分けます。

**Related**

[Q-001](#q-001-利用の要求と想定する呼び出し元)、[Q-003](#q-003-cplat_session_token_logon-の扱い)

### Q-003 cplat_session_token_logon の扱い

**Status**

未回答

**Question**

Linux の `cplat_session_token_logon()` を、PAM で検証する対象に含めますか。

**Context**

- **BL-001 の記載と異なる点**: BL-001 はこの関数に触れていません。この関数も、名前とパスワードを受け取り、Linux では `CPLAT_ERR_UNSUPPORTED` を返します ([session.h](../../../prod/include/cplat/session/session.h) の 205〜234 行目、[session_linux.c](../../../prod/libsrc/cplat/session/session_linux.c) の 329〜346 行目)。
- **関連する現状**: パスワードを使わない対の関数 `cplat_session_token_from_id()` も、Linux では `CPLAT_ERR_UNSUPPORTED` です (同じファイルの 350〜368 行目)。Linux のセッション向けのトークンは、`cplat_session_token_open_user()` でセッションのユーザー自身のトークンにセッションの環境変数を持たせる経路だけです (session.h の 187〜190 行目)。
- **判断の影響**: 含める場合、セッションのユーザー以外のユーザーを、そのセッションの表示 (X11 や Wayland) へ起動する経路が Linux に生まれます。表示の接続の許可は表示サーバーの設定に依存し、cplat では保証できません。パスワードなしの対 (`from_id`) が UNSUPPORTED のままだと、パスワードの有無で提供の範囲が食い違います。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 含めません。Linux では、`cplat_session_token_from_id()` と同じく `CPLAT_ERR_UNSUPPORTED` のままにします。
- [ ] B: 含めます。PAM で検証してから、指定のセッションの環境変数を持たせたトークンを返します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存の対の関数との整合と、表示の接続の安全を優先しました。  
理由: パスワードなしの `from_id` を Linux で提供しない設計と食い違わずに済みます。ほかのユーザーのセッションの表示へ起動できるかは cplat の外の設定で決まり、成功を契約にできません。  
重要な制約: B を選ぶ場合は、`cplat_session_token_from_id()` を Linux で提供するかも、別の Q で確かめる必要があります。

**Related**

[Q-002](#q-002-pam-で提供する公開関数の範囲)

### Q-004 PAM の呼び出しの段階

**Status**

未回答

**Question**

トークンを得る処理で、PAM のどの段階まで呼び出しますか。

**Context**

- **経緯と背景**: PAM は、認証 (`pam_authenticate`)、アカウントの有効性の確認 (`pam_acct_mgmt`。期限切れ、ロック、ログイン禁止の時間帯など)、資格の設定 (`pam_setcred`。Kerberos のチケットなど)、セッションの開始と終了 (`pam_open_session` と `pam_close_session`。`pam_limits` の資源の上限、`pam_systemd` のセッションの登録、`pam_loginuid` など) の 4 つの段階を持ちます。BL-001 の恒久対応案は、最初の 2 つ (`pam_start()`、`pam_authenticate()`、`pam_acct_mgmt()`) を挙げています。
- **Windows との対応**: Windows の `LogonUserW` は、資格情報を検証し、ログオン セッションを作ってトークンを返します。アカウントの無効、期限切れのパスワード、ログオンの時間帯の制限は、`LogonUserW` が失敗として返します (see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-logonuserw)。Linux の 4 段階のうち、最初の 2 つがこの検証に当たります。
- **判断の影響**: セッションの開始は、子プロセスが終わるまで PAM のハンドルを保ち、終わった後に `pam_close_session` を呼ぶ必要があります。いまのトークンは uid、gid、補助グループなどの値の組で ([account_internal.h](../../../prod/include_internal/cplat/account/account_internal.h) の 43〜60 行目)、子プロセスの寿命と結び付いていません。
- **各案の具体例**:

```c
/* 案 A: 検証だけ。ハンドルは関数の中で閉じ、トークンは既存の uid からの組み立てで作る */
pam_start(service, name, &conv, &pamh);
ret = pam_authenticate(pamh, flags); /* flags は Q-021 で決めます */
if (ret == PAM_SUCCESS) ret = pam_acct_mgmt(pamh, flags);
pam_end(pamh, ret);
/* 成功時: getpwnam_r() で uid を求め、cplat_internal_account_token_create_from_uid() */
```

```c
/* 案 B: セッションまで開く。トークンが pam_handle_t を持ち、起動した子の終了後に閉じる */
pam_setcred(pamh, PAM_ESTABLISH_CRED);
pam_open_session(pamh, 0);
/* ... 子の終了後 ... */
pam_close_session(pamh, 0);
pam_setcred(pamh, PAM_DELETE_CRED);
pam_end(pamh, PAM_SUCCESS);
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 認証とアカウントの有効性の確認 (`pam_authenticate` と `pam_acct_mgmt`) だけを呼び出し、関数の中で `pam_end` します。
- [ ] B: A に加えて、資格の設定とセッションの開始と終了まで行います (トークンの寿命と子プロセスの寿命を結び付けます)。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存のトークンの契約 (値の組で、同じトークンを複数の起動に使える) を保つことを優先しました。  
理由: セッションの開始は、トークンと子プロセスの寿命の対応 (同じトークンで複数を起動した場合に何回開くか) を新たに決める必要があり、`account_token.h` の所有権の契約 (14〜19 行目) と合いません。検証の 2 段階で、Windows の `LogonUserW` が失敗として返す条件 (無効、期限切れ、時間帯) と同じ範囲を確かめられます。  
重要な制約: A では、`pam_limits` の資源の上限や `pam_systemd` のセッションの登録は、起動した子プロセスに適用されません。必要になった場合は、別の案件でセッションの API として検討します。

**Related**

[Q-005](#q-005-pam-のサービス名の決め方)、[Q-009](#q-009-トークンに格納するユーザーの決め方)

### Q-005 PAM のサービス名の決め方

**Status**

未回答

**Question**

`pam_start()` に渡すサービス名 (`/etc/pam.d/` のどの設定を使うか) を、どう決めますか。

**Context**

- **経緯と背景**: サービス名は、PAM が読む `/etc/pam.d/<サービス名>` の名前です。該当するファイルがない場合、PAM は `/etc/pam.d/other` を使います。BL-001 はサービス名に触れていません。
- **このマシン (Oracle Linux 8.10) の設定で確かめた事実**:
    - `/etc/pam.d/su` は `auth sufficient pam_rootok.so` を含みます。root が `su` のサービス名で検証すると、パスワードを確かめずに成功します。
    - `/etc/pam.d/other` は 4 段階とも `pam_deny.so` です。独自の名前で設定ファイルを置かない場合、検証は必ず失敗します。
    - `/etc/pam.d/login` は `auth substack system-auth`、`account required pam_nologin.so` などで、`pam_rootok` を含みません。
    - `system-auth` は RHEL 系の共通の設定で、Debian 系にはありません (Debian 系の共通の設定は `common-auth`)。
- **世間の事例**: 多くのデーモンは自分の名前をサービス名にします (`sshd`、`sudo`、`cockpit`、`polkit-1` など)。PostgreSQL は既定の名前 `postgresql` を持ち、設定 (`pam_service`) で変えられます。
- **調査役 (Fable) の見立てとの違い**: 調査役も、固定の独自の名前 `cplat` を既定にすることを推奨しました。Linux-PAM のアプリケーション開発者向けの手引きも「固定の名前が最も安全」としています (see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/doc/adg/Linux-PAM_ADG.xml)。一方で調査役は、PostgreSQL の `pamservice` のように、呼び出し側が名前を差し替えられる形も併せて持つことを勧めました。この文書の推奨は、差し替えを設けない A です。差し替えを設けると、呼び出し側が `su` や `runuser` (`/etc/pam.d/runuser` も `auth sufficient pam_rootok.so` だけ) を渡す誤用を cplat が防げないためです。調査役も、この誤用は文書で警告するしかないとしています。
- **各案の具体例**:

```c
/* 案 A: cplat の固定の名前。配布する側が /etc/pam.d/cplat を置く。なければ other (RHEL 系は拒否) */
pam_start("cplat", name, &conv, &pamh);
```

```text
# 案 A で配布する側が置く /etc/pam.d/cplat の例 (RHEL 系)
auth     substack  system-auth
account  required  pam_nologin.so
account  include   system-auth
```

```c
/* 案 B: 呼び出し側がサービス名を指定する関数を追加する (Linux だけが使う引数) */
int cplat_account_token_logon_service(const char *service, const char *name, const char *password,
                                      cplat_account_token **token_out, cplat_error *detail_out);
```

```c
/* 案 C: login の設定を使う。配布の作業は要らないが、login の方針 (nologin など) に従う */
pam_start("login", name, &conv, &pamh);
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) cplat の固定の名前 `cplat` を使います。配布する側が `/etc/pam.d/cplat` を置き、置かない場合は `other` の設定に従います。
- [ ] B: 呼び出し側がサービス名を指定する関数を追加します (既存の `cplat_account_token_logon()` は A または C の名前を使います)。
- [ ] C: `login` を使います。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全を最優先し、次に両 OS で同じ呼び出しにすることを優先しました。  
理由: 固定の独自の名前は、`su` の `pam_rootok` のような root を無条件に通す設定を誤って使う余地がありません。RHEL 系では、設定を置かない限り `other` の `pam_deny` で失敗するため、設定の漏れが「検証なしの成功」にならず「失敗」になります。公開関数の引数は両 OS で同じままです。  
重要な制約: Debian 系の `other` は共通の設定を取り込むため、設定を置かない場合も通常の認証で動きます。配布の手順 (設定ファイルの置き方) を、`docs/prerequisites.md` に記載する必要があります。利用側の app ごとに方針を分けたい要求があれば、B を選んでください。

**Related**

[Q-004](#q-004-pam-の呼び出しの段階)、[Q-019](#q-019-受入確認の方法)

### Q-006 パスワードの渡し方

**Status**

未回答

**Question**

パスワードを PAM へ、どの方法で渡しますか。

**Context**

- **経緯と背景**: PAM のモジュールは、アプリケーションが渡す会話関数 (`struct pam_conv`) を通してパスワードを問い合わせます。別の方法として、`pam_set_item(pamh, PAM_AUTHTOK, password)` で先に設定する方法があります。
- **このマシンの設定で確かめた事実**: `/etc/pam.d/system-auth` の `pam_unix.so` には `try_first_pass` が付いています。`try_first_pass` は、先に設定された `PAM_AUTHTOK` を使い、なければ会話関数で問い合わせます。この指定のない設定では、`PAM_AUTHTOK` を先に設定しても会話関数で問い合わせます。
- **パスワードの消去**: Windows の実装は、変換したパスワードを使用後に `cplat_secure_zero()` で消去しています ([account_token_windows.c](../../../prod/libsrc/cplat/account/account_token_windows.c) の 132〜134 行目)。会話関数の応答は、PAM が `free()` で解放するため、`malloc()` で確保して渡します。
- **各案の具体例**:

```c
/* 案 A: 会話関数で渡す。パスワードを伏せた問い合わせ (PAM_PROMPT_ECHO_OFF) に、複製を返す */
static int account_token_linux_conversation(int count, const struct pam_message **messages,
                                            struct pam_response **responses_out, void *context);
struct pam_conv conv = {account_token_linux_conversation, (void *)password};
```

```c
/* 案 B: PAM_AUTHTOK を先に設定する。try_first_pass などのない設定では、会話関数が別に要る */
pam_set_item(pamh, PAM_AUTHTOK, password);
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 会話関数で渡します。
- [ ] B: `PAM_AUTHTOK` を先に設定し、会話関数は問い合わせを失敗として返します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 設定に依存せずに動くことを優先しました。  
理由: 会話関数は PAM の標準の受け渡しで、モジュールの引数 (`try_first_pass` など) に依存しません。B は、`/etc/pam.d/` の設定によって検証が必ず失敗します。  
重要な制約: 会話関数が返す応答は PAM の所有になり、cplat の側では消去できません。Linux-PAM の `_pam_drop_reply` は応答を上書きしてから解放しますが、1.5.3 で「コンパイラの最適化で上書きが消えうる」として非推奨になり、後継の `pam_overwrite_string` に置き換わりました (see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/NEWS、see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/libpam/include/security/_pam_macros.h)。Oracle Linux 8 (1.3.1) と 9 (1.5.1) では、PAM へ渡した複製の消去は確実ではありません。cplat が消去するのは自分の作業用の複製だけとし、PAM へ渡した複製の消去は Linux-PAM に依存すると `account_token.h` に記載します。応答の配列と各文字列は `malloc()` で確保します (see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/doc/man/pam_conv.3.xml)。

**Related**

[Q-007](#q-007-会話関数が想定外の問い合わせを受けた場合)

### Q-007 会話関数が想定外の問い合わせを受けた場合

**Status**

未回答

**Question**

会話関数が、パスワード以外の入力を求められた場合に、どう応答しますか。

**Context**

- **経緯と背景**: 会話関数には、伏せた入力 (`PAM_PROMPT_ECHO_OFF`)、表示する入力 (`PAM_PROMPT_ECHO_ON`。ユーザー名や確認の文言など)、エラーの表示 (`PAM_ERROR_MSG`)、情報の表示 (`PAM_TEXT_INFO`) の問い合わせが来ます。2 要素認証のモジュール (ワンタイム パスワードなど) は、2 回目の伏せた入力を求めます。期限切れの通知などは、表示の問い合わせで来ます。
- **判断の影響**: cplat の API は 1 つのパスワードだけを受け取ります。2 回目の伏せた入力に同じパスワードを返すと、ワンタイム パスワードの欄へパスワードを送ることになります。
- **各案の具体例**:

```c
/* 案 A: 伏せた入力は 1 回だけパスワードを返す。2 回目の伏せた入力と、表示する入力は PAM_CONV_ERR。表示の問い合わせは空の応答で読み捨てる */
case PAM_PROMPT_ECHO_OFF: if (used) return PAM_CONV_ERR; /* 複製を返す */ used = 1; break;
case PAM_PROMPT_ECHO_ON:  return PAM_CONV_ERR;
case PAM_ERROR_MSG:
case PAM_TEXT_INFO:       /* 応答なし */ break;
```

```c
/* 案 B: 伏せた入力には毎回パスワードを返す */
case PAM_PROMPT_ECHO_OFF: /* 毎回、複製を返す */ break;
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 伏せた入力には 1 回だけパスワードを返し、2 回目の伏せた入力と表示する入力は `PAM_CONV_ERR` で失敗させます。表示の問い合わせは読み捨てます。
- [ ] B: 伏せた入力には毎回パスワードを返し、表示する入力は失敗させます。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全を優先しました。  
理由: パスワードを、別の目的の入力欄へ送らずに済みます。2 要素認証を求める設定では検証が失敗し、成功と誤ることはありません。  
重要な制約: 2 要素認証を設定したサービス名では、この関数は使えません。この制約を `account_token.h` に記載します。

**Related**

[Q-006](#q-006-パスワードの渡し方)、[Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応)

### Q-008 名前の書式の扱い

**Status**

未回答

**Question**

Linux で、`name` に `\` や `@` を含む名前を、どう扱いますか。

**Context**

- **経緯と背景**: Windows は `name` を `ドメイン\名前`、`名前@ドメイン` (UPN)、`名前` の 3 つの書式で解釈します ([account_token.h](../../../prod/include/cplat/account/account_token.h) の 59 行目と 82〜88 行目)。Linux のユーザー名には書式の規則がなく、SSSD や Winbind で参加したドメインのユーザーは `名前@ドメイン` や `ドメイン\名前` の名前を持つことがあります。
- **既存の Linux の API**: Linux の名前による検索は、「アカウント データベースに登録された名前だけ」を扱います ([機能仕様 account.md](../../functional-spec/account.md) の 48 行目)。
- **各案の具体例**:

```c
/* 案 A: そのまま PAM へ渡す。"user@example.com" も、登録された名前であれば検証される */
pam_start(service, name, &conv, &pamh);
```

```c
/* 案 B: Windows と同じ規則で分け、名前だけを渡す。"EXAMPLE\\alice" は "alice" として検証される */
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 書式を解釈せず、そのまま PAM へ渡します。
- [ ] B: Windows と同じ規則で分け、ユーザー名の部分だけを PAM へ渡します。
- [ ] C: `\` または `@` を含む名前を `CPLAT_ERR_INVALID_ARGUMENT` で拒否します。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存の Linux の名前の扱い (登録された名前だけ) との整合を優先しました。  
理由: 名前の解釈は、PAM と NSS (SSSD など) の設定が決めます。B は、別のドメインの同じ名前のユーザーを取り違えるおそれがあります。C は、ドメインに参加した Linux の正しい名前を拒否します。

**Related**

[Q-009](#q-009-トークンに格納するユーザーの決め方)

### Q-009 トークンに格納するユーザーの決め方

**Status**

未回答

**Question**

検証に成功した後、トークンへ格納するユーザーを、どの名前から求めますか。

**Context**

- **経緯と背景**: PAM のモジュールは、認証の途中でユーザー名 (`PAM_USER`) を書き換えることがあります (大文字と小文字の正規化、別名の解決など)。検証した名前と、トークンへ格納するユーザーが食い違うと、検証していないユーザーとして起動することになります。
- **既存の処理**: トークンは `cplat_internal_account_token_create_from_uid()` で uid から作ります ([account_token_linux.c](../../../prod/libsrc/cplat/account/account_token_linux.c) の 180〜229 行目)。名前から uid を求めるには `getpwnam_r()` を使います。testfw には `getpwnam_r` の mock があります (`framework/testfw/include/mock_pwd.h` の 17〜29 行目)。
- **各案の具体例**:

```c
/* 案 A: 検証の後の PAM_USER を使う */
const void *user = NULL;
pam_get_item(pamh, PAM_USER, &user);
getpwnam_r((const char *)user, &pw, buffer, size, &result);
cplat_internal_account_token_create_from_uid(pw.pw_uid, token_out, detail_out);
```

```c
/* 案 B: 呼び出し側が渡した name を使う */
getpwnam_r(name, &pw, buffer, size, &result);
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 検証の後の `PAM_USER` を `pam_get_item()` で得て、`getpwnam_r()` で uid を求めます。
- [ ] B: 呼び出し側が渡した `name` で、`getpwnam_r()` を呼び出します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 (検証したユーザーと起動するユーザーの一致) を優先しました。  
理由: PAM が検証したユーザーは、検証の後の `PAM_USER` です。調査役 (Fable) も、モジュールが名前を正規化することがあるため、認証の後に `PAM_USER` を読み直す手順を勧めました。ただし、他のプログラムの実装での確認はしておらず、一般的な作法としての見立てです。  
重要な制約: `getpwnam_r()` で該当がない場合 (PAM では検証できたが NSS に登録がない) の結果コードは、[Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応) の対応に含めます。

**Related**

[Q-004](#q-004-pam-の呼び出しの段階)、[Q-008](#q-008-名前の書式の扱い)

### Q-010 root 以外からの呼び出しの扱い

**Status**

未回答

**Question**

root 以外のプロセスから `cplat_account_token_logon()` を呼び出した場合を、どう扱いますか。

**Context**

- **経緯と背景**: 標準の `pam_unix` は、root 以外のプロセスでは `/etc/shadow` を読めないため、setuid のヘルパー `unix_chkpwd` (このマシンでは `/usr/sbin/unix_chkpwd`、`-rwsr-xr-x root`) で検証します。このヘルパーは、呼び出し元の実 uid の名前と異なるユーザーの検証を求められると、実 uid へ恒久的に特権を手放すため、自分以外のユーザーのパスワードは検証できません。期限の確認 (`chkexpiry`) も同じ処理の後にあるため、`pam_acct_mgmt` も他のユーザーでは失敗します。失敗の結果は `PAM_AUTH_ERR` で、パスワードの誤りと区別できません (see: https://raw.githubusercontent.com/linux-pam/linux-pam/v1.3.1/modules/pam_unix/unix_chkpwd.c、see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/modules/pam_unix/pam_unix.8.xml)。PostgreSQL の文書も、root でないサーバーでは `/etc/shadow` による PAM の認証が失敗すると記載しています (see: https://www.postgresql.org/docs/current/auth-pam.html)。この見立ては調査役 (Fable) の独立の調査と一致しました。照合したのは上流の v1.3.1 のソースで、Oracle Linux 8 の修正の入った版での実機の確認はしていません。SSSD や LDAP のモジュールは、root でなくても検証できる場合があります。
- **Windows との差**: Windows の `LogonUserW` は特別な権限を要しません ([account_token.h](../../../prod/include/cplat/account/account_token.h) の 92〜93 行目)。
- **各案の具体例**:

```c
/* 案 A: 事前に確かめず、PAM の結果に従う。pam_unix では他のユーザーは PAM_AUTH_ERR になる */
ret = pam_authenticate(pamh, 0);
```

```c
/* 案 B: 事前に確かめる。実効 uid が 0 でなく、自分以外の名前なら PAM を呼ばずに PERMISSION_DENIED */
if (geteuid() != 0 && 自分の名前と異なる) return CPLAT_ERR_PERMISSION_DENIED;
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 事前に確かめず、PAM の結果に従います。必要な権限を `account_token.h` に記載します。
- [ ] B: 実効 uid が 0 でなく、自分以外のユーザーの場合は、PAM を呼び出さずに `CPLAT_ERR_PERMISSION_DENIED` を返します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: OS の認証の設定に従うことを優先しました。  
理由: 検証できるかはモジュールが決め、cplat の事前の判定は SSSD などで検証できる場合まで拒否します。A でも、pam_unix で検証できない場合は失敗として返り、成功と誤ることはありません。  
重要な制約: A では、root 以外で自分以外を検証した場合に「パスワードの誤り」と同じ結果になり、権限の不足と区別できません。この点を `account_token.h` の「必要な権限」に記載します。

**Related**

[Q-001](#q-001-利用の要求と想定する呼び出し元)、[Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応)

### Q-011 PAM の結果と cplat の結果コードの対応

**Status**

未回答

**Question**

PAM の結果を、cplat の結果コードへどう対応させますか。

**Context**

- **経緯と背景**: Windows は、資格情報の誤り (`ERROR_LOGON_FAILURE`) を `CPLAT_ERR_PERMISSION_DENIED` にし、それ以外は Windows のエラーの変換に任せています ([account_token_windows.c](../../../prod/libsrc/cplat/account/account_token_windows.c) の 137〜146 行目)。`ERROR_LOGON_FAILURE` は、ユーザーが存在しない場合も返ります。cplat の結果コードは [result.h](../../../prod/include/cplat/base/result.h) の 95〜261 行目です。`CPLAT_ERR_AUTHENTICATION_FAILED` (260 行目) は、暗号の認証タグの検証の失敗を表します。
- **案 A の対応表**:

| PAM の結果 | 意味 | 案 A の結果コード |
| --- | --- | --- |
| `PAM_AUTH_ERR`、`PAM_USER_UNKNOWN`、`PAM_MAXTRIES` | 資格情報の誤り、ユーザーなし、試行の上限 | `CPLAT_ERR_PERMISSION_DENIED` |
| `PAM_ACCT_EXPIRED`、`PAM_NEW_AUTHTOK_REQD`、`PAM_PERM_DENIED`、`PAM_AUTHTOK_EXPIRED` | アカウントの期限切れ、パスワードの変更が必要、拒否 | `CPLAT_ERR_PERMISSION_DENIED` |
| `PAM_CONV_ERR` | 会話関数が応答しなかった ([Q-007](#q-007-会話関数が想定外の問い合わせを受けた場合)) | `CPLAT_ERR_UNSUPPORTED` |
| `PAM_BUF_ERR` | メモリの不足 | `CPLAT_ERR_OUT_OF_MEMORY` |
| `PAM_AUTHINFO_UNAVAIL`、`PAM_SYSTEM_ERR`、`PAM_ABORT`、その他 | 認証の情報源に届かない、設定の誤りなど | `CPLAT_ERR_UNKNOWN` |
| 検証の後の `getpwnam_r()` で該当なし ([Q-009](#q-009-トークンに格納するユーザーの決め方)) | PAM では検証できたが NSS に登録がない | `CPLAT_ERR_NOT_FOUND` |

- **調査役 (Fable) の見立てとの違い**: 調査役は、`PAM_CONV_ERR` を `CPLAT_ERR_UNKNOWN` に含めました。この文書の案 A は、`PAM_CONV_ERR` を `CPLAT_ERR_UNSUPPORTED` にしています。cplat の会話関数が `PAM_CONV_ERR` を返すのは、2 要素認証などの対応しない問い合わせを受けた場合 ([Q-007](#q-007-会話関数が想定外の問い合わせを受けた場合)) で、「この設定では非対応」を表すためです。ほかの対応は両者で一致しました。Windows の `ERROR_ACCOUNT_DISABLED` や `ERROR_PASSWORD_EXPIRED` が、いまの Windows の変換でどの結果コードになるかは未確認です。
- **案 B**: ユーザーなし (`PAM_USER_UNKNOWN`) を `CPLAT_ERR_NOT_FOUND` に分けます。ほかは案 A と同じです。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 上の表のとおり、資格情報とアカウントの拒否はすべて `CPLAT_ERR_PERMISSION_DENIED` にします。
- [ ] B: ユーザーなしだけを `CPLAT_ERR_NOT_FOUND` に分け、ほかは A と同じにします。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 (ユーザーの有無を漏らさない) と、Windows との結果の一致を優先しました。  
理由: Windows の `ERROR_LOGON_FAILURE` は、ユーザーなしとパスワードの誤りを区別しません。同じ扱いにすると、利用側の分岐が両 OS で同じになり、ユーザーの有無を推測する手掛かりも与えません。  
重要な制約: 期限切れなどを PERMISSION_DENIED にまとめるため、利用側が理由を区別するには、詳細エラー ([Q-012](#q-012-詳細エラーへの-pam-のドメインの追加)) を参照する必要があります。

**Related**

[Q-007](#q-007-会話関数が想定外の問い合わせを受けた場合)、[Q-009](#q-009-トークンに格納するユーザーの決め方)、[Q-012](#q-012-詳細エラーへの-pam-のドメインの追加)

### Q-012 詳細エラーへの PAM のドメインの追加

**Status**

未回答

**Question**

PAM の結果を詳細エラー (`cplat_error`) に格納するため、新しいドメインを追加しますか。

**Context**

- **経緯と背景**: `cplat_error` は、`domain`、`result`、`code` の組です ([error.h](../../../prod/include/cplat/base/error.h) の 501〜506 行目)。ドメインは、NONE、ERRNO、WINDOWS、SOCKET_ERRNO、WINSOCK、GAI の 6 つです (同じファイルの 82〜137 行目)。GAI は、errno とも Windows のエラーとも異なる番号体系 (`getaddrinfo()` の `EAI_*`) のために追加した前例です。PAM の結果 (`PAM_*`) も独自の番号体系です。
- **各案の具体例**:

```c
/* 案 A: ドメインを追加する (公開の列挙型への追加) */
CPLAT_ERROR_DOMAIN_PAM = 6 /**< PAM の結果 (PAM_*) を保持しています。 */
/* 期限切れの場合: detail = {CPLAT_ERROR_DOMAIN_PAM, CPLAT_ERR_PERMISSION_DENIED, PAM_ACCT_EXPIRED} */
```

```c
/* 案 B: 追加しない。PAM の失敗は空の詳細 (NONE) にする */
/* 期限切れの場合: detail = {CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0} */
```

- **判断の影響**: 案 A は、`cplat_error_get_cause()` などのドメインごとの分岐 ([error.c](../../../prod/libsrc/cplat/base/error.c) の 210、263、288 行目付近) と、文字列化、テストへの追加を伴います。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `CPLAT_ERROR_DOMAIN_PAM` を追加し、PAM の結果を `code` に格納します。
- [ ] B: 追加せず、PAM の失敗は空の詳細にします。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 診断の情報を失わないことを、変更量の抑制より優先しました。  
理由: [Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応) の案 A は、期限切れとパスワードの誤りを同じ結果コードにまとめます。理由を区別する手段は詳細エラーだけです。Windows では WINDOWS のドメインで `ERROR_ACCOUNT_EXPIRED` などを区別できるため、Linux でも同じ粒度にそろいます。GAI の前例と同じ形で追加できます。  
重要な制約: 公開の列挙型への追加は、Windows を含む `error.h`、`api-cheatsheet.md`、`cplat_error_*` の関数の分岐とテストに及びます。

**Related**

[Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応)

### Q-013 スレッド セーフの契約

**Status**

未回答

**Question**

Linux の `cplat_account_token_logon()` のスレッド セーフの契約を、どうしますか。

**Context**

- **経緯と背景**: いまの宣言は「本関数はスレッド セーフです」としています ([account_token.h](../../../prod/include/cplat/account/account_token.h) の 95〜96 行目)。PAM のハンドルは呼び出しごとに作りますが、`pam(3)` は「各スレッドが自分のハンドルを使う場合に限り、libpam はスレッド セーフ」としています (see: https://man7.org/linux/man-pages/man3/pam.3.html)。モジュール (pam_sss、pam_krb5、第三者のモジュールなど) のスレッド セーフについては、公式の文書に保証の記載がありません (調査役 (Fable) の調査でも見つかりませんでした)。
- **各案の具体例**:

```c
/* 案 A: cplat の中で、PAM の呼び出し (pam_start から pam_end まで) をプロセス全体で直列化する */
cplat_internal_mutex_lock(&s_pam_lock);
/* pam_start ... pam_end */
cplat_internal_mutex_unlock(&s_pam_lock);
```

```c
/* 案 B: 直列化しない。スレッド セーフはモジュールに依存すると記載する */
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) cplat の中で PAM の呼び出しを直列化し、スレッド セーフの契約を保ちます。
- [ ] B: 直列化せず、Linux ではモジュールに依存すると記載します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全と、両 OS で同じ契約にすることを優先しました。  
理由: 利用側は、OS とモジュールの組み合わせごとにスレッド セーフかを確かめずに済みます。  
重要な制約: 直列化すると、失敗時の遅延 ([Q-014](#q-014-失敗時の遅延の扱い)) の間、ほかのスレッドの検証も待ちます。

**Related**

[Q-014](#q-014-失敗時の遅延の扱い)

### Q-014 失敗時の遅延の扱い

**Status**

未回答

**Question**

検証の失敗時に PAM が入れる遅延を、どう扱いますか。

**Context**

- **経緯と背景**: `pam_unix` (`nodelay` の指定がない場合) や `pam_faildelay` は、検証の失敗時に数秒の遅延を入れます。総当たりの試行を遅くするためです。`pam_unix` は失敗時に `pam_fail_delay(pamh, 2000000)` (2 秒) を求め、実際の遅延は最大で 50% の幅でばらつくため、1〜3 秒になります。アプリケーションは `pam_set_item(pamh, PAM_FAIL_DELAY, 関数)` で、遅延を自分で処理する関数を登録できます (see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/doc/man/pam_fail_delay.3.xml)。
- **関連する副作用**: `pam_faillock` を設定したシステムでは、失敗の回数でアカウントがロックされます。cplat の呼び出しも、ログインの失敗と同じく数えられます。共通の設定を取り込むと、cplat の失敗で `login` や `sshd` のログインもロックされます。このマシンの `system-auth` と `password-auth` には `pam_faillock` の行はありません (see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/modules/pam_faillock/pam_faillock.8.xml)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) PAM の遅延に従い、失敗時に戻りが遅れることと、失敗が数えられることを `account_token.h` に記載します。
- [ ] B: `PAM_FAIL_DELAY` で遅延を打ち消す関数を登録し、すぐに戻します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 (総当たりの試行への抵抗) を優先しました。  
理由: 遅延と失敗の回数の制限は、システムの管理者が決めた方針です。cplat が打ち消すと、cplat を使うサービスがパスワードの総当たりの経路になります。  
重要な制約: 失敗時は、数秒の間、戻りません。

**Related**

[Q-013](#q-013-スレッド-セーフの契約)

### Q-015 libpam のリンク方式

**Status**

未回答

**Question**

`libcplat.so` から libpam を、どの方式で使いますか。

**Context**

- **経緯と背景**: BL-001 は「libpam を `LIBS` に加え、`docs/link-policy.md` に記載します」としています。前例の libsystemd は、`LIBS += systemd` で `libcplat.so` へ直接リンクし (`DT_NEEDED: libsystemd.so.0`)、`prod/cbin` へ同梱しません ([link-policy.md](../../link-policy.md) の 42〜45 行目、[makepart.mk](../../../prod/libsrc/cplat/makepart.mk) の 31〜41 行目)。`libcplat.so` は `dl` もリンクしています (40 行目)。
- **このマシンの事実**: 実行時の `libpam.so.0` は `pam` のパッケージ (`pam-1.3.1-40.0.1.el8_10`) にあり、`sudo` などが依存するため、通常の Linux に入っています。
- **各案の具体例**:

```make
# 案 A: 直接リンクする
LIBS += crypto_app dl stdc++ systemd pam
```

```c
/* 案 B: 初回の呼び出しで dlopen("libpam.so.0") し、関数を dlsym で得る。libpam がなければ UNSUPPORTED */
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) libsystemd と同じく、`LIBS += pam` で直接リンクします。
- [ ] B: 実行時に `dlopen()` で読み込みます。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存の前例 (libsystemd) との統一を優先しました。  
理由: libpam は libsystemd と同じく OS 標準のライブラリで、同梱の対象にしない扱いもそろいます。B は、関数の型を手で合わせる必要があり、mock の置き換え (override ヘッダーによる関数名の置き換え) とも合いません。  
重要な制約: A では、PAM を使わない利用側も `libpam.so.0` に依存します。

**Related**

[Q-016](#q-016-ビルド時の開発パッケージの検出)、[Q-018](#q-018-testfw-の-pam-の-mock-の構成)

### Q-016 ビルド時の開発パッケージの検出

**Status**

未回答

**Question**

PAM の開発パッケージ (ヘッダー `security/pam_appl.h` とリンク用の `libpam.so`) がない環境のビルドを、どう扱いますか。

**Context**

- **経緯と背景**: libsystemd は、`pkg-config --exists libsystemd` で検出し、見つからなければ `$(error ...)` で、導入するパッケージ名を示して止めます ([makepart.mk](../../../prod/libsrc/cplat/makepart.mk) の 31〜39 行目、testfw の `libsrc/mock_systemd/makepart.mk` も同じ)。
- **このマシンの事実**: `pam-devel` は未導入で、`/usr/include/security/` がありません。`pam-devel` は、Oracle Linux 8 では `ol8_baseos_latest` のリポジトリから入手できます (`dnf info pam-devel` で確認)。Oracle Linux 9 と 10 では AppStream のリポジトリにあります (see: https://yum.oracle.com/repo/OracleLinux/OL9/appstream/x86_64/index.html、see: https://yum.oracle.com/repo/OracleLinux/OL10/appstream/x86_64/index.html)。pkg-config のファイル (`pam.pc`) は Linux-PAM 1.5.2 で追加されたため、Oracle Linux 8 (1.3.1) と 9 (1.5.1) の `pam-devel` にはないと推定されます (see: https://raw.githubusercontent.com/linux-pam/linux-pam/master/NEWS。各 RPM のファイル一覧は未確認)。libsystemd と同じ `pkg-config --exists` の検出は、3 つの版で共通には使えません。
- **各案の具体例**:

```make
# 案 A: libsystemd と同じく、なければ止める。pam.pc に頼らず、ヘッダーの前処理で検出する
ifndef MAKEFW_SYNC_EVAL
    ifneq ($(shell echo '#include <security/pam_appl.h>' | $(CC) -E -x c - >/dev/null 2>&1 && echo 1),1)
        $(error PAM の開発ファイルが見つかりません。pam-devel または libpam0g-dev をインストールしてください)
    endif
endif
```

```text
案 B: なければ PAM を使わずにビルドし、Linux の logon は UNSUPPORTED のままにする (ビルドの構成で契約が変わる)
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) libsystemd と同じく、なければ導入するパッケージ名を示してビルドを止めます。検出は pkg-config ではなく、ヘッダーの有無で行います。
- [ ] B: なければ PAM を使わずにビルドし、`CPLAT_ERR_UNSUPPORTED` を返します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 前例との統一と、ビルドの構成で契約が変わらないことを優先しました。  
理由: B は、同じ版の cplat でもビルドした環境によって関数の結果が変わり、テストの期待値も分かれます。  
重要な制約: A では、CI のコンテナーと開発の環境 (WSL) に `pam-devel` が必要です ([Q-017](#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入))。導入までの間、Linux の cplat はビルドできません。

**Related**

[Q-015](#q-015-libpam-のリンク方式)、[Q-017](#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入)

### Q-017 CI コンテナーと WSL への pam-devel の導入

**Status**

未回答

**Question**

CI のコンテナー (Oracle Linux 8、9、10) と開発の環境 (WSL) へ、`pam-devel` をどう導入しますか。

**Context**

- **確かめた事実**: CI のコンテナーの定義 (`/home/user/oracle-linux-container/src/Dockerfile`、コミット `9c3c979`) のパッケージの一覧に `pam-devel` はありません。前例の `systemd-devel` は 186 行目にあります。WSL の環境は、同じイメージを基にします (`src/Containerfile.wsl` の 1〜2 行目、`ARG BASE_IMAGE`)。このマシン (WSL、Oracle Linux 8.10) にも `pam-devel` は入っていません。
- **書き込みの範囲**: `/home/user/oracle-linux-container` は、このリポジトリの外の別のリポジトリです。
- **各案の具体例**:

```dockerfile
# 案 A: Dockerfile のパッケージの一覧へ追加する (systemd-devel の隣)
        systemd-devel \
        pam-devel \
```

```text
案 B: 案 A に加え、イメージの再構築を待たずに、いまの WSL へ手動で導入する (sudo dnf install -y pam-devel)
```

**Answer**

選択方式: 単一選択

- [ ] A: Dockerfile のパッケージの一覧へ `pam-devel` を追加し、CI と WSL はイメージの更新で導入します。
- [ ] B: (推奨) A に加え、イメージの更新を待たずに、いまの WSL へ手動で導入します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: B  
優先した基準: 作業を止めないことと、環境の定義を正本にすることの両方を優先しました。  
理由: Dockerfile が CI と WSL の両方の正本で、そこへ追加すれば以後の環境にも入ります。イメージの更新には時間がかかるため、実装と局所テストの間は手動の導入で進めます。  
重要な制約: CI は、新しいイメージが使われるまで、Linux の cplat のビルドに失敗します。cplat の変更を push する前に、イメージの更新を済ませる順序が必要です。Windows 側のセッションへの依頼は要りません (Windows の cplat は PAM を使いません)。

**Related**

[Q-016](#q-016-ビルド時の開発パッケージの検出)

### Q-018 testfw の PAM の mock の構成

**Status**

未回答

**Question**

testfw に追加する PAM の mock を、どの構成にしますか。

**Context**

- **経緯と背景**: 新しい OS の API には testfw に mock を用意する運用です。前例の libsystemd の mock は、独立した静的ライブラリ `libmock_systemd.a` (`framework/testfw/libsrc/mock_systemd/`、`SKIP_BUILD = WINDOWS`)、Mock クラスのヘッダー `include/mock_systemd.h`、override ヘッダー `include_override/systemd/` で構成します ([how-to-mock.md](../../../../../framework/testfw/docs/how-to-mock.md) の 377〜390 行目)。mock の関数は、Mock クラスが生成されていれば委譲し、なければ実関数を呼びます (`include/mock_systemd.h` の 4〜11 行目)。Windows の `LogonUserW` の mock は `mock_libc` にあります (`include/mock_windows.h` の 132 行目と 359 行目)。
- **破棄の競合の案件との関係**: 案件 `261217-testfw-mock-teardown-race` は、すべての mock の呼び出し口を `TESTFW_MOCK_ACQUIRE` のガードの形へ移しました (how-to-mock.md の 201〜203 行目)。PAM の mock もこの形で書きます。この案件は第 3 ゲートの承認を待っており (作業 WBS の 5.1)、testfw の変更はその後に行います。
- **各案の具体例**:

```text
案 A: libsystemd と同じ構成の独立したライブラリ
  framework/testfw/include/mock_pam.h
  framework/testfw/include_override/security/pam_appl.h
  framework/testfw/libsrc/mock_pam/ (mock_pam.cc と各関数、makepart.mk に SKIP_BUILD = WINDOWS)
  利用するテストの makepart.mk: LIBS += mock_pam pam
```

```text
案 B: mock_libc に入れる
  mock_libc をリンクするすべてのテストが libpam に依存する
```

- **mock する関数**: `pam_start`、`pam_authenticate`、`pam_acct_mgmt`、`pam_get_item`、`pam_end` と、[Q-014](#q-014-失敗時の遅延の扱い) で B を選ぶ場合の `pam_set_item` です。会話関数は cplat の内部の関数で、mock の動作から呼び出して検証します。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) libsystemd と同じ構成の独立したライブラリ (`libmock_pam.a`) にします。
- [ ] B: `mock_libc` に入れます。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存の前例との統一と、影響の局所化を優先しました。  
理由: `mock_libc` へ入れると、PAM と関係のないテストも libpam に依存します。独立したライブラリなら、PAM を使うテスト (`accountTokenLinuxTest` と CREDENTIAL の起動のテスト) だけがリンクします。  
重要な制約: testfw の変更は、破棄の競合の案件の完了後に行います。mock の追加は `create-testfw-mock` スキルの手順に従います。

**Related**

[Q-015](#q-015-libpam-のリンク方式)、[Q-019](#q-019-受入確認の方法)

### Q-019 受入確認の方法

**Status**

未回答

**Question**

mock による単体テストのほかに、実際の PAM での確認を行いますか。

**Context**

- **経緯と背景**: 単体テストは PAM の関数を mock で置き換えるため、`/etc/pam.d/cplat` の設定や `unix_chkpwd` の振る舞いは確かめられません。元の案件の手動の検証の手順書 (`app/cplat/docs/account-session-manual-verification.md`) は、BL-002 として未実施の項目を残しています。
- **確認できる環境**: WSL では、root で試験用のユーザーを作り、`/etc/pam.d/cplat` を置いて、正しいパスワードと誤ったパスワードで検証できます。これは OS の設定 (ユーザーと `/etc/pam.d/`) を変える操作です。
- **各案の具体例**:

```text
案 A: mock の単体テストに加え、WSL で手動の検証を行い、手順を account-session-manual-verification.md に追加する
  M-PAM-1: root で、正しいパスワードの検証が成功し、トークンの uid が試験用のユーザーになる
  M-PAM-2: root で、誤ったパスワードが CPLAT_ERR_PERMISSION_DENIED になる
  M-PAM-3: /etc/pam.d/cplat がない場合に、RHEL 系で失敗する
  M-PAM-4: root 以外で、自分以外のユーザーの検証が失敗する
  M-PAM-5: CREDENTIAL の指定で、試験用のユーザーとして子プロセスが起動する
```

```text
案 B: mock の単体テストだけ。実際の PAM での確認は、BL-002 と同じく残課題にする
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) mock の単体テストに加え、WSL で手動の検証を行い、手順書に追加します。
- [ ] B: mock の単体テストだけにし、実際の PAM での確認は残課題にします。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 正しさの確認 (mock では検出できない誤りの検出) を優先しました。  
理由: サービス名、会話関数の応答、`PAM_USER` の扱いの誤りは、mock では期待どおりに見えても実際の PAM で失敗します。WSL で root を使えば、追加の機材なしに確かめられます。  
重要な制約: WSL の OS の設定 (試験用のユーザーと `/etc/pam.d/cplat`) を変えるため、実施の前にユーザーの許可が要ります。確認の後に元へ戻す手順も手順書に含めます。

**Related**

[Q-005](#q-005-pam-のサービス名の決め方)、[Q-018](#q-018-testfw-の-pam-の-mock-の構成)

### Q-020 機能仕様の要件 FUNC-004 の UUID の扱い

**Status**

未回答

**Question**

機能仕様の要件 `CPLAT-ACCOUNT-FUNC-004` の文を変える場合に、UUID を維持しますか。

**Context**

- **経緯と背景**: `CPLAT-ACCOUNT-FUNC-004` は「cplat のアカウント機能は、別のユーザーとしてプロセスを起動するための資格を、Windows では名前とパスワード、または識別子だけから取得し、Linux では識別子から取得します。」です ([account.md](../../functional-spec/account.md) の 27 行目)。同じ文書の 70 行目の表と、104 行目の適用範囲外 (「Linux でのパスワードによる資格の取得」) も変わります。
- **規範**: 同じ論理要件である限り、要件文を変えても UUID を変えません。分割、統合、別の論理要件への置き換えでは、既存の ID と UUID を廃止します ([機能仕様の記載規範](../../../../general/docs/functional-spec-guideline.md) の 106〜107 行目と 208〜217 行目)。
- **各案の具体例**:

```text
案 A: 要件文を「両 OS とも、名前とパスワード、または識別子から取得します。」へ変え、ID と UUID を維持する
案 B: Linux の名前とパスワードによる取得を、新しい要件 ID と UUID の行として追加し、FUNC-004 は Windows の記載を残す
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 同じ論理要件 (資格の取得) の具体化として、要件文を変え、ID と UUID を維持します。
- [ ] B: Linux の取得を別の要件として追加し、新しい ID と UUID を付けます。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 規範 (要件の具体化では UUID を維持) に従うことを優先しました。  
理由: 要件の目的 (別のユーザーとして起動するための資格の取得) は変わらず、Linux の取得方法が増えるだけです。これは規範の「要件の具体化」に当たります。  
重要な制約: 適用範囲外の 104 行目は削除し、「前提と制約」に Linux の必要な権限とサービス名の設定を加えます。

### Q-021 空のパスワードの扱い

**Status**

未回答

**Question**

パスワードが空のアカウントを、空のパスワードで検証できるようにしますか。

**Context**

- **経緯と背景**: `cplat_account_token_logon()` は、`password` に空文字列を受け付けます (NULL だけを拒否します。[account_token.h](../../../prod/include/cplat/account/account_token.h) の 60 行目と 72〜73 行目)。CREDENTIAL の指定も「必須 (空文字列は可)」です ([process.h](../../../prod/include/cplat/runtime/process.h) の 196 行目)。このマシンの `/etc/pam.d/system-auth` の `pam_unix.so` には `nullok` が付いており、パスワードの欄が空のアカウントは空のパスワードで認証に成功します。
- **PAM の指定**: `pam_authenticate()` に `PAM_DISALLOW_NULL_AUTHTOK` を渡すと、`nullok` の設定があっても空のパスワードのアカウントを拒否します (see: https://man7.org/linux/man-pages/man3/pam_authenticate.3.html)。調査役 (Fable) も、この指定の採否を判断が必要な点として挙げました。
- **Windows の状況**: Windows には、空のパスワードのローカル アカウントのログオンをコンソールに限る方針 (既定で有効) があります (see: https://learn.microsoft.com/en-us/previous-versions/windows/it-pro/windows-10/security/threat-protection/security-policy-settings/accounts-limit-local-account-use-of-blank-passwords-to-console-logon-only)。この方針が `LogonUserW` の結果に与える影響は、確認していません。
- **各案の具体例**:

```c
/* 案 A: 空のパスワードのアカウントを拒否する */
ret = pam_authenticate(pamh, PAM_SILENT | PAM_DISALLOW_NULL_AUTHTOK);
```

```c
/* 案 B: 設定 (nullok) に従う */
ret = pam_authenticate(pamh, PAM_SILENT);
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `PAM_DISALLOW_NULL_AUTHTOK` を指定し、空のパスワードのアカウントを拒否します。
- [ ] B: 指定せず、`/etc/pam.d/` の設定 (`nullok`) に従います。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全を優先しました。  
理由: root のサービスが受け取った資格情報を検証する用途では、パスワードのないアカウントへの起動を許す理由がありません。Windows の既定の方針も、空のパスワードの利用をコンソールに限っています。  
重要な制約: 引数としての空文字列は、これまでどおり受け付けます。拒否は PAM の結果 (`PAM_AUTH_ERR`) として返り、[Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応) の対応で `CPLAT_ERR_PERMISSION_DENIED` になります。

**Related**

[Q-004](#q-004-pam-の呼び出しの段階)、[Q-011](#q-011-pam-の結果と-cplat-の結果コードの対応)

### Q-022 サービスの設定ファイルがない場合の事前の確認

**Status**

未回答

**Question**

`/etc/pam.d/cplat` がない場合を、PAM を呼び出す前に確かめて別の結果にしますか。

**Context**

- **経緯と背景**: [Q-005](#q-005-pam-のサービス名の決め方) の案 A では、設定ファイルがないと RHEL 系は `other` の `pam_deny` で `PAM_AUTH_ERR` になり、パスワードの誤りと区別できません。配布の作業の漏れに気付きにくくなります。この点は調査役 (Fable) が挙げました。
- **確認の難しさ**: PAM が設定を探す場所は、`/etc/pam.d/`、`/etc/pam.conf` のほか、新しい版では `/usr/lib/pam.d/` などもあり、版と構成で異なります (調査役の見立て。版ごとの確認はしていません)。cplat が探す場所を固定すると、PAM と食い違うおそれがあります。
- **各案の具体例**:

```c
/* 案 A: 確かめない。設定の置き方と、ない場合の結果を文書に記載する */
```

```c
/* 案 B: 確かめる。どの候補にもなければ PAM を呼ばずに CPLAT_ERR_UNSUPPORTED を返す */
if (access("/etc/pam.d/cplat", F_OK) != 0 && access("/usr/lib/pam.d/cplat", F_OK) != 0) return CPLAT_ERR_UNSUPPORTED;
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 事前に確かめず、PAM の結果に従います。設定の置き方と、ない場合の結果を `docs/prerequisites.md` と `account_token.h` に記載します。
- [ ] B: 事前に確かめ、ない場合は `CPLAT_ERR_UNSUPPORTED` を返します。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: PAM の設定の解決を PAM に任せること (判定の食い違いの回避) を優先しました。  
理由: B は、PAM の探索の規則を cplat が再現する必要があり、版によって「設定はあるのに UNSUPPORTED」になるおそれがあります。A でも、失敗は失敗として返り、成功と誤ることはありません。詳細エラー ([Q-012](#q-012-詳細エラーへの-pam-のドメインの追加)) を追加すれば、PAM の結果の値は利用側から参照できます。  
重要な制約: A では、設定の漏れとパスワードの誤りが同じ結果になります。手動の検証 ([Q-019](#q-019-受入確認の方法)) の手順に、設定がない場合の確認を含めます。

**Related**

[Q-005](#q-005-pam-のサービス名の決め方)、[Q-012](#q-012-詳細エラーへの-pam-のドメインの追加)
