<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-13 00:12:09 JST
最終更新エージェント: claude code (session_01KJc53T1R1GDcwNHSVt5a4a)
稼働 OS: Linux (WSL)
上流文書: `261213-windows-long-path-cplat-overview.md` (全体管理文書)。削除されている場合があります。
下流文書: `261213-windows-long-path-cplat-lightadr.md` (簡易 ADR)、`261213-windows-long-path-cplat-design.md` (最終仕様)、`261213-windows-long-path-cplat-backlog.md` (残課題一覧)。いずれも未作成です。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。ユーザーが編集した最新版を読み直し、上流文書の全体管理文書が存在する場合は、その再開手順に従って作業 WBS の `← **CURRENT**` の項目から再開します。存在しない場合は、各 Q の **Status** から未回答と未解決の Q を特定し、扱いをユーザーに確認してください。この文書には Q&A の本文だけを置き、新しい Q は末尾へ追記します。作業 WBS、質問一覧、観点別の確認などの管理情報をこの文書へ追加しないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261213 Windows の長いパス 検討

ファイル名: `261213-windows-long-path-cplat-discussion.md`

この文書は、案件の前提を確認する質問と回答だけを置きます。案件の識別、作業 WBS、経緯は全体管理文書 (`261213-windows-long-path-cplat-overview.md`) にあります。新しい質問は末尾に追記します。

各 Q で使う用語は次のとおりです。

