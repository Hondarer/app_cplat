<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 11:50:28 JST
最終更新エージェント: agy
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-of-peer-and-owner-security-overview.md` (削除あり)
下流文書: `261220-cplat-account-of-peer-and-owner-security-lightadr.md`、`261220-cplat-account-of-peer-and-owner-security-design.md`、`261220-cplat-account-of-peer-and-owner-security-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 他プロセス・接続相手アカウントと所有者属性 検討

## 明確化のための確認項目

### Q-001 BL-020 をこの案件に含めるか

**Status**

未回答

**Question**

`261205-process-orchestration-sample-backlog-phase3-backlog.md` の `BL-020` (識別子権限が `2^32` 以上の SID の文字列化の Windows 実機確認) を、この案件に含めて実施しますか。

**Context**

- **経緯と背景**: 推進計画 (`261211-remaining-backlog-plan-design.md`) では、`BL-002` が `P09`、`BL-003` が `P10`、`BL-020` は `P08` (`BL-013`、`BL-017` と同じテスト補完案件) に割り当てられています。一方、本案件で `BL-003` を公開 API に引き上げる際、現行の SDDL 生成経路をそのまま使うと `cplat_account_id_to_string()` の出力を `ConvertStringSecurityDescriptorToSecurityDescriptorW()` に渡す構造になります。
- **根拠資料**: [261205-process-orchestration-sample-backlog-phase3-backlog.md](../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md)、[261211-remaining-backlog-plan-design.md](../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md)、[account_id.c](../../../prod/libsrc/cplat/account/account_id.c#L342-L422)、[accountIdTest.cc](../../../test/src/libcplatTest/account/accountIdTest/accountIdTest.cc#L1029-L1055)、[ipc_win_security.c](../../../prod/libsrc/cplat_ipc/ipc_win_security.c#L48-L132)。
- **現行ソースとの照合結果**:
    - 対策元 `backlog.md` では `account_id_format` が 360〜378 行、`cplat_ipc_internal_win_get_current_user_sid_string` が 38〜57 行、`cplat_ipc_internal_win_make_owner_security` が 61〜120 行と記載されています。現行ソースではそれぞれ 342〜422 行 (権限分岐は 363〜383 行)、48〜67 行、71〜132 行です。
    - `accountIdTest.cc` には `from_string_and_to_string_round_trip_authority_2_pow_32` (1030 行) と `from_string_and_to_string_round_trip_authority_2_pow_40` (1055 行) があり、cplat 内部の往復変換は検証済みですが、`ConvertSidToStringSidW` および `ConvertStringSecurityDescriptorToSecurityDescriptorW` との Windows 実機比較はありません。
- **各案の影響**:
    - 案 A (推奨): 本案件で `BL-003` の Windows 実機確認と一緒に合成 SID テストを追加し、`BL-020` を閉じます。推進計画 `P08` からの移動となるため、第 3 ゲート後の記録整合が必要です。
    - 案 B: `BL-020` は `P08` に残し、本案件の対象を `BL-002` と `BL-003` に絞ります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) この案件に含め、Windows 実機確認で `BL-020` もあわせて解消する。
