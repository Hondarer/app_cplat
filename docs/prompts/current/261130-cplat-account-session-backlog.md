<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-26 23:04:01 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261130-cplat-account-session-overview.md` (全体管理文書)、`261130-cplat-account-session-design.md` (最終仕様)、`261130-cplat-account-session-discussion.md` (検討用 Markdown)、`261130-cplat-account-session-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。 継続案件 (BL-003): `../../../../general/docs/prompts/current/261205-checker-run-workflow-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261205-checker-run-workflow-discussion.md` (検討用 Markdown)、`../../../../general/docs/prompts/current/261205-checker-run-workflow-lightadr.md` (簡易 ADR)、`../../../../general/docs/prompts/current/261205-checker-run-workflow-design.md` (最終仕様)。 推進計画 (261211-remaining-backlog-plan): `../../../../general/docs/prompts/current/261211-remaining-backlog-plan-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (最終仕様)。 継続案件 261220-cplat-account-pam-verification (BL-001、案件名「cplat の資格の API の公開面の整理」): `261220-cplat-account-pam-verification-overview.md` (全体管理文書)、`261220-cplat-account-pam-verification-discussion.md` (検討用 Markdown)、`261220-cplat-account-pam-verification-lightadr.md` (簡易 ADR)、`261220-cplat-account-pam-verification-design.md` (最終仕様)。 継続案件 261220-lab-vm-verification (BL-002): `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261220-lab-vm-verification-discussion.md` (検討用 Markdown)、`../../../../general/docs/prompts/current/261220-lab-vm-verification-lightadr.md` (簡易 ADR)。、`261226-cplat-service-suspend-overview.md` (全体管理文書。未作成・削除あり)、`261226-cplat-service-suspend-design.md` (最終仕様)
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。上流文書が存在する場合は、各課題の背景と見送りの判断を上流文書で確認します。存在しない場合は、この文書を単体の残課題一覧として扱います。このファイルの残課題を参照して新たな成果物の作成または更新を始めるときは、元案件の再開とは別の作業として扱います。その開始には agree-before-implement を原則として使い、新しい全体管理文書と検討用 Markdown から開始してください。継続作業によってこのファイルの残課題を対策する場合は、このファイルや各項目の記載を削除することなく、継続作業の開始時 (全体管理文書と検討用 Markdown の作成時) から検討・設計・実装・整理の各段階において、このファイルのメタ情報、各項目の状態、および経緯と対処を随時更新することを原則とします。また、フェーズ分けした対策で対処できていない項目がある場合は、当該継続作業の backlog にも必ず転記し、最新作業の backlog を見れば残件が把握できるようにしてください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261130 cplat アカウントとセッション 残課題一覧

ファイル名: `261130-cplat-account-session-backlog.md`

## 案件の識別

案件名: `261130-cplat-account-session`  
作成日: `2026-11-30`  
整理状態: 随時追記中

この文書は、見送る決定がなされた問題点や、作業中に潜在的な問題や別問題として判明したものの、今回は対策しなかった残課題を記録します。作業期間中は気付いた時点で随時追記し、設計および実装・検証作業がすべて完了した後に、再構築して整理します。

## 残課題一覧

Table: cplat アカウントとセッションの残課題

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| [BL-001](#bl-001-linux-での-pam-によるパスワードの検証) | Linux での PAM によるパスワードの検証 | 検討時見送り | 低 | 対策不要 (共通面に置かないと決定。継続案件 261220-cplat-account-pam-verification) |
| [BL-002](#bl-002-実機での事前の確認-w0-と手動の検証-w14-の未実施) | 実機での事前の確認 (W0) と手動の検証 (W14) の未実施 | 作業中に判明 | 高 | 対応済み (W0 の P3 はドメインの環境がなく未確認。継続案件 261220-lab-vm-verification) |
| [BL-003](#bl-003-doxygen-のコマンド引数と句読点の規則が作業手順から漏れる) | Doxygen のコマンド引数と句読点の規則が作業手順から漏れる | 作業中に判明 | 中 | 対策済み (継続案件 261205-checker-run-workflow) |
| [BL-004](#bl-004-windows-の名前からの識別子の取得が常に失敗する) | Windows の名前からの識別子の取得が常に失敗する | 作業中に判明 | 高 | 対応済み (継続案件 261220-lab-vm-verification) |
| [BL-005](#bl-005-w0-の結果で分かった制約を文書へ反映していない) | W0 の結果で分かった制約を文書へ反映していない | 継続案件での摘出 | 中 | 対応済み (継続案件 261226-cplat-service-suspend) |

## BL-001 Linux での PAM によるパスワードの検証

### 概要と問題点

- **現状の事象**: この案件では、ユーザー名とパスワードによるログオン (起動用のトークンの取得) と、資格情報を指定する起動を、Linux では提供せず `CPLAT_ERR_UNSUPPORTED` を返します。
- **本来あるべき姿**: Linux でも、PAM (Pluggable Authentication Modules) でパスワードを検証してトークンを得られ、Windows と同じ呼び出しで別ユーザーとして起動できること。

### 経緯と見送り理由

- **摘出契機**: 前提検討時に見送り ([Q-006](261130-cplat-account-session-discussion.md#q-006-linux-でのパスワードによるログオン) の案 A。[LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式))。
- **今回の見送り理由**: ユーザーが示した要求は Windows を対象としたもので、Linux でのパスワードの検証は示されていません。対応には libpam へのリンクと、testfw への PAM の mock の追加が必要です。
- **継続作業での経緯と対処**: 未着手。 2026-12-11: 推進計画 (261211-remaining-backlog-plan) の案件 P13 に割り当てました (状態: 未着手)。 2026-12-20 18:41: 継続案件「cplat の資格の API の公開面の整理」(全体管理文書 `261220-cplat-account-pam-verification-overview.md`) の最終仕様 (`261220-cplat-account-pam-verification-design.md`) では、Linux に PAM を導入せず、リンク先、配布設定、CI 環境、testfw のモックも変えずに、この課題を対策不要として閉じます (状態: 対応中)。共通 API では別ユーザーとしての起動にトークンを渡し、名前とパスワードによるログオンと起動、対象のセッション向けの資格の取得、昇格したトークンの取得は Windows 専用とし、Linux で非対応を返すだけの関数は削除します。実装の後に、状態を「対策不要」へ更新する予定です。 2026-12-21 17:33: 対策不要として閉じました。共通の起動の指定をトークンにそろえ、名前とパスワードによるログオンと起動は Windows 専用の 5 関数として公開しました (cplat 43353f97、916d26e9)。Linux に PAM は導入していません。Linux と Windows の局所確認が成功しました (CI の結果は継続案件の全体管理文書に記録します)。

### 影響範囲とリスク

- **影響対象**: cplat のアカウントの起動用のトークンの取得と、`cplat_process_options` の資格情報の指定による起動 (Linux)。
- **放置した場合のリスク**: Linux で、root 以外のプロセスから別ユーザーとして起動する手段がありません。利用側が OS ごとに分岐する必要があります。

### 推奨される対応策

- **恒久対応案**: `pam_start()`、`pam_authenticate()`、`pam_acct_mgmt()` でパスワードを検証し、得たユーザーの uid、gid、補助グループをトークンに格納します。libpam を `LIBS` に加え、`docs/link-policy.md` に記載します。testfw に PAM の mock (`include_override/security/pam_appl.h` など) を追加します。
- **参考情報**: [Q-006](261130-cplat-account-session-discussion.md#q-006-linux-でのパスワードによるログオン)、[Q-009](261130-cplat-account-session-discussion.md#q-009-資格情報を指定する起動の提供)

## BL-002 実機での事前の確認 (W0) と手動の検証 (W14) の未実施

### 概要と問題点

- **現状の事象**: 最終仕様の W0 (事前の確認 P1 から P9) と W14 (手動の検証 M1 から M9) は、LocalSystem で動くサービス、別のローカル ユーザー、UAC が有効な管理者、ドメインに参加した PC、GNOME のセッションがある Linux を必要とします。一括進行で利用できる環境 (Windows 側は管理者権限なし、ドメイン未参加、別の一般ユーザーなし。Linux は WSL) では、いずれも実施できません。
- **本来あるべき姿**: W0 の各項目の結果を確かめ、「許す変更」に当たる場合は実装を直してから、W14 の手動の検証で、別ユーザーとしての起動、セッション上の GUI の起動、サービスのセッションのイベントを実機で確かめること。

### 経緯と見送り理由

- **摘出契機**: 作業の着手時 (2026-12-02、全体管理文書の「着手時の前提の確認 (2026-12-02)」)。
- **今回の見送り理由**: 環境がなく、自走の指示 (実現できない仕様は残課題へ送って先へ進む) に従いました。実装は、W0 の各項目の「期待」が成り立つ前提で、最終仕様の既定の指定のとおりに行い、単体テスト (mock) で検証します。
- **継続作業での経緯と対処**: 2026-12-03 に、Linux (WSL) で実施できる範囲を実施しました。W0 の P8 は、`SessionNew`、`SessionRemoved`、`LockedHint` の `PropertiesChanged` を確認しました (`Active` の変化は未確認)。W14 は、M1 (Linux) と M4 が合格し、M9 は Linux のログオン、ロック、ロック解除、ログオフだけ確認しました。残りは、W0 の P1 から P7 と P9、W14 の M1 (Windows)、M2、M3、M5 から M8、M9 (Windows と、Linux の接続と切断) です。詳細は全体管理文書の「反映と検証の記録」にあります。 2026-12-11: 推進計画 (261211-remaining-backlog-plan) の案件 P15 に割り当てました (状態: 未着手)。 2026-12-20 17:01: 推進計画の順序を待たずに、継続案件 261220-lab-vm-verification (全体管理文書 `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md`) で、4 台の検証機での確認として検討を開始しました (状態: 検討中)。 2026-12-22 06:57: W0 の P8 と P9、W14 の M8 と M9 (Linux) を、検証機 (Oracle Linux 9.9) で確かめ、すべて期待どおりの結果か、記録だけを求める項目の結果を得ました。Windows の項目は確認中です。 2026-12-22 07:30: Windows の W0 (P1、P2、P4 から P7) と W14 (M1 から M3、M5 から M7、M9) を、検証機 (Windows 11 24H2、ドメインの参加なし) で確かめました。W14 は、見つかった不具合の修正の後にすべて合格です。結果は手順書の「結果の記録」と、継続案件の全体管理文書にあります。W0 の P3 (ドメインのアカウントの S4U) は、ドメインに参加した PC がないため未確認のまま残します。分かった制約の文書への反映は BL-005 です (状態: 対応済み)。

### 影響範囲とリスク

- **影響対象**: Windows の LSA によるログオン (パスワードと S4U) と、ログオン SID を加えたトークンでの描画 (P1 から P4)、S4U のトークンの制約の記載 (P5)、`CreateProcessWithTokenW` と `CreateProcessWithLogonW` の標準入出力 (P6)、ログオフの時点のユーザーの取得 (P7)、Linux の logind の通知 (P8) と GUI の起動に要る環境変数 (P9)。
- **放置した場合のリスク**: 認証パッケージ、ログオンの種別、ログオン SID の属性が実機で働かない場合、該当する API が実行時に失敗します。単体テストは mock で OS の関数を置き換えるため、この種の誤りを検出できません。

### 推奨される対応策

- **恒久対応案**: 最終仕様の W0 の表と W14 の表の環境を用意し、W14 で作る手順書 (`app/cplat/docs/account-session-manual-verification.md`) に従って実施します。期待と異なる項目は、W0 の表の「許す変更」の範囲で直し、範囲を超える場合は新しい案件で検討します。
- **参考情報**: 最終仕様の「W0 実機での事前の確認」と「W14 実機での手動の検証」、全体管理文書の「技術的な未確認事項」(V-001、V-003、V-004、V-005、V-008 から V-012)

## BL-003 Doxygen のコマンド引数と句読点の規則が作業手順から漏れる

### 概要と問題点

- **現状の事象**: 公開ヘッダー `prod/include/cplat/account/account.h` の 5 か所で、`@ref CPLAT_ACCOUNT_KIND_GROUP。` のように `@ref` の引数の直後に日本語の句読点が続いていました。Doxygen が句読点まで参照先の名前として読み、CI (run 47019868629) の `docs-warns` の `doxy_public.warn` と `doxy_internal.warn` に「unable to resolve reference」の警告が 5 件ずつ出ました。
- **本来あるべき姿**: `app/general/docs/coding-guideline.md` の節「Doxygen コメントの @p などコマンド引数と日本語句読点の間隔」の規則 (引数と句読点の間に半角スペースを入れる) が、Doxygen のコメントを書く作業の手順から確実に適用され、CI の前に検出されること。

### 経緯と見送り理由

- **摘出契機**: 成果物の承認前の CI の `docs-warns` (2026-12-03、統括がユーザーの指摘を受けて確認)。
- **当該箇所の修正**: 5 か所は、引数と句読点の間に半角スペースを入れて直しました (cplat 918c321f、ルート 828bf797)。
- **漏れた原因**:
    1. 規則は `coding-guideline.md` の後半 (5031 行目付近) にだけあり、`maintain-doxygen-comment` スキルとその参照先 `app/general/docs/doxygen-comment-guideline.md` からは案内がありません。
    2. 検出の手段 (`framework/docsfw/bin/text_style_jp.py` の `doxygen-inline-arg-punctuation-spacing` ルール) はあり、修正前の account.h に `--dry-run` を実行すると 5 か所すべてを指摘します。しかし AGENTS.md はこのツールを Markdown の変更時の確認として示しており、この案件でも文書にだけ実行し、ヘッダーには実行していませんでした。
    3. `maintain-doxygen-comment` スキルは、参照を変えた場合に `make doxy` で警告を確かめるよう求めています。この案件の記録 (W15 の全体確認を含む) には `make doxy` の実行の記載がなく、`make` と `make test` の `.warn` だけを確かめていました。
    4. 規範の節は「Doxygen はこのケースで警告を出さない」としていますが、`@ref` は参照の解決に失敗した警告を出します (`@p` などの書式のコマンドは警告を出しません)。
- **今回の見送り理由**: スキルと規範の変更は、この案件の範囲 (cplat のアカウントとセッション) を超えるため。一括進行の指示に従い、残課題として送りました。
- **継続作業での経緯と対処**: 2026-12-04 の CI (run 47219446999、ルート 7f2932c0) で、`docs-warns` が出なくなり、当該の 5 か所の警告が解消したことを確かめました。規則の漏れへの対策 (下の恒久対応案) は未着手です。 2026-12-05 に継続案件 `261205-checker-run-workflow` (全体管理文書 `../../../../general/docs/prompts/current/261205-checker-run-workflow-overview.md`) で検討を開始しました (状態: 検討中。次のイテレーションに向けて検討文書を先行して作成し、確認項目の回答待ちです)。 2026-12-05 09:00 にユーザーの回答を受け、方針を合意しました (簡易 ADR `../../../../general/docs/prompts/current/261205-checker-run-workflow-lightadr.md` の LADR-005 と LADR-006)。恒久対応案の 3 点 (スキルと `doxygen-comment-guideline.md` からの案内、Doxygen コメントを変えたソースとヘッダーへの `text_style_jp.py --dry-run` の手順、規範の「警告を出さない」の記述の書き分け) を行います。`make doxy` の定型の確認の追加と、ビルドでの自動の検査は行いません。ルートの `AGENTS.md` は変えません。同じ継続案件のほかの論点 (編集時のチェッカーの実行) で追加の確認が生じたため、最終仕様は未作成で、状態は検討中のままです。 追加の確認は 2026-12-05 16:27 に解決しました。2026-12-05 17:00 に最終仕様 `../../../../general/docs/prompts/current/261205-checker-run-workflow-design.md` を作成しました (状態: 対応中)。確定した方針は項目 4 (スキルと `doxygen-comment-guideline.md` からの案内と手順、規範の「警告を出さない」の記述の書き分け) です。書き込み先は `app/general` だけです。最終仕様の承認 (第 2 ゲート) 待ちで、着手は、いまのイテレーションと案件 261205-c-checker-followup のコミットの後です。 2026-12-07 に、統合ワークスペースとサブモジュールの Git で追跡されているソースとヘッダーに残っていた句読点の規則の既存の指摘 (cplat の 3 ファイル、string-catalog-sample の 1 ファイル) を直し、全件の走査で 0 件になったことを確かめました (cplat 32235099、ルート 5b9f3bd5)。

### 影響範囲とリスク

- **影響対象**: Doxygen のコメントを書くすべての app と framework の作業、`maintain-doxygen-comment` スキル、`doxygen-comment-guideline.md`、`coding-guideline.md` の該当の節。
- **放置した場合のリスク**: `@ref` の誤りは CI の `docs-warns` まで気付けず、`@p` などの誤りは警告も出ないため、生成物の書式の崩れが残ります。

### 推奨される対応策

- **恒久対応案**:
    - `maintain-doxygen-comment` スキルと `doxygen-comment-guideline.md` から、`coding-guideline.md` の該当の節へ案内します。
    - C/C++ の Doxygen コメントを変えた場合にも、対象のソースへ `text_style_jp.py --dry-run` を実行する手順を、スキルに加えます。
    - `coding-guideline.md` の「警告を出さない」の記述を直し、`@ref` は参照を解決できない警告が出ることを書き分けます。
- **参考情報**: CI run 47019868629 の `docs-warns`、cplat 918c321f。

### 着手前の調査 (2026-12-03)

- **前提の確認**: 規則の節、検出のルール、スキルの記載を確かめ、上の「漏れた原因」の 1 から 4 が成り立つことを確認しました。cplat の `prod/include` で `@ref` の直後に句読点が続く箇所は、修正後は 0 件です。
- **対策の選択肢**:
    - 案 A: スキルと Doxygen の規範から案内し、ソースにも `text_style_jp.py --dry-run` を実行する手順を加える (推奨。既存のツールで検出でき、変更は文書とスキルだけ)。
    - 案 B: 案 A に加え、`make doxy` の実行と `doxy*.warn` の確認を、案件の全体確認 (W15 などの最終の検証) の定型の項目にする。CI の前に `@ref` の誤り以外の Doxygen の警告も拾えますが、確認の時間が増えます。
    - 案 C: ビルド (makefw) で `text_style_jp.py` の該当のルールをソースに自動で実行する。漏れはなくなりますが、ビルドの時間と依存が増えます。
- **着手前に確認する事項**: 案 B の定型化の範囲 (公開ヘッダーを変えた案件だけにするか)。推奨は、公開ヘッダーまたは Doxygen のタグを変えた案件だけ。
- **検証の環境と方法**: 修正前の account.h の写しに `text_style_jp.py --dry-run` を実行して検出を確かめ、`make doxy` の `doxy*.warn` が空になることを確かめます。スキルの変更は [スキル同期](../../../../general/docs/skill-sync.md) の手順に従います。

### 着手前の調査の追記 (2026-12-05)

継続案件の検討文書の作成に伴う読み取りの調査です (ルート 6284ce14 の作業ツリー)。対策や検証を実行した結果ではありません。

- 現在の `account.h` への `text_style_jp.py --dry-run` は指摘 0 件で、ほかのルールの指摘も出ません (C のヘッダーへ、余分な指摘なしで実行できます)。
- `make doxy` の確認は、`maintain-doxygen-comment` スキルと `doxygen-comment-guideline.md` の 99 行目にすでに記載があります。案 B は、既存の記載と重なります。
- 規範の「警告を出さない」の記載は `coding-guideline.md` の 5048 行目です。スキルの正本は `app/general/.agents/skills/maintain-doxygen-comment/SKILL.md` です。

## BL-004 Windows の名前からの識別子の取得が常に失敗する

### 概要と問題点

- **現状の事象**: Windows の `cplat_account_lookup_name()` (`prod/libsrc/cplat/account/account_windows.c`) は、存在する名前に対しても `CPLAT_ERR_INVALID_ARGUMENT` (詳細は 0) を返します。`LookupAccountNameW()` は成功したときに `cbSid` を更新せず、入力の容量 (68) のまま返します。cplat はこの値を SID の長さとして `cplat_internal_account_id_from_sid_bytes()` へ渡すため、SID の形の検査で不一致になります。検証機 (Windows 11 24H2、ビルド 26100) で、`cmk`、`<コンピューター名>\cplatv1`、`Administrators` のいずれも `cbSid` は 68 のままで、`GetLengthSid()` は 28、28、16 でした。
- **本来あるべき姿**: 成功の後の SID の長さを `GetLengthSid()` で求め (`IsValidSid()` で確かめてから)、名前から識別子を取得できること。単体テストの `LookupAccountNameW()` の mock が、成功時に `cbSid` を実際の長さへ書き換えない (実機の振る舞いに合わせる) こと。

### 経緯と見送り理由

- **摘出契機**: 継続案件 261220-lab-vm-verification の G3 で、アカウントとセッションの実機検証手順 (W14) の M1 の準備中に、Windows 側のセッションが発見しました (2026-12-21)。`cplatverify whoami` の往復の変換が FAIL になりました。
- **今回の見送り理由**: 案件は完了済みで、検証機の案件は製品のコードを直さない定めです。修正するかどうかは、検証機の案件の Q-033 で確認しました。
- **継続作業での経緯と対処**: 2026-12-21 23:08: 継続案件 261220-lab-vm-verification の Q-033 で、ユーザーがその案件で直すことを選びました (状態: 対応中)。 2026-12-22 06:10: SID の長さを `GetLengthSid()` で求める修正を加えました (app/cplat a7c21d6c)。Windows のホストで accountWindowsTest の 39 件が成功し、cmk-lab3 で M1 と M2 が合格しました。続けて、LocalSystem の whoami の往復が FAIL になる件 (`LookupAccountNameW()` が S-1-5-18、19、20 に `SidTypeWellKnownGroup` を返す) を、検証機の案件の Q-035 でユーザーに確かめ、この 3 つをユーザーとして扱う修正を加えました。 2026-12-22 07:30: サービスの実行ユーザーの修正 (app/cplat 82f4b567) も、ホストの accountWindowsTest 41 件と、cmk-lab3 の LocalSystem の whoami で合格しました (状態: 対応済み)。

### 影響範囲とリスク

- **影響対象**: Windows の `cplat_account_lookup_name()` と、それを使う利用側 (名前からユーザーやグループを指定するすべての処理)。W14 の M1 の whoami、M2 と M7 の from-id。
- **放置した場合のリスク**: Windows で名前からアカウントを指定する機能が使えません。単体テストの mock が実機と異なる振る舞いをするため、テストでは検出されません。

### 推奨される対応策

- **恒久対応案**: 成功の後に `IsValidSid()` で確かめ、`GetLengthSid()` の値を SID の長さとして渡します。mock の `fill_lookup_name()` が `cbSid` を書き換えないよう直し、成功時に入力の容量が残る場合のテストを加えます。
- **参考情報**: `prod/libsrc/cplat/account/account_windows.c` の `LookupAccountNameW()` の呼び出しと `cplat_internal_account_id_from_sid_bytes()` の呼び出し、`test/src/libcplatTest/account/accountWindowsTest/accountWindowsTest.cc` の `fill_lookup_name()`。

## BL-005 W0 の結果で分かった制約を文書へ反映していない

### 概要と問題点

- **現状の事象**: 最終仕様の「W0 実機での事前の確認」は、確認の結果で分かった制約を Doxygen コメントと機能仕様に書くと定めています。継続案件 261220-lab-vm-verification で、次の制約が分かりました。
    - P9 (Linux): GNOME の Xorg のセッションでは、logind がディスプレイの名前を持たず、`sd_session_get_display()` から `DISPLAY` を得られません。`DISPLAY` を利用側が `env_overrides` で補わないと、GUI のプログラムは `cannot open display` で終わります。`XAUTHORITY` は、GNOME が同じユーザーの接続を許しているため不要でした。Wayland では、補わなくても起動しました。
    - P5 (Windows): S4U のトークンでは、別の機器のネットワーク共有を使えません。DPAPI の復号と EFS のファイルの読み取りは、同じユーザーが先にパスワードでログオンしていれば通る場合があり、再起動の直後は失敗します。
    - P6 (Windows): 昇格した管理者から `CreateProcessWithTokenW` で別のユーザーを起動すると、トークンのログオン SID に `winsta0` と `default` へのアクセスを与えない場合、子が出力も終了もしないまま止まりました。与えると、パイプから出力を読め、終了コード 0 でした。cplat は、この経路でアクセス制御を変えていません。
    - P7 (Windows): `WTS_SESSION_LOGOFF` を受けた時点では、`WTSQuerySessionInformationW()` は成功しますが、ユーザー名とドメインは空です。cplat が、ログオンの時点で記録したユーザーを先に使う仕様は必要です。
- **本来あるべき姿**: 公開ヘッダーの Doxygen コメントと機能仕様に、利用側が守る条件として書かれていること。P6 は、cplat の API を通した場合の結果 (W14 の M2 など) と照らして、実装の変更が要るかを決めること。

### 経緯と見送り理由

- **摘出契機**: 継続案件 261220-lab-vm-verification の G3 と G4 での W0 の確認 (2026-12-22)。
- **今回の見送り理由**: 継続案件は、定めた項目を除いて、製品の実装と契約の記載を変えない定めです。
- **継続作業での経緯と対処**: 未着手。

### 影響範囲とリスク

- **影響対象**: `cplat_session_process_start()` で Xorg のセッションへ GUI を起動する利用側、`cplat_account_token_from_id()` のトークンでネットワークや暗号化したデータを使う Windows の利用側、昇格した管理者から別のユーザーを起動する利用側。
- **放置した場合のリスク**: 利用側が失敗の理由を契約から知ることができず、cplat の不具合と誤って判断します。P6 は、子が止まったまま待ち続けるおそれがあります。

### 推奨される対応策

- **恒久対応案**: `session.h`、`account_token.h`、`process.h` の Doxygen コメントと、機能仕様の `session.md`、`account.md`、`runtime.md` に制約を書きます。P6 は、cplat の起動の API で同じ止まり方をするかを先に確かめます。
- **参考情報**: 継続案件の全体管理文書の「反映と検証の記録」。

### 継続作業での経緯と対処

- 2026-12-26: [261226-cplat-service-suspend](261226-cplat-service-suspend-overview.md) で検討を始めました。
- 2026-12-26: 制約を公開ヘッダーと機能仕様に書きました。トークンでの起動は、特権がなければ `CPLAT_ERR_PERMISSION_DENIED` を返し、別の起動方法へ切り替えません。
