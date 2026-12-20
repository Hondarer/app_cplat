<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 12:20:07 JST
最終更新エージェント: claude code (Opus) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-ipc-test-completion-overview.md` (削除あり)
下流文書: `261220-cplat-ipc-test-completion-lightadr.md`、`261220-cplat-ipc-test-completion-design.md`、`261220-cplat-ipc-test-completion-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat_ipc テストの補完 検討

## 明確化のための確認項目

パスは、断りがない限りリポジトリ ルートからの相対パスです。  
行番号は 2026-12-20 12:12 JST の作業ツリー (`app/cplat` `af663698`) で確かめた値です。  
対策元は `app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` で、以下では「対策元」と書きます。  
「調査役」は、推奨の確度を上げるために独立した見立てを求めた読み取り専用のエージェント (Fable) です。

### Q-001 BL-020 を扱う案件

**Status**

未回答

**Question**

対策元の BL-020 (識別子権限が 2^32 以上の SID の文字列化の Windows 実機確認) を、この案件と作成中の案件 `261220-cplat-account-of-peer-and-owner-security` のどちらで扱いますか。

**Context**

- **経緯と背景**: 推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` の 180 行) は、BL-013、BL-017、BL-020 を「テストの追加と確認だけ」として 1 つの案件 P08 (この案件) にまとめました (同 195 行)。その後に作成された案件 `261220-cplat-account-of-peer-and-owner-security` の検討用 Markdown の Q-001 (16 行) が、BL-020 をその案件へ移す案を推奨付きで問うています (未回答)。2 つの Q の回答は一致させる必要があります。
- **確かめ直した事実**:
    - BL-020 が確認を求める書式化は `app/cplat/prod/libsrc/cplat/account/account_id.c` の `account_id_format` (342 行から 422 行。2^32 以上の分岐は 363 行から 383 行) にあります。公開関数 `cplat_account_id_to_string` の実装であり、`cplat_ipc` の処理ではありません。対策元の行番号 (360〜378 行) は現行のソースと異なります。
    - `cplat_ipc` 側の呼び出し元は `app/cplat/prod/libsrc/cplat_ipc/ipc_win_security.c` の `cplat_ipc_internal_win_get_current_user_sid_string` (48 行から 67 行。対策元は 38〜57 行) で、文字列化するのは現在のユーザーの SID だけです。この文字列は、同じファイルの `cplat_ipc_internal_win_make_owner_security` (71 行から 132 行。対策元は 61〜120 行) の SDDL と、`ipc_transport_unix_windows.c` の `acquire_instance_mutex` (1364 行から 1385 行) のミューテックス名のハッシュに使われます。対策元の「置換前と異なるハッシュ」は、このミューテックス名を指します。
    - 公式に定義された識別子権限は 0、1、2、3、4、5、15、16、17、18 で、すべて 2^32 未満です (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c6ce4275-3d90-4890-ab3a-514745e4637e)。ユーザー アカウントの SID は `S-1-5-21-…` の形です (see: https://learn.microsoft.com/en-us/windows-server/identity/ad-ds/manage/understand-security-identifiers)。「存在しない」と明言する公式の文はありませんが、IPC の経路で 2^32 以上の分岐に到達する実在のアカウントは確認できません (調査役の見立ても同じです)。
    - Linux の `cplat_account_id` はユーザー ID の数値で、SID の書式化のコードは Windows だけでコンパイルされます (`account_id.c` の 344 行の `#if defined(PLATFORM_WINDOWS)`)。確認には Windows が要ります。
    - `app/cplat/test/src/libcplatTest/account/accountIdTest/accountIdTest.cc` の 1030 行と 1055 行に、cplat の中での往復 (文字列から識別子、識別子から文字列) のテストがあります。Windows の `ConvertSidToStringSidW` の出力との比較はありません。
    - 作成中の案件の Q-021 は `ipc_win_security.c` と `ipcWinSecurityTest/` の削除を、Q-019 は SDDL 方式の維持を推奨しています。SDDL 方式を維持する場合、所有者だけに許可する属性 (BL-003) の正しさは、SID の文字列が Windows の SDDL の解釈と一致することに依存します。Q-019 でバイナリの ACL の構築を選ぶと、SDDL の経路はなくなります。