- **MAX_PATH**: Windows の従来のファイル API が受け付けるパスの長さの上限で、260 文字 (終端を含む) です。cplat は `PLATFORM_PATH_MAX` (Windows では 260 要素) と `PLATFORM_PATH_UTF8_MAX` (Windows では 780 バイト) として公開しています (`app/cplat/prod/include/cplat/crt/path.h:65-83`)。
- **拡張パス (`\\?\` 接頭辞)**: パスの先頭に `\\?\` を付けると、Windows はパスの正規化を省き、約 32,767 文字までのパスを受け付けます。共有フォルダー (UNC) のパス `\\server\share\...` は `\\?\UNC\server\share\...` になります。cplat はすでに一時ファイルの作成で、完全なパスが `MAX_PATH` 以上の場合だけこの接頭辞を付けています (`app/cplat/prod/libsrc/cplat/crt/temp_file_windows.c:266-288`)。
- **ABI**: コンパイル済みのプログラムとライブラリの間の取り決めです。構造体の大きさやメンバーの位置が変わると、古いライブラリに合わせてコンパイルしたプログラムは、再コンパイルしない限り新しいライブラリと正しく動きません。

## 明確化のための確認項目

### Q-001 ファイル識別子の構造体の大きさの変更

**Status**

未回答

**Question**

ReFS で一意な 128 ビットのファイル識別子を扱うために (F07 の BL-021)、公開構造体 `cplat_file_id` をどの方式で変えますか。

**Context**

- **経緯と背景**: `cplat_file_id` は、ファイルの実体が同じかを比べるための公開構造体です。トレースのファイル出力は、この値を比べて、同じパスにファイルが作り直されたことを検出しています (`app/cplat/prod/libsrc/cplat/trace/backends/file/trace_file.c:874-886`)。Windows の `cplat_file_get_id()` と `cplat_file_get_path_id()` は `GetFileInformationByHandle()` の 64 ビットの識別子を使います (`app/cplat/prod/libsrc/cplat/crt/file.c:509`、`:564`)。ReFS の識別子は 128 ビットのため、64 ビットでは別のファイルを同じと判定するおそれがあります。128 ビットの識別子は `GetFileInformationByHandleEx(FileIdInfo)` で得られる `FILE_ID_INFO` 構造体にあり、`cplat_path_is_same_file()` はすでにこちらを使っています (`app/cplat/prod/libsrc/cplat/crt/path_identity.c:141-161`)。
- **影響の範囲**: 着手前の調査で全サブモジュールとルートを検索した結果、`cplat_file_id` の利用は cplat の内部 (`trace_file.c`) と cplat のテストだけです。`app/porter`、`app/struct-meta`、ルートの app、.NET の例には利用がありません。`mock_cplat.h` は引数をポインターで受けるため、構造体の変更だけなら変更は要りません。
- **規範**: 共通のコーディング規範は、予約フィールドを「再コンパイルを前提とできない ABI を要する外部公開 API の構造体」に置くと定めています (`app/general/docs/coding-guideline.md:2013-2030`)。`cplat_file_id` には予約フィールドがありません。
- **現状の構造体** (`app/cplat/prod/include/cplat/crt/file.h:80-85`、16 バイト):

```c
typedef struct cplat_file_id
{
    uint64_t volume; /* Linux は st_dev、Windows は dwVolumeSerialNumber */
    uint64_t index;  /* Linux は st_ino、Windows は nFileIndexHigh / nFileIndexLow の連結 */
} cplat_file_id;
```

- **案 A (構造体を変える) の場合**: 構造体を 24 バイトにし、`get_id` と `get_path_id` の両方を `FileIdInfo` へ改めます。公開関数は増えません。リポジトリ内は同時に再ビルドされるため、利用側は比較の書き換えだけで済みます。書き換えるのは `trace_file.c:880-886`、`traceFileTest.cc:58-62`、`traceFileCoverageTest.cc:31-35`、`fileTest.cc` の比較です。識別子の型は [Q-002](#q-002-ファイル識別子の表現) で決めます。

```c
typedef struct cplat_file_id
{
    uint64_t volume;    /* Windows は FILE_ID_INFO.VolumeSerialNumber */
    uint8_t index[16];  /* Windows は FILE_ID_INFO.FileId、Linux は st_ino を下位 8 バイトへ */
} cplat_file_id;

/* 利用側の比較 */
if (a.volume == b.volume && memcmp(a.index, b.index, sizeof(a.index)) == 0)
```

- **案 B (構造体を変え、比較の公開関数も加える) の場合**: 案 A に加えて `cplat_file_id_equal()` のような公開関数を加えます。利用側は構造体の中身を知らずに比べられます。公開関数が増えるため、`mock_cplat.h` と mock の実装、`exportTest.cc`、`errorContractTest.cc`、`api-cheatsheet.md` の変更が要ります (`app/cplat/AGENTS.md`)。

```c
int cplat_file_id_equal(const cplat_file_id *a, const cplat_file_id *b);
```

- **案 C (新しい API を加え、旧 API を残す) の場合**: 新しい型と関数を加え、旧 API は「ReFS で一意とは限らない」と明記して残します。ABI は保たれます。公開関数が 2 つ以上増え、案 B と同じく mock と文書の変更が要ります。旧 API を後で削除すると、もう 1 度 ABI が変わります。

```c
typedef struct cplat_file_id128 { uint64_t volume; uint8_t index[16]; } cplat_file_id128;
int cplat_file_get_id128(const cplat_file *file, cplat_file_id128 *id_out, cplat_error *detail_out);
int cplat_file_get_path_id128(const char *path, cplat_file_id128 *id_out, cplat_error *detail_out);
```

- **案 D (大きさを保ち、128 ビットを 64 ビットへ畳む) の場合**: ハッシュなどで 64 ビットに縮めます。構造体は変わりませんが、衝突し得るため一意性という目的を満たしません。
- **注意**: 調査では、`FILE_ID_INFO` のボリュームの番号 (64 ビット) と、`GetFileInformationByHandle()` のボリュームの番号 (32 ビット) が同じ値とは限らないと推測しています (未確認)。どの案でも、`get_id` と `get_path_id` は同じ変更で改める必要があります。片方だけ改めると、比較が一致しなくなります。
- **前提**: 案 A と案 B は、リポジトリの外で再コンパイルせずに使う利用者がいないことを前提にします。この前提は [Q-005](#q-005-再コンパイルせずに使う利用者の想定) で確かめます。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 構造体を変える。比較の公開関数は加えない。
- [x] B: 構造体を変え、比較の公開関数も加える。
- [ ] C: 新しい API を加え、旧 API を残す。
- [ ] D: 構造体の大きさを保ち、128 ビットを 64 ビットへ畳む。
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 正しさ、規範との整合、変更の小ささ、ABI の互換性の順  
理由: 一意性を確保できるのは A、B、C です。`cplat_file_id` は予約フィールドを持たず、利用はリポジトリ内の cplat に閉じているため、規範の「再コンパイルで解消する構造体」に当たると読めます。A は公開関数を増やさないため、mock とエクスポートの表を変えずに済みます。C は移行期間と旧 API の削除の 2 段階になります。D は目的を満たしません。

**Related**

[Q-002](#q-002-ファイル識別子の表現)、[Q-003](#q-003-ディレクトリの識別子の取得)、[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-005](#q-005-再コンパイルせずに使う利用者の想定)、[Q-017](#q-017-testfw-の-windows-api-の-mock-の追加)

### Q-002 ファイル識別子の表現

**Status**

未回答

**Question**

`cplat_file_id` の 128 ビットのファイル識別子を、どの型で表しますか。

**Context**

- **経緯と背景**: [Q-001](#q-001-ファイル識別子の構造体の大きさの変更) で構造体を変える案 (A、B) または新しい型を加える案 (C) を選んだ場合に、識別子のメンバーの型を決める必要があります。Windows の `FILE_ID_INFO.FileId` は、16 バイトの配列 (`FILE_ID_128` の `Identifier`) です。Linux の `st_ino` は 64 ビットです。
- **案 A (16 バイトの配列) の場合**: OS の表現をそのまま写し、比較は `memcmp` で行います。バイトの並びの解釈は要りません。

```c
uint8_t index[16];
/* 比較 */
memcmp(a.index, b.index, sizeof(a.index)) == 0
```

- **案 B (64 ビットの整数 2 つ) の場合**: 上位と下位の 64 ビットに分けます。比較は `==` を 2 回行います。16 バイトの配列から 2 つの整数へ詰め替えるときに、どちらを上位とするかの取り決めが要ります。

```c
uint64_t index_high;
uint64_t index_low;
/* 比較 */
a.index_high == b.index_high && a.index_low == b.index_low
```

- **判断の影響**: 案 B は、既存の `index` を使う利用側のコードを、メンバー名の変更だけで直せる場合があります。案 A は、利用側の比較を `memcmp` へ書き換えます。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 16 バイトの配列 (`uint8_t index[16]`) にする。
- [ ] B: 64 ビットの整数 2 つ (上位と下位) にする。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: OS の表現との一致、取り決めの少なさの順  
理由: 着手前の調査の推奨です。OS が返す 16 バイトをそのまま保持するため、上位と下位の取り決めが要りません。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-003 ディレクトリの識別子の取得

**Status**

未回答

**Question**

`cplat_file_get_path_id()` で、ディレクトリの識別子も取得できるようにしますか。

**Context**

- **経緯と背景**: Windows の `cplat_file_get_path_id()` は、`CreateFileU()` を `FILE_FLAG_BACKUP_SEMANTICS` なしで呼びます (`app/cplat/prod/libsrc/cplat/crt/file.c:557-558`)。このフラグがないと、Windows はディレクトリを開けません。そのため、ディレクトリのパスを渡すと失敗します。Linux の `stat` はディレクトリでも識別子を返すため、両 OS で動作が異なります。`cplat_path_is_same_file()` はすでにこのフラグを指定しています (`path_identity.c:141-142`)。
- **案 A (対象にする) の場合**: フラグを指定し、ディレクトリでも識別子を返します。両 OS の動作がそろいます。ディレクトリの識別子を確かめるテストを加えます。
- **案 B (対象にしない) の場合**: 現在の動作を保ち、Windows でディレクトリを渡すと失敗します。別の残課題として記録します。
- 対策元の BL-021 の着手前の調査も、同時に対象にすることを推奨しています。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) ディレクトリも対象にする。
- [ ] B: 対象にせず、別の残課題にする。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 両 OS の動作の一致、既存の実装 (`cplat_path_is_same_file()`) との一貫性の順  
理由: フラグ 1 つの追加で、Linux と同じ動作になります。`FileIdInfo` へ改める変更と同じ関数を直すため、別の案件に分けると同じ箇所を 2 回変更します。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-004 FileIdInfo が失敗するファイル システムでの扱い

**Status**

未回答

**Question**

`GetFileInformationByHandleEx(FileIdInfo)` が失敗するファイル システムで、`cplat_file_get_id()` と `cplat_file_get_path_id()` は従来の `GetFileInformationByHandle()` へ切り替えますか。

**Context**

- **経緯と背景**: `FileIdInfo` の照会は、FAT や一部のネットワーク共有などで失敗する場合があります。`cplat_path_is_same_file()` は、失敗した場合に切り替えず、失敗を返しています (`app/cplat/prod/libsrc/cplat/crt/path_identity.c`)。
- **案 A (切り替えずに失敗を返す) の場合**: `path_identity.c` と同じ動作になります。該当のファイル システムでは、識別子を取得できなくなります。トレースのファイル出力は、識別子が取れない場合に作り直しの検出を行わない作りです (`trace_file.c:874-878` の `self_id_valid` と戻り値の確認)。
- **案 B (切り替える) の場合**: 64 ビットの識別子で値を返します。取得はできますが、1 つの構造体に、128 ビットの値と 64 ビットを広げた値が混ざります。ボリュームの番号の幅も異なるため ([Q-001](#q-001-ファイル識別子の構造体の大きさの変更) の注意)、同じファイルでも照会の方法によって値が変わるおそれがあります。

```c
/* 案 B の流れ */
if (!GetFileInformationByHandleEx(h, FileIdInfo, &info, sizeof(info)))
{
    /* GetFileInformationByHandle() で 64 ビットの値を取り、上位を 0 で埋める */
}
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 切り替えずに失敗を返す (`cplat_path_is_same_file()` にそろえる)。
- [x] B: `GetFileInformationByHandle()` へ切り替える。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: cplat_path_is_same_file() も変えて、より高機能にすべきと考えた。技術的に実現/統一不可能であればユーザーに指摘してください。

**Recommendation**

推奨: A  
優先した基準: 値の一貫性、既存の実装との一貫性の順  
理由: 着手前の調査の推奨です。同じ API の値が照会の方法で変わらないようにし、`cplat_path_is_same_file()` と同じ規則にします。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-005 再コンパイルせずに使う利用者の想定

**Status**

未回答

**Question**

cplat の配布物 (例: タグ `v20261201.0.0`) を、リポジトリの外で再コンパイルせずに使う利用者を想定しますか。

**Context**

- **経緯と背景**: [Q-001](#q-001-ファイル識別子の構造体の大きさの変更) の案 A と案 B は、構造体の大きさを変えます。古いヘッダーでコンパイルしたプログラムは 16 バイトの領域を用意し、新しいライブラリはそこへ 24 バイトを書きます。再コンパイルしない利用者がいれば、領域の外を書き換えることになります。
- **分からないこと**: 着手前の調査では、リポジトリ内に利用者がいないことだけを確かめました。リポジトリの外の利用者がいるかは、リポジトリからは分かりません。
- **案 A (想定しない) の場合**: リポジトリ内の同時の再ビルドだけを前提にし、Q-001 は構造体を変える案で進められます。
- **案 B (想定し、リリース ノートで告知する) の場合**: 構造体を変える案を採り、ABI の変更をリリース ノートに記載します。リリース ノートの記載先と形式を別に決めます。
- **案 C (想定し、ABI を保つ) の場合**: Q-001 は新しい API を加える案 (C) を選ぶ必要があります。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 想定しない (リポジトリ内の同時の再ビルドだけを前提にする)。
- [ ] B: 想定し、構造体を変えたうえでリリース ノートで告知する。
- [ ] C: 想定し、ABI を保つ (Q-001 は新しい API を加える案にする)。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 製造中の段階では、互換性より正しい最終形を優先する (ユーザーが過去の案件で示した方針)  
理由: cplat は製造中で、利用者はリポジトリ内の app です。A なら Q-001 で構造体を正しい大きさへ直せます。リポジトリの外の利用者の有無はリポジトリからは確かめられないため、利用者がいる場合は B か C を選んでください。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-006 長いパスに対応させる API の範囲

**Status**

未回答

**Question**

この案件で、`MAX_PATH` 以上の長いパスに対応させる cplat の公開 API を、どの範囲にしますか。

**Context**

- **経緯と背景**: F07 の BL-018 (削除)、BL-022 (同一ファイルの判定)、BL-021 の `cplat_file_get_path_id()` は、どれも「UTF-8 のパスを必要な長さの UTF-16 にし、`MAX_PATH` 以上なら `\\?\` を付ける」という 1 つの内部処理 (以下、共通関数) で直せます。調査では、同じ型の制約を持つ公開 API がほかにも見つかりました。
    - 記録にある API: `cplat_fopen()`、`cplat_freopen()`、`cplat_remove()`、`cplat_rename()` (`app/cplat/prod/libsrc/cplat/crt/stdio.c:67`、`:139`、`:386`、`:443-444`)、`cplat_path_is_same_file()` (`path_identity.c:124`)、`cplat_file_get_path_id()` (`file.c:550`)
    - 記録にない API: `cplat_open()`、`cplat_access()`、`cplat_rmdir()`、`cplat_stat()`、`cplat_mkdir()`、`cplat_makedirs()`、`cplat_file_open()`、ファイルの日時の取得と設定、`cplat_path_get_full()`、`cplat_path_equal()` (`crt/fcntl.c:48`、`crt/unistd.c:355`、`crt/sys_stat.c:91-233`、`crt/file.c:165`、`crt/file_timestamp.c:291`、`crt/path.c:164-205`、`:378-379`)
- **機能仕様**: `app/cplat/docs/functional-spec/crt.md:110` は「パスの長さは、cplat が対応対象として定める最大パス長を上限とします」と定めています。どの案でも、この「前提と制約」の見直しが要ります。
- **案 A (記録の範囲) の場合**: `cplat_fopen_temp()` が返したパスを、`cplat_remove()`、`cplat_fopen()`、`cplat_rename()` へそのまま渡せます。`stdio.h:534-535` と `api-cheatsheet.md:140` の制限の記載 (`DeleteFileW()` で削除するよう求める記載) を削除します。記録にない API は新しい残課題にし、機能仕様には長いパスを扱える API の範囲を記載します。同じ長いパスを `cplat_stat()` では扱えない不揃いが残ります。
- **案 B (crt 全体) の場合**: 案 A に加えて、記録にない API も直します。機能仕様を「Windows でも拡張パスの上限まで扱える」と改められます。`cplat_path_get_full()` と `cplat_path_equal()` は、返すパスの形 (`//?/` を返すか) と長さの契約 (`path.h:203`、`:238`) を新たに設計する必要があります。テストの件数は案 A の 2 倍以上になると推測しています。
- **案 C (削除だけ) の場合**: `cplat_remove()` だけを直します。`cplat_fopen()` などに同じ制約が残り、BL-022 と BL-021 の長さの制約も残ります。
- 推進計画は、P04 の規模感をすでに「大」としています (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:176`)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 記録の範囲 (`stdio.c` の 4 関数、`cplat_path_is_same_file()`、`cplat_file_get_path_id()`) にし、残りの API は新しい残課題にする。
- [x] B: crt 全体 (記録にない API を含む) にする。
- [ ] C: `cplat_remove()` だけにする。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: やりきって。

**Recommendation**

推奨: A  
優先した基準: 受入条件の達成、範囲の制御、一貫性の順  
理由: A で記録の「本来あるべき姿」(`cplat_fopen_temp()` が返したパスをそのまま削除できること) を満たせます。B は、パスを返す API の契約という別の設計を含みます。A では不揃いが残るため、機能仕様にその範囲を明記します。

**Related**

[Q-007](#q-007-短いパスの扱い)、[Q-008](#q-008-拡張パスの形の入力の受け付け)、[Q-009](#q-009-同一ファイルの判定の失敗の分類)

### Q-007 短いパスの扱い

**Status**

未回答

**Question**

共通関数で、完全なパスが `MAX_PATH` 未満の短いパスにも `\\?\` を付けますか。

**Context**

- **経緯と背景**: 共通関数は、入力を `GetFullPathNameW()` で絶対パスにし、長さを測ってから Win32 のファイル API へ渡します。`\\?\` を付けると、Windows はパスの正規化を行いません。たとえば、末尾のドットや空白の除去、`/` から `\` への変換、`..` の解決が行われなくなります。
- **案 A (長い場合だけ付ける) の場合**: 完全なパスが `MAX_PATH` 以上の場合だけ付け、短いパスは今と同じ文字列を渡します。既存の利用者の動作は変わりません。一時ファイルの作成 (`temp_file_windows.c:270-273`) と同じ規則です。

```text
入力 C:\work\a.txt             -> C:\work\a.txt (今と同じ)
入力 C:\work\<長いディレクトリ>\a.txt -> \\?\C:\work\<長いディレクトリ>\a.txt
```

- **案 B (常に付ける) の場合**: すべてのパスを絶対パスにして `\\?\` を付けます。長さによって経路が分かれません。短いパスの正規化が働かなくなるため、末尾にドットや空白を含むパスなどで、既存の動作が変わるおそれがあります (推測)。

```text
入力 C:\work\a.txt -> \\?\C:\work\a.txt
入力 a.txt.        -> \\?\C:\work\a.txt. (末尾のドットが残る)
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 完全なパスが `MAX_PATH` 以上の場合だけ付ける。
- [ ] B: 常に絶対化して付ける。
- [x] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 既存の実装との一貫性(APIとしてのシンプルさ、最終実装の世間一般への適合性、プラットフォーム抽象化を行う)を優先した場合でもAかどうか再考してください。

**Recommendation**

推奨: A  
優先した基準: 既存の動作の維持、既存の実装との一貫性の順  
理由: 短いパスの動作が変わらないため、既存の利用者とテストへの影響がありません。cplat がすでに一時ファイルで使っている規則と同じです。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-008](#q-008-拡張パスの形の入力の受け付け)

### Q-008 拡張パスの形の入力の受け付け

**Status**

未回答

**Question**

共通関数で、cplat 自身が返す `//?/C:/...` の形のパスを入力として受け付けますか。

**Context**

- **経緯と背景**: `cplat_fopen_temp()` は、拡張パスで作った一時ファイルのパスを、区切りを `/` へそろえた `//?/C:/...` の形で返します (`app/cplat/prod/libsrc/cplat/crt/stdio_temp.c:216`)。`stdio.h:530` には「そのまま Win32 のファイル API へ渡すことはできません」とあります。Windows は `\\?\` の区切りを `\` に限るためです。
- **案 A (受け付ける) の場合**: 共通関数は、先頭が `//?/` または `//./` (区切りはどちらでもよい) のパスを、区切りを `\` へそろえて、絶対化せずにそのまま使います。`cplat_fopen_temp()` が返したパスを、そのまま `cplat_remove()` などへ渡せます。

```c
char path[32767 * 3 + 1]; /* 拡張パスの上限を受けられる大きさ */
FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path), NULL); /* path は //?/C:/... */
cplat_fclose(fp);
cplat_remove(path, NULL); /* 案 A では成功する */
```

- **案 B (受け付けない) の場合**: 利用者は、`//?/` の形のパスを自分で `\\?\` の形へ直してから渡します。Q-006 の受入条件 (返したパスをそのまま削除できること) を満たせません。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 受け付ける。
- [ ] B: 受け付けない。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 抽象化層として理想の選択がAであれば、A。

**Recommendation**

推奨: A  
優先した基準: 受入条件の達成、API の間の一貫性の順  
理由: cplat が返したパスを cplat の API が受け付けない状態を解消できます。記録の本来あるべき姿を満たすには、この受け付けが要ります。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-007](#q-007-短いパスの扱い)

### Q-009 同一ファイルの判定の失敗の分類

**Status**

未回答

**Question**

`cplat_path_is_same_file()` (F07 の BL-022) で、パスが長すぎて照会できない場合を、どう扱いますか。

**Context**

- **経緯と背景**: 現在の Windows の実装は、パスを 260 要素の配列へ変換し (`app/cplat/prod/libsrc/cplat/crt/path_identity.c:124`)、絶対化せずに `CreateFileW()` へ渡します (`:141`)。短い相対パスでも、カレント ディレクトリと合わせた長さが `MAX_PATH` を超えると `ERROR_PATH_NOT_FOUND` で失敗します。この関数はそのエラーを「存在しない」として扱うため (`:147-151`)、実在するファイルを別の実体と判定します。
- **記録との違い**: 記録は、`compress-cli` が入力と出力の同じファイルを見逃して入力を上書きするおそれを挙げています。調査では、`compress-cli` が直後に呼ぶ `cplat_path_get_full()` が 260 文字以上で失敗するため (`app/cplat/prod/libsrc/cplat/crt/path.c:164-205`)、現状は「正規化に失敗しました」で終わると読めました (実行では未確認)。公開 API の誤判定は残ります。
- **案 A (長いパスも照会する) の場合**: 共通関数で絶対化と `\\?\` の付与を行い、長いパスでも同一、別の実体、不存在を正しく判定します。それでも長さで失敗した場合 (`ERROR_FILENAME_EXCED_RANGE` など) は、`CPLAT_ERR_BUFFER_TOO_SMALL` を返し、「存在しない」とは区別します。
- **案 B (長いパスを事前に拒否する) の場合**: 長いパスを検出して失敗を返し、「存在しない」と区別します。誤判定はなくなりますが、長いパスでは判定できません。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 長いパスも照会し、長さの失敗は `CPLAT_ERR_BUFFER_TOO_SMALL` にする。
- [ ] B: 長いパスを事前に検出し、存在しない場合と区別して拒否する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 判定の正しさ、共通関数の再利用の順  
理由: 記録の推奨と同じです。[Q-006](#q-006-長いパスに対応させる-api-の範囲) の共通関数をそのまま使えるため、追加の設計は失敗の分類だけです。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)

### Q-010 昇格プロセスの報告先のパスの保持

**Status**

未回答

**Question**

昇格プロセスが受け取る結果の報告先のパス (F07 の BL-019) を、どの方式で保持しますか。

**Context**

- **経緯と背景**: 管理者へ昇格して起動された子プロセスは、`--cplat-result-file=` で渡された報告先のパスを、静的な配列 `s_result_target_path[PLATFORM_PATH_UTF8_MAX]` に保持します (`app/cplat/prod/libsrc/cplat/runtime/elevated_process.c:320`)。Windows では 780 バイトのため、780 バイト以上のパスは `CPLAT_ERR_BUFFER_TOO_SMALL` で拒否します (`:960-963`)。親が作る報告先は一時ファイルで、一時ディレクトリが長いと `\\?\` 付きの長いパスになります (`:735-748`)。書き込みに使う `CreateFileU()` には長さの制限がありません (`app/cplat/prod/libsrc/cplat/win32/file_api.c:39-59`)。そのため、制約は受け取りの配列だけです。
- **公開ヘッダーの契約**: `elevated_process.h:158-171` は「1 度だけ呼び出してください」「スレッド セーフではありません」としています。解放のための公開 API はありません。cplat には、内部で終了時に解放する仕組み (`*_dispose_on_shutdown`、例: `console_internal.h:99`) があります。
- **案 A (動的に確保し、内部の終了処理で解放する) の場合**: `value_len + 1` バイトを確保します。再び呼ばれた場合は前の領域を解放して置き換えます。解放は cplat の内部の終了処理で行い、公開 API は加えません。確保の失敗は `CPLAT_ERR_OUT_OF_MEMORY` で返し、`elevated_process.h:158` の戻り値の記載を改めます。
- **案 B (動的に確保し、公開の終了関数で解放する) の場合**: 利用者が解放の時期を決められます。公開関数が増え、`mock_cplat.h` とエクスポートの表の変更が要ります。
- **案 C (結果を書き込んだ後に解放する) の場合**: 解放の仕組みが要りません。報告を 2 回行うと、2 回目は報告先がありません。現状の契約は報告の回数を制限していません。
- **案 D (固定長の配列を広げる) の場合**: `32767 * 3 + 1` バイトの静的な領域にします。記録は、別の長さで同じ制約が残るとして推奨していません。
- **未確認**: `ShellExecuteExW` で渡せる引数全体の長さの上限は確かめていません。Windows の実機で確かめます。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 動的に確保し、cplat の内部の終了処理で解放する。
- [ ] B: 動的に確保し、公開の終了関数で解放する。
- [ ] C: 結果を書き込んだ後に解放する。
- [ ] D: 固定長の配列を拡張パスの上限まで広げる。
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 正しさ、公開 API を増やさないこと、既存の仕組みの再利用の順  
理由: 長さの制約がなくなり、繰り返しの呼び出しも扱えます。公開 API が増えないため、mock の変更が要りません。

**Related**

[Q-018](#q-018-実際の昇格を含む往復の確認)

### Q-011 porter-test の一時ファイルのパスの扱い

**Status**

未回答

**Question**

porter-test が受信データを保存する一時ファイルのパス (F07 の BL-020) を、どの方式で扱いますか。

**Context**

- **経緯と背景**: `app/porter/prod/src/cmd/porter-test/porter-test.c` は、受信したバイナリ データを一時ファイルに保存します。パスの受け取りに 260 バイトの配列 `char tmp_path[PLATFORM_PATH_MAX]` を使い (1073 行目)、`cplat_fopen_temp()` の詳細エラーを受け取りません (1074 行目)。失敗時の削除は CRT の `remove()` です (1100 行目)。保存に失敗した場合の出力は、原因を含みません (1105-1108 行目)。一時ディレクトリが長いと、パスが配列に収まらず保存に失敗します。
- **案 A (必要量を返す一時ファイルの API を cplat に加える) の場合**: 記録の推奨です。例えば `cplat_fopen_temp_alloc()` を加え、cplat がパスの領域を確保して返します。公開関数が増えるため、`mock_cplat.h`、エクスポートの表、`api-cheatsheet.md` の変更と、返す領域の所有権と解放の規則の設計が要ります。
- **案 B (porter-test の領域を広げる) の場合**: porter-test が拡張パスの上限 (`32767 * 3 + 1` バイト程度) をヒープに確保して `cplat_fopen_temp()` へ渡します。詳細エラーを受け取って原因を出力し、削除を `cplat_remove()` へ改めます。cplat の公開 API は変わりません。

```c
size_t tmp_size = 32767U * 3U + 1U;
char *tmp_path = malloc(tmp_size);
cplat_error detail = {0};
FILE *fp = cplat_fopen_temp("ptr", "wb", tmp_path, tmp_size, &detail);
/* 失敗時は detail を出力し、削除は cplat_remove(tmp_path, NULL) */
```

- **案 C (780 バイトへ広げるだけ) の場合**: `PLATFORM_PATH_UTF8_MAX` へ変えます。記録は短期の対策としており、それより長いパスは扱えません。
- **依存**: 削除を `cplat_remove()` へ改めるには、[Q-006](#q-006-長いパスに対応させる-api-の範囲) の対策で `cplat_remove()` が長いパスを扱える必要があります。

**Answer**

選択方式: 単一選択

- [ ] A: 必要量を返す一時ファイルの API を cplat に加える。
- [x] B: (推奨) porter-test の領域を拡張パスの上限まで広げ、詳細エラーの出力と `cplat_remove()` による削除に改める。
- [ ] C: `PLATFORM_PATH_UTF8_MAX` (780 バイト) へ広げるだけにする。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: B  
優先した基準: 正しさ、公開 API を増やさないこと、変更の局所化の順  
理由: B は OS の上限までのパスを扱えます。記録の推奨 A の目的 (cplat の一時ファイルの作成と同じ範囲を保証すること) を、cplat の API を増やさずに満たします。A は mock のヘッダーの変更を伴います。上限の値を公開マクロにするかは、最終仕様の作成時に別に確かめます。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-012](#q-012-長い一時ディレクトリでの-porter-の結合テスト)

### Q-012 長い一時ディレクトリでの porter の結合テスト

**Status**

未回答

**Question**

長い一時ディレクトリ (`TMP`) で porter-test が受信データを保存できることを確かめる結合テストを、`porterSendRecvTest` に加えますか。

**Context**

- **経緯と背景**: 結合テスト `app/porter/test/src/integration/porterSendRecvTest/porterSendRecvTest.cc` は、「バイナリ データを保存しました」の出力を待って保存を確かめています (`:1862`、`:1880`、`:1943`)。長い `TMP` の場合のテストはありません。
- **記録にない制約**: porter のテストの補助 `app/porter/test/include/porter_test_helper.h:154-161` は、Windows で `char tmp_dir[PLATFORM_PATH_MAX]`、`GetTempPathA()`、`GetTempFileNameA()` を使って設定ファイルを作ります。調査では、長い `TMP` を設定するとこの補助が失敗すると推測しています (未確認)。
- **案 A (加える) の場合**: `porterSendRecvTest` に長い `TMP` の場合を加え、`porter_test_helper.h` も長いパスを扱えるように直します。変更は porter のテストの補助にも及び、ほかの porter のテストの設定ファイルの作成にも影響します。継続的に確かめられます。
- **案 B (加えない) の場合**: 結合テストは変えず、`porter-test` を単独で起動して、長い `TMP` での保存を Windows と Linux の実機で確かめます。確認は 1 回限りで、テストとして残りません。
- **衝突のおそれ**: porter では別の案件 `261212-porter-packet-trace` が進行中です。案 A は porter のテストにも変更が及ぶため、その案件との順序の調整が要ります。
- 着手前の調査は、この判断の推奨を示していません。

**Answer**

選択方式: 単一選択

- [x] A: 加える (`porter_test_helper.h` の修正を含む)。
- [ ] B: 加えず、`porter-test` を単独で起動して確かめる。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: なし  
優先した基準: 該当なし  
理由: 着手前の調査は付随する判断として挙げただけで、推奨を示していません。A は継続的な確認と引き換えにテストの補助の変更が増え、B は変更が少ない代わりに確認が残りません。どちらを重く見るかの根拠が資料にないため、推奨を示しません。

**Related**

[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い)

### Q-013 DLL に依存する実行ファイルの配置の制約の扱い

**Status**

未回答

**Question**

cplat の DLL に依存する実行ファイルを長いディレクトリから起動できない問題 (F07 の BL-024) を、どこまで扱いますか。

**Context**

- **経緯と背景**: 2026-11-26 の Windows の実機の確認 (10.0.26100、`LongPathsEnabled=1`) で、`libcplat.dll` に依存する実行ファイルを `MAX_PATH` を超えるディレクトリに置くと、接頭辞なしのパスでは起動できませんでした。`CreateProcessW` は成功しますが、子プロセスが `0xC0000106` (`STATUS_NAME_TOO_LONG`) ですぐに終了します。起動する API の `lpApplicationName` 引数に `\\?\` 付きのパスを渡すと起動できました。原因は、Windows のローダーが依存する DLL を探す処理と推測されていますが、確かめていません。
- **現状の文書**: cplat、porter、makefw の正本文書に、この配置の制約の記載はありません。記載先の候補は `app/cplat/docs/prerequisites.md` の「アプリケーションへの制約」の節です。
- **案 A (現環境で観測し、回避策を文書化する) の場合**: 現環境 (10.0.26300) で再び観測し、10.0.26100 の過去の観測と分けて記録します。回避策 (`\\?\` 付きの `lpApplicationName`、または配置を `MAX_PATH` 以内にすること) を `prerequisites.md` に記載します。cplat のコードは変わりません。
- **案 B (cplat の起動 API で回避する) の場合**: 案 A に加えて、`cplat_process` が実行ファイルのパスが長い場合に `\\?\` 付きの `lpApplicationName` を設定します。現在の通常の起動は `lpApplicationName` を NULL にしています (`app/cplat/prod/libsrc/cplat/runtime/process.c:500`)。`lpApplicationName` を設定すると `PATH` の探索が働かなくなるため、cplat が実行ファイルを自分で解決する必要があり、起動の動作が変わります。
- **案 C (原因の特定まで行う) の場合**: ローダーの動作を Process Monitor で調べます。Process Monitor の利用には管理者権限が要り、一般ユーザーの Windows のセッションではできません。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 現環境で観測し、回避策を `app/cplat/docs/prerequisites.md` の「アプリケーションへの制約」に記載する。
- [ ] B: A に加えて、cplat の起動 API で `\\?\` 付きの `lpApplicationName` を設定する。
- [x] C: ローダーの原因の特定まで行う。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 原因がわからないまま放置しない。

**Recommendation**

推奨: A  
優先した基準: 利用者が回避できる情報を早く出すこと、起動の動作を変えないことの順  
理由: 原因を断定しなくても、利用者が回避できる情報を記載できます。B は `PATH` の探索の意味を変えるため、別の設計の判断とします。記録の推奨も A です。

**Related**

[Q-014](#q-014-cplat-に依存しない-dll-との比較)

### Q-014 cplat に依存しない DLL との比較

**Status**

未回答

**Question**

BL-024 の実機の観測で、cplat に依存しない一般の DLL (自作の DLL) に依存する実行ファイルも、比べる対象に加えますか。

**Context**

- **経緯と背景**: 過去の観測は、`libcplat.dll` に依存する実行ファイルと、DLL に依存しない実行ファイルを比べただけです。長いディレクトリからの起動の失敗が cplat に固有か、DLL への依存一般で起きるかは分かっていません。
- **案 A (加える) の場合**: 比べる対象を「cplat の DLL」「自作の DLL」「依存なし」の 3 つにします。自作の DLL でも失敗すれば、制約は Windows の DLL の読み込み一般のものであり、記載先を makefw の文書など cplat 以外にする判断の材料になります。cplat だけで失敗すれば、cplat の DLL に原因がある可能性が高まります。検証用の DLL を 1 つ用意する手間が増えます。
- **案 B (加えない) の場合**: 過去の観測と同じ 2 つを比べます。原因が cplat に固有かは分からないまま、cplat の文書に記載します。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 加える。
- [ ] B: 加えない。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 記載先の判断の正しさ、確認の手間の順  
理由: 原因が cplat に固有かどうかで、記載先が変わるためです。追加の手間は検証用の DLL 1 つです。

**Related**

[Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い)

### Q-015 マニフェストの手順の範囲

**Status**

未回答

**Question**

`mt -outputresource` が `activeCodePage` を消す問題 (F07 の BL-025) を、どこまで扱いますか。

**Context**

- **経緯と背景**: Windows の実行ファイルに埋め込むマニフェスト (アプリケーションの動作を宣言する XML) で、`longPathAware` は「長いパスを扱える」宣言、`activeCodePage` は「UTF-8 を使う」宣言です。2026-11-26 の確認で、`mt -manifest longpath.manifest -outputresource:...` を単独で使うと、元のマニフェストが置き換わり `activeCodePage` が消えました。makefw はリンカーの `/MANIFEST:EMBED /MANIFESTINPUT:"..."` で埋め込んでおり (`framework/makefw/makefiles/_flags.mk:176`)、現在のテンプレートに UTF-8 の指定を消す欠陥は見つかっていません。`WIN32_MANIFEST` は 1 つのファイルだけを受け取ります (`_flags.mk:152-161`)。
- **前提**: cplat の実行ファイルには `longPathAware` がありません (makefw が埋め込むのは `framework/makefw/makefiles/utf8_manifest.manifest` の `activeCodePage` だけです)。
- **案 A (手順の文書化だけ) の場合**: `framework/makefw/docs/windows-utf8-console.md` に、両方の要素を含むマニフェストを `WIN32_MANIFEST` で指定する例、`mt -manifest orig.manifest longpath.manifest` による結合、`mt.exe` を長いパスのファイルに使わないことを記載します。製品の動作は変わりません。
- **案 B (`longPathAware` を既定で導入する) の場合**: すべての実行ファイルが長いパスを宣言します。BL-022 などの前提 (プロセスが長いパスを宣言していないこと) が変わり、レジストリの `LongPathsEnabled` の値によって動作が変わるようになります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 手順の文書化だけにする。
- [x] B: `longPathAware` を既定で導入する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 全実行ファイルの動作の変更ではあるが、特別の注意は不要という認識。問題が予想される場合はAもありうる。問題があったらユーザーに報告すること。

**Recommendation**

推奨: A  
優先した基準: 動作を変えないこと、記録との一致の順  
理由: 記録の推奨と同じです。既定の導入は全実行ファイルの動作の変更であり、別の判断とします。

### Q-016 Windows だけの成果物の長さの数え方

**Status**

未回答

**Question**

パスの長さの上限の検査 (F16 の BL-001) で、Windows だけにある obj の成果物を、どの方法で数えますか。

**Context**

- **経緯と背景**: `framework/makefw/bin/check_windows_path_budget.py:40-61` は、Linux の作業ツリーにある成果物の相対パスに、Windows で増える文字数を加えて、Windows でのパスの長さを見積もります。`obj/` の配下には一律に 4 文字 (`mdd/`)、`.o` には 2 文字を加えます。Windows だけにある成果物 (`<成果物名>.link.mk.output`、`.link-head`、`.ilk`、`.pdb` など。`framework/makefw/makefiles/_link_objects.mk:106-155`) は数えていません。Windows の実行ファイルの名前は `.exe` を含むため、Linux の `<name>.link.mk` に対して Windows は `<name>.exe.link.mk.output` になり、11 文字長くなります。
- **現状の値**: 現在の Linux の作業ツリーでの検査の最大は 135 文字、上限は 158 文字です。調査で `obj/mdd/<名前>.exe.link.mk.output` の長さを推定した最長は 143 文字で、上限の内です (Windows の実測は未確認)。
- **案 A (規則の一覧を作る) の場合**: 成果物の種類 (実行ファイル、DLL、静的ライブラリ) ごとに、Windows での名前の形を計算します。見積もりは正確になりますが、makefw のテンプレートが成果物の名前を変えるたびに一覧を直す必要があります。
- **案 B (保守的に一律に加える) の場合**: `obj/` の配下の `*.link.mk` に、最長の差分 (`.exe` と `.output` の 11 文字) を一律に加えます。DLL などでは実際より長く数えますが、実際より短く数えることはありません。

**Answer**

選択方式: 単一選択

- [ ] A: 規則の一覧を作る。
- [x] B: (推奨) 最長の差分を一律に加える。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: B  
優先した基準: 実際より短く見積もらないこと、保守の単純さの順  
理由: B は長く数えるだけで、記録の本来あるべき姿 (Windows だけの成果物を短く数えないこと) を満たします。推定の最長 143 文字は上限 158 文字の内のため、長く数えても検査は失敗しない見込みです (推測)。

### Q-017 testfw の Windows API の mock の追加

**Status**

未回答

**Question**

共通関数の失敗の経路を確かめるために、`framework/testfw` の Windows API の mock を追加することを、この案件の範囲に含めますか。

**Context**

- **経緯と背景**: testfw の `mock_windows.h` で置き換えられる Windows API は、`CreateFileW` と `GetFileInformationByHandleEx` です。共通関数が使う `GetFullPathNameW` と、削除や改名で使う `DeleteFileW`、`MoveFileExW`、`_wremove` は置き換えられません。推進計画は、P04 で変更するリポジトリを `app/cplat`、`app/porter`、`framework/makefw` としており、testfw を含めていません (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:176`)。
- **案 A (含めない) の場合**: 共通関数は、実際のファイル システムに長いパスを作って確かめます。`GetFullPathNameW` の失敗 (メモリ不足など) を注入するテストは作りません。BL-021 の「上位 64 ビットだけが異なる識別子」の比較は、既存の `GetFileInformationByHandleEx` の mock で確かめられます。
- **案 B (含める) の場合**: testfw に `GetFullPathNameW` などの mock を加え、失敗の経路を確かめるテストを作ります。testfw の変更はすべてのテストのビルドに影響するため、推進計画の並行の規則 (testfw を変更する間はテストを実行するほかの案件と並行させない) に従う必要があります。
- **mock_cplat.h との関係**: cplat の公開関数を加える案 ([Q-001](#q-001-ファイル識別子の構造体の大きさの変更) の B と C、[Q-010](#q-010-昇格プロセスの報告先のパスの保持) の B、[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い) の A) を選ぶと、この Q の回答によらず `mock_cplat.h` の変更が要ります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 含めず、実際のファイル システムでの確認にとどめる。
- [x] B: 含め、testfw に `GetFullPathNameW` などの mock を加える。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: ランタイムのAPIを利用する場合は、testfwの拡張を必ず行う運用である。

**Recommendation**

推奨: A  
優先した基準: 推進計画の範囲の維持、影響するリポジトリの最小化の順  
理由: 推進計画の変更するリポジトリの範囲で収まり、testfw の変更による並行の制約が生じません。BL-021 の確認に要る mock は既存のもので足ります。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)、[Q-010](#q-010-昇格プロセスの報告先のパスの保持)、[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い)

### Q-018 実際の昇格を含む往復の確認

**Status**

未回答

**Question**

BL-019 の確認のうち、実際に管理者へ昇格して結果を返す往復の確認を、この案件の受入条件に含めますか。

**Context**

- **経緯と背景**: 実際の昇格には管理者の資格情報が要ります。この案件で使う Windows のセッション (c-mod-sub-win) は一般ユーザーです。対策元の BL-019 は、往復の確認を「管理者資格情報を使える別環境が要る (BL-010 と同じ条件)」としています。BL-010 は、推進計画で管理者権限が要る実機確認の案件 P15 に割り当てられ、検証機で行います (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:187`)。
- **案 A (含めない) の場合**: 一般ユーザーで呼べる経路 (報告先の抽出と書き込み、779、780、781 バイトの境界、非 ASCII、再設定、確保の失敗) だけを P04 で確かめます。往復の確認は P04 の残課題として記録し、P15 と同じ検証機で行います。推進計画は ReFS の実ボリュームでの確認を同じ扱いにしています (同 140 行目)。
- **案 B (含める) の場合**: P04 の中で検証機に往復の確認を依頼します。検証機が用意されるまで、P04 は完了できません。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 含めず、P04 の残課題として記録し、P15 と同じ検証機で確かめる。
- [x] B: 含め、P04 の中で検証機に依頼する。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 推進計画の扱いとの一貫性、案件を環境待ちで止めないことの順  
理由: 推進計画は、機材や権限が要る確認を受入条件から外し、残課題として記録する扱いを ReFS で定めています。同じ扱いにすると、P04 は一般ユーザーの環境だけで完了できます。

**Related**

[Q-010](#q-010-昇格プロセスの報告先のパスの保持)

### Q-019 UNC のパスの確認

**Status**

未回答

**Question**

共有フォルダー (UNC) の長いパス (`\\?\UNC\`) の実機での確認を、この案件の受入条件に含めますか。

**Context**

- **経緯と背景**: 共通関数は、UNC のパス `\\server\share\...` が長い場合に `\\?\UNC\server\share\...` へ直します (一時ファイルの作成と同じ規則、`app/cplat/prod/libsrc/cplat/crt/temp_file_windows.c:275-285`)。実機で確かめるには、一般ユーザーで使える共有フォルダーが要ります。管理用の共有 (`C$`) は管理者権限が要ると推測しています (未確認)。対策元の BL-022 は「UNC は、利用できる共有環境を確保してから追加します」としています。
- **案 A (含めない) の場合**: UNC の接頭辞への変換は、文字列の変換として単体テストで確かめます。実機での確認は、共有を用意できた時点で行う残課題として記録します。
- **案 B (含める) の場合**: c-mod-sub-win で一般ユーザーが使える共有を用意し、P04 の中で確かめます。共有の作成に管理者権限が要る場合は、P04 が環境待ちになります。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 含めず、変換は単体テストで確かめ、実機の確認は残課題として記録する。
- [x] B: 含め、共有を用意して P04 の中で確かめる。
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 記録との一致、案件を環境待ちで止めないことの順  
理由: 対策元の記録が、共有の確保を UNC の確認の前提としています。変換の規則は単体テストで確かめられます。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-018](#q-018-実際の昇格を含む往復の確認)
