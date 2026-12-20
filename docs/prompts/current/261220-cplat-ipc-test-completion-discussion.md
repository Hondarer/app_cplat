<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 17:24:43 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-ipc-test-completion-overview.md` (削除あり)
下流文書: `261220-cplat-ipc-test-completion-lightadr.md`、`261220-cplat-ipc-test-completion-design.md`、`261220-cplat-ipc-test-completion-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat_ipc テストの補完 検討

## 明確化のための確認項目

パスは、断りがない限りリポジトリ ルートからの相対パスです。  
行番号は 2026-12-20 12:30 JST の作業ツリーで確かめた値です。  
対策元は `app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` で、以下では「対策元」と書きます。  
「調査役」は、推奨の確度を上げるために独立した見立てを求めた読み取り専用のエージェント (Fable) です。

並行する案件 `261220-cplat-account-of-peer-and-owner-security` とは 1 つの最終像で整合させています。  
セキュリティ契約の層、Windows のトランスポートの構成、BL-020 は、その案件の検討用 Markdown (`app/cplat/docs/prompts/current/261220-cplat-account-of-peer-and-owner-security-discussion.md`、以下「アカウントの案件」) の Q-001、Q-002、Q-010 で決めます。この文書は BL-020 を扱いません。  
この文書では、Windows 専用ソースの条件網羅の判定 (BL-017) と、cplat の mock の構成 (BL-013) を決めます。最初の Q 群 ([Q-001](#q-001-windows-専用ソースの条件網羅の規範)、[Q-004](#q-004-cplat-の-mock-の構成)) がそれぞれの最終像で、ほかの Q はその細部です。

### Q-001 Windows 専用ソースの条件網羅の規範

**Status**

解決済み

**Question**

Windows でしかコンパイルされないソースの条件網羅 (C2) を、リポジトリ全体でどの規範で判定しますか。

**Context**

- **問題の本質**: BL-017 は 3 ファイルの問題に見えますが、規範の欠落の 1 つの現れです。`framework/testfw/docs/how-to-test.md` の「カバレッジの基準」(25 行) は C2 を原則とし、「計測は Linux を正本とする」(36 行) は Windows では行網羅だけを確かめると定めます。Windows でしかコンパイルされないソースの C2 をどう判定するかは、どこにも定めがありません。そのため BL-017 は案件ごとに残課題になります。
- **規模**: `app/cplat/prod/` だけで `*_windows.c` が 20 本前後、約 14,000 行あります (調査役の集計)。`crt/file.c`、`runtime/process.c`、`runtime/elevated_process.c` などの共有ファイルの中の Windows の分岐は別です。ほかの app には `app/porter/prod/src/cmd/tech-sample/tcpServer` があります。既存のリポジトリに、Windows 専用ソースの C2 を条件対応表で判定した例はありません。
- **構造の観点 (調査役の確認)**: Windows 専用ファイルの複合条件の多くは、OS の API の呼び出しではなく、状態の遷移、再試行、期限の計算、引数の検査の層にあります。例として、`app/cplat/prod/libsrc/cplat_ipc/ipc_transport_unix_windows.c` 900〜1010 行のリアクターのスロット管理は、`ipc_transport_unix_linux.c` 790〜900 行と同じ論理です。この層を OS に依存しない共有のファイルへ出せば、Linux の gcov で C2 を計測できます。
- **Windows で分岐を計測する手段**: MSVC の範囲では、公式文書に分岐の報告を出す実用の手段が見つかりません (Microsoft.CodeCoverage.Console の公式ページに分岐の指標の記載がない。see: https://learn.microsoft.com/en-us/visualstudio/test/microsoft-code-coverage-console-tool)。clang-cl と LLVM のソース ベースのカバレッジは分岐と MC/DC を表示できます (see: https://clang.llvm.org/docs/SourceBasedCodeCoverage.html)。ただし makefw の Windows は `cl.exe` を前提とし (`framework/makefw/makefiles/prepare.mk` 224 行)、導入にはコンパイラの切り替え、CI のランナーへの導入、`/ALTERNATENAME` を使う mock の互換の確認が要ります (導入の可否は未検証)。
- **アカウントの案件との関係**: アカウントの案件の Q-001 で A、Q-002 で B を選ぶと、`cplat_ipc` の Windows 専用ソースは `ipc_win_security.c` (232 行) と `ipc_transport_unix_windows.c` (1,481 行) がなくなり、`ipc_transport_pipe_windows.c` だけになります。Windows 専用の行を減らすこと自体が、この規範の第 1 の手段です。
- **各案の最終像**:

```text
案 A (推奨): OS 専用ファイルを薄くする規範を testfw に定め、全 app へ適用する
  1. *_windows.c と *_linux.c には、OS の API の呼び出しと、その結果の cplat の結果コードへの変換だけを置く。
     状態の遷移、再試行、期限の計算、引数の検査は、OS に依存しない共有のファイルへ出す。
     → 判断の論理は Linux の gcov で C2 を計測する。
  2. 薄い OS 層は、Windows の行網羅 (OpenCppCoverage) と、testfw の mock による OS の API の失敗の注入で判定する。
     薄い層に複合条件を書く場合は、条件ごとの真と偽を通すテストをテストのコメントに記録する。
  framework/testfw/docs/how-to-test.md の「計測は Linux を正本とする」節に、この 2 段を書く。
案 B: Windows でも分岐を計測する (clang-cl と llvm-cov の計測の構成を makefw と testfw に加える framework の案件)
案 C: Windows 専用ソースは、条件対応表、行網羅、テストの実行結果を併用して判定する手順を testfw に定め、全 app へ適用する
案 D: BL-017 の 3 ソースだけ、条件対応表で判定する (旧版の推奨。規範は変えない)
```

- **調査役の見立て**: 手作業の条件対応表は 20 本、14,000 行に対して維持できず、3 本だけに作ると局所の対策になる、という見立てです。まず Windows 専用の行を減らし、OS 専用ファイルを薄くする規範を作り、残る量を見て計測の導入か規範の明文化かを選ぶ順を推奨しています (確度は中)。旧版の推奨 (案 D) と食い違います。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) OS 専用ファイルを薄くする規範を testfw に定め、判断の論理は Linux で C2 を計測し、薄い OS 層は行網羅と mock による失敗の注入で判定する。全 app に適用する。
- ➖ B: clang-cl と llvm-cov で Windows でも分岐を計測する仕組みを framework に導入する。
- ➖ C: 条件対応表による判定の手順を testfw に定め、全 app の Windows 専用ソースに適用する。
- ➖ D: BL-017 の 3 ソースだけを条件対応表で判定する。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 両 OS で同じ計測の正本 (Linux の gcov) を保つことと、保守の負担が増えない最終形  
理由: A は C2 を測れない範囲そのものを小さくするため、手作業の照合を増やしません。判断の論理が OS に依存しない共有のファイルへ移ることで、Linux と Windows の論理の重複 (リアクターのスロット管理など) も消えます。B は対称な計測を得られますが、makefw の Windows のコンパイラの前提を変える framework の大きな案件で、導入の可否も確かめていません。C と D は手作業の表を作り、ソースの変更のたびに古くなります。  
重要な制約: A は `app/cplat` の既存の Windows 専用ソースの多くを分割する、変更量の多い移行を伴います。移行の範囲と案件は [Q-002](#q-002-bl-017-を扱う案件と時期) で決めます。A の後も薄い層の分岐が多く残る場合は、B を改めて検討します。C または D を選んだ場合は、条件対応表の置き場所を問う Q を追加します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-002](#q-002-bl-017-を扱う案件と時期)、[Q-003](#q-003-testfw-に足りない-windows-api-の-mock)、アカウントの案件の Q-001、Q-002、Q-014

### Q-002 BL-017 を扱う案件と時期

**Status**

解決済み

**Question**

BL-017 (Windows 専用の IPC の 3 ソースの条件網羅) を、どの案件でいつ扱いますか。

**Context**

- **経緯と背景**: 推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` 180〜182 行、210 行) は、P08 (この案件) を P09、P10 (アカウントの案件) より先に置いています。同じライブラリを変更する案件は並行させない規則です (同 155 行)。
- **アカウントの案件の影響**: その Q-001 と Q-002 の推奨のとおりになると、BL-017 の 3 ソースのうち `ipc_win_security.c` と `ipc_transport_unix_windows.c` は削除され、`ipc_transport_pipe_windows.c` も相手の確認と所有者限定の作成が公開 API の呼び出しに変わります。先に条件を洗い出すと、作り直しになります。
- **Q-001 の影響**: [Q-001](#q-001-windows-専用ソースの条件網羅の規範) で A を選ぶと、BL-017 は「IPC の 3 ソース」ではなく「cplat の Windows 専用ソースを薄い層の規範へ移す」作業の一部になります。
- **各案の順序**:

```text
案 A (推奨): BL-017 を、Q-001 の規範の制定と cplat の全 Windows 専用ソースの移行を行う新しい案件へ移す。
            新しい案件は、アカウントの案件の実装の完了の後に始める。この案件は BL-013 だけになる。
案 B: この案件で、アカウントの案件の実装の後に残る IPC の Windows 専用ソースだけを扱う。
      ほかの Windows 専用ソースの移行は別の案件にする。
案 C: この案件で、現行の 3 ソースを先に扱う (推進計画の順)。アカウントの案件の後に作り直しが生じる。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) BL-017 を、規範の制定と全件の移行を行う新しい案件へ移し、アカウントの案件の実装の後に始める。
- ➖ B: この案件で、アカウントの案件の実装の後に残る IPC の Windows 専用ソースだけを扱う。
- ➖ C: この案件で、現行の 3 ソースを先に扱う。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 規範の新設と既存の箇所の移行を同じ変更で行うこと、作り直しの回避  
理由: 規範を作るのと同じ案件ですべての Windows 専用ソースを移せば、規範と実態が最初から一致します。B は IPC だけを先に移し、ほかのソースが規範に合わない状態を残します。C は変わることが分かっているソースのテストを先に作ります。  
重要な制約: A では、新しい案件の起票と、対策元の BL-017 の転記の記録が要ります。[Q-001](#q-001-windows-専用ソースの条件網羅の規範) で A 以外を選んだ場合は、B または C の中から選び直してください。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-windows-専用ソースの条件網羅の規範)、[Q-003](#q-003-testfw-に足りない-windows-api-の-mock)、[Q-008](#q-008-変更するテストの既存の空行の指摘)、アカウントの案件の Q-001、Q-002、Q-015

### Q-003 testfw に足りない Windows API の mock

**Status**

解決済み

**Question**

Windows 専用ソースのテストで、失敗を注入したい Windows API の mock が testfw にない場合、どう扱いますか。

**Context**

- **確かめ直した事実**: 現行の 3 ソースが呼ぶ API のうち、`WSASocketW`、`SetFileInformationByHandle`、`CreateMutexW`、`CreateIoCompletionPort`、`PeekNamedPipe`、`LocalFree`、`EqualSid`、`ConvertStringSecurityDescriptorToSecurityDescriptorW` は、`framework/testfw/include/mock_*.h` と `app/cplat/test/include/` のどちらにも定義がありません。アカウントの案件の推奨のとおりになると、このうち `ipc_transport_pipe_windows.c` に残るのは `CreateIoCompletionPort` と `PeekNamedPipe` で、`libcplat` に移る所有者限定の作成と接続相手の取得には `ImpersonateNamedPipeClient` などが加わります。
- **規範と前例**: `how-to-test.md` の「到達できない条件への対処」(52 行) は、inject、mock による失敗の注入、理由の記録の順に試すと定めます。対策元の案件の LADR-001 は、足りない OS の API の mock を testfw へ追加すると決めています。
- **[Q-001](#q-001-windows-専用ソースの条件網羅の規範) との関係**: A では、薄い OS 層の判定が mock による失敗の注入に依存するため、mock の不足はそのまま判定の欠落になります。
- **影響**: testfw の mock の追加は `framework/testfw` の変更で、testfw を使うすべてのテストのビルドに影響します。mock のヘッダーを変えた場合は、testfw を先に make してから利用側のテストを実行します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 足りない mock を testfw に追加し、失敗の経路へ到達させる。追加する一覧は、BL-017 を扱う案件 ([Q-002](#q-002-bl-017-を扱う案件と時期)) で、変更後のソースから確定する。
- ➖ B: testfw は変えず、到達できない理由をテスト コードに記録する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 規範の対処の順序 (mock による注入を理由の記録より先に試す) と、過去の決定 (LADR-001) との整合  
理由: 規範は、mock で到達できる失敗の経路を「到達できない」と記録することを認めていません。新しい OS の API には testfw の mock を用意する運用とも一致します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-windows-専用ソースの条件網羅の規範)、[Q-002](#q-002-bl-017-を扱う案件と時期)

### Q-004 cplat の mock の構成

**Status**

解決済み

**Question**

`mock_cplat` と `mock_cplat_ipc` (BL-013 の対象) を、どの構成にしますか。

**Context**

- **問題の本質**: BL-013 の危険 (動的に解決する関数名の誤り、Windows の `MOCK_CPLAT_IPC_LINK_IMPL` の登録の漏れ) は、同じ関数の一覧を手で 4 か所に書いていることから生じます。リポジトリには、この危険を構造で消す方式がすでにあり、第一者の cplat の mock だけがその方式を使っていません。
- **cplat の mock の現状**: `mock_cplat_ipc` は関数ごとの `.cc` (9 本、`app/cplat/test/libsrc/mock_cplat_ipc/`) と、`MOCK_CPLAT_IPC_LINK_IMPL` の列挙 (`app/cplat/test/include/mock_cplat_ipc.h`)、`ON_CALL` の列挙 (`mock_cplat_ipc.cc`) を手で保ちます。real delegate は関数名を文字列で書きます (例: `mock_cplat_ipc_server_stop.cc` の `"cplat_ipc_server_stop"`)。公開関数の一覧の正本は、別に `app/cplat/test/src/libcplat_ipcTest/exportTest/exportTest.cc` の `CPLAT_IPC_EXPORT_TABLE` にあります。`mock_cplat` も同じ構成で、`.cc` が 597 本、`MOCK_CPLAT_LINK_IMPL` が 691 件です。`mock_cplat_ipc` をリンクするテストは 0 件です。
- **第三者のライブラリの方式**: `app/general/docs/shared-library-mock-guideline.md` の「構成」は、公開関数の一覧を `mock_<lib>_api_table.h` に集め、同じ表から宣言、`MOCK_METHOD`、real delegate、ラッパー、`ON_CALL` を生成すると定めます。`app/zlib`、`app/sqlite`、`app/lua`、`app/openssl`、`app/cjson` がこの方式で、`exportTest` は同じ表で実ライブラリのシンボルと照合します (例: `app/zlib/test/src/libzlibTest/exportTest` の `zlib_symbols_match_api_table`)。
- **各案の最終像**:

```text
案 A (推奨): cplat の 2 つの mock を、第三者のライブラリと同じ API 表の方式へ移す
  app/cplat/test/include/mock_cplat_ipc_api_table.h   公開関数の唯一の一覧 (include guard なし)
  mock_cplat_ipc.h / mock_cplat_ipc.cc                表から宣言、MOCK_METHOD、real delegate、ラッパー、
                                                      ON_CALL、MOCK_CPLAT_IPC_LINK_IMPL を生成する
  libcplat_ipcTest/exportTest                         同じ表で実 DLL のシンボルとシグネチャを照合する
  → 関数名の誤りと登録の漏れは、表と実 DLL の照合 (恒久の exportTest) で検出される。
    mock_cplat も同じ方式にする (移す案件は Q-005)。
  app/cplat/docs/mock-cplat-guideline.md は、対象を cplat の 2 つの mock とし、shared-library-mock-guideline.md
  との差 (内部関数の mock、_caller の関数) だけを書く。
案 B: mock_cplat_ipc だけを API 表の方式へ移し、mock_cplat は手書きのまま残す。
案 C: 手書きのまま、一時的なテスト mockCplatIpcTest で両 OS の委譲を確かめてから削除する (旧版の推奨)。
案 D: 利用側のテストが現れるまで確認を見送る (対策元の案件の Q-053 の決定のまま)。
```

```c
/* 案 A の表の例 (mock_cplat_ipc_api_table.h) */
MOCK_CPLAT_IPC_RET(int, cplat_ipc_server_stop,
                   (cplat_ipc_server * server, cplat_timespan timeout, cplat_error *detail_out),
                   (server, timeout, detail_out), (_, _, _))
```

- **過去の判断**: 対策元の案件の Q-053 で、ユーザーは「むやみにテストを増やすことは歓迎されない」と補足し、確認用のテストを設けない C を選びました。案 A は関数ごとのテストを足さず、既存の恒久の `exportTest` で表を照合します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `mock_cplat` と `mock_cplat_ipc` を API 表の方式へ移し、`exportTest` も同じ表で照合する。
- ➖ B: `mock_cplat_ipc` だけを API 表の方式へ移す。
- ➖ C: 手書きのまま、一時的なテストで委譲を確かめてから削除する。
- ➖ D: 利用側のテストが現れるまで確認を見送る。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 全 app で対称な mock の構成と、誤りを構造で起こせなくすること  
理由: 表を唯一の一覧にすれば、BL-013 の危険のうち関数名の誤りと登録の漏れは、生成と恒久の `exportTest` の照合で常に検出されます。一時的なテストの確認は、確認した時点の状態しか保証しません。第一者と第三者の mock が同じ方式になり、`create-mock-cplat-mock` と `create-mock-shared-lib` の手順の差も小さくなります。B は cplat の中で 2 つの方式を並べます。  
重要な制約: `mock_cplat` には、内部関数の mock (実関数へ委譲しない)、`_caller` の関数、可変長引数の `va_list` 版への委譲があり、表の種類を分ける設計が要ります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-005](#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-006](#q-006-mock-自体のテストの規範)、[Q-007](#q-007-ライブラリ内部の呼び出しの-os-差)

### Q-005 mock_cplat を API 表方式へ移す案件

**Status**

解決済み

**Question**

[Q-004](#q-004-cplat-の-mock-の構成) で A を選んだ場合に、`mock_cplat` の API 表の方式への移行を、どの案件で行いますか (A 以外を選んだ場合は回答不要です)。

**Context**

- **規模**: `mock_cplat` は `.cc` が 597 本、`MOCK_CPLAT_LINK_IMPL` が 691 件で、`app/cplat/test/` のほぼすべてのテストがリンクします。`mock_cplat_ipc` は 9 関数です。
- **並行する作業**: 先行案件 `261220-cplat-test-placement-exceptions` が `mock_cplat` に内部関数の mock を追加中で、アカウントの案件も `mock_cplat` に関数を追加します (`app/cplat/AGENTS.md` の「公開関数を追加する場合は mock_cplat にも同じ変更で mock を追加」)。
- **各案の影響**:
    - 案 A: この案件で `mock_cplat_ipc` を移し、表の方式を cplat に確立します。`mock_cplat` の移行は新しい案件で、先行案件とアカウントの案件の完了の後に行います。それまで `mock_cplat` は手書きのままです。
    - 案 B: この案件で両方を移します。先行案件とアカウントの案件の完了を待ち、この案件の規模は大きくなります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) この案件で `mock_cplat_ipc` を移し、`mock_cplat` は新しい案件で、先行する 2 案件の完了の後に移す。
- ➖ B: この案件で両方を移す。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 最終像は 1 つに決めたうえで、`mock_cplat` を変更中のほかの案件と競合させないこと  
理由: `mock_cplat` はほかの 2 案件が変更中で、この案件で同時に作り替えると変更が衝突します。9 関数の `mock_cplat_ipc` で表の方式を先に確立すれば、`mock_cplat` の移行はその手順を繰り返す形になります。  
重要な制約: A は `mock_cplat` の移行を先送りする形です。新しい案件をこの案件の残課題に起票し、`mock-cplat-guideline.md` には移行の途中であることを書かず、移行の完了時に最終の規則だけを書きます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-004](#q-004-cplat-の-mock-の構成)

### Q-006 mock 自体のテストの規範

**Status**

解決済み

**Question**

mock ライブラリそのものを確かめるテストを、リポジトリ全体でどう扱いますか。

**Context**

- **運用と実態の差**: 2026-09-30 にユーザーが示した運用は「mock 自体の委譲を確かめるテストは確認の後に削除する」で、正本の文書には書かれていません。一方、恒久の mock のテストが複数あります: `app/zlib` の `mockZlibTest` (9 件。委譲、呼び出し元の情報、可変長引数)、`app/cjson` の `mockCjsonTest`、testfw の `mockInstanceTest`、`mockSystemdTest`、`app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` (2026-12-20 追加。2 関数の委譲と差し替え)。`framework/testfw/docs/how-to-test.md` の「TEST_SRCS を空にしない」(205 行) は、mock ライブラリのテストのディレクトリ名を「mock ライブラリ名 + `Test`」とする前提で書かれています。
- **[Q-004](#q-004-cplat-の-mock-の構成) との関係**: API 表の方式では、関数ごとの名前と登録は表と `exportTest` の照合で保証されます。残る危険は、表から生成する仕組み自体 (委譲、差し替え、呼び出し元の情報、Windows の DLL の探索) で、これは関数ごとではなく mock ライブラリごとに 1 回確かめれば足ります。
- **各案の具体例**:

```text
案 A (推奨): 関数ごとの委譲の確認は exportTest の表の照合に任せ、関数ごとのテストは置かない。
            生成の仕組みを確かめる少数の恒久テスト mock<ライブラリ名>Test を、mock ライブラリごとに 1 つ置く
            (mockZlibTest と同じ形。mock_cplat_ipc は mockCplatIpcTest)。
            mockKeyAndAddressTest のような特定の関数だけを確かめるテストは削除する。
            framework/testfw/docs/how-to-mock.md に書く。
案 B: mock 自体のテストはすべて一時的とし、確認の後に削除する運用を正本に書く。
      mockZlibTest などの既存の恒久テストも削除する。
案 C: 関数ごとの委譲と差し替えのテストを恒久に置く。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 関数ごとの確認は表の照合に任せ、生成の仕組みを確かめる恒久テストを mock ライブラリごとに 1 つ置く。特定の関数だけのテストは削除する。
- ➖ B: mock 自体のテストはすべて一時的とし、既存の恒久テストも削除する。
- ➖ C: 関数ごとのテストを恒久に置く。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 全 mock ライブラリで同じ規範にすることと、テストを増やさないというユーザーの過去の判断の趣旨  
理由: 「一時的」の運用の目的は、関数ごとの冗長なテストを残さないことでした。A は関数ごとのテストを置かず、生成の仕組みという 1 か所の危険だけを恒久に確かめます。BL-013 で調査役が指摘した Windows の DLL の探索も、この 1 つのテストで両 OS の実行ごとに確かめられます。B は既存の第三者の mock の仕組みの検証を失います。  
重要な制約: A は 2026-09-30 の運用を改める判断です。`mockKeyAndAddressTest` の削除は、`mock_cplat` が表の方式へ移るまで ([Q-005](#q-005-mock_cplat-を-api-表方式へ移す案件)) 待つ扱いにできます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-004](#q-004-cplat-の-mock-の構成)、[Q-005](#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-007](#q-007-ライブラリ内部の呼び出しの-os-差)

### Q-007 ライブラリ内部の呼び出しの OS 差

**Status**

解決済み

**Question**

共有ライブラリの内部で公開関数を呼ぶ箇所が、Linux ではテストの mock を通り、Windows では通らないという差を、どう扱いますか。

**Context**

- **確かめた事実**: `cplat_ipc_server_start` と `cplat_ipc_server_dispose` は内部で `cplat_ipc_server_stop` を呼びます (`app/cplat/prod/libsrc/cplat_ipc/ipc_server.c` 489、498、603 行)。makefw は共有ライブラリを `-fvisibility=hidden` でビルドし、公開関数だけを既定の可視性にします (`framework/makefw/makefiles/makelibsrc_c_cpp.mk` 127〜138 行)。`-Bsymbolic` などの指定はどの共有ライブラリにもありません。そのため Linux では公開関数の内部の呼び出しが PLT を経由し (旧版の調査役が `libcplat_ipc.so` の `R_X86_64_JUMP_SLOT` で確認)、テストの実行体の mock の定義が割り込みます。Windows の DLL の中では割り込みません。
- **影響**: 実ライブラリをリンクするテストで `cplat_ipc_server_stop` に置いた `EXPECT_CALL` の回数が OS で変わります。`app/cplat/docs/mock-cplat-guideline.md` の 62〜65 行は、実ライブラリをリンクしない構成で `libcplat` の内部の確保の回数を OS 間で一致させると定めており、同じ差を構成で避けています。この差は makefw でビルドするすべての共有ライブラリに共通です。
- **各案の具体例**:

```make
# 案 A (推奨): makefw の Linux の共有ライブラリのリンクに、内部の呼び出しを自身の定義へ固定する指定を加える
LDFLAGS += -Wl,-Bsymbolic-functions
```

```text
案 B: makefw は変えず、mock-cplat-guideline.md の 62 行の節の対象に mock_cplat_ipc を加え、
      実ライブラリをリンクしない構成を利用側のテストに求める。
案 C: 差を放置する。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) makefw の Linux の共有ライブラリのリンクに `-Wl,-Bsymbolic-functions` を加え、内部の呼び出しを両 OS で同じ扱いにする。
- ➖ B: makefw は変えず、実ライブラリをリンクしない構成を規範で求める。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 全 app で両 OS の振る舞いを同じにすること  
理由: 差の原因はリンクの既定で、1 か所の指定で makefw でビルドするすべての共有ライブラリの差が消えます。B は利用側に構成の制約を求め続けます。  
重要な制約: Linux で内部の呼び出しへの割り込みに依存しているテストがあると、A で失敗します。実装の前に、実ライブラリと mock を同時にリンクするテストを走査し、全体テストの要否とコストをユーザーに確かめます。framework の変更のため、ほかの案件の framework への書き込みとの順序の調整が要ります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-004](#q-004-cplat-の-mock-の構成)、[Q-006](#q-006-mock-自体のテストの規範)、[Q-009](#q-009-受入確認の範囲)

### Q-008 変更するテストの既存の空行の指摘

**Status**

解決済み

**Question**

この案件で変更するテストのファイルに残る `check_c_blank_lines.py` の既存の指摘 (対策元の BL-022 の一部) を、この案件で直しますか。

**Context**

- **確かめ直した事実**: 2026-12-20 12:12 JST に `python3 app/general/bin/check_c_blank_lines.py app/cplat/test/src/libcplat_ipcTest` を実行し、50 件の指摘を確かめました。このうち `ipcTransportPipeTest/ipcTransportPipeProtectionTest.cc` が 17 件、`ipcWinSecurityTest/ipcWinSecurityTest.cc` が 2 件です。BL-022 は推進計画の P06 に割り当てられ、未着手です (`261211-remaining-backlog-plan-design.md` 177 行)。
- **[Q-002](#q-002-bl-017-を扱う案件と時期) との関係**: A を選ぶと、この案件は BL-017 のテストを変更しないため、この Q の対象は [Q-004](#q-004-cplat-の-mock-の構成) で作り直す `mock_cplat_ipc` と `exportTest` の範囲だけになります。`ipcWinSecurityTest.cc` はアカウントの案件で削除される見込みです。

**Answer**

選択方式: 単一選択

- ➖ A: 変更するファイルの既存の指摘をこの案件で直す。
- ✅ B: (推奨) 既存の指摘は直さず P06 に任せ、この案件で追加・変更する行は指摘 0 件にする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: B  
優先した基準: 推進計画の割り当ての維持と、差分の目的の分離  
理由: BL-022 は 13 ファイルの一括の修正として P06 に割り当て済みで、一部だけを直すと対処が 2 つの案件に分かれます。

**Assessment**

B を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-002](#q-002-bl-017-を扱う案件と時期)

### Q-009 受入確認の範囲

**Status**

解決済み

**Question**

この案件の受入確認を、どの環境でどこまで行いますか。

**Context**

- **経緯と背景**: Windows の DLL の探索とリンクの保持は Windows でしか確かめられません。WSL のセッションが指揮し、Windows 固有の確認だけを Windows のセッションへ依頼します。`AGENTS.md` の「変更後の確認」は、変更を含む最も狭いディレクトリで `make` と `make test` を実行し、`.warn` を確かめるよう定めます。framework または複数の app にまたがる全体テストは、コストを説明してからユーザーに確認します。
- **案ごとの範囲**: [Q-004](#q-004-cplat-の-mock-の構成) の A では `app/cplat/test/libsrc/mock_cplat_ipc/`、`app/cplat/test/src/libcplat_ipcTest/exportTest/`、新設の `mockCplatIpcTest/` が変わります。[Q-007](#q-007-ライブラリ内部の呼び出しの-os-差) の A では makefw の変更がすべての共有ライブラリのリンクに影響します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 変更したディレクトリの局所の確認を両 OS で行い、framework を変更した場合は CI の両 OS の結果も確かめる。全体テストは、必要と判断した時点でコストを示してユーザーに確認する。
- ➖ B: A に加えて、`app/cplat` の全体テストを両 OS で必ず行う (Windows の cplat の全体テストは約 3 時間)。
- ➖ C: Linux の局所の確認だけを受入の条件とし、Windows の確認を別の案件へ送る。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 13:19:49 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 変更の影響に見合う確認と、Windows でしか確かめられない項目の確実な確認  
理由: BL-013 の目的は Windows での委譲とリンクの保持の確認を含むため、C では目的を果たせません。makefw の変更はすべての共有ライブラリに及ぶため、局所の確認に加えて CI で両 OS の結果を確かめます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-004](#q-004-cplat-の-mock-の構成)、[Q-007](#q-007-ライブラリ内部の呼び出しの-os-差)、アカウントの案件の Q-014

### Q-010 API 表のない mock ライブラリの恒久テストを置く時期

**Status**

解決済み

**Question**

API 表のない 7 つの mock ライブラリについて、ライブラリごとの恒久テストを置く時期と、同じライブラリを対象とする関数ごとのテストを削除する時期を、どうしますか。

**Context**

- **経緯と背景**: 第 1 ゲートの通過後、最終仕様の確認で、未決の点が見つかりました。[Q-006](#q-006-mock-自体のテストの規範) の回答 (LADR-004) は「生成の仕組みを確かめる恒久テストを mock ライブラリごとに 1 つ置く。特定の関数だけのテストは削除する」で、置く時期を決めていません。最終仕様は、恒久テストを `mockCplatIpcTest` だけ追加し、関数ごとのテストの削除はこの案件で行います。
- **恒久テストのない 7 ライブラリ**: 最終仕様の「既存の恒久テストと不足箇所」(最終仕様の 122 から 138 行) は、14 の mock ライブラリのうち、次の 7 つにライブラリ単位のテストがないと記録しています。いずれも API 表の方式ではありません (`*_api_table.h` があるのは `mock_zlib`、`mock_sqlite3`、`mock_lua`、`mock_cjson`、`mock_openssl` だけで、`mock_cplat_ipc` はこの案件で加わります)。
    - `mock_cplat` (`app/cplat/test/libsrc/`)、`mock_libc`、`mock_libssh`、`mock_syslog` (`framework/testfw/libsrc/`)、`mock_calc`、`mock_calcbase` (`app/calc/test/libsrc/`)、`mock_porter` (`app/porter/test/libsrc/`)
    - `mock_syslog` は Linux の `LD_PRELOAD` 用の共有ライブラリで、ほかと確かめ方が異なります (最終仕様の 138 行)。
    - 表から生成しない mock では、恒久テストが確かめる対象は「生成の仕組み」ではなく、未登録時の実委譲、既定の `ON_CALL` からの委譲、`EXPECT_CALL` による差し替えという共通の呼び出し経路です (最終仕様の 115 から 120 行と同じ 3 条件)。
- **削除する関数ごとのテストの対象**: 最終仕様の 145 から 161 行が削除するテストは、`mock_cplat` と `mock_libc` を確かめています。
    - `mock_cplat`: `app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` (6 行と 26 行の 2 ケース)、`crt/stdioTest/stdioFgetsTest.cc` の 740 行の `delegates_line_buffer_operations`、`win32/serviceApiTest/serviceApiTest.cc` の 258 行と 274 行の 2 ケース (`app/cplat/test/libsrc/mock_cplat/win32/mock_ChangeServiceConfig2U.cc` などの実委譲)
    - `mock_libc`: `prompt/promptWindowsTest/promptWindowsTest.cc` の 449 行の `readconsole_mock_uses_real_delegate` (`framework/testfw/libsrc/mock_libc/mock_ReadConsoleW.cc`)、`framework/testfw/test/src/mockInterfacesTest/` (11 行と 49 行の 2 ケース。`makepart.mk` で `LIBS += mock_libc`)
    - 恒久テストを置かずに削除すると、`mock_cplat` と `mock_libc` には、ライブラリそのものを確かめるテストがなくなります。
- **1 つの判断として尋ねる理由**: 削除は LADR-004 で決まっており、未決なのは時期だけです。関数ごとのテストは、同じライブラリの恒久テストに置き換わる関係にあるため、削除の時期は恒久テストを置く時期に合わせます。
- **mock_cplat の事情**: `mock_cplat` の API 表の方式への移行は、[Q-005](#q-005-mock_cplat-を-api-表方式へ移す案件) の回答により新しい案件で行い、この案件の残課題 BL-002 に記録されています。BL-002 は、`mock_cplat` を変更中の 2 案件 (`261220-cplat-test-placement-exceptions`、`261220-cplat-account-of-peer-and-owner-security`) の完了の後に始めます。移行では `mock_cplat` の定義が表からの生成に置き換わります。
- **各案の具体例**:

```text
案 A  この案件で 7 つすべてに恒久テストを置き、関数ごとのテストも最終仕様どおりすべて削除する
      mock_cplat の恒久テストは手書きの形で書き、BL-002 の移行で書き直す

案 B  (推奨) この案件で mock_cplat を除く 6 つに恒久テストを置く
      mock_libc を対象とする関数ごとのテスト (promptWindowsTest の 1 ケース、mockInterfacesTest) はこの案件で削除する
      mock_cplat の恒久テスト (mockCplatTest) と、mock_cplat を対象とする関数ごとのテスト
      (mockKeyAndAddressTest、stdioFgetsTest の 1 ケース、serviceApiTest の 2 ケース) の削除は、
      BL-002 の移行の案件で行う
      この案件の変更先に app/calc と app/porter が加わる

案 C  この案件では mockCplatIpcTest だけを置き、7 つの恒久テストと
      mock_cplat、mock_libc を対象とする関数ごとのテストの削除を、新しい残課題に起票する
```

**Answer**

選択方式: 単一選択

- ➖ A: この案件で 7 つすべてに恒久テストを置き、関数ごとのテストもすべて削除する。
- ✅ B: (推奨) この案件で `mock_cplat` を除く 6 つに恒久テストを置き、`mock_libc` を対象とする関数ごとのテストを削除する。`mock_cplat` の恒久テストと、`mock_cplat` を対象とする関数ごとのテストの削除は、BL-002 の移行の案件で行う。
- ➖ C: 7 つの恒久テストと、`mock_cplat`、`mock_libc` を対象とする関数ごとのテストの削除を、新しい残課題に起票する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:24:43 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: B  
優先した基準: 規範を定めた変更で既存の mock も同じ形へ移すこと、どの mock ライブラリにも確かめるテストがない期間を作らないこと、変更中の `mock_cplat` と競合させないこと。  
理由: 案 B は、この案件で `how-to-mock.md` に書く規範を、6 つの mock ライブラリへ同じ変更で適用します。`mock_libc` は恒久テストを置いてから関数ごとのテストを消すため、確かめる手段が途切れません。`mock_cplat` だけを BL-002 に送るのは、ほかの 2 案件が変更中であることと、表の方式への移行で定義が作り替わり、手書きの形で書いた恒久テストが書き直しになるためです。案 A は、その書き直しと、変更中の 2 案件との競合を招きます。案 C は、規範を書いた後も 7 つが規範に合わない状態を残します。  
重要な制約: 案 B では、BL-002 の推奨される対応策に「`mockCplatTest` の追加と、`mock_cplat` を対象とする関数ごとのテストの削除」を加える必要があります。また、`mock_syslog` の恒久テストは `LD_PRELOAD` で読み込む形になり、Linux だけで実行します。

**Assessment**

推奨の B が選ばれ、補足はありません。[Q-006](#q-006-mock-自体のテストの規範) の決定 (恒久テストを mock ライブラリごとに 1 つ置き、特定の関数だけのテストは削除する) の時期を定めるもので、矛盾はありません。[Q-005](#q-005-mock_cplat-を-api-表方式へ移す案件) の決定 (`mock_cplat` の移行は BL-002 の新しい案件で行う) とも整合します。

この案件では、`mock_libc`、`mock_libssh`、`mock_syslog`、`mock_calc`、`mock_calcbase`、`mock_porter` に恒久テストを置き、`mock_libc` を対象とする関数ごとのテスト (`promptWindowsTest` の 1 ケースと `mockInterfacesTest`) を削除します。`mock_cplat` を対象とする関数ごとのテスト (`mockKeyAndAddressTest`、`stdioFgetsTest` の 1 ケース、`serviceApiTest` の 2 ケース) は、この案件では残し、`mockCplatTest` の追加とあわせて BL-002 の継続案件で削除します。

作業ツリーで変更先を確かめた結果、`app/calc` は親リポジトリの管理下 (サブモジュールではない)、`app/porter` はサブモジュールです。恒久テストの置き場所は、`framework/testfw` に 3 つ、親リポジトリの `app/calc` に 2 つ、`app/porter` に 1 つです。各親ディレクトリの `makefile` は makefw のテンプレートで、配下のディレクトリを走査するため、親の `makefile` の変更は要りません。

既存の実装を確かめた結果、未登録時の動作は mock ごとに異なります。`mock_libc` と `mock_porter` は実関数へ委譲し、`mock_libssh` は `USE_REAL_LIBSSH` の定義がなければ偽の実装を返し、`mock_calc` と `mock_calcbase` は実関数へ委譲せず、既定の `ON_CALL` も固定値 (`calcbase_add` だけは加算) を返します。`mock_syslog` は `Mock_*` のクラスを持たず、`LD_PRELOAD` で読み込むと `syslog()` の出力を `SYSLOG_TEST_FD` のパイプへ書きます。このため、Context が挙げた 3 条件 (未登録時の実委譲、既定の `ON_CALL` からの委譲、`EXPECT_CALL` による差し替え) は、そのままでは 6 つすべてに当てはまりません。恒久テストは各 mock の既存の動作 (未登録時、既定の `ON_CALL`、`EXPECT_CALL`) を確かめるものとして、最終仕様に mock ごとの期待する動作を記載します。mock の動作そのものは変更しません。

LADR-004 の決定と、残課題一覧の BL-002 の推奨される対応策へ反映します。

**Related**

[Q-004](#q-004-cplat-の-mock-の構成)、[Q-005](#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-006](#q-006-mock-自体のテストの規範)、[Q-009](#q-009-受入確認の範囲)

### Q-011 mock_syslog の syslog が差し替えられない不具合の扱い

**Status**

解決済み

**Question**

`mock_syslog` の恒久テスト (`mockSyslogTest`) で見つかった、`syslog()` を差し替えられない既存の不具合を、どう扱いますか。

**Context**

- 最終仕様は、`mock_syslog` の恒久テストが Linux で成功することを受入条件にしています。また、各 mock の動作そのものは変えないと決めています ([Q-010](#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) の Assessment)。
- 実装の結果、`mockSyslogTest` は 1 件中 0 件の成功でした。`LD_PRELOAD` で `libmock_syslog.so` を読み込んでも、`syslog()` が差し替わりません。
- 原因は、makefw が共有ライブラリに `-fvisibility=hidden` を付けることです (`framework/makefw/makefiles/makelibsrc_c_cpp.mk` の 134〜138 行目)。`mock_syslog.c` の `syslog()` に公開の指定がないため、ライブラリの外から見えないシンボル (`LOCAL`) になっています。成果物の日付から、少なくとも 12 月 14 日から続いている不具合です。
- 既存の利用者の `overrideSampleIntegrationTest` は、cplat の `SYSLOG_TEST_FD` の経路で出力を受けているため、この不具合が表に出ていませんでした。恒久テストを置く目的 (mock ライブラリ自身の不具合を見つけること) どおりに見つかった不具合です。
- 失敗したテストを残したままコミットすると、CI が失敗します。そのため、この案件のコミットは、この Q の回答まで止めています。

案ごとの変更の例:

```c
/* 案 A: mock_syslog.c の差し替え関数だけを公開する */
__attribute__((visibility("default")))
void syslog(int priority, const char *fmt, ...)
```

```make
# 案 B: mock_syslog の makepart.mk で、このライブラリだけ既定の公開範囲に戻す
CFLAGS += -fvisibility=default
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `mock_syslog.c` の `syslog()` に `__attribute__((visibility("default")))` を付けて、この案件で直します。理由を `see:` の根拠 URL とともにコメントに残し、`mockSyslogTest` と `overrideSampleIntegrationTest` が Linux で成功することを確かめます。
- ➖ B: `mock_syslog` の `makepart.mk` で `-fvisibility=default` を指定し、ライブラリ全体を既定の公開範囲に戻して直します。
- ➖ C: この案件では直さず、残課題に起票します。`mockSyslogTest` は、直すまでビルドの対象から外します。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 18:56:10 JST 以前 (検討用 Markdown の保存時刻)

**Recommendation**

推奨: A  
優先した基準: 恒久テストで見つかった不具合をその場で直すこと、変更を差し替える関数だけに限ること、makefw の既定 (公開しないこと) を保つこと。  
理由: 案 A は、`LD_PRELOAD` で差し替える関数だけを公開し、makefw が隠すほかのシンボルの扱いを変えません。`mock_syslog` が差し替えるのは `syslog()` の 1 つだけです。案 B は、makefw の既定に対するライブラリ単位の例外を増やし、`makepart.mk` の指定が makefw の `findstring` による判定と並ぶ順序に依存します。案 C は、壊れた mock を残し、恒久テストを置いた意味を失わせます。  
重要な制約: 案 A と B は「mock の動作そのものは変えない」という決定の例外になります (公開範囲の修正であり、`syslog()` の処理は変えません)。決定 (LADR-004) と最終仕様の変更対象に、`framework/testfw/libsrc/mock_syslog/mock_syslog.c` を加えます。

**Assessment**

推奨の A が選ばれ、補足はありません。mock の動作 (処理の内容) は変えず、公開範囲だけを直す例外として、LADR-004 の決定と最終仕様の変更対象 (`framework/testfw/libsrc/mock_syslog/mock_syslog.c`) に反映しました。修正後、Linux で `mockSyslogTest` (1/1) と `overrideSampleIntegrationTest` が成功しました。

**Related**

[Q-010](#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期)