- **各案の影響**:
    - 案 A: 作成中の案件で扱います。この案件は BL-013 と BL-017 だけになり、[Q-002](#q-002-bl-020-の確認の形) と [Q-003](#q-003-sid-の書式が-windows-と異なる場合の扱い) は回答不要になります。推進計画の P08 から BL-020 を外す記録を、両案件の第 3 ゲートの前に揃えます。
    - 案 B: この案件で扱います。BL-020 の確認は `accountIdTest` (Windows の節) に置くことになり、作成中の案件が `ipc_win_security.c` を削除しても影響を受けません。SDDL での解釈の確認は、作成中の案件の BL-003 の確認と重なります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 作成中の案件 `261220-cplat-account-of-peer-and-owner-security` で扱い、この案件の範囲から外す (その案件の Q-001 で A を選ぶ回答と一致)。
- [ ] B: この案件で扱う (その案件の Q-001 で B を選ぶ回答と一致)。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 確認の対象と実装の所在の一致、確認の重複の回避  
理由: BL-020 の対象は公開関数 `cplat_account_id_to_string` の書式で、`cplat_ipc` のテストの補完ではありません。IPC の経路では実在のアカウントが 2^32 以上の分岐に到達しないため、`cplat_ipc` のテストに置く意味は薄くなります。作成中の案件は同じ `account` カテゴリを変更し、SDDL の方式 (同案件の Q-019) と所有者属性の Windows 実機確認も扱います。書式の確認と SDDL での解釈の確認を、1 回の Windows の作業にまとめられます。  
重要な制約: 2 つの案件の回答が食い違うと、BL-020 がどちらの範囲にも入らないか、二重に扱われます。どちらを選んでも、作成中の案件の Q-001 に同じ判断を記入してください。

**Related**

[Q-002](#q-002-bl-020-の確認の形)、[Q-003](#q-003-sid-の書式が-windows-と異なる場合の扱い)、`app/cplat/docs/prompts/current/261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001、Q-019、Q-021

### Q-002 BL-020 の確認の形

**Status**

未回答

**Question**

[Q-001](#q-001-bl-020-を扱う案件) で B (この案件で扱う) を選んだ場合に、BL-020 の確認をどの形で行いますか (A を選んだ場合は回答不要です)。

**Context**

- **経緯と背景**: 対策元の BL-020 の推奨は「`libcplatTest` のアカウント関連テストまたは `ipcWinSecurityTest` に Windows テストを追加」です。`framework/testfw/docs/how-to-test.md` の「主な確認点に基づいて単体テストの配置先を決める」(88 行) により、書式化の確認の配置先は `account_id.c` のテスト ディレクトリ `accountIdTest` に決まります。`ipcWinSecurityTest` は、作成中の案件の Q-021 で削除が提案されています。
- **現状のテストの構成**: `accountIdTest/makepart.mk` は `TEST_SRCS` に `account_id.c` を指定し、`mock_libc` と `mock_cplat` をリンクします。テストのソースから Windows API (`AllocateAndInitializeSid`、`ConvertSidToStringSidW`) を直接呼ぶと、OS の出力を基準値として比較できます。
- **Linux から閉じられる範囲**: 書式が MS-DTYP の文法 (`"0x" 12HEXDIG`) に合うことは文書で確かめられます ([Q-003](#q-003-sid-の書式が-windows-と異なる場合の扱い))。`ConvertSidToStringSidW` の出力との一致と、SDDL での受理は Windows の実機が要ります。調査役も、合成 SID を使うテスト 1 件で足りると見立てています。
- **各案の具体例**:

```cpp
// 案 A: accountIdTest の Windows の節に、OS の関数を基準値とする恒久テストを置く
TEST(accountIdTest, to_string_matches_convert_sid_to_string_sid_authority_2_pow_32)
{
    // Arrange
    SID_IDENTIFIER_AUTHORITY authority = {{0x00, 0x01, 0x00, 0x00, 0x00, 0x00}}; // [状態] - 権限 2^32 を用意する。
    PSID sid = nullptr;
    ASSERT_TRUE(AllocateAndInitializeSid(&authority, 1, 5, 0, 0, 0, 0, 0, 0, 0, &sid));
    // (OS の ConvertSidToStringSidW の結果と、cplat_account_id_to_string の結果を比べる)
}
```

```text
案 B: 一時的な確認用のプログラムを Windows のセッションで実行し、両者の出力と
      ConvertStringSecurityDescriptorToSecurityDescriptorW の成否を記録した後、プログラムを削除する。
      リポジトリにテストは残らない。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `accountIdTest` の Windows の節に、`ConvertSidToStringSidW` の出力を基準値とする恒久テストを追加する。
- [ ] B: 一時的な確認用のプログラムで確かめ、結果を記録してから削除する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 製品の振る舞いの回帰の検出  
理由: この確認は mock 自体の確認ではなく、公開関数の出力が OS の正規の書式と一致するという製品の契約の確認です。書式化のコードを将来変更した場合にも同じ不一致を検出できるため、恒久テストが適しています。一時的なテストを削除する運用 ([Q-004](#q-004-bl-013-の委譲の確認の方法)) は mock 自体の確認に限られるため、この確認には当てはまりません。  
重要な制約: テストのソースから Windows API を直接呼ぶため、`advapi32` のリンクの指定が `accountIdTest/makepart.mk` に要るかを実装時に確かめます。

**Related**

[Q-001](#q-001-bl-020-を扱う案件)、[Q-003](#q-003-sid-の書式が-windows-と異なる場合の扱い)

### Q-003 SID の書式が Windows と異なる場合の扱い

**Status**

未回答

**Question**

[Q-001](#q-001-bl-020-を扱う案件) で B を選び、確認の結果、権限が 2^32 以上の SID の `cplat_account_id_to_string` の出力が `ConvertSidToStringSidW` の出力と異なった場合 (例: 16 進の大文字と小文字の違い)、どう扱いますか (A を選んだ場合は回答不要です)。

**Context**

- **現状のコード**: `account_id_format` は小文字の 16 進数字の表 (`account_id.c` の 345 行 `"0123456789abcdef"`) で 12 桁を出力します。読み取り側の `account_id_read_authority` (577 行から 630 行) は `0x` と `0X`、16 進の大文字と小文字の両方を受け付けます。
- **OS の書式 (公式文書)**: MS-DTYP 2.4.2.1 は、権限が 2^32 以上の場合を `IdentifierAuthorityHex = "0x" 12HEXDIG` と定めます (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c92a27b1-c772-4fa7-a432-15df5f1b66a1)。大文字と小文字の指定はありません。参照先の ABNF (RFC 5234) は文字列の大文字と小文字を区別しないため、現行の小文字の出力は文法に合います。SDDL の文法 (MS-DTYP 2.5.1.1) も同じ SID の文法を参照します (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/f4296d69-1c0f-491f-9587-a960b292d070)。Win32 の `ConvertSidToStringSidW` のページは 16 進の書式に触れていません。
- **公式ではない実装 (参考)**: 調査役によると、ReactOS の `RtlConvertSidToUnicodeString` は小文字の 12 桁で出力します。Wine は 2^32 以上の出力を実装しておらず、解析側に「Microsoft の実装は 2^32 - 1 より大きい値を扱えない」という趣旨のコメントがあります。このコメントが正しければ、Windows の SDDL の解析が 2^32 以上の権限を拒否する可能性があり、書式の差とは別の判断 (SDDL に渡す前に拒否するか) が要ります。どちらも実機で確かめるまで確定しません。
- **差があった場合の影響**: SDDL の解釈が成功するなら、セキュリティ記述子の内容は変わりません。一方、文字列そのものを比較やハッシュに使う箇所 (`acquire_instance_mutex` のミューテックス名) では、OS の関数で文字列化する別の実装と値が一致しません。修正すると、`accountIdTest` の往復のテスト (1030 行、1055 行) の期待値も変わります。
- **各案の具体例**:

```c
/* 案 A: OS の書式に合わせる (例: OS が大文字なら表を差し替える) */
static const char hex_digits[] = "0123456789ABCDEF";
```

```text
案 B: 現行の小文字の書式を cplat の仕様として維持し、OS との差を
      app/cplat/docs/functional-spec/account.md などの正本に記載する。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `account_id_format` を `ConvertSidToStringSidW` の出力に合わせて修正し、恒久テストで一致を保つ。
- [ ] B: 現行の書式を cplat の仕様として維持し、OS との差を正本に記載する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: cplat の API 設計の優先順位 (安全 > C 標準と同じ使い勝手 > 世間の事例に近い両 OS 共通の基盤)  
理由: SID の文字列は OS や他のツールの出力と比較されます。OS と同じ出力にしておけば、利用者が文字列を比べたときに一致しない事態を防げます。破壊的な変更になりますが、影響するのは権限が 2^32 以上の SID だけです。  
重要な制約: 差がなければこの Q の決定は適用されません。SDDL の解析が 2^32 以上の権限を拒否すると分かった場合は、この Q とは別の Q で扱いを確認します。

**Related**

[Q-001](#q-001-bl-020-を扱う案件)、[Q-002](#q-002-bl-020-の確認の形)

### Q-004 BL-013 の委譲の確認の方法

**Status**

未回答

**Question**

`mock_cplat_ipc` の実行時の委譲 (対策元の BL-013) を、どの方法で確かめますか。

**Context**

- **経緯と背景**: `mock_cplat_ipc` は `cplat_ipc` の公開 9 関数の mock です (`app/cplat/test/include/mock_cplat_ipc.h`、`app/cplat/test/libsrc/mock_cplat_ipc/`)。2026-12-08 の対策元の案件の Q-053 (`261205-process-orchestration-sample-backlog-phase3-discussion.md` の 2896 行) では、推奨の A (確認用の小さなテストの新設) ではなく C (ビルドの確認だけにとどめ、利用側のテストに委ねる) が選ばれました。補足は「むやみにテストを増やすことは歓迎されない。最終的にサンプルを作成した場合は、そのテストで呼び出すことになる。」です。推進計画は、この案件の着手時に「利用側のテストで行うか、確認用の小さなテストで行うか」を確認すると定めています (`261211-remaining-backlog-plan-design.md` の 226 行)。
- **確かめ直した事実**:
    - `mock_cplat_ipc` をリンクするテストは 0 件です (`app/` と `framework/` の `makepart.mk`、`makefile`、ソースを検索)。
    - 解決するシンボル名 9 個は `exports.map` の 9 個と一致し、`MOCK_CPLAT_IPC_LINK_IMPL` にも 9 個が登録されています (調査役が静的に照合)。実行時に確かめていないのは、Windows の DLL の探索と、テストが `Mock_cplat_ipc` を参照しない場合のオブジェクトの脱落 (`app/cplat/docs/mock-cplat-guideline.md` の 70 行と 71 行と同じ事象) です。
    - `cplat_ipc` を使う利用側のテストは `app/process-orchestration-sample/test/src/libprocess_orchestrationTest/orchestratorClientTest/` と `test/src/integration/orchestrationE2ETest/` の 2 つで、どちらも実ライブラリ (`LIBS := process_orchestration cplat_ipc cplat`) をリンクします。`orchestratorClientTest` の 22 件は、実際のサーバーを起動して経路を通しています。`mock_cplat_ipc` へ替える予定の記録はありません。
    - mock 自体のテストを確認の後に削除した前例が `app/cplat/docs/prompts/past/261204-managed-system-overview.md` の 386 行と 409 行 (AC-19。Linux だけで一時的なテストを作り、確認の後に削除) にあります。
    - 一方、2026-12-20 10:59 のコミット `b6c8f768` で、mock 自体を確かめる恒久テスト `app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` (2 件) が追加されています。testfw (`mockInstanceTest`、`mockSystemdTest`) や `app/cjson` (`mockCjsonTest`) などにも恒久の mock のテストがあります。運用は統一されていません。
    - `framework/testfw/docs/how-to-test.md` の「TEST_SRCS を空にしない」(205 行) は、mock ライブラリの試験のディレクトリ名を「mock ライブラリ名 + `Test`」とし、`TEST_SRCS` を空にする場合は理由を `makepart.mk` に書くよう定めています。この案のディレクトリ名は `mockCplatIpcTest` になります。
- **調査役の見立て**: 一時的なテストが妥当 (確度は中から高) で、自分の見立てと一致します。調査役は、前例の AC-19 が Linux だけで確かめたのに対し、BL-013 の危険は Windows 側 (リンクの保持、DLL の解決) にあるため、Windows でも実行する必要があると指摘しています。
- **各案の具体例**:

```text
案 A (推奨): app/cplat/test/src/libcplat_ipcTest/mockCplatIpcTest/ を作り、
            Linux (WSL) と Windows のセッションで make test を実行して結果を記録し、
            確認の後にディレクトリを削除する。リポジトリにテストは残らない。
案 B: 同じテストを恒久に残す (mockKeyAndAddressTest と同じ扱い)。
案 C: orchestratorClientTest のリンクを mock_cplat_ipc へ替え、利用側のテストで確かめる。
      process-orchestration-sample (ルートのリポジトリ) の変更になり、実サーバーを使う 22 件の構成が変わる。
案 D: 現状のまま利用側のテストを待ち、BL-013 を未着手のまま次の残課題一覧へ移す。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 一時的なテスト `mockCplatIpcTest` で両 OS の委譲を確かめ、結果を記録してから削除する。
- [ ] B: `mockCplatIpcTest` を恒久のテストとして残す。
- [ ] C: `orchestratorClientTest` を `mock_cplat_ipc` をリンクする構成へ替えて確かめる。
- [ ] D: 確認を見送り、利用側のテストが現れるまで BL-013 を残課題に残す。
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 過去の判断 (テストを増やさない) との整合と、Windows でのリンク保持の誤りの早期検出  
理由: A はリポジトリにテストを残さないため、Q-053 の補足「むやみにテストを増やすことは歓迎されない」と矛盾しません。そのうえで、ビルドでは見つからない関数名の誤りと `MOCK_CPLAT_IPC_LINK_IMPL` の漏れを、利用側のテストが現れる前に両 OS で確かめられます。C は実サーバーを使う既存の 22 件の構成を変え、別のリポジトリへ変更が広がります。さらに [Q-005](#q-005-bl-013-で確かめる範囲) の Linux のシンボルの割り込みを持ち込みます。D は現状と同じで、BL-013 が解消しません。  
重要な制約: `mockKeyAndAddressTest` の存在により、「mock 自体のテストは残さない」という運用は正本に書かれておらず、守られてもいません。運用を正本に明記するかを [Q-006](#q-006-一時的な-mock-のテストの運用の明記) で確認します。

**Related**

[Q-005](#q-005-bl-013-で確かめる範囲)、[Q-006](#q-006-一時的な-mock-のテストの運用の明記)、[Q-012](#q-012-受入確認の範囲)

### Q-005 BL-013 で確かめる範囲

**Status**

未回答

**Question**

`mock_cplat_ipc` の委譲の確認で、どの範囲を確かめますか。

**Context**

- **経緯と背景**: 対策元の BL-013 の「本来あるべき姿」は、未注入の場合に 9 関数が実 `libcplat_ipc` へ委譲されることと、`EXPECT_CALL` で差し替えられることを両 OS で確かめることです。
- **追加で確かめる価値がある点**: `app/cplat/docs/mock-cplat-guideline.md` の「実ライブラリをリンクしない構成と内部呼び出しへの注入」(62 行) は、実ライブラリをリンクせず mock の既定の委譲で実関数を呼ぶ構成では、ライブラリ内部の関数同士の呼び出しがテストの mock を通らないと定めています。`cplat_ipc` では、`cplat_ipc_server_start` と `cplat_ipc_server_dispose` が内部で `cplat_ipc_server_stop` を呼びます (`app/cplat/prod/libsrc/cplat_ipc/ipc_server.c` の 489 行、498 行、603 行)。
- **リンクの構成による OS の差 (調査役の確認)**:
    - `libcplat_ipc.so` は `exports.map` で公開 9 関数を動的シンボルに出し、`-Bsymbolic` を指定していません。ビルド済みの `libcplat_ipc.so` では、`cplat_ipc_server_stop` などの内部呼び出しが PLT 経由 (`R_X86_64_JUMP_SLOT`) です。
    - そのため Linux では、テストが実ライブラリもリンクすると、テスト実行体の mock の定義が動的シンボルに出て、内部の `cplat_ipc_server_stop` の呼び出しが mock を通ります。Windows は DLL の中で解決されるため通りません。利用側のテストが `cplat_ipc_server_stop` に置いた `EXPECT_CALL` の回数が、OS で変わります。
    - `cplat_ipc_*` を参照する別の共有ライブラリ (例: `libprocess_orchestration.so`) をリンクした場合も、Linux では同じ割り込みが起きる見込みです (リンカーの挙動からの推論で、実測していません)。
    - 実ライブラリをリンクしない構成 (`mock-cplat-guideline.md` の 62 行の構成) では、両 OS で内部の呼び出しが mock を通らない見込みです。
- **各案の具体例**:

```text
案 A (推奨): 実ライブラリをリンクしない構成で、9 関数それぞれの未注入時の委譲、EXPECT_CALL による差し替え、
            内部の cplat_ipc_server_stop の呼び出しが mock を通らないこと、を両 OS で確かめる。
            確認の結果を mock-cplat-guideline.md の 62 行の節の対象 (mock_cplat_ipc) として記録する。
案 B: 9 関数の未注入時の委譲と EXPECT_CALL による差し替えだけを確かめる (対策元の記載のとおり)。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 9 関数の委譲と差し替えに加え、内部の呼び出しが mock を通らないことも両 OS で確かめる。
- [ ] B: 9 関数の委譲と差し替えだけを両 OS で確かめる。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 利用側のテストの期待回数が OS で一致すること  
理由: 内部の呼び出しが mock を通るかどうかは、リンクの構成と OS で変わることが、調査役のビルド済みのライブラリの確認で分かっています。一時的なテストに 1 件足すだけで、利用側のテストが取るべきリンクの構成 (実ライブラリをリンクしない) を両 OS の実測で裏付けられます。  
重要な制約: [Q-004](#q-004-bl-013-の委譲の確認の方法) で D を選んだ場合は回答不要です。`mock-cplat-guideline.md` の 62 行の節は `libcplat` だけを例に書かれているため、`mock_cplat_ipc` にも当てはまることを書き足すかは、最終仕様の反映計画で決めます。

**Related**

[Q-004](#q-004-bl-013-の委譲の確認の方法)、[Q-012](#q-012-受入確認の範囲)

### Q-006 一時的な mock のテストの運用の明記

**Status**

未回答

**Question**

「mock 自体の委譲を確かめるテストは確認の後に削除する」という運用を、正本の文書に明記しますか。

**Context**

- **経緯と背景**: この運用は、2026-09-30 の cplat のフィルター API の mock の追加の際にユーザーが示したもので、[Q-004](#q-004-bl-013-の委譲の確認の方法) の前例 (AC-19) でも適用されました。しかし、`app/cplat/docs/mock-cplat-guideline.md` の「変更時の確認」(73 行から 78 行) は「`app/cplat` の局所テストを実行し、テストが成功することを確認します」とだけ書き、一時的なテストの作成と削除には触れていません。`framework/testfw/docs/how-to-test.md` (205 行) は、mock ライブラリの試験のディレクトリを恒久に置く前提で命名の規則を定めています。
- **運用と実態の差**: 2026-12-20 に追加された `app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` は、mock 自体を確かめる恒久テストです。正本に運用がないため、作業者によって扱いが分かれています。
- **各案の具体例**:

```markdown
<!-- 案 A: app/cplat/docs/mock-cplat-guideline.md の「変更時の確認」に追記する例 -->
- `mock_cplat` または `mock_cplat_ipc` に関数を追加した場合は、`mock<ライブラリ名>Test` の一時的なテストで、
  未注入時の委譲と `EXPECT_CALL` による差し替えを両 OS で確かめます。確認の後にテストのディレクトリを削除します。
```

```text
案 B: 正本には書かず、作業ごとの記録 (docs/prompts/) とエージェントの記憶で運用する (現状)。
案 C: 運用を改め、mock のテストを恒久に残す方針を正本に書く (mockKeyAndAddressTest と同じ扱い)。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `app/cplat/docs/mock-cplat-guideline.md` の「変更時の確認」に、一時的なテストで確かめて削除する運用を明記する。
- [ ] B: 正本には書かず、現状のまま運用する。
- [ ] C: mock のテストを恒久に残す方針へ改め、正本に書く。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 運用の統一と、作業者による扱いの差の解消  
理由: 運用がエージェントの記憶と過去の記録にしかないため、別の作業者 (`mockKeyAndAddressTest` の作成者) には伝わっていません。cplat の mock の正本に書けば、`create-mock-cplat-mock` スキルから参照される規則として全作業者に届きます。  
重要な制約: 既存の `mockKeyAndAddressTest` を削除するかは、この案件の対象 (BL-013、BL-017、BL-020) の外です。A または C を選んだ場合は、その扱いをこの案件の残課題一覧に記録します。testfw の一般規則 (`how-to-test.md`) を変えるかは cplat の外に及ぶため、この Q では扱いません。

**Related**

[Q-004](#q-004-bl-013-の委譲の確認の方法)

### Q-007 BL-017 の完了の判定の方式

**Status**

未回答

**Question**

Windows 専用の 3 ソース (`ipc_transport_unix_windows.c`、`ipc_transport_pipe_windows.c`、`ipc_win_security.c`) の条件網羅 (C2) の完了を、どの方式で判定しますか。

**Context**

- **規範**: `framework/testfw/docs/how-to-test.md` の「カバレッジの基準」(25 行) は、条件網羅を原則とし、命令網羅の充足をもって完了としないと定めます。「計測は Linux を正本とする」(36 行) は、条件網羅の充足確認を Linux (gcov / gcovr) で行い、Windows では行網羅だけを確認すると定めます。Windows の OpenCppCoverage は行カバレッジだけを提供します (see: https://github.com/OpenCppCoverage/OpenCppCoverage#features)。3 ソースは全体が `#if defined(PLATFORM_WINDOWS)` で囲まれ、Linux では計測できません。規範は Windows 専用ソースの C2 の判定方法を定めていません。
- **規模**: 3 ソースの判定と既存テストの件数は次のとおりです (`if (` と `&&`、`||` の出現数による概数)。Linux 版の `ipc_transport_unix_linux.c` (`if` 77、`&&`/`||` 17) のテスト `ipcTransportUnixLinuxTest` は 71 件と inject を持ちます。調査役は、ループと三項演算子を含めて 3 ソースの条件をおよそ 290 個、Linux 版と同じ密度なら追加のテストを 150 件前後と見積もっています。推進計画の規模感「中」(180 行) より大きくなる見込みです。

| ソース | `if` | `&&` / `||` | static 関数 | テスト | 件数 | inject |
| --- | --- | --- | --- | --- | --- | --- |
| `ipc_transport_unix_windows.c` (1481 行) | 99 | 21 | 61 | `ipcTransportUnixWindowsTest` | 12 | なし |
| `ipc_transport_pipe_windows.c` (1353 行) | 95 | 22 | 47 | `ipcTransportPipeTest` | 14 | なし |
| `ipc_win_security.c` (232 行) | 18 | 4 | 2 | `ipcWinSecurityTest` | 4 | なし |

- **Windows で分岐を計測する手段 (調査役の確認)**:
    - Microsoft.CodeCoverage.Console は、公式ページに分岐や条件の指標の記載がありません (see: https://learn.microsoft.com/en-us/visualstudio/test/microsoft-code-coverage-console-tool)。
    - MSVC の `/fsanitize-coverage` は試験的な機能で、ファジング用の呼び出しを挿入するだけで、報告は出ません (see: https://learn.microsoft.com/en-us/cpp/build/reference/fsanitize-coverage)。
    - clang-cl と LLVM のソース ベースのカバレッジは分岐と MC/DC を表示できます (see: https://clang.llvm.org/docs/SourceBasedCodeCoverage.html)。ただし makefw の Windows は `cl.exe`、`link.exe`、`lib.exe` を前提とし (`framework/makefw/makefiles/prepare.mk` の 224 行の `cl.exe` の確認、`_msvc_compile.mk`、`_flags.mk`)、導入にはコンパイラの切り替え、計測の実行時ライブラリのリンク、結果の変換、CI のランナーへの導入、`/ALTERNATENAME` を使う mock の互換確認が要ります。
- **各案の具体例**:

```markdown
<!-- 案 A: 条件対応表の例 (1 行が 1 つの条件) -->
| 行 | 判定 | 条件 | 真を通すテスト | 偽を通すテスト | 到達できない理由 |
| --- | --- | --- | --- | --- | --- |
| 403 | `if (!GetNamedPipeServerProcessId(...))` | 呼び出しの失敗 | PeerPidQueryFailure | ConnectSucceeds | - |
```

```text
案 B: Windows で clang-cl と LLVM のソースベースのカバレッジを導入し、分岐を実測する。
      framework/makefw と framework/testfw の Windows の計測の変更を伴う別案件になる。
案 C: Windows 専用ソースは行網羅だけで完了とし、その旨を how-to-test.md に明記する。
      25 行の「命令網羅の充足をもって完了としない」原則の例外になる。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 条件対応表、OpenCppCoverage の行網羅、テストの実行結果を併用して判定する。
- [ ] B: Windows で分岐を計測できる仕組みを別案件で導入し、その完了後に実測で判定する。
- [ ] C: Windows 専用ソースは行網羅だけで完了とし、規範に明記する。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 規範の C2 の原則の維持と、ツールの導入を待たずに着手できること  
理由: C は規範の 25 行の原則と矛盾します。B は makefw の Windows のコンパイラの前提を変える framework の別案件の規模で、BL-017 の中では過大です。MSVC だけで分岐を計測する実用の手段は、公式文書の範囲では見つかりません。A は「到達できない条件への対処」(52 行) の手順を OS を問わず適用する形で、規範の延長として扱えます。調査役も同じ推奨 (確度は中) です。  
重要な制約: A の判定は人手の照合に依存するため、ソースを変更すると表が古くなります。表の置き場所と更新の扱いを [Q-010](#q-010-条件対応表の置き場所) で確認します。作成中の案件の Q-022 も、Windows の確認に条件対応表を使う前提で書かれているため、この Q と同じ判断にそろえます。どの案でも、Windows 専用ソースの判定方法を `how-to-test.md` に書き足すかを最終仕様で決めます。

**Related**

[Q-008](#q-008-bl-017-の着手の時期)、[Q-009](#q-009-testfw-に足りない-windows-api-の-mock)、[Q-010](#q-010-条件対応表の置き場所)

### Q-008 BL-017 の着手の時期

**Status**

未回答

**Question**

BL-017 の実装 (3 ソースのテストの追加) を、作成中の案件 `261220-cplat-account-of-peer-and-owner-security` の実装に対して、いつ始めますか。

**Context**

- **経緯と背景**: 推進計画は、P08 (この案件) を P09、P10 (作成中の案件が統合した BL-002、BL-003) より先に置いています (`261211-remaining-backlog-plan-design.md` の 180 行から 182 行、210 行)。同じライブラリを変更する案件は並行させない規則です (同 155 行)。
- **作成中の案件が提案している変更** (いずれも未回答で、推奨の案の内容です):
    - Q-003: `cplat_ipc_internal_win_get_current_user_sid_string` を廃止し、呼び出し元 (`ipc_win_security.c` の 87 行、`ipc_transport_unix_windows.c` の 1377 行) を書き換えます。
    - Q-004: 接続相手の確認を新しい公開関数へ置き換えます。対象は `ipc_transport_pipe_windows.c` の 403 行から 415 行、`ipc_transport_unix_windows.c` の 1138 行から 1162 行、`ipc_win_security.c` の 136 行の関数です。
    - Q-021: `ipc_win_security.c` と `ipcWinSecurityTest/` を削除し、`ipcTransportPipeTest/` と `ipcTransportUnixWindowsTest/` の `ADD_SRCS` からも外します。
    - Q-023: 実装は先行案件 `261220-cplat-test-placement-exceptions` の完了後に始めます。
- **影響**: BL-017 の 3 ソースはすべて、作成中の案件の変更対象です。BL-017 を先に実装すると、`ipc_win_security.c` のテストは削除され、2 つのトランスポートでは書き換えた条件の分のテストと条件対応表を作り直すことになります。BL-013 (`mock_cplat_ipc`) は 3 ソースに触れないため、この影響を受けません。調査役も同じ点を独立に指摘しています。
- **各案の順序**:

```text
案 A (推奨): 先行案件の完了 → この案件の BL-013 → 作成中の案件の実装 → この案件の BL-017
案 B: 先行案件の完了 → この案件の BL-013 と BL-017 → 作成中の案件の実装 (推進計画の順)
案 C: 先行案件の完了 → 作成中の案件の実装 → この案件の BL-013 と BL-017
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) BL-013 は先行案件の完了後に進め、BL-017 は作成中の案件の実装の完了後に始める。
- [ ] B: 推進計画の順のまま、BL-013 と BL-017 を作成中の案件より先に実装する。
- [ ] C: この案件全体を、作成中の案件の実装の完了後に始める。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 作り直しの回避と、影響のない項目の早期の解消  
理由: BL-017 の対象のソースが作成中の案件で変わることが分かっているため、変更の後に条件を洗い出せば、テストと条件対応表を一度で作れます。BL-013 は対象が重ならないため、待つ理由がありません。B は作り直しが生じ、C は BL-013 を理由なく待たせます。  
重要な制約: A では、この案件の完了が作成中の案件の完了に依存します。作成中の案件の Q-021 で `ipc_win_security.c` が残る回答になった場合は、そのソースも BL-017 の対象に残ります。BL-013 と作成中の案件の実装は同じ `app/cplat` を変更するため、並行させずに順に進めます。

**Related**

[Q-007](#q-007-bl-017-の完了の判定の方式)、[Q-009](#q-009-testfw-に足りない-windows-api-の-mock)、`app/cplat/docs/prompts/current/261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-003、Q-004、Q-021、Q-023

### Q-009 testfw に足りない Windows API の mock

**Status**

未回答

**Question**

BL-017 で、失敗を注入したい Windows API の mock が testfw にない場合、どう扱いますか。

**Context**

- **確かめ直した事実**: 3 ソースが呼ぶ Windows API のうち、次の 8 個は `framework/testfw/include/mock_*.h` と `app/cplat/test/include/` のどちらにも定義がありません (自分の検索と調査役の検索の結果が一致)。`WSAIoctl`、`WSAPoll`、`CreateEventW`、`GetTokenInformation`、`OpenProcess` などのほかの API は mock があります。
    - `ipc_transport_unix_windows.c`: `WSASocketW` (1359 行)、`SetFileInformationByHandle` (1236 行)、`CreateMutexW` (1406 行)、`LocalFree`
    - `ipc_transport_pipe_windows.c`: `CreateIoCompletionPort` (3 か所)、`PeekNamedPipe` (2 か所)、`LocalFree`
    - `ipc_win_security.c`: `EqualSid`、`ConvertStringSecurityDescriptorToSecurityDescriptorW`
- **置き換えの範囲の制約**: 置き換えのヘッダーは `TEST_SRCS` のソースにだけ効き、`ADD_SRCS` で取り込んだソース (`ipcTransportPipeTest` と `ipcTransportUnixWindowsTest` の `ipc_win_security.c` など) には効きません (各 `makepart.mk` のコメント)。
- **規範と前例**: `framework/testfw/docs/how-to-test.md` の「到達できない条件への対処」(52 行) は、inject、mock による失敗の注入の順に試し、それでも到達できない条件は理由をテスト コードに残すと定めています。対策元の案件の LADR-001 (`261205-process-orchestration-sample-backlog-phase3-lightadr.md` の 57 行) は、条件網羅の充足で足りない OS の API の mock が見つかった場合に、testfw へ追加すると決めています。testfw への書き込みは、testfw へ書き込むほかの案件のコミットの後に行う規則です。
- **影響**: testfw の mock の追加は `framework/testfw` (別のサブモジュール) の変更になり、すべてのテストのビルドに影響します (推進計画の 155 行は、testfw を変更する案件とテストを実行するほかの案件を並行させないと定めています)。mock のヘッダーを変えた場合は、提供元の testfw を先に make してから利用側のテストを実行します。
- **各案の具体例**:

```text
案 A (推奨): 足りない mock を testfw の mock_windows.h などに追加し、この案件で失敗の経路へ到達させる。
案 B: testfw は変えず、到達できない条件として理由をテスト コードに記録する。
案 C: 足りない mock の追加は別案件にし、この案件では理由を記録して残課題に送る。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 足りない mock を testfw に追加し、この案件で失敗の経路へ到達させる。
- [ ] B: testfw は変えず、到達できない理由をテスト コードに記録する。
- [ ] C: mock の追加を別案件にし、この案件では理由を記録して残課題に送る。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 規範の対処の順序 (mock による注入を、理由の記録より先に試す) と過去の決定 (LADR-001) との整合  
理由: 規範は、mock で到達できる失敗の経路を「到達できない」として記録することを認めていません。足りない mock の追加は LADR-001 で先例があり、新しい OS API には testfw の mock を用意する運用とも一致します。  
重要な制約: testfw の変更は、ほかの案件の testfw への書き込みとの順序の調整が要ります。追加する mock の一覧は、作成中の案件の実装の後のソースで条件対応表を作ってから (WBS の 4.7) 確定します。`LocalFree` のように失敗が判定に使われない関数は、追加の対象から外れる場合があります。

**Related**

[Q-007](#q-007-bl-017-の完了の判定の方式)、[Q-008](#q-008-bl-017-の着手の時期)

### Q-010 条件対応表の置き場所

**Status**

未回答

**Question**

[Q-007](#q-007-bl-017-の完了の判定の方式) で A (条件対応表を使う) を選んだ場合に、条件対応表をどこに置きますか。

**Context**

- **経緯と背景**: 条件対応表は、各条件の真と偽をどのテストが通すかを示す照合の記録です。ソースを変更すると内容が古くなります。
- **関係する規則**: リポジトリの規則では、正本の文書は最終仕様だけを書き、作業の経緯は `docs/prompts/` の記録に残します。`framework/testfw/docs/how-to-test.md` (52 行) は、到達できない条件の理由をテスト コードのコメントに残すと定めています。テストの `results/` は `.gitignore` の対象 (`app/cplat/test/src/libcplat_ipcTest/.gitignore` の 37 行) で、管理されません。
- **各案の具体例**:

```text
案 A (推奨): この案件の記録 (app/cplat/docs/prompts/current/261220-cplat-ipc-test-completion-*.md) に置き、
            到達できない条件の理由だけをテスト コードのコメントにも残す。
案 B: 各テスト ディレクトリに条件対応表のファイル (例: ipcTransportPipeTest/conditions.md) を置き、管理する。
      ソースの変更のたびに更新が要る。
案 C: 表は作らず、各テストの先頭のコメントに、通す条件の行番号を書く。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) この案件の記録に置き、到達できない条件の理由だけをテスト コードに残す。
- [ ] B: 各テスト ディレクトリに条件対応表のファイルを置いて管理する。
- [ ] C: 表は作らず、各テストのコメントに通す条件を書く。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 規範との整合 (経緯は記録へ、到達できない理由はテスト コードへ) と、保守の負担の抑制  
理由: 条件対応表は特定の版のソースに対する照合の結果で、ソースの変更とともに古くなります。案件の記録に置けば、判定の根拠を残しつつ、管理するファイルを増やしません。B はソースの変更のたびに表の更新を求めることになり、更新の漏れが起きやすくなります。  
重要な制約: [Q-007](#q-007-bl-017-の完了の判定の方式) で A 以外を選んだ場合は回答不要です。

**Related**

[Q-007](#q-007-bl-017-の完了の判定の方式)

### Q-011 変更するテストの既存の空行の指摘

**Status**

未回答

**Question**

BL-017 で変更するテストのファイルに残る `check_c_blank_lines.py` の既存の指摘 (対策元の BL-022 の一部) を、この案件で直しますか。

**Context**

- **確かめ直した事実**: 2026-12-20 12:12 JST に `python3 app/general/bin/check_c_blank_lines.py app/cplat/test/src/libcplat_ipcTest` を実行し、50 件の指摘を確かめました (対策元の記載と同じ)。このうち BL-017 の対象は `ipcTransportPipeTest/ipcTransportPipeProtectionTest.cc` の 17 件と `ipcWinSecurityTest/ipcWinSecurityTest.cc` の 2 件です。`app/cplat/test/src/integration/ipc` は 76 件で、対策元の記載 (74 件) より 2 件多くなっています。
- **推進計画の割り当て**: BL-022 は推進計画の P06 (テストのコメントの検査の残り) に割り当てられ (`261211-remaining-backlog-plan-design.md` の 177 行)、未着手です。
- **各案の影響**:
    - 案 A: BL-017 で変更する 2 ファイルの 19 件をこの案件で直し、BL-022 の残りは P06 に残します。対策元の BL-022 に、一部を直した記録が要ります。
    - 案 B: 直さず、P06 に任せます。この案件で追加するテストの行は指摘 0 件にします。

**Answer**

選択方式: 単一選択

- [ ] A: 変更する 2 ファイルの既存の指摘 (19 件) をこの案件で直す。
- [ ] B: (推奨) 既存の指摘は直さず、P06 に任せる。この案件で追加する行は指摘 0 件にする。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: B  
優先した基準: 推進計画の割り当ての維持と、差分の目的の分離  
理由: BL-022 は 13 ファイルの一括修正として P06 に割り当て済みです。一部だけをこの案件で直すと、BL-022 の対処が 2 つの案件に分かれ、記録の整合を取る手間が増えます。テストの追加の差分と空行の整形の差分を分けておけば、追加したテストの確認もしやすくなります。  
重要な制約: [Q-008](#q-008-bl-017-の着手の時期) で A を選び、作成中の案件が `ipcWinSecurityTest/` を削除した場合、そのファイルの 2 件は削除とともに消えます。

**Related**

[Q-008](#q-008-bl-017-の着手の時期)

### Q-012 受入確認の範囲

**Status**

未回答

**Question**

この案件の受入確認を、どの環境でどこまで行いますか。

**Context**

- **経緯と背景**: BL-013 の確認と BL-017 のテストは Windows での実行が要ります。リポジトリの運用では、WSL のセッションが指揮し、Windows 固有の確認だけを Windows のセッションへ依頼します。`AGENTS.md` の「変更後の確認」は、変更を含む最も狭いディレクトリで `make` と `make test` を実行し、`.warn` を確かめるよう定めています。framework または複数の app にまたがる全体テストは、コストを説明してからユーザーに確認します。
- **環境ごとにできること**:
    - Linux (WSL): `mockCplatIpcTest` の実行、testfw の mock の追加のビルド (Windows 専用の 3 テストは Linux ではテストが 0 件になります)。
    - Windows のセッション: `mockCplatIpcTest` と 3 テストの `make`、`make test`、OpenCppCoverage の行網羅の結果。
    - CI (GitHub Actions): 両 OS のビルドとテスト。[Q-009](#q-009-testfw-に足りない-windows-api-の-mock) で testfw を変更する場合は、testfw を使うすべてのテストに影響します。
- **各案の範囲**:

```text
案 A (推奨): 変更したディレクトリの局所の make と make test を Linux と Windows のセッションで行い、
            testfw を変更した場合は CI の両 OS の結果も確かめる。全体テストは行わない。
案 B: 案 A に加え、app/cplat 全体のテストを両 OS で行う (Windows の cplat の全体テストは約 3 時間)。
案 C: Linux の局所の確認だけを受入条件とし、Windows の確認を別案件へ送る。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 変更したディレクトリの局所の確認を両 OS で行い、testfw を変更した場合は CI の両 OS の結果も確かめる。
- [ ] B: A に加えて、`app/cplat` の全体テストを両 OS で行う。
- [ ] C: Linux の局所の確認だけを受入条件とし、Windows の確認を別案件へ送る。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 変更の影響範囲に見合う確認と、Windows でしか確かめられない項目の確実な確認  
理由: この案件の変更はテストと mock に限られ、製品のソースは変えません (BL-020 をこの案件で扱い、[Q-003](#q-003-sid-の書式が-windows-と異なる場合の扱い) で修正する場合を除く)。BL-013 と BL-017 の目的は Windows での確認そのものなので、C では目的を果たせません。testfw の変更は利用するすべてのテストに影響するため、局所の確認に加えて CI で両 OS の結果を確かめます。  
重要な制約: Windows のセッションへの依頼は、WSL のセッションが手順と確認の観点を示して行います。

**Related**

[Q-004](#q-004-bl-013-の委譲の確認の方法)、[Q-005](#q-005-bl-013-で確かめる範囲)、[Q-007](#q-007-bl-017-の完了の判定の方式)、[Q-009](#q-009-testfw-に足りない-windows-api-の-mock)