- [ ] B: この案件には含めず、推進計画の `P08` に残す。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全性の裏付け優先、検証の一括化  
理由: [Q-019](#q-019-セキュリティ記述子の構築方式) で SDDL 構築を維持する場合、`cplat_account_id_to_string()` の出力が Windows の SDDL 解釈器と整合することが `BL-003` 公開 API の正しさの根拠になります。ただし、[Q-019](#q-019-セキュリティ記述子の構築方式) でバイナリ ACL 構築を選ぶ場合、`BL-020` は `BL-003` の経路から外れるため B の合理性が高まります。

**Related**

[Q-019](#q-019-セキュリティ記述子の構築方式)、[Q-022](#q-022-受入確認の-os-範囲と網羅基準)

### Q-002 既存の所有者限定 DACL 作成箇所の統合範囲

**Status**

未回答

**Question**

`cplat` 内で所有者限定の DACL を自前作成している既存 3 か所のうち、今回の公開 API への置き換え対象をどこまでにしますか。

**Context**

- **経緯と背景**: 調査の結果、Windows の所有者限定セキュリティ記述子を組み立てる処理が `app/cplat` 内に 3 か所あります。各所で許可対象・アクセス権・構築手段が異なります。
- **根拠資料**: [ipc_win_security.c](../../../prod/libsrc/cplat_ipc/ipc_win_security.c#L71-L132)、[file.c](../../../prod/libsrc/cplat/crt/file.c#L821-L873)、[elevated_process.c](../../../prod/libsrc/cplat/runtime/elevated_process.c#L1775-L1805)。
- **3 か所の比較**:

| 箇所 | 構築方式 | 許可対象とアクセス権 | 継承 |
| --- | --- | --- | --- |
| `cplat_ipc/ipc_win_security.c` (71〜132 行) | SDDL (`cplat_account_id_to_string`) | 作成ユーザー (`GA`)、任意で `LocalSystem` (`GA`) | 無効 (`D:P`) |
| `cplat/crt/file.c` (821〜873 行) | SDDL (`ConvertSidToStringSidW` 直接) | `SYSTEM` (`FA`)、`Administrators` (`FA`)、実行ユーザー (`FA`) | 無効 (`D:P`) |
| `cplat/runtime/elevated_process.c` (1775〜1805 行) | バイナリ ACL (`InitializeAcl` / `AddAccessAllowedAce`) | `SYSTEM` (`GA`)、`Administrators` (`FILE_GENERIC_WRITE`)、実行ユーザー (`GA`) | なし |

- **補足**: `crt/file.c` のコメント (818〜819 行) には、昇格プロセスでは所有者が Administrators になるため `OW` ではなく実行ユーザーの SID を指定する理由が記されています。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `ipc_win_security.c` (と `cplat_ipc` の 2 呼び出し元) だけを置き換え、`crt/file.c` と `elevated_process.c` は対象外にする。
- [ ] B: `ipc_win_security.c` と `crt/file.c` を新 API に統一する (`Administrators` の有無やアクセス権 `GA`/`FA` の差を表現できる設計が必要)。
- [ ] C: 3 か所すべてを新 API に統一する (`Administrators` への権限差やバイナリ ACL からの移行を伴う)。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全性優先 (既存動作の回帰回避)、変更範囲の明確化  
理由: 3 か所でアクセス権 (`GA`、`FA`、`FILE_GENERIC_WRITE`) と許可対象 (`Administrators` の有無) が異なるため、一括統合すると `crt/file.c` や `elevated_process.c` のセキュリティ契約まで変えるおそれがあります。今回の `BL-003` の対象である `ipc_win_security.c` に絞って引き上げ、既存 2 か所の統合は別課題として残すほうが安全です。

**Related**

[Q-017](#q-017-所有者属性の許可対象の指定方式)

### Q-003 現在ユーザー SID 文字列取得の内部関数の扱い

**Status**

未回答

**Question**

`ipc_win_security.c` (48〜67 行) に残る `cplat_ipc_internal_win_get_current_user_sid_string()` をどのように扱いますか。

**Context**

- **経緯と背景**: `cplat_ipc_internal_win_get_current_user_sid_string()` は、`cplat_account_get_current()` と `cplat_account_id_to_string()` を順に呼ぶだけの 2 関数合成です。現在は `ipc_win_security.c` (87 行) と `ipc_transport_unix_windows.c` (1377 行、`acquire_instance_mutex`) が呼び出しています。
- **根拠資料**: [ipc_win_security.c](../../../prod/libsrc/cplat_ipc/ipc_win_security.c#L48-L67)、[ipc_transport_unix_windows.c](../../../prod/libsrc/cplat_ipc/ipc_transport_unix_windows.c#L1364-L1400)、[coding-guideline.md](../../../docs/coding-guideline.md) の「ラッパーを作る条件」。
- **現行コード引用**:

```c
int cplat_ipc_internal_win_get_current_user_sid_string(char *sid_out, size_t sid_size, cplat_error *detail_out)
{
    cplat_account_id user_id;
    int rc;

    if ((sid_out == NULL) || (sid_size == 0U))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    sid_out[0] = '\0';

    rc = cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, &user_id, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    return cplat_account_id_to_string(sid_out, sid_size, &user_id);
}
```

- **規範との整合性**: `cplat` コーディング規範の「ラッパーを作る条件」では、プラットフォーム差異の吸収や安全性強化を伴わず既存 API を組み合わせるだけの関数を公開 API に増やす根拠が弱くなります。一方、`cplat_ipc` の内部に残す場合は `ipc_win_security.c` と `ipcWinSecurityTest` の存続理由になります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 廃止し、呼び出し元で `cplat_account_get_current()` と `cplat_account_id_to_string()` を直接呼ぶ。
- [ ] B: `cplat` の公開 API として引き上げる (例: `cplat_account_get_current_string()`。2 関数の単純合成となるため規範上の根拠が弱い)。
- [ ] C: `cplat_ipc` の内部関数として残す。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 設計統一優先 (規範準拠)、不要な中間層の削減  
理由: 既存の公開 API 2 個の呼び出しで同じ動作を得られ、`cplat_ipc_internal_win_get_current_user_sid_string()` を廃止すれば `ipc_win_security.c` を丸ごと撤去できる見込みです。

**Related**

[Q-021](#q-021-ipcwinsecuritytest-等の既存テスト構成の扱い)

### Q-004 接続相手検証の書き換え対象範囲

**Status**

未回答

**Question**

`BL-002` の新設 API へ置き換える既存コードの範囲をどこまでにしますか。

**Context**

- **経緯と背景**: 対策元 `backlog.md` の `BL-002` は、`cplat_ipc` が OS API を直接呼んで接続相手のユーザーを確認している箇所を `cplat` 公開 API へ置き換えることを本来あるべき姿としています。現行ソースでは次の箇所が該当します。
- **根拠資料**: [ipc_win_security.c](../../../prod/libsrc/cplat_ipc/ipc_win_security.c#L136-L190)、[ipc_transport_pipe_windows.c](../../../prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c#L403-L415)、[ipc_transport_unix_windows.c](../../../prod/libsrc/cplat_ipc/ipc_transport_unix_windows.c#L1138-L1162)、[ipc_transport_unix_linux.c](../../../prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c#L1007-L1020)、[elevated_process.c](../../../prod/libsrc/cplat/runtime/elevated_process.c#L1909-L1925)。
- **現行ソースとの照合結果**:
    - 対策元 `backlog.md` では `cplat_ipc_internal_win_verify_process_user` が 126 行と記載されていますが、現行 `ipc_win_security.c` では 136 行です。
    - 対策元 `backlog.md` では `ipc_transport_unix_linux.c` が 1005〜1010 行と記載されていますが、現行の `verify_peer_uid` は 1007〜1020 行 (`SO_PEERCRED` は 1014 行、比較は 1019 行) です。
    - `ipc_transport_pipe_windows.c` の呼び出しは 410 行 (`GetNamedPipeServerProcessId` は 403 行)、`ipc_transport_unix_windows.c` の呼び出しは 1161 行 (`WSAIoctl(SIO_AF_UNIX_GETPEERPID)` は 1154 行) です。
    - なお、`runtime/elevated_process.c` (1918 行) は `GetNamedPipeClientProcessId` で **アカウント** ではなく起動した **子プロセスの PID 一致** を確かめているため、用途が異なります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `cplat_ipc` の 3 トランスポート (`ipc_transport_pipe_windows.c`、`ipc_transport_unix_windows.c`、`ipc_transport_unix_linux.c`) を新 API へ置き換え、`cplat_ipc_internal_win_verify_process_user()` を廃止する。`elevated_process.c` は対象外にする。
- [ ] B: `cplat` への公開 API 追加だけを行い、`cplat_ipc` の書き換えは後続案件 (`P11` など) に回す。
- [ ] C: `cplat_ipc` の 3 トランスポートに加え、`elevated_process.c` も対象に含める。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: `BL-002` の受入要件充足、変更範囲の明確化  
理由: `cplat_ipc` の 3 トランスポートを同じ変更で置き換えることで、重複する OS API 直接呼び出しを即座に解消できます。`elevated_process.c` は PID そのものの一致検証であり、`cplat_account_id` を得る処理ではないため対象外が適切です。

**Related**

[Q-005](#q-005-別プロセス取得の対象識別子と型)、[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型)、[Q-012](#q-012-別プロセス取得失敗時の結果コード分類)

### Q-005 別プロセス取得の対象識別子と型

**Status**

未回答

**Question**

別プロセスのアカウントを取得する公開 API は、対象プロセスをどの型で指定しますか。

**Context**

- **経緯と背景**: `cplat_ipc` では、`GetNamedPipeServerProcessId()` (`ipc_transport_pipe_windows.c` 403 行) や `SIO_AF_UNIX_GETPEERPID` (`ipc_transport_unix_windows.c` 1154 行) が OS のプロセス ID を返します。既存の `cplat_process_get_pid()` ([process.h](../../../prod/include/cplat/runtime/process.h#L90)) は戻り値型に `uint32_t` を採用しています。
- **優先順位と規範との照合**:
    - 優先順位は **安全 > C 標準と同じ使い勝手 > 世間の事例に近い両 OS 共通の基盤** です。
    - `app/cplat/docs/coding-guideline.md` は、OS 固有の型を公開 API へ露出しない方針です。Windows の `DWORD` や Linux の `pid_t` を公開ヘッダーへ直接出す案は、この方針と矛盾します。
    - 一方、PID による指定には、ID の取得から `OpenProcess` / `/proc/<pid>` 参照までの間にプロセスが終了し、同じ PID が別ユーザーのプロセスへ再利用される競合 (TOCTOU) リスクが残ります。この制約は Doxygen に明記する必要があります。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): uint32_t process_id を受け取る (OS 型を露出しない) */
CPLAT_EXPORT int CPLAT_API cplat_account_get_process(uint32_t process_id,
                                                     cplat_account_kind kind,
                                                     cplat_account_current which,
                                                     cplat_account_id *id_out,
                                                     cplat_error *detail_out);
```

```c
/* 案 B: cplat_process ハンドルのみ受け取る (接続相手の PID には使えず BL-002 を解けない) */
CPLAT_EXPORT int CPLAT_API cplat_account_get_process(const cplat_process *process,
                                                     cplat_account_kind kind,
                                                     cplat_account_id *id_out,
                                                     cplat_error *detail_out);
```

```c
/* 案 C: OS 固有型 (DWORD / pid_t) を直接受け取る (cplat の OS 型非露出方針と矛盾) */
#if defined(PLATFORM_WINDOWS)
CPLAT_EXPORT int CPLAT_API cplat_account_get_process(DWORD process_id, ...);
#else
CPLAT_EXPORT int CPLAT_API cplat_account_get_process(pid_t process_id, ...);
#endif
```

(注: `kind`、`which`、引数順は [Q-006](#q-006-別プロセス取得の対象種別)、[Q-007](#q-007-別プロセス取得の-linux-の-id-区分)、[Q-013](#q-013-bl-002-新設関数の引数順序) で個別に確定します。)

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `uint32_t process_id` で指定し、PID 再利用リスク (TOCTOU) を Doxygen に明記する。
- [ ] B: `cplat_process *` ハンドル経由のみとし、PID 指定の公開 API は設けない (接続相手 PID から呼べず、`BL-002` を満たせない)。
- [ ] C: OS 固有型 (`DWORD` / `pid_t`) で指定する (`cplat` の OS 型非露出方針と矛盾する)。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全上の制約の明示、両 OS 共通の ABI (`cplat_process_get_pid()` との型統一)  
理由: `GetNamedPipeServerProcessId()` 等から得た PID をそのまま渡せるため `BL-002` を満たせ、OS 固有ヘッダーへの依存も増えません。PID 再利用リスクは完全には消せないため、接続相手の確認には可能な限りハンドル/ソケット ベースの API ([Q-008](#q-008-接続相手ソケット取得の要否とハンドル型)) を優先するよう Doxygen で案内します。

**Related**

[Q-006](#q-006-別プロセス取得の対象種別)、[Q-007](#q-007-別プロセス取得の-linux-の-id-区分)、[Q-024](#q-024-別プロセス取得で-process_id-に-0-を渡したときの扱い)

### Q-006 別プロセス取得の対象種別

**Status**

未回答

**Question**

別プロセスのアカウント取得 API は、ユーザー識別子だけを対象にしますか、それともグループ識別子も取得できるようにしますか。

**Context**

- **経緯と背景**: 既存の `cplat_account_get_current()` ([account.h](../../../prod/include/cplat/account/account.h#L118-L119)) は `cplat_account_kind kind` (`CPLAT_ACCOUNT_KIND_USER` / `CPLAT_ACCOUNT_KIND_GROUP`) を受け取ります。
- **OS の対応**:
    - Windows: `OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION)` → `OpenProcessToken(TOKEN_QUERY)` → `GetTokenInformation()` で、`TokenUser` (`USER`) と `TokenPrimaryGroup` (`GROUP`) の双方を取得できます (`account_windows.c` 297〜348 行の既存パターンと同じ)。
    - Linux: `/proc/<pid>/status` の `Uid:` / `Gid:` 行から実・実効 uid/gid を取得できます。
- **補足**: `BL-016` (共通サービス空間、`CPLAT_IPC_ACCESS_GROUP`) で接続相手や別プロセスのグループ確認が必要になる可能性があります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `cplat_account_kind kind` を引数に取り、`CPLAT_ACCOUNT_KIND_USER` と `CPLAT_ACCOUNT_KIND_GROUP` の両方をサポートする。
- [ ] B: ユーザー専用とし、`kind` 引数は置かない (常に `CPLAT_ACCOUNT_KIND_USER` の識別子を返す)。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存 API との設計統一、将来の ABI 破壊回避  
理由: `cplat_account_get_current()` と同じ `kind` 引数を持つことで学習コストと実装分岐を抑えられ、グループ認可 (`BL-016`) の追加時に別関数を増やさずに済みます。

**Related**

[Q-005](#q-005-別プロセス取得の対象識別子と型)、[Q-007](#q-007-別プロセス取得の-linux-の-id-区分)

### Q-007 別プロセス取得の Linux の ID 区分

**Status**

未回答

**Question**

別プロセスのアカウント取得 API で、Linux の実 ID (real) と実効 ID (effective) の区別をどのように表現しますか。

**Context**

- **経緯と背景**: 既存の `cplat_account_get_current()` ([account.h](../../../prod/include/cplat/account/account.h#L71-L78)) は `cplat_account_current which` (`CPLAT_ACCOUNT_CURRENT_REAL` / `CPLAT_ACCOUNT_CURRENT_EFFECTIVE`) を受け取ります。
- **OS の差**:
    - Linux の `/proc/<pid>/status` は `Uid: <real> <effective> <saved> <fs>`、`Gid: <real> <effective> <saved> <fs>` を持つため、実 ID と実効 ID の双方を取得できます。一方、ソケットの `SO_PEERCRED` (`ipc_transport_unix_linux.c` 1019 行) は実効 uid/gid を返します。
    - Windows の `OpenProcessToken()` はプロセスのプライマリ トークンのみを返し、他プロセスの任意スレッドの偽装トークンは取得しません。そのため Windows では `REAL` と `EFFECTIVE` が同じ結果 (プロセスのトークン) になります。
- **各案の比較**:
    - 案 A: `cplat_account_current which` を引数に取り、`REAL` / `EFFECTIVE` を選択できるようにする (Windows ではどちらもプロセスのトークンを返す旨を Doxygen に明記)。
    - 案 B: `which` 引数を置かず、両 OS とも「Linux は実効 ID、Windows はプロセスのトークン」に固定する (`SO_PEERCRED` と一致し、Windows との意味差が出ない)。
    - 案 C: `which` 引数を置かず、「Linux は実 ID、Windows はプロセスのトークン」に固定する (`ipc_transport_unix_linux.c` 1019 行の実効 uid 比較とずれるため、setuid プロセスで挙動差が生じる)。

**Answer**

選択方式: 単一選択

- [ ] A: `cplat_account_current which` を引数に取り、Linux は実/実効を切り替え、Windows はいずれもプロセスのトークンを返す。
- [ ] B: (推奨) `which` 引数を置かず、Linux は実効 ID、Windows はプロセスのトークンに固定する。
- [ ] C: `which` 引数を置かず、Linux は実 ID、Windows はプロセスのトークンに固定する (`SO_PEERCRED` の実効 ID 比較と一致しない)。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: B  
優先した基準: 安全性優先 (実効権限による識別の一貫性)、OS 間での契約の単純化  
理由: 接続相手の権限確認では、setuid 等で切り替わった実効 ID が判断基準になり、`SO_PEERCRED` の挙動とも一致します。また、他プロセスには「単一のスレッドの偽装トークン」という概念が定まらないため、常に無視される引数を Windows 向けに持つより、引数を持たず両 OS で同じ意味に固定するほうが誤用を防げます。

**Related**

[Q-005](#q-005-別プロセス取得の対象識別子と型)、[Q-006](#q-006-別プロセス取得の対象種別)

### Q-008 接続相手ソケット取得の要否とハンドル型

**Status**

未回答

**Question**

`BL-002` の「ソケットの接続相手のアカウント取得」を `cplat` の公開 API として設ける場合、どのハンドル型を受け取る設計にしますか。

**Context**

- **経緯と背景**: 現行の `cplat_ipc` では、Linux (`ipc_transport_unix_linux.c` 1014 行) が生 `int fd` に対して `getsockopt(fd, SOL_SOCKET, SO_PEERCRED, ...)` を呼び、Windows (`ipc_transport_unix_windows.c` 1154 行) が生 `SOCKET sock` に対して `WSAIoctl(sock, SIO_AF_UNIX_GETPEERPID, ...)` を呼んでいます。
- **規範および既存契約との照合**:
    - `app/cplat/docs/coding-guideline.md` の「net カテゴリの公開面の方針」は、`winsock2.h` や `sys/socket.h` を公開ヘッダーから排除し、OS 固有のソケット型を API 境界へ出さない方針です。そのため、案 B (`int fd` / `SOCKET` を直接受け取る) はこの方針と矛盾します。
    - 既存の `cplat_socket` ([socket.h](../../../prod/include/cplat/net/socket.h#L74-L81)) は `typedef intptr_t cplat_socket;` で、Linux の `int` と Windows の `SOCKET` (`UINT_PTR`) を格納できる幅を持ちます。ただし、`socket.h` の冒頭 (3〜4 行) には「**IPv4 ソケット**」と記載されているため、`AF_UNIX` ソケットを渡せるようにするには `socket.h` の説明契約を見直すか、型を共用してよいかの合意が必要です。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): cplat_socket を受け取る */
CPLAT_EXPORT int CPLAT_API cplat_account_get_socket_peer(cplat_socket sock,
                                                         cplat_account_kind kind,
                                                         cplat_account_id *id_out,
                                                         cplat_error *detail_out);
```

```c
/* 案 B: OS 固有型 (int / SOCKET) を受け取る (OS 型非露出方針と矛盾) */
#if defined(PLATFORM_WINDOWS)
CPLAT_EXPORT int CPLAT_API cplat_account_get_socket_peer(SOCKET sock, ...);
#else
CPLAT_EXPORT int CPLAT_API cplat_account_get_socket_peer(int fd, ...);
#endif
```

```c
/* 案 C: ソケットからの PID 取得のみを設け、cplat_account_get_process() と組み合わせる */
CPLAT_EXPORT int CPLAT_API cplat_socket_get_peer_pid(cplat_socket sock,
                                                     uint32_t *pid_out,
                                                     cplat_error *detail_out);
```

- **案 C の制約**: Linux は `SO_PEERCRED` だけで PID を経由せず直接 `uid`/`gid` を安全に取れるのに対し、案 C では必ず PID を経由するため TOCTOU リスクが増え、2 回の呼び出しが必要になります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `cplat_socket` を受け取る接続相手アカウント取得関数を公開し、`cplat_socket` の契約に `AF_UNIX` の受け入れを明記する。
- [ ] B: OS 固有型 (`int fd` / `SOCKET`) を直接受け取る (`net` の公開面方針・OS 型非露出方針と矛盾する)。
- [ ] C: 接続相手アカウント取得関数は設けず、ソケットから PID を取る関数と [Q-005](#q-005-別プロセス取得の対象識別子と型) の関数を組み合わせる。
- [ ] D: ソケット接続相手の取得は `cplat` に追加せず、`cplat_ipc` の内部にとどめる。
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全優先 (Linux で `SO_PEERCRED` の直接取得により PID 再利用を回避)、両 OS 共通 ABI の統一  
理由: 既存の `cplat_socket` (`intptr_t`) を再利用することで新しいハンドル型や OS ヘッダー依存を増やさずに済み、Linux 側では `SO_PEERCRED` の `uid`/`gid` を原子的に取得できます。`socket.h` の「IPv4 ソケット」という記載を「この関数では `AF_UNIX` ソケットも受け付ける」旨へ見直すことが前提となります。

**Related**

[Q-009](#q-009-接続相手ソケット取得の配置カテゴリ)、[Q-010](#q-010-接続相手ソケット取得の対象プロトコルと失敗結果)、[Q-011](#q-011-接続相手ソケット取得の対象種別)

### Q-009 接続相手ソケット取得の配置カテゴリ

**Status**

未回答

**Question**

[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型) で `cplat_socket` を受け取る関数を公開する場合、どの公開ヘッダーとカテゴリに配置しますか。

**Context**

- **経緯と背景**: 関数が `cplat_socket` と `cplat_account_id` の 2 つの型を同時に扱うため、`account` と `net` のどちらを配置先にするかでヘッダー間の依存方向が変わります。
- **現状の依存関係**:
    - `app/cplat/prod/include/cplat/account/account.h` は `base/` のみを include し、`net/` には依存していません。
    - `app/cplat/prod/include/cplat/net/socket.h` は `base/` と `clock/` のみを include し、`account/` には依存していません。
- **各案のトレードオフ**:
    - 案 A (`cplat/account/account.h`): `account` が `net/socket.h` に依存する形になります。ただし `socket.h` は OS ヘッダーを含まないため循環依存や OS 露出は起きません。`cplat_account_*` という命名に統一できます。
    - 案 B (`cplat/net/socket.h`): `net` が `account/account.h` に依存する形になります。`cplat_socket_get_peer_account()` のようにソケット操作としてまとまります。
    - 案 C: `cplat/account/account_peer.h` のような別ヘッダーに分離します (`account.h` 本体から `net/socket.h` への依存を避けられますが、ヘッダー数が増えます)。

**Answer**

選択方式: 単一選択

- [ ] A: `cplat/account/account.h` に置く (`cplat_account_*` の命名で統一。`account.h` から `net/socket.h` への依存が追加される)。
- [ ] B: `cplat/net/socket.h` に置く (`cplat_socket_*` の命名で統一。`socket.h` から `account/account.h` への依存が追加される)。
- [ ] C: (推奨) `cplat/account/` の別ヘッダー (例: `cplat/account/account_socket.h` 等) に分離し、`account.h` と `socket.h` の双方に依存を追加しない。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: C  
優先した基準: モジュール間の疎結合維持、既存ヘッダー利用者への影響抑制  
理由: `account.h` だけを使う利用者に `net/socket.h` の取り込みを強制せず、`socket.h` だけを使う利用者にも `account.h` を強制せずに済みます。なお、`cplat/account/account.h` 1 ファイルにまとめる簡潔さを優先する場合は A も有力です。[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型) で C または D を選んだ場合、本 Q は対象外とします。

**Related**

[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型)

### Q-010 接続相手ソケット取得の対象プロトコルと失敗結果

**Status**

未回答

**Question**

Windows の `SIO_AF_UNIX_GETPEERPID` や非 `AF_UNIX` ソケットなど、接続相手のアカウントを取得できない失敗を、どの結果コードで返しますか。

**Context**

- **経緯と背景**: 現行の `ipc_transport_unix_windows.c` (1138〜1162 行) は、`WSAIoctl(SIO_AF_UNIX_GETPEERPID)` が失敗した場合にエラー番号で区別せずすべて `CPLAT_ERR_UNSUPPORTED` を返します (コメントで「確認が使えない Windows の版と、その版が返すエラー番号は未確認のため」と明記)。なお、`BL-018` は推進計画 (`261211-remaining-backlog-plan-design.md`) で「サポート対象外のため対策不要」として閉じられています。
- **対象プロトコル**: `SO_PEERCRED` (Linux) と `SIO_AF_UNIX_GETPEERPID` (Windows) はどちらも `AF_UNIX` 接続済みストリーム ソケット向けであり、TCP/UDP ソケットでは相手のプロセスやユーザーを取得できません。
- **各案の比較**:
    - 案 A: 現行 `ipc_transport_unix_windows.c` と同じに、`SIO_AF_UNIX_GETPEERPID` 失敗時と非 `AF_UNIX` ソケット時は `CPLAT_ERR_UNSUPPORTED` を返し、生の OS エラーは `detail_out` に格納します。
    - 案 B: 非 `AF_UNIX` ソケット (`ENOPROTOOPT` / `WSAEINVAL` 等) は `CPLAT_ERR_UNSUPPORTED`、それ以外の一時的エラーは `cplat_internal_error_report_*` の標準分類で返します。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `SIO_AF_UNIX_GETPEERPID` 失敗時と非対応プロトコルは `CPLAT_ERR_UNSUPPORTED` に統一し、`detail_out` に OS エラー詳細を記録する。
- [ ] B: 非対応プロトコルだけ `CPLAT_ERR_UNSUPPORTED` とし、その他の OS エラーは標準のエラー写像で分類する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全側への統一、既存挙動との一貫性  
理由: `BL-018` で古い Windows の版がサポート対象外と確定しており、`SIO_AF_UNIX_GETPEERPID` 自体の公式エラー番号仕様も存在しないため、エラー番号に依存した分岐を作る根拠が不足しています。詳細な診断は `detail_out` (`cplat_error`) で保持できるため、呼び出し側の運用を妨げません。[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型) で D を選んだ場合、本 Q は対象外とします。

**Related**

[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型)、[Q-012](#q-012-別プロセス取得失敗時の結果コード分類)

### Q-011 接続相手ソケット取得の対象種別

**Status**

未回答

**Question**

接続相手ソケットのアカウント取得 API は、ユーザー識別子だけを対象にしますか、それともグループ識別子も取得できるようにしますか。

**Context**

- **経緯と背景**: Linux の `SO_PEERCRED` (`struct ucred`) は `uid` と `gid` を同時に返します。Windows では `SIO_AF_UNIX_GETPEERPID` で得た PID からプロセス トークンを開けば、`TokenUser` と `TokenPrimaryGroup` の双方を取得できます。
- **関連要件**: `BL-016` (共通サービス空間) の `CPLAT_IPC_ACCESS_GROUP` では、接続相手のグループによる認可が必要になる可能性があります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `cplat_account_kind kind` を引数に取り、`CPLAT_ACCOUNT_KIND_USER` と `CPLAT_ACCOUNT_KIND_GROUP` の両方をサポートする。
- [ ] B: ユーザー専用とし、`kind` 引数は置かない (常に `CPLAT_ACCOUNT_KIND_USER` を返す)。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: [Q-006](#q-006-別プロセス取得の対象種別) との設計統一、将来の ABI 破壊回避  
理由: 両 OS とも追加のコストなく `GROUP` をサポートでき、`cplat_account_get_current()`・別プロセス取得 API と同じ `cplat_account_kind` の契約にそろえられます。[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型) で C または D を選んだ場合、本 Q は対象外とします。

**Related**

[Q-006](#q-006-別プロセス取得の対象種別)、[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型)

### Q-012 別プロセス取得失敗時の結果コード分類

**Status**

未回答

**Question**

別プロセスのアカウント取得 API が失敗した場合、どの粒度で結果コードを返しますか。

**Context**

- **経緯と背景**: 現行の `ipc_win_security.c` (136〜191 行) は、`OpenProcessToken(self)`・`OpenProcess(peer)`・`read_token_user` の失敗について、メモリ確保失敗 (`CPLAT_ERR_OUT_OF_MEMORY`) 以外をすべて `CPLAT_ERR_PERMISSION_DENIED` として返します。
- **既存実装の事実**: `account_windows.c` (39〜44 行) は `account_windows_token_buffer` という固定長共用体 (`sizeof(TOKEN_USER) + sizeof(void *) + SECURITY_MAX_SID_SIZE`) を使ってトークン情報を読むため、動的確保 (`cplat_malloc`) が不要で `CPLAT_ERR_OUT_OF_MEMORY` 経路自体を減らせます。
- **規範との照合**: `app/cplat/docs/coding-guideline.md` の「エラー処理と戻り値規約」は、分類済みの共通結果コード (`CPLAT_ERR_NOT_FOUND`、`CPLAT_ERR_PERMISSION_DENIED`、`CPLAT_ERR_INVALID_ARGUMENT` など) を返し、OS エラー値を `detail_out` へ格納する方針です。存在しない PID と権限不足をすべて `CPLAT_ERR_PERMISSION_DENIED` に潰すと、呼び出し側で原因を切り分けにくくなります。
- **各案の影響**:
    - 案 A (推奨): `cplat` 公開 API は OS エラーの分類済み結果コード (存在しない PID は `CPLAT_ERR_NOT_FOUND`、権限不足は `CPLAT_ERR_PERMISSION_DENIED` など) と `detail_out` を返します。`cplat_ipc` の接続相手検証側は、自プロセスと一致すると確認できなければ接続拒否 (`CPLAT_ERR_PERMISSION_DENIED`) とする契約を維持できます。
    - 案 B: `OOM` 以外の失敗をすべて `CPLAT_ERR_PERMISSION_DENIED` に統一します (既存の `ipc_win_security.c` と同じですが、一般の `cplat` 公開 API 規約から外れます)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 公開 API は OS エラーに応じた分類済み結果コードと `detail_out` を返し、`cplat_ipc` 側で必要に応じて拒否結果へ変換する。
- [ ] B: 現行 `ipc_win_security.c` と同様に、`OOM` 以外の失敗をすべて `CPLAT_ERR_PERMISSION_DENIED` で返す。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 設計統一優先 (エラー規約準拠)、安全性の両立  
理由: 汎用ライブラリとしては「不在」と「権限不足」を区別するほうが誠実で診断しやすく、`cplat_ipc` の「確認不能なら拒否」という安全契約は呼び出し側で維持できます。

**Related**

[Q-004](#q-004-接続相手検証の書き換え対象範囲)、[Q-005](#q-005-別プロセス取得の対象識別子と型)

### Q-013 BL-002 新設関数の引数順序

**Status**

未回答

**Question**

`BL-002` で新設するアカウント取得関数の引数順序は、どちらの規約にそろえますか。

**Context**

- **経緯と背景**: `app/cplat/docs/coding-guideline.md` の「引数順序規約」には「変換・整形系 (出力先頭)」と「ハンドル・操作系 (操作対象先頭、出力末尾)」の 2 つがあります。既存の `account.h` では次のように混在しています。
    - `cplat_account_get_current(kind, which, id_out, detail_out)` (条件先頭、`id_out`、`detail_out` 末尾)
    - `cplat_account_lookup_name(name, kind, id_out, detail_out)` (入力先頭、`id_out`、`detail_out` 末尾)
    - `cplat_account_token_get_id(token, id_out, detail_out)` (`account_token.h`、対象先頭、`id_out`、`detail_out` 末尾)
    - `cplat_account_get_name(name_out, name_size, detail_out, id)` (出力バッファー先頭、`detail_out`、入力末尾)
- **各案の具体例**:

```c
/* 案 A (推奨): 既存の識別子取得系と同じ (対象・条件..., id_out, detail_out) */
int cplat_account_get_process(uint32_t process_id, cplat_account_kind kind,
                              cplat_account_id *id_out, cplat_error *detail_out);
```

```c
/* 案 B: 変換・整形系と同じ (id_out, detail_out, 対象・条件...) */
int cplat_account_get_process(cplat_account_id *id_out, cplat_error *detail_out,
                              uint32_t process_id, cplat_account_kind kind);
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `(対象/条件..., id_out, detail_out)` 順にし、既存の識別子取得関数 (`cplat_account_get_current`、`cplat_account_lookup_name`、`cplat_account_token_get_id`) とそろえる。
- [ ] B: `(id_out, detail_out, 対象/条件...)` 順にし、`cplat_account_get_name` や変換・整形系規約とそろえる。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 設計統一優先 (既存 `cplat_account_id` 出力 API との一貫性)  
理由: 固定長値型 `cplat_account_id *id_out` を返す既存の 3 関数はすべて `(対象/条件..., id_out, detail_out)` 順であり、本案件の新設関数も同じ「対象から識別子を取得する操作」に該当するためです。

**Related**

[Q-005](#q-005-別プロセス取得の対象識別子と型)、[Q-008](#q-008-接続相手ソケット取得の要否とハンドル型)

### Q-014 同一ユーザー確認の便利関数の要否

**Status**

未回答

**Question**

「接続相手または指定プロセスが現在のユーザーと同じか」を一発で確かめる便利関数を、`cplat` の公開 API に追加しますか。

**Context**

- **経緯と背景**: `cplat_ipc` の 3 トランスポートが行っている検証は、「現在のユーザーを取得 → 相手のユーザーを取得 → `cplat_account_id_equals()` で比較」の 3 呼び出しで表現できます。対策元 `backlog.md` の `BL-002` の本来あるべき姿も「公開関数で取得でき、`cplat_account_id` の比較で確認できること」と記されています。
- **規範との照合**: `app/cplat/docs/coding-guideline.md` の「ラッパーを作る条件」では、既存 API の単純な組み合わせだけの便利関数を増やさない方針です。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 追加しない。利用側で取得 API と `cplat_account_id_equals()` を組み合わせる。
- [ ] B: 同一ユーザー確認用の便利関数も追加する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 公開 API の最小化、設計統一優先  
理由: グループ認可や許可リスト照合 (`BL-016`) では単純な同一ユーザー比較だけでは足りないため、基本プリミティブ (取得 + 比較) のみを公開するほうが無駄がありません。

**Related**

[Q-004](#q-004-接続相手検証の書き換え対象範囲)

### Q-015 BL-003 のプラットフォーム範囲とヘッダー配置

**Status**

未回答

**Question**

`BL-003` (所有者だけに許可する Windows セキュリティ属性の作成) の公開 API を、どのプラットフォーム範囲とヘッダー配置で提供しますか。

**Context**

- **経緯と背景**: `cplat_ipc_internal_win_make_owner_security()` (`ipc_win_security.c` 71〜132 行) は Windows の `SECURITY_ATTRIBUTES` と `PSECURITY_DESCRIPTOR` を組み立てる関数です。Linux には対応する型やオブジェクトが存在しません。
- **規範および機能仕様との照合**:
    - 既存の `app/cplat/prod/include/cplat/win32/win32.h` は `*U` 接尾辞の UTF-8 境界ラッパー専用です。機能仕様 [win32.md](../../../docs/functional-spec/win32.md) は、「**Win32 の結果体系を cplat 共通の結果体系へ変換すること**」「**文字列を扱わない Win32 API のラップ**」「**Win32 API を Linux でも使用できる機能へ抽象化すること**」を適用範囲外と明記しています。
    - したがって、案 B (`win32/win32.h` へ追加) は `win32.md` の適用範囲外と矛盾します。
    - 既存の Windows 専用・共通結果コード規約の公開ヘッダーの前例には、`cplat/runtime/process_priority_windows.h`、`cplat/trace/etw.h`、`cplat/trace/eventlog.h` があります (`exportTest.cc` の `CPLAT_EXPORT_TABLE_PLATFORM` に登録)。
    - 案 C (両 OS 共通で Linux を空操作) は、もし Linux で `CPLAT_OK` を返すと「保護された」と誤解される危険があり、「安全」の優先順位に反します。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) Windows 専用の公開ヘッダー (例: `cplat/account/owner_security_windows.h`) を新設し、共通結果コードと `cplat_error` の規約で提供する。
- [ ] B: `cplat/win32/win32.h` へ Win32 規約の関数として追加する (`docs/functional-spec/win32.md` の適用範囲外と矛盾する)。
- [ ] C: 両 OS 共通の公開 API とし、Linux では `CPLAT_ERR_UNSUPPORTED` を返す。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全優先 (Linux で誤った保護期待を生まない)、規範・機能仕様との整合  
理由: `process_priority_windows.h` と同じ Windows 専用ヘッダーの様式を採ることで、Linux 側で無意味な型やスタブを露出せず、`win32.md` の UTF-8 ラッパー定義とも衝突しません。Linux の `exports.map` は `cplat_*;` のみなので変更は不要で、Windows 専用テスト・エクスポート表 (`CPLAT_EXPORT_TABLE_PLATFORM`) へ素直に追加できます。

**Related**

[Q-016](#q-016-所有者限定セキュリティ属性の-abi)、[Q-020](#q-020-bl-003-の機能仕様の記載先)

### Q-016 所有者限定セキュリティ属性の ABI

**Status**

未回答

**Question**

`BL-003` で公開する所有者限定セキュリティ属性 API の ABI (所有権と解放方法) を、どの形にしますか。

**Context**

- **経緯と背景**: 現行の `cplat_ipc_internal_win_make_owner_security()` (`ipc_win_security.c` 71〜132 行) は、`SECURITY_ATTRIBUTES *attributes_out` と `PSECURITY_DESCRIPTOR *descriptor_out` を同時に出力し、呼び出し側が `LocalFree(descriptor)` で解放する設計です。
- **優先順位に沿ったリスク評価** (**安全 > C 標準と同じ使い勝手 > 世間の事例に近い両 OS 共通の基盤**):
    - 現行形式 (案 B) は、`LocalFree` と `cplat_free` の取り違え、`LocalFree` 忘れによるリーク、`attributes_out` のコピーに伴うダングリング ポインター／二重解放が起きやすくなります。
    - 不透明ハンドル + `*_create` / `*_dispose` 対 (案 A) は、`app/cplat/docs/coding-guideline.md` の「生成と破棄の動詞対」に準拠し、解放手段の取り違えと寿命の混乱を API 境界で防げます。
- **各案の具体例・コード比較**:

```c
/* 案 A (推奨): 不透明ハンドルによる所有権のカプセル化 */
typedef struct cplat_owner_security cplat_owner_security;

CPLAT_EXPORT int CPLAT_API cplat_owner_security_create(uint32_t flags,
                                                       cplat_owner_security **security_out,
                                                       cplat_error *detail_out);
CPLAT_EXPORT LPSECURITY_ATTRIBUTES CPLAT_API
cplat_owner_security_get_attributes(const cplat_owner_security *security);
CPLAT_EXPORT void CPLAT_API cplat_owner_security_dispose(cplat_owner_security *security);
```

```c
/* 案 B: 現行と同じ生構造体 + LocalFree 露出 (解放手段取り違えリスクあり) */
CPLAT_EXPORT int CPLAT_API cplat_owner_security_make(uint32_t flags,
                                                     SECURITY_ATTRIBUTES *attributes_out,
                                                     PSECURITY_DESCRIPTOR *descriptor_out,
                                                     cplat_error *detail_out);
```

```c
/* 案 C: SECURITY_ATTRIBUTES を値型で持ち、専用 dispose で解放 (コピー時の二重解放リスクあり) */
CPLAT_EXPORT int CPLAT_API cplat_owner_security_init(uint32_t flags,
                                                     SECURITY_ATTRIBUTES *attributes_out,
                                                     cplat_error *detail_out);
CPLAT_EXPORT void CPLAT_API cplat_owner_security_dispose(SECURITY_ATTRIBUTES *attributes);
```

- **補足**: `LPSECURITY_ATTRIBUTES` は `CreateNamedPipeU` や `CreateMutexW` に渡す際、Win32 API の型と一致する必要があります。また、`cplat_owner_security_get_attributes(NULL)` は `NULL` を返す契約にできます。(`const SECURITY_ATTRIBUTES *` ではなく `LPSECURITY_ATTRIBUTES` とするのは、Win32 API の引数が非 `const` の `LPSECURITY_ATTRIBUTES` のためです。)

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 不透明ハンドル `cplat_owner_security` と `*_create` / `*_get_attributes` / `*_dispose` で提供する。
- [ ] B: 現行と同じ `SECURITY_ATTRIBUTES *` と `PSECURITY_DESCRIPTOR *` を返し、呼び出し側が `LocalFree()` で解放する。
- [ ] C: `SECURITY_ATTRIBUTES` のみを入出力し、内部の `lpSecurityDescriptor` を専用 `*_dispose` で解放する。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全優先 (`LocalFree` 取り違えと二重解放の防止)、`cplat` の `*_create` / `*_dispose` 規約との統一  
理由: 呼び出し側は `cplat_owner_security_dispose()` 1 つで確実に後始末でき、SDDL 方式・バイナリ ACL 方式のどちらを内部採用しても ([Q-019](#q-019-セキュリティ記述子の構築方式)) ABI を壊さずに変更できます。

**Related**

[Q-015](#q-015-bl-003-のプラットフォーム範囲とヘッダー配置)、[Q-017](#q-017-所有者属性の許可対象の指定方式)、[Q-018](#q-018-所有者属性のハンドル継承の扱い)、[Q-019](#q-019-セキュリティ記述子の構築方式)

### Q-017 所有者属性の許可対象の指定方式

**Status**

未回答

**Question**

所有者限定セキュリティ属性で、作成ユーザー以外に追加許可する対象 (LocalSystem など) をどの形式で指定しますか。

**Context**

- **経緯と背景**: 現行の `ipc_win_security.c` (98〜105 行) は `int include_system` で「作成ユーザーのみ (`GA`)」と「作成ユーザー + `LocalSystem` (`GA`)」を切り替えています。呼び出し元は次の 2 か所です。
    - `ipc_transport_pipe_windows.c` (1109 行): `include_system = 1` (作成ユーザー + `LocalSystem`)
    - `ipc_transport_unix_windows.c` (1399 行、`acquire_instance_mutex`): `include_system = 0` (作成ユーザーのみ。なお対策元 `backlog.md` では「ディレクトリ保護・1392 行」と記載されていますが、現行ソースでは 1399 行の二重起動防止ミューテックス `Global\cplat-ipc-%016llx` です。)
- **拡張性**: 将来 [Q-002](#q-002-既存の所有者限定-dacl-作成箇所の統合範囲) の `crt/file.c` のように `Administrators` を含めたい場合、`int include_system` のシグネチャでは ABI の変更が必要になります。
- **各案の具体例**:

```c
/* 案 A (推奨): ビットフラグ uint32_t flags */
#define CPLAT_OWNER_SECURITY_NONE          0U
#define CPLAT_OWNER_SECURITY_ALLOW_SYSTEM  (1U << 0)
```

```c
/* 案 B: 現行と同じ int include_system (0 または非 0) */
int include_system
```

```c
/* 案 C: enum で許可対象の組み合わせを列挙 */
typedef enum cplat_owner_security_mode
{
    CPLAT_OWNER_SECURITY_OWNER_ONLY = 0,
    CPLAT_OWNER_SECURITY_OWNER_AND_SYSTEM = 1
} cplat_owner_security_mode;
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) ビット フラグ `uint32_t flags` (`0` は作成ユーザーのみ、`CPLAT_OWNER_SECURITY_ALLOW_SYSTEM` で `LocalSystem` を追加) にする。
- [ ] B: 現行と同じ `int include_system` (0 または非 0) のままにする。
- [ ] C: 列挙型 (`enum`) で許可対象の組み合わせを表す。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 将来の拡張時の ABI 安定性、呼び出し側の可読性 (`1` / `0` より意味が明確)  
理由: 未定義ビットを `CPLAT_ERR_INVALID_ARGUMENT` で弾く契約にすれば安全性も確保でき、将来 `ALLOW_ADMINISTRATORS` 等を足す際も破壊的変更になりません。

**Related**

[Q-002](#q-002-既存の所有者限定-dacl-作成箇所の統合範囲)、[Q-016](#q-016-所有者限定セキュリティ属性の-abi)

### Q-018 所有者属性のハンドル継承の扱い

**Status**

未回答

**Question**

作成する `SECURITY_ATTRIBUTES` の `bInheritHandle` をどのように扱いますか。

**Context**

- **経緯と背景**: 現行の `ipc_win_security.c` (128 行) は `attributes_out->bInheritHandle = FALSE;` に固定しています。ハンドルを継承可能にすると、権限付きの名前付きパイプやミューテックスが意図せず子プロセスへ漏れるリスクがあります。
- **各案の比較**:
    - 案 A (推奨): 常に `FALSE` (継承不可) に固定します。
    - 案 B: [Q-017](#q-017-所有者属性の許可対象の指定方式) の `flags` に継承可フラグ (`CPLAT_OWNER_SECURITY_INHERITABLE` 等) を追加します (現状の `cplat_ipc` では不使用)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 常に `bInheritHandle = FALSE` (継承不可) に固定する。
- [ ] B: フラグで継承可 (`TRUE`) を指定できるようにする。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全優先 (最小権限・意図しないハンドル漏洩の防止)  
理由: 現行 `cplat_ipc` で継承が必要な箇所はなく、不要なオプションを増やさないほうが安全で単純です。

**Related**

[Q-016](#q-016-所有者限定セキュリティ属性の-abi)

### Q-019 セキュリティ記述子の構築方式

**Status**

未回答

**Question**

Windows のセキュリティ記述子を内部で組み立てる方式として、現行の SDDL 文字列方式を維持しますか、それともバイナリ ACL 構築へ切り替えますか。

**Context**

- **経緯と背景**:
    - `ipc_win_security.c` (98〜124 行) は `cplat_account_id_to_string()` の SID 文字列を SDDL (`D:P(A;;GA;;;%s)` 等) へ埋め込み、`ConvertStringSecurityDescriptorToSecurityDescriptorW()` を呼んでいます。
    - 一方、`elevated_process.c` (1775〜1805 行) はバイナリ API (`InitializeAcl`、`AddAccessAllowedAce`、`InitializeSecurityDescriptor`、`SetSecurityDescriptorDacl`) を直接呼んでおり、SID の文字列化を介しません。
    - なお、SDDL 方式の既定では `SE_DACL_PROTECTED` が `D:P` で明示されます。バイナリ方式に切り替える場合は `SetSecurityDescriptorControl(sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED)` 相当の設定も忘れないようにする必要があります。
- **BL-020 との関係**: SDDL 方式を維持する場合は、権限が `2^32` 以上の SID の文字列化が Windows の SDDL 解釈器と整合するかの確認 ([Q-001](#q-001-bl-020-をこの案件に含めるか)) が直接関係します。バイナリ ACL 方式にすると、この構築経路は `cplat_account_id_to_string()` に依存しなくなります (ただし `cplat_account_id_to_string()` 自体の `BL-020` の確認意義は残ります)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 現行と同じ SDDL 文字列方式 (`D:P(A;;GA;;;%s)` と `ConvertStringSecurityDescriptorToSecurityDescriptorW`) を維持する。
- [ ] B: バイナリ ACL 構築 (`InitializeAcl` + `AddAccessAllowedAce` + `SetSecurityDescriptorDacl` + `SE_DACL_PROTECTED`) へ切り替える。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 検証済み実装の維持、変更量と新規不具合リスクの抑制  
理由: [Q-016](#q-016-所有者限定セキュリティ属性の-abi) で不透明ハンドルにすれば内部構築方式は ABI に表れず、後からバイナリ方式へ切り替えても破壊的変更になりません。まずは実績ある SDDL 方式で引き上げ、`BL-020` の実機確認で境界ケースまで裏付ける構成が堅実です。

**Related**

[Q-001](#q-001-bl-020-をこの案件に含めるか)、[Q-016](#q-016-所有者限定セキュリティ属性の-abi)

### Q-020 BL-003 の機能仕様の記載先

**Status**

未回答

**Question**

`BL-003` (所有者限定セキュリティ属性の作成) を追加する際、`app/cplat/docs/functional-spec/` のどの文書へ機能要件を反映しますか。

**Context**

- **経緯と背景**: `app/cplat/AGENTS.md` の「機能の増減と機能仕様の同期」は、機能の追加と同じ変更の中で `docs/functional-spec/` の該当文書へ要件 ID と UUID 付きの行と節を追加することを義務付けています。
- **既存文書の構成**:
    - [account.md](../../../docs/functional-spec/account.md): アカウント識別子・起動用資格を扱う仕様です。現在「所有者限定セキュリティ属性」の節はありません。
    - [win32.md](../../../docs/functional-spec/win32.md): UTF-8 境界ラッパー専用の仕様です。共通結果体系への変換や非文字列 API は適用範囲外です。
    - 独立カテゴリとして `security.md` 等を新設する場合は、`docs/functional-spec/README.md` の文書一覧と `docs/functional-spec-guideline.md` の要件 ID 接頭辞の確認も必要になります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `app/cplat/docs/functional-spec/account.md` に機能要件と節を追加する。
- [ ] B: `app/cplat/docs/functional-spec/win32.md` の範囲を改定して追加する。
- [ ] C: 新しい機能仕様ファイル (`security.md` 等) を追加し、`README.md` と要件 ID 接頭辞も更新する。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 既存文書構成との整合、変更量抑制  
理由: 所有者限定のアクセス許可はアカウント識別子 (作成ユーザー) に基づく機能であり、`account.md` に Windows 固有の保護機能として追記すれば `win32.md` の前提を壊さず、新カテゴリ新設の手続きも避けられます。

**Related**

[Q-015](#q-015-bl-003-のプラットフォーム範囲とヘッダー配置)

### Q-021 ipcWinSecurityTest 等の既存テスト構成の扱い

**Status**

未回答

**Question**

`ipc_win_security.c` の 3 関数が廃止または公開 API へ移行した後、既存の `ipcWinSecurityTest/` と `ipcTransportPipeTest/`・`ipcTransportUnixWindowsTest/` の `ADD_SRCS` をどのように整理しますか。

**Context**

- **経緯と背景**: 現行の `app/cplat/test/src/libcplat_ipcTest/` では、次の 3 ディレクトリが `ipc_win_security.c` を参照しています。
    - [ipcWinSecurityTest/makepart.mk](../../../test/src/libcplat_ipcTest/ipcWinSecurityTest/makepart.mk): `TEST_SRCS` に `ipc_win_security.c` を指定。
    - [ipcTransportPipeTest/makepart.mk](../../../test/src/libcplat_ipcTest/ipcTransportPipeTest/makepart.mk): `ADD_SRCS` に `ipc_win_security.c` を指定。
    - [ipcTransportUnixWindowsTest/makepart.mk](../../../test/src/libcplat_ipcTest/ipcTransportUnixWindowsTest/makepart.mk): `ADD_SRCS` に `ipc_win_security.c` を指定。
- **規範との照合**: `framework/testfw/docs/how-to-test.md` は、1 つの対象ソースに 1 つのテスト ディレクトリを対応させ、提供元 (`libcplat`) の公開 API は `mock_cplat` 経由で利用する構成を原則としています。
- **各案の影響**:
    - 案 A (推奨): `ipc_win_security.c` を廃止し、`ipcWinSecurityTest/` を削除します。`ipcTransportPipeTest/` と `ipcTransportUnixWindowsTest/` の `ADD_SRCS` から `ipc_win_security.c` を外し、新設する公開 API は `mock_cplat` と `libcplatTest/account/` のテストで検証します。
    - 案 B: `ipc_win_security.c` を薄い内部ラッパーとして残し、`ipcWinSecurityTest/` も維持します (不要な内部層が残り、`BL-002`・`BL-003` の解消効果が薄れます)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `ipc_win_security.c` を廃止して `ipcWinSecurityTest/` を削除し、他 2 テストの `ADD_SRCS` からも外す。
- [ ] B: `ipc_win_security.c` を薄い内部ラッパーとして残し、既存 3 テストの構成を維持する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 設計統一優先 (testfw の配置原則準拠)、重複実装の解消  
理由: [Q-003](#q-003-現在ユーザー-sid-文字列取得の内部関数の扱い) と [Q-004](#q-004-接続相手検証の書き換え対象範囲) で `ipc_win_security.c` の全関数が置き換わるため、残存ラッパーを置かずに削除するほうが保守対象を減らせます。なお、既存 `ipcWinSecurityTest.cc` の異常系テスト観点は、新設する `libcplatTest/account/` のテストへ引き継ぎます。

**Related**

[Q-003](#q-003-現在ユーザー-sid-文字列取得の内部関数の扱い)、[Q-004](#q-004-接続相手検証の書き換え対象範囲)

### Q-022 受入確認の OS 範囲と網羅基準

**Status**

未回答

**Question**

本案件の実装完了時における受入確認の OS 範囲と網羅計測の基準をどのように定めますか。

**Context**

- **経緯と背景**: 本案件は Linux (WSL) 向けと Windows 向けの双方のコードを変更し、`BL-003` は Windows 専用です。また、推進計画や `BL-017` の経緯にあるとおり、条件網羅 (C2) の実測正本は Linux の `gcov` / `gcovr` であり、Windows の OpenCppCoverage は行網羅のみを計測します。
- **権限の制約**: 異なるユーザーによる `OpenProcess` 拒否や異ユーザー接続確認には管理者権限または別アカウント環境 (Hyper-V 検証機、`P11` / `P15`) が必要です。一般ユーザーの Windows 環境では、同一ユーザーでの成功経路・無効引数・存在しない PID・所有者属性の生成と利用 (および [Q-001](#q-001-bl-020-をこの案件に含めるか) で含めた場合の合成 SID 検証) を確認できます。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) Linux で `make`・`make test`・`gcov`/`gcovr` の C2 を確認し、Windows/MSVC で一般ユーザー範囲の `make`・`make test`・OpenCppCoverage の行網羅・条件対応表・実機確認を行う。異ユーザー確認は `P11` (`BL-016`) の検証機に委ねる。
- [ ] B: Linux でのビルド・テスト確認のみを受入条件とし、Windows 実機確認を別案件へ送る (`BL-003` の実動作が未確認になる)。
- [ ] C: 異ユーザー環境を用意して本案件内で別ユーザー拒否の実機確認まで完了させる。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 検証の実効性、環境制約との整合  
理由: `BL-003` は Windows 専用 API であるため Windows でのビルドと実動作の確認は必須です。一方、異ユーザー環境の用意は `P11` / `P15` の前提となっているため、本案件の受入は一般ユーザー範囲に区切り、残りの異ユーザー実機確認は `P11` へ委ねる区分が現実的です。

**Related**

[Q-001](#q-001-bl-020-をこの案件に含めるか)

### Q-023 先行案件との実施順序と着手条件

**Status**

未回答

**Question**

現在進行中の先行案件 `261220-cplat-test-placement-exceptions` と、本案件の進め方をどのように調整しますか。

**Context**

- **経緯と背景**: `261220-cplat-test-placement-exceptions-overview.md` によると、先行案件は 2026-12-20 11:47 に第 2 ゲートが承認され、現在別作業者が `app/cplat/test/include/mock_cplat.h`、`app/cplat/test/libsrc/mock_cplat/`、`app/cplat/test/src/libcplatTest/` の変更を実施中です。本案件のフェーズ 4 (実装) も `mock_cplat` と `libcplatTest` を変更するため、並行実装するとファイル競合とビルド衝突が発生します。
- **各案の影響**:
    - 案 A (推奨): フェーズ 1〜3 (検討用 Markdown の合意・最終仕様の作成と第 2 ゲート承認) は先行案件と並行して進め、フェーズ 4 (実装・テスト・`make`) のみ先行案件の完了確認後に開始します。
    - 案 B: 先行案件の完了を待ってからフェーズ 1 の回答・検討を再開します。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) フェーズ 1〜3 は先行案件と並行して進め、フェーズ 4 (実装・`make`・`make test`) は先行案件の完了後に開始する。
- [ ] B: 先行案件の完了を待ってからフェーズ 1 の検討を再開する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 競合回避と待ち時間の短縮  
理由: 検討用 Markdown と最終仕様は先行案件の変更対象とファイルが重ならないため、先に設計の合意だけを終えておけば、先行案件の完了直後にすぐ実装へ入れます。

### Q-024 別プロセス取得で process_id に 0 を渡したときの扱い

**Status**

未回答

**Question**

[Q-005](#q-005-別プロセス取得の対象識別子と型) で `uint32_t process_id` を受け取る場合、`process_id == 0` を指定したときの動作をどちらにしますか。

**Context**

- **経緯と背景**: Windows では PID `0` は System Idle Process を指し、`OpenProcess` は開けません。Linux でも PID `0` は実在するユーザー プロセスではなく、POSIX の `kill(0, ...)` のように「現在プロセス／プロセス グループ」を暗黙に意味させる API もあります。一方、`cplat` には現在のプロセス専用の `cplat_account_get_current()` がすでに用意されています。
- **各案の比較**:
    - 案 A (推奨): `process_id == 0` を不正な引数として `CPLAT_ERR_INVALID_ARGUMENT` を返します。未初期化の `0` が渡った場合に自プロセスとして成功してしまう誤判定を防げます。
    - 案 B: `process_id == 0` を現在のプロセスとして扱い、`cplat_account_get_current()` と同等の識別子を返します。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `process_id == 0` は `CPLAT_ERR_INVALID_ARGUMENT` を返す。
- [ ] B: `process_id == 0` は現在のプロセスとして扱い、現在のプロセスの識別子を返す。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全優先 (未初期化 `0` による誤認証の防止)  
理由: ゼロ初期化した構造体の PID を検証へ渡してしまった場合に、案 B では「自身と同じユーザー」として誤って通ってしまう危険があります。自プロセスの取得は `cplat_account_get_current()` を明示的に使う契約とするほうが安全です。

**Related**

[Q-005](#q-005-別プロセス取得の対象識別子と型)
