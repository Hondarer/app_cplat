<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-14 11:44:57 JST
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

解決済み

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

- ➖ A: (推奨) 構造体を変える。比較の公開関数は加えない。
- ✅ B: 構造体を変え、比較の公開関数も加える。
- ➖ C: 新しい API を加え、旧 API を残す。
- ➖ D: 構造体の大きさを保ち、128 ビットを 64 ビットへ畳む。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。Q-005 の A (リポジトリ内の同時の再ビルドだけを前提にする) と整合します。公開関数が増えるため、`mock_cplat.h` と mock の実装、`exportTest.cc`、`api-cheatsheet.md` を同じ変更で改めます。Q-017 の Context に記載した「公開関数を加える案では `mock_cplat.h` の変更が要る」という関係とも整合します。  
明確化: Context の `cplat_file_id_equal()` は例示の名前です。cplat の既存の同種の関数は `cplat_session_id_equals()` (`prod/include/cplat/session/session_id.h:82`) と `cplat_account_id_equals()` (`prod/include/cplat/account/account.h:256`) で、どちらも 2 つのポインターを受け、等しければ 1、それ以外と NULL の場合は 0 を返します。名前と戻り値の規則はこの既存の形 (`cplat_file_id_equals()`) にそろえ、最終仕様で確定します。`trace_file.c:880-886` の比較と、Q-004 の補足で改める `cplat_path_is_same_file()` の内部の比較は、この関数と同じ比較の処理を使います。

**Recommendation**

推奨: A  
優先した基準: 正しさ、規範との整合、変更の小ささ、ABI の互換性の順  
理由: 一意性を確保できるのは A、B、C です。`cplat_file_id` は予約フィールドを持たず、利用はリポジトリ内の cplat に閉じているため、規範の「再コンパイルで解消する構造体」に当たると読めます。A は公開関数を増やさないため、mock とエクスポートの表を変えずに済みます。C は移行期間と旧 API の削除の 2 段階になります。D は目的を満たしません。

**Related**

[Q-002](#q-002-ファイル識別子の表現)、[Q-003](#q-003-ディレクトリの識別子の取得)、[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-005](#q-005-再コンパイルせずに使う利用者の想定)、[Q-017](#q-017-testfw-の-windows-api-の-mock-の追加)

### Q-002 ファイル識別子の表現

**Status**

解決済み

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

- ✅ A: (推奨) 16 バイトの配列 (`uint8_t index[16]`) にする。
- ➖ B: 64 ビットの整数 2 つ (上位と下位) にする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。Q-001 の B、Q-004 の B と整合します。Q-004 の切り替えで得た 64 ビットの値と、Linux の `st_ino` は、先頭の 8 バイトへ格納し、残りの 8 バイトを 0 で埋めます。格納の順は最終仕様で定めます。値は同じ OS の同じプロセスの中で比べるだけなので、バイトの並びの解釈は要りません。[Q-021](#q-021-切り替えて得た識別子であることの通知) で種別のメンバーを加える案を選んだ場合は、構造体のメンバーが 1 つ増えます。

**Recommendation**

推奨: A  
優先した基準: OS の表現との一致、取り決めの少なさの順  
理由: 着手前の調査の推奨です。OS が返す 16 バイトをそのまま保持するため、上位と下位の取り決めが要りません。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-003 ディレクトリの識別子の取得

**Status**

解決済み

**Question**

`cplat_file_get_path_id()` で、ディレクトリの識別子も取得できるようにしますか。

**Context**

- **経緯と背景**: Windows の `cplat_file_get_path_id()` は、`CreateFileU()` を `FILE_FLAG_BACKUP_SEMANTICS` なしで呼びます (`app/cplat/prod/libsrc/cplat/crt/file.c:557-558`)。このフラグがないと、Windows はディレクトリを開けません。そのため、ディレクトリのパスを渡すと失敗します。Linux の `stat` はディレクトリでも識別子を返すため、両 OS で動作が異なります。`cplat_path_is_same_file()` はすでにこのフラグを指定しています (`path_identity.c:141-142`)。
- **案 A (対象にする) の場合**: フラグを指定し、ディレクトリでも識別子を返します。両 OS の動作がそろいます。ディレクトリの識別子を確かめるテストを加えます。
- **案 B (対象にしない) の場合**: 現在の動作を保ち、Windows でディレクトリを渡すと失敗します。別の残課題として記録します。
- 対策元の BL-021 の着手前の調査も、同時に対象にすることを推奨しています。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) ディレクトリも対象にする。
- ➖ B: 対象にせず、別の残課題にする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。Q-004 の補足で `cplat_path_is_same_file()` と照会の処理を共通にするため、`FILE_FLAG_BACKUP_SEMANTICS` の指定も 1 か所にまとまります。ほかの回答との矛盾はありません。

**Recommendation**

推奨: A  
優先した基準: 両 OS の動作の一致、既存の実装 (`cplat_path_is_same_file()`) との一貫性の順  
理由: フラグ 1 つの追加で、Linux と同じ動作になります。`FileIdInfo` へ改める変更と同じ関数を直すため、別の案件に分けると同じ箇所を 2 回変更します。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-004 FileIdInfo が失敗するファイル システムでの扱い

**Status**

解決済み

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

- ➖ A: (推奨) 切り替えずに失敗を返す (`cplat_path_is_same_file()` にそろえる)。
- ✅ B: `GetFileInformationByHandle()` へ切り替える。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: cplat_path_is_same_file() も変えて、より高機能にすべきと考えた。技術的に実現/統一不可能であればユーザーに指摘してください。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B で、補足は「`cplat_path_is_same_file()` も同じく切り替える」です。技術的に実現でき、Linux と Windows で公開 API の形を変えずに統一できます。MSVC の標準ライブラリの `std::filesystem::equivalent` が、`FileIdInfo` を先に試し、特定のエラーの場合だけ `GetFileInformationByHandle()` へ切り替え、64 ビットの値を 128 ビットの領域の先頭へ入れて残りを 0 で埋める方式を採っています。  
明確化: 「より高機能」は次の内容として扱います。(1) `cplat_file_get_id()`、`cplat_file_get_path_id()`、`cplat_path_is_same_file()` の 3 つが、ハンドルから識別子を得る 1 つの内部の処理を共有します。(2) その処理が `FileIdInfo` を先に試し、使えないファイル システム (FAT 系や一部の共有) では従来の照会へ切り替えます。これにより、3 つの関数とも、現在は失敗するファイル システムで結果を返せます。(3) ReFS では `FileIdInfo` が成功するため、切り替えは起きず、128 ビットの一意性 (BL-021 の目的) は保たれます。  
指摘: 切り替えて得た識別子は、`FileIdInfo` の識別子より弱い値です。Microsoft の文書は、FAT の識別子が時間の経過で変わり得る (一部のデフラグ製品、長い名前へのリネーム) としています。その場で 2 つのパスを比べる `cplat_path_is_same_file()` には影響しません。識別子を保持して後で比べるトレースのファイル出力は、FAT 系のボリュームで、作り直していないファイルを「作り直された」と判定して開き直す場合があります (誤って同じと判定する方向ではありません)。Linux には対応する切り替えがなく、この差は Windows の内部に閉じます。  
残る判断は、切り替える条件 ([Q-020](#q-020-fileidinfo-から従来の照会へ切り替える条件))、切り替えたことを呼び出し側へ知らせるか ([Q-021](#q-021-切り替えて得た識別子であることの通知))、実ボリュームでの確認 ([Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認)) です。`GetFileInformationByHandle()` は testfw に mock がないため、Q-017 の回答に従って mock を加えます。

**Recommendation**

推奨: A  
優先した基準: 値の一貫性、既存の実装との一貫性の順  
理由: 着手前の調査の推奨です。同じ API の値が照会の方法で変わらないようにし、`cplat_path_is_same_file()` と同じ規則にします。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-005 再コンパイルせずに使う利用者の想定

**Status**

解決済み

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

- ✅ A: (推奨) 想定しない (リポジトリ内の同時の再ビルドだけを前提にする)。
- ➖ B: 想定し、構造体を変えたうえでリリース ノートで告知する。
- ➖ C: 想定し、ABI を保つ (Q-001 は新しい API を加える案にする)。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。Q-001 の B (構造体を変える) の前提を満たします。ほかの回答との矛盾はありません。

**Recommendation**

推奨: A  
優先した基準: 製造中の段階では、互換性より正しい最終形を優先する (ユーザーが過去の案件で示した方針)  
理由: cplat は製造中で、利用者はリポジトリ内の app です。A なら Q-001 で構造体を正しい大きさへ直せます。リポジトリの外の利用者の有無はリポジトリからは確かめられないため、利用者がいる場合は B か C を選んでください。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)

### Q-006 長いパスに対応させる API の範囲

**Status**

解決済み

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

- ➖ A: (推奨) 記録の範囲 (`stdio.c` の 4 関数、`cplat_path_is_same_file()`、`cplat_file_get_path_id()`) にし、残りの API は新しい残課題にする。
- ✅ B: crt 全体 (記録にない API を含む) にする。
- ➖ C: `cplat_remove()` だけにする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: やりきって。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B で、補足は「やりきって」です。記録にない API (`cplat_open()`、`cplat_access()`、`cplat_rmdir()`、`cplat_stat()`、`cplat_mkdir()`、`cplat_makedirs()`、`cplat_file_open()`、ファイルの日時、`cplat_path_get_full()`、`cplat_path_equal()`) も対象にし、長いパスを拒否する仕組み `crt_check_wpath_length()` (`prod/libsrc/cplat/crt/crt.h:57-68`、呼び出しは 5 か所) を廃止します。機能仕様 `docs/functional-spec/crt.md:110` の「前提と制約」を改めます。新しい残課題へ送る API はありません。  
明確化: 回答から一意に決まらない点が 3 つ残ります。(1) 「crt 全体」の外にも、同じ型の固定長の領域が cplat の製品コードに約 45 か所、ほかの app に約 12 か所あります。範囲の境界を [Q-023](#q-023-crt-以外にある固定長のパスの扱い) で確かめます。(2) 利用側が領域を `PLATFORM_PATH_MAX` で用意する現在の契約のままでは、API が長いパスを扱えても利用側が受け取れません。[Q-024](#q-024-長いパスを受け取る領域の大きさの契約) で確かめます。(3) Context に記載した「返すパスの形」の設計は [Q-025](#q-025-cplat-が返す長いパスの形) で確かめます。  
未確認: `_wsopen_s()`、`_waccess()`、`_wstat64()`、`_wmkdir()`、`_wrmdir()` などの CRT の関数が `\\?\` 付きのパスを受け付けるかは、Windows の実機で確かめていません。受け付けない関数は Win32 の API の直接の呼び出しへ置き換える必要があり、その場合は mock の追加も増えます。実装の最初に実機で確かめます。

**Recommendation**

推奨: A  
優先した基準: 受入条件の達成、範囲の制御、一貫性の順  
理由: A で記録の「本来あるべき姿」(`cplat_fopen_temp()` が返したパスをそのまま削除できること) を満たせます。B は、パスを返す API の契約という別の設計を含みます。A では不揃いが残るため、機能仕様にその範囲を明記します。

**Related**

[Q-007](#q-007-短いパスの扱い)、[Q-008](#q-008-拡張パスの形の入力の受け付け)、[Q-009](#q-009-同一ファイルの判定の失敗の分類)

### Q-007 短いパスの扱い

**Status**

解決済み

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

- ➖ A: (推奨) 完全なパスが `MAX_PATH` 以上の場合だけ付ける。
- ➖ B: 常に絶対化して付ける。
- ✅ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 既存の実装との一貫性 (API としてのシンプルさ、最終実装の世間一般への適合性、プラットフォーム抽象化を行う) を優先した場合でも A かどうか再考してください。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は「示した優先順位 (既存の実装との一貫性、API の単純さ、最終実装の世間一般への適合、プラットフォームの抽象化) でも A かを再考する」という依頼で、選択は確定していません。  
再考の結果: 「長い場合だけ付ける」という方向は、示された優先順位でも妥当です。.NET、Rust、Go の標準ライブラリが、絶対化した後の長さがしきい値以上の場合だけ接頭辞を付けています。常に付けるのは Node.js です。Rust のソースは、接頭辞付きのパスより通常のパスのほうが、利用者に理解されやすく、多くのソフトウェアで扱えると説明しています。cplat の一時ファイルの作成も同じ方向です。  
ただし、元の案 A の内容には不足が 1 つあります。Windows は、ディレクトリを作る場合のパスを `MAX_PATH` から 12 を引いた 248 文字未満に制限します (Microsoft Learn)。Q-006 の B で `cplat_mkdir()` と `cplat_makedirs()` が対象になったため、しきい値を 260 だけにすると、248 文字から 259 文字のディレクトリを作れません。  
また、元の案 B の例 (「末尾のドットが残る」) は、共通関数が先に `GetFullPathNameW()` で正規化する設計では当てはまらない見込みです (未確認)。案 A と案 B の違いは、動作の違いより、接頭辞付きのパスを OS へ渡す頻度の違いです。  
しきい値を含めて [Q-026](#q-026-拡張パスの接頭辞を付ける条件) で確かめます。

**History**

- 2026-12-13: [Q-026](#q-026-拡張パスの接頭辞を付ける条件) の A (長い場合だけ付け、しきい値を一律に 248 文字にする) の回答で解決しました。

**Recommendation**

推奨: A  
優先した基準: 既存の動作の維持、既存の実装との一貫性の順  
理由: 短いパスの動作が変わらないため、既存の利用者とテストへの影響がありません。cplat がすでに一時ファイルで使っている規則と同じです。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-008](#q-008-拡張パスの形の入力の受け付け)

### Q-008 拡張パスの形の入力の受け付け

**Status**

解決済み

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

- ✅ A: (推奨) 受け付ける。
- ➖ B: 受け付けない。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 抽象化層として理想の選択が A であれば、A。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は条件付きの A です。入力の受け付けとしては、A が抽象化層の理想に合います。理由は次の 3 点です。(1) cplat は返すパスの区切りを `/` へそろえるため、利用者が Windows から得た `\\?\C:\...` を cplat のパスの関数へ通すと `//?/C:/...` になります。これを受け付けないと、cplat の中で往復できません。(2) すでに接頭辞が付いたパスをそのまま通すのは、.NET、Rust、Go に共通する扱いです。(3) 受け付けない場合、利用者が OS ごとの変換を自分で書くことになり、抽象化の目的に反します。条件を満たすため、A で確定します。  
明確化: 理想の全体像は、入力を受け付けることに加えて、cplat が返すパスに接頭辞を出さないことです。`//?/C:/...` という形は Win32 の API がそのままでは長いパスとして扱わない cplat だけの表記で、これを返すこと自体が抽象化の漏れです。Q-006 の B で crt 全体が長い通常の形のパスを受け付けるようになれば、`cplat_fopen_temp()` が接頭辞付きの形を返す理由はなくなります。返す形は [Q-025](#q-025-cplat-が返す長いパスの形) で確かめます。Q-025 でどの案を選んでも、入力の受け付けは維持します。

**Recommendation**

推奨: A  
優先した基準: 受入条件の達成、API の間の一貫性の順  
理由: cplat が返したパスを cplat の API が受け付けない状態を解消できます。記録の本来あるべき姿を満たすには、この受け付けが要ります。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-007](#q-007-短いパスの扱い)

### Q-009 同一ファイルの判定の失敗の分類

**Status**

解決済み

**Question**

`cplat_path_is_same_file()` (F07 の BL-022) で、パスが長すぎて照会できない場合を、どう扱いますか。

**Context**

- **経緯と背景**: 現在の Windows の実装は、パスを 260 要素の配列へ変換し (`app/cplat/prod/libsrc/cplat/crt/path_identity.c:124`)、絶対化せずに `CreateFileW()` へ渡します (`:141`)。短い相対パスでも、カレント ディレクトリと合わせた長さが `MAX_PATH` を超えると `ERROR_PATH_NOT_FOUND` で失敗します。この関数はそのエラーを「存在しない」として扱うため (`:147-151`)、実在するファイルを別の実体と判定します。
- **記録との違い**: 記録は、`compress-cli` が入力と出力の同じファイルを見逃して入力を上書きするおそれを挙げています。調査では、`compress-cli` が直後に呼ぶ `cplat_path_get_full()` が 260 文字以上で失敗するため (`app/cplat/prod/libsrc/cplat/crt/path.c:164-205`)、現状は「正規化に失敗しました」で終わると読めました (実行では未確認)。公開 API の誤判定は残ります。
- **案 A (長いパスも照会する) の場合**: 共通関数で絶対化と `\\?\` の付与を行い、長いパスでも同一、別の実体、不存在を正しく判定します。それでも長さで失敗した場合 (`ERROR_FILENAME_EXCED_RANGE` など) は、`CPLAT_ERR_BUFFER_TOO_SMALL` を返し、「存在しない」とは区別します。
- **案 B (長いパスを事前に拒否する) の場合**: 長いパスを検出して失敗を返し、「存在しない」と区別します。誤判定はなくなりますが、長いパスでは判定できません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 長いパスも照会し、長さの失敗は `CPLAT_ERR_BUFFER_TOO_SMALL` にする。
- ➖ B: 長いパスを事前に検出し、存在しない場合と区別して拒否する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。Q-006 の B の共通関数を使います。`ERROR_FILENAME_EXCED_RANGE` は既存の対応表 (`prod/libsrc/cplat/base/error.c:939-940`) で長さの超過に分類済みです。`path.h:274-275` の「入力が `PLATFORM_PATH_MAX` 文字を超える場合に `CPLAT_ERR_BUFFER_TOO_SMALL` を返します」の記載は、同じ変更で改めます。ほかの回答との矛盾はありません。

**Recommendation**

推奨: A  
優先した基準: 判定の正しさ、共通関数の再利用の順  
理由: 記録の推奨と同じです。[Q-006](#q-006-長いパスに対応させる-api-の範囲) の共通関数をそのまま使えるため、追加の設計は失敗の分類だけです。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)

### Q-010 昇格プロセスの報告先のパスの保持

**Status**

解決済み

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

- ✅ A: (推奨) 動的に確保し、cplat の内部の終了処理で解放する。
- ➖ B: 動的に確保し、公開の終了関数で解放する。
- ➖ C: 結果を書き込んだ後に解放する。
- ➖ D: 固定長の配列を拡張パスの上限まで広げる。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。ほかの回答との矛盾はありません。同じファイルには、自分の実行ファイルのパスを受ける固定長の領域 (`elevated_process.c:388`、`:690`、`:1447`) があります。これを対象にするかは [Q-023](#q-023-crt-以外にある固定長のパスの扱い) で確かめます。

**Recommendation**

推奨: A  
優先した基準: 正しさ、公開 API を増やさないこと、既存の仕組みの再利用の順  
理由: 長さの制約がなくなり、繰り返しの呼び出しも扱えます。公開 API が増えないため、mock の変更が要りません。

**Related**

[Q-018](#q-018-実際の昇格を含む往復の確認)

### Q-011 porter-test の一時ファイルのパスの扱い

**Status**

解決済み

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

- ➖ A: 必要量を返す一時ファイルの API を cplat に加える。
- ✅ B: (推奨) porter-test の領域を拡張パスの上限まで広げ、詳細エラーの出力と `cplat_remove()` による削除に改める。
- ➖ C: `PLATFORM_PATH_UTF8_MAX` (780 バイト) へ広げるだけにする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。Q-006 の B により `cplat_remove()` が長いパスを扱えるため、依存は満たされます。  
明確化: Recommendation で「最終仕様の作成時に別に確かめる」とした上限の値の公開マクロは、Q-006 の B によって crt 全体の利用側に共通する論点になりました。[Q-024](#q-024-長いパスを受け取る領域の大きさの契約) で確かめ、porter-test はその結果のマクロを使います。

**Recommendation**

推奨: B  
優先した基準: 正しさ、公開 API を増やさないこと、変更の局所化の順  
理由: B は OS の上限までのパスを扱えます。記録の推奨 A の目的 (cplat の一時ファイルの作成と同じ範囲を保証すること) を、cplat の API を増やさずに満たします。A は mock のヘッダーの変更を伴います。上限の値を公開マクロにするかは、最終仕様の作成時に別に確かめます。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-012](#q-012-長い一時ディレクトリでの-porter-の結合テスト)

### Q-012 長い一時ディレクトリでの porter の結合テスト

**Status**

解決済み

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

- ✅ A: 加える (`porter_test_helper.h` の修正を含む)。
- ➖ B: 加えず、`porter-test` を単独で起動して確かめる。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。`porter_test_helper.h:156` と `:158` の `GetTempPathA()` と `GetTempFileNameA()` を、長いパスを扱える方法へ改めます。porter の送受信トレースの案件との順序は、作業 WBS の段階 5 で扱います。ほかの回答との矛盾はありません。

**Recommendation**

推奨: なし  
優先した基準: 該当なし  
理由: 着手前の調査は付随する判断として挙げただけで、推奨を示していません。A は継続的な確認と引き換えにテストの補助の変更が増え、B は変更が少ない代わりに確認が残りません。どちらを重く見るかの根拠が資料にないため、推奨を示しません。

**Related**

[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い)

### Q-013 DLL に依存する実行ファイルの配置の制約の扱い

**Status**

解決済み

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

- ➖ A: (推奨) 現環境で観測し、回避策を `app/cplat/docs/prerequisites.md` の「アプリケーションへの制約」に記載する。
- ➖ B: A に加えて、cplat の起動 API で `\\?\` 付きの `lpApplicationName` を設定する。
- ✅ C: ローダーの原因の特定まで行う。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 原因がわからないまま放置しない。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は C です。対策元の BL-024 の恒久対応案 (「まず原因を特定します」) と一致します。  
明確化: C は、案 A の内容 (現環境での観測と、回避策の `prerequisites.md` への記載) を含むものとして扱います。対策元の「本来あるべき姿」が文書への記載を求めているためです。原因が cplat の側で回避できるものと分かった場合の対策は、原因によって内容が変わるため、特定の後に改めて質問します。  
指摘: Context に記載したとおり、Process Monitor は管理者権限が要り、c-mod-sub-win (一般ユーザー) では使えません。手段を [Q-027](#q-027-ローダーの原因を特定する手段)、どこまで分かれば特定とするかを [Q-028](#q-028-ローダーの原因の特定の到達点) で確かめます。対策元の記録には「マニフェストの `longPathAware` の有無で変わりません」とあり (10.0.26100)、Q-015 の B はこの問題を解消しない見込みです。

**Recommendation**

推奨: A  
優先した基準: 利用者が回避できる情報を早く出すこと、起動の動作を変えないことの順  
理由: 原因を断定しなくても、利用者が回避できる情報を記載できます。B は `PATH` の探索の意味を変えるため、別の設計の判断とします。記録の推奨も A です。

**Related**

[Q-014](#q-014-cplat-に依存しない-dll-との比較)

### Q-014 cplat に依存しない DLL との比較

**Status**

解決済み

**Question**

BL-024 の実機の観測で、cplat に依存しない一般の DLL (自作の DLL) に依存する実行ファイルも、比べる対象に加えますか。

**Context**

- **経緯と背景**: 過去の観測は、`libcplat.dll` に依存する実行ファイルと、DLL に依存しない実行ファイルを比べただけです。長いディレクトリからの起動の失敗が cplat に固有か、DLL への依存一般で起きるかは分かっていません。
- **案 A (加える) の場合**: 比べる対象を「cplat の DLL」「自作の DLL」「依存なし」の 3 つにします。自作の DLL でも失敗すれば、制約は Windows の DLL の読み込み一般のものであり、記載先を makefw の文書など cplat 以外にする判断の材料になります。cplat だけで失敗すれば、cplat の DLL に原因がある可能性が高まります。検証用の DLL を 1 つ用意する手間が増えます。
- **案 B (加えない) の場合**: 過去の観測と同じ 2 つを比べます。原因が cplat に固有かは分からないまま、cplat の文書に記載します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 加える。
- ➖ B: 加えない。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は A です。Q-013 の C の絞り込みにも使えます。Q-015 の B で `longPathAware` が既定になるため、観測の組み合わせに、マニフェストの `longPathAware` の有無と、レジストリの `LongPathsEnabled` の値の記録を加えます。ほかの回答との矛盾はありません。

**Recommendation**

推奨: A  
優先した基準: 記載先の判断の正しさ、確認の手間の順  
理由: 原因が cplat に固有かどうかで、記載先が変わるためです。追加の手間は検証用の DLL 1 つです。

**Related**

[Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い)

### Q-015 マニフェストの手順の範囲

**Status**

解決済み

**Question**

`mt -outputresource` が `activeCodePage` を消す問題 (F07 の BL-025) を、どこまで扱いますか。

**Context**

- **経緯と背景**: Windows の実行ファイルに埋め込むマニフェスト (アプリケーションの動作を宣言する XML) で、`longPathAware` は「長いパスを扱える」宣言、`activeCodePage` は「UTF-8 を使う」宣言です。2026-11-26 の確認で、`mt -manifest longpath.manifest -outputresource:...` を単独で使うと、元のマニフェストが置き換わり `activeCodePage` が消えました。makefw はリンカーの `/MANIFEST:EMBED /MANIFESTINPUT:"..."` で埋め込んでおり (`framework/makefw/makefiles/_flags.mk:176`)、現在のテンプレートに UTF-8 の指定を消す欠陥は見つかっていません。`WIN32_MANIFEST` は 1 つのファイルだけを受け取ります (`_flags.mk:152-161`)。
- **前提**: cplat の実行ファイルには `longPathAware` がありません (makefw が埋め込むのは `framework/makefw/makefiles/utf8_manifest.manifest` の `activeCodePage` だけです)。
- **案 A (手順の文書化だけ) の場合**: `framework/makefw/docs/windows-utf8-console.md` に、両方の要素を含むマニフェストを `WIN32_MANIFEST` で指定する例、`mt -manifest orig.manifest longpath.manifest` による結合、`mt.exe` を長いパスのファイルに使わないことを記載します。製品の動作は変わりません。
- **案 B (`longPathAware` を既定で導入する) の場合**: すべての実行ファイルが長いパスを宣言します。BL-022 などの前提 (プロセスが長いパスを宣言していないこと) が変わり、レジストリの `LongPathsEnabled` の値によって動作が変わるようになります。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 手順の文書化だけにする。
- ✅ B: `longPathAware` を既定で導入する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 全実行ファイルの動作の変更ではあるが、特別の注意は不要という認識。問題が予想される場合は A もありうる。問題があったらユーザーに報告すること。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。調査の結果、導入を見送るべき問題は見つかりませんでした。報告する影響は次の 4 点です。(1) `longPathAware` は、レジストリの `LongPathsEnabled` が 1 の場合だけ効きます。0 の環境では動作は今と変わりません。(2) 効いた場合に `MAX_PATH` の制限がなくなるのは、Microsoft Learn が列挙する Win32 の関数 (`CreateFileW`、`DeleteFileW`、`MoveFileExW`、`GetFileAttributesExW`、`CreateDirectoryW`、`SetCurrentDirectoryW` など) です。cplat の crt の API は、共通関数が接頭辞を付けるため、レジストリの値によらず同じ動作になります。共通関数を通らない経路 (子プロセスの作業ディレクトリなど) は、レジストリの値で動作が変わります。(3) 効いた環境では、カレント ディレクトリや検索の結果が 260 文字以上になり得ます。固定長の領域で受ける箇所 ([Q-023](#q-023-crt-以外にある固定長のパスの扱い)) は、失敗として扱う場面が増えます。(4) BL-024 の起動の失敗は、過去の観測では `longPathAware` の有無で変わりませんでした。  
明確化: BL-025 の「本来あるべき姿」(既存の `activeCodePage` を保ったまま組み込む手順が makefw の文書に定まっていること) を満たすため、B でも `framework/makefw/docs/windows-utf8-console.md` の改訂 (既定のマニフェストの内容、`mt -outputresource` を単独で使わないこと、`mt.exe` を長いパスのファイルに使わないこと) と、取り出した XML に両方の要素が残ることの確認を行います。  
残る判断は、既定にする方法と対象の範囲 ([Q-029](#q-029-longpathaware-を既定にする方法)) と、レジストリの両方の値での確認 ([Q-030](#q-030-longpathsenabled-の両方の値での確認)) です。現在のマニフェストは `WIN32_MANIFEST` を指定した実行ファイルだけに埋め込まれ、指定は `app/makepart.mk:32` (ルートのリポジトリ) にあります。方法によっては、推進計画の「変更するリポジトリ」にルートが加わります。

**Recommendation**

推奨: A  
優先した基準: 動作を変えないこと、記録との一致の順  
理由: 記録の推奨と同じです。既定の導入は全実行ファイルの動作の変更であり、別の判断とします。

### Q-016 Windows だけの成果物の長さの数え方

**Status**

解決済み

**Question**

パスの長さの上限の検査 (F16 の BL-001) で、Windows だけにある obj の成果物を、どの方法で数えますか。

**Context**

- **経緯と背景**: `framework/makefw/bin/check_windows_path_budget.py:40-61` は、Linux の作業ツリーにある成果物の相対パスに、Windows で増える文字数を加えて、Windows でのパスの長さを見積もります。`obj/` の配下には一律に 4 文字 (`mdd/`)、`.o` には 2 文字を加えます。Windows だけにある成果物 (`<成果物名>.link.mk.output`、`.link-head`、`.ilk`、`.pdb` など。`framework/makefw/makefiles/_link_objects.mk:106-155`) は数えていません。Windows の実行ファイルの名前は `.exe` を含むため、Linux の `<name>.link.mk` に対して Windows は `<name>.exe.link.mk.output` になり、11 文字長くなります。
- **現状の値**: 現在の Linux の作業ツリーでの検査の最大は 135 文字、上限は 158 文字です。調査で `obj/mdd/<名前>.exe.link.mk.output` の長さを推定した最長は 143 文字で、上限の内です (Windows の実測は未確認)。
- **案 A (規則の一覧を作る) の場合**: 成果物の種類 (実行ファイル、DLL、静的ライブラリ) ごとに、Windows での名前の形を計算します。見積もりは正確になりますが、makefw のテンプレートが成果物の名前を変えるたびに一覧を直す必要があります。
- **案 B (保守的に一律に加える) の場合**: `obj/` の配下の `*.link.mk` に、最長の差分 (`.exe` と `.output` の 11 文字) を一律に加えます。DLL などでは実際より長く数えますが、実際より短く数えることはありません。

**Answer**

選択方式: 単一選択

- ➖ A: 規則の一覧を作る。
- ✅ B: (推奨) 最長の差分を一律に加える。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。ほかの回答との矛盾はありません。

**Recommendation**

推奨: B  
優先した基準: 実際より短く見積もらないこと、保守の単純さの順  
理由: B は長く数えるだけで、記録の本来あるべき姿 (Windows だけの成果物を短く数えないこと) を満たします。推定の最長 143 文字は上限 158 文字の内のため、長く数えても検査は失敗しない見込みです (推測)。

### Q-017 testfw の Windows API の mock の追加

**Status**

解決済み

**Question**

共通関数の失敗の経路を確かめるために、`framework/testfw` の Windows API の mock を追加することを、この案件の範囲に含めますか。

**Context**

- **経緯と背景**: testfw の `mock_windows.h` で置き換えられる Windows API は、`CreateFileW` と `GetFileInformationByHandleEx` です。共通関数が使う `GetFullPathNameW` と、削除や改名で使う `DeleteFileW`、`MoveFileExW`、`_wremove` は置き換えられません。推進計画は、P04 で変更するリポジトリを `app/cplat`、`app/porter`、`framework/makefw` としており、testfw を含めていません (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:176`)。
- **案 A (含めない) の場合**: 共通関数は、実際のファイル システムに長いパスを作って確かめます。`GetFullPathNameW` の失敗 (メモリ不足など) を注入するテストは作りません。BL-021 の「上位 64 ビットだけが異なる識別子」の比較は、既存の `GetFileInformationByHandleEx` の mock で確かめられます。
- **案 B (含める) の場合**: testfw に `GetFullPathNameW` などの mock を加え、失敗の経路を確かめるテストを作ります。testfw の変更はすべてのテストのビルドに影響するため、推進計画の並行の規則 (testfw を変更する間はテストを実行するほかの案件と並行させない) に従う必要があります。
- **mock_cplat.h との関係**: cplat の公開関数を加える案 ([Q-001](#q-001-ファイル識別子の構造体の大きさの変更) の B と C、[Q-010](#q-010-昇格プロセスの報告先のパスの保持) の B、[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い) の A) を選ぶと、この Q の回答によらず `mock_cplat.h` の変更が要ります。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 含めず、実際のファイル システムでの確認にとどめる。
- ✅ B: 含め、testfw に `GetFullPathNameW` などの mock を加える。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: ランタイムの API を利用する場合は、testfw の拡張を必ず行う運用である。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。推進計画の P04 の「変更するリポジトリ」に `framework/testfw` を加える必要があります。推進計画の規則 (`261211-remaining-backlog-plan-design.md:158`) により、testfw を変更している間は、テストを実行するほかの案件 (並行してよい相手の P05 を含む) と並行させません。推進計画の更新は、まとめ役が行います。  
明確化: 補足の運用を、Q-004 の切り替えにも適用します (`GetFileInformationByHandle()` の mock)。現在の testfw にあるのは `CreateFileW`、`GetFileInformationByHandleEx`、`GetTempPathW`、`_wfsopen`、`_wfopen_s`、`ShellExecuteExW` などで、`GetFullPathNameW`、`GetFileInformationByHandle`、`MoveFileExW`、`DeleteFileW`、`_wremove`、`_wsopen_s`、`_waccess`、`_wstat64`、`_wmkdir`、`_wrmdir`、`GetFileAttributesExW` の mock はありません。Q-006 の B で変更する関数が増えたため、mock を加える API の範囲を [Q-031](#q-031-testfw-に-mock-を加える-api-の範囲) で確かめます。

**Recommendation**

推奨: A  
優先した基準: 推進計画の範囲の維持、影響するリポジトリの最小化の順  
理由: 推進計画の変更するリポジトリの範囲で収まり、testfw の変更による並行の制約が生じません。BL-021 の確認に要る mock は既存のもので足ります。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)、[Q-010](#q-010-昇格プロセスの報告先のパスの保持)、[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い)

### Q-018 実際の昇格を含む往復の確認

**Status**

解決済み

**Question**

BL-019 の確認のうち、実際に管理者へ昇格して結果を返す往復の確認を、この案件の受入条件に含めますか。

**Context**

- **経緯と背景**: 実際の昇格には管理者の資格情報が要ります。この案件で使う Windows のセッション (c-mod-sub-win) は一般ユーザーです。対策元の BL-019 は、往復の確認を「管理者資格情報を使える別環境が要る (BL-010 と同じ条件)」としています。BL-010 は、推進計画で管理者権限が要る実機確認の案件 P15 に割り当てられ、検証機で行います (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:187`)。
- **案 A (含めない) の場合**: 一般ユーザーで呼べる経路 (報告先の抽出と書き込み、779、780、781 バイトの境界、非 ASCII、再設定、確保の失敗) だけを P04 で確かめます。往復の確認は P04 の残課題として記録し、P15 と同じ検証機で行います。推進計画は ReFS の実ボリュームでの確認を同じ扱いにしています (同 140 行目)。
- **案 B (含める) の場合**: P04 の中で検証機に往復の確認を依頼します。検証機が用意されるまで、P04 は完了できません。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 含めず、P04 の残課題として記録し、P15 と同じ検証機で確かめる。
- ✅ B: 含め、P04 の中で検証機に依頼する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。Context に記載したとおり、検証機が用意されるまで P04 は完了できません。Q-013 の C と Q-019 の B も検証機を要するため、依頼を 1 回にまとめます。P04 には P06 が依存し、P06 には P07 以降が依存するため、検証機を待つ間の後続の案件の扱いを [Q-033](#q-033-検証機を待つ間の依存する案件の扱い) で確かめます。

**Recommendation**

推奨: A  
優先した基準: 推進計画の扱いとの一貫性、案件を環境待ちで止めないことの順  
理由: 推進計画は、機材や権限が要る確認を受入条件から外し、残課題として記録する扱いを ReFS で定めています。同じ扱いにすると、P04 は一般ユーザーの環境だけで完了できます。

**Related**

[Q-010](#q-010-昇格プロセスの報告先のパスの保持)

### Q-019 UNC のパスの確認

**Status**

解決済み

**Question**

共有フォルダー (UNC) の長いパス (`\\?\UNC\`) の実機での確認を、この案件の受入条件に含めますか。

**Context**

- **経緯と背景**: 共通関数は、UNC のパス `\\server\share\...` が長い場合に `\\?\UNC\server\share\...` へ直します (一時ファイルの作成と同じ規則、`app/cplat/prod/libsrc/cplat/crt/temp_file_windows.c:275-285`)。実機で確かめるには、一般ユーザーで使える共有フォルダーが要ります。管理用の共有 (`C$`) は管理者権限が要ると推測しています (未確認)。対策元の BL-022 は「UNC は、利用できる共有環境を確保してから追加します」としています。
- **案 A (含めない) の場合**: UNC の接頭辞への変換は、文字列の変換として単体テストで確かめます。実機での確認は、共有を用意できた時点で行う残課題として記録します。
- **案 B (含める) の場合**: c-mod-sub-win で一般ユーザーが使える共有を用意し、P04 の中で確かめます。共有の作成に管理者権限が要る場合は、P04 が環境待ちになります。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 含めず、変換は単体テストで確かめ、実機の確認は残課題として記録する。
- ✅ B: 含め、共有を用意して P04 の中で確かめる。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 07:57:37 JST (ファイルの最終保存日時)

**Assessment**

回答は B です。Q-018 の B と同じ方向で、矛盾はありません。  
明確化: 一般ユーザーの c-mod-sub-win では、共有を新しく作れない見込みです (共有の作成は管理者権限が要ると推測。未確認)。共有を誰がどこに用意するかを [Q-032](#q-032-unc-の共有を用意する方法) で確かめます。変換の単体テストは、B でも加えます。

**Recommendation**

推奨: A  
優先した基準: 記録との一致、案件を環境待ちで止めないことの順  
理由: 対策元の記録が、共有の確保を UNC の確認の前提としています。変換の規則は単体テストで確かめられます。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-018](#q-018-実際の昇格を含む往復の確認)

### Q-020 FileIdInfo から従来の照会へ切り替える条件

**Status**

解決済み

**Question**

`GetFileInformationByHandleEx(FileIdInfo)` が失敗した場合に、どの失敗で `GetFileInformationByHandle()` へ切り替えますか。

**Context**

- **経緯と背景**: [Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い) の回答は「切り替える。`cplat_path_is_same_file()` も同じく切り替える」です。`cplat_file_get_id()`、`cplat_file_get_path_id()`、`cplat_path_is_same_file()` の 3 つが、ハンドルから識別子を得る 1 つの内部の処理を共有します。切り替えて得る 64 ビットの識別子は、ReFS では一意とは限りません (Microsoft Learn の `BY_HANDLE_FILE_INFORMATION`)。
- **切り替えが要る場面**: `FileIdInfo` を扱えないファイル システム (FAT 系や一部の共有) です。どのエラーが返るかは、Windows の実機では確かめていません。
- **世間の実装**: MSVC の標準ライブラリ (`std::filesystem::equivalent` の内部の `_Get_file_id_by_handle`) は、エラーが `ERROR_NOT_SUPPORTED` または `ERROR_INVALID_PARAMETER` の場合だけ切り替え、ほかのエラーはそのまま返します。
- **案 A (2 つのエラーの場合だけ切り替える) の場合**: 「この機能を扱えない」という失敗だけを切り替えます。権限の拒否や一時的な失敗は、失敗として返します。ReFS で一時的に失敗しても 64 ビットの値へ落ちないため、別のファイルを同じと判定するおそれがありません。同じファイルに対して `get_id` と `get_path_id` の方法が食い違うこともありません。

```c
if (!GetFileInformationByHandleEx(h, FileIdInfo, &info, sizeof(info)))
{
    const DWORD error_code = GetLastError();

    if (error_code != ERROR_NOT_SUPPORTED && error_code != ERROR_INVALID_PARAMETER)
    {
        return /* error_code の失敗を返す */;
    }

    /* GetFileInformationByHandle() で 64 ビットの値を取り、残りを 0 で埋める */
}
```

- **案 B (どの失敗でも切り替える) の場合**: 条件の分岐がなく、想定していないエラーを返すファイル システムでも値を返せます。一時的な失敗でも切り替わるため、ReFS で 64 ビットの値を使う場合や、同じファイルの値が呼び出しごとに食い違う場合が起こり得ます。食い違うと、トレースのファイル出力は「作り直された」と判定して開き直します。
- **分からないこと**: 2 つのエラーのほかに、「扱えない」ことを別のエラーで返すファイル システムがあるかは分かりません。あった場合、案 A ではそのファイル システムで失敗を返します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `ERROR_NOT_SUPPORTED` と `ERROR_INVALID_PARAMETER` の場合だけ切り替える。
- ➖ B: どの失敗でも切り替える。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。`FileIdInfo` の照会が `ERROR_NOT_SUPPORTED` または `ERROR_INVALID_PARAMETER` で失敗した場合だけ `GetFileInformationByHandle()` へ切り替え、ほかのエラーはそのまま返します。一時的な失敗で同じファイルの値が食い違う場合は起きません。

**Recommendation**

推奨: A  
優先した基準: 判定の正しさ、世間の実装との一致、対応できるファイル システムの広さの順  
理由: ReFS の一意性 (BL-021 の目的) を、一時的な失敗があっても保てます。MSVC の標準ライブラリと同じ条件です。対応できないファイル システムが見つかった場合は、エラーの値を根拠にして条件へ加えられます。

**Related**

[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-021](#q-021-切り替えて得た識別子であることの通知)、[Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認)

### Q-021 切り替えて得た識別子であることの通知

**Status**

解決済み

**Question**

従来の照会へ切り替えて得た識別子であることを、呼び出し側が知れるようにしますか。

**Context**

- **経緯と背景**: [Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い) の切り替えで得る識別子は、`FileIdInfo` の識別子より弱い値です。Microsoft Learn は、FAT の識別子が一部のデフラグ製品や、長い名前へのリネームで変わり得るとしています。[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い) の補足の「より高機能」が、この違いを呼び出し側へ知らせることまで含むかは、回答からは決まりません。
- **影響する利用箇所**: トレースのファイル出力は、識別子を保持して後で比べます (`app/cplat/prod/libsrc/cplat/trace/backends/file/trace_file.c:874-886`)。FAT 系のボリュームでは、作り直していないファイルを「作り直された」と判定して開き直す場合があります。`cplat_path_is_same_file()` はその場で 2 つを比べるため、影響しません。
- **案 A (知らせない) の場合**: 構造体は [Q-001](#q-001-ファイル識別子の構造体の大きさの変更) と [Q-002](#q-002-ファイル識別子の表現) で決めた形のままです。値は 0 で埋めた 16 バイトにそろえ、値だけで比べます。MSVC の標準ライブラリと同じです。識別子の強さの違いは、ヘッダーと機能仕様に「プラットフォーム差」として記載します。

```c
typedef struct cplat_file_id
{
    uint64_t volume;
    uint8_t index[16]; /* 切り替えた場合は先頭の 8 バイトに 64 ビットの値、残りは 0 */
} cplat_file_id;
```

- **案 B (種別のメンバーを加える) の場合**: 構造体に、識別子の種別を表すメンバーを加えます。呼び出し側は、弱い識別子の場合に別の扱い (例: 時間をまたいだ比較をしない) を選べます。比較の関数は、種別が異なる 2 つを「異なる」と判定します。Linux では常に同じ種別になります。構造体が大きくなり (パディングを含めて 32 バイト)、利用側が種別を見る処理を書く必要が出ます。

```c
typedef struct cplat_file_id
{
    uint64_t volume;
    uint8_t index[16];
    int kind; /* 例: OS の完全な識別子か、切り替えて得た識別子か */
} cplat_file_id;
```

- **前提**: どちらの案でも、[Q-005](#q-005-再コンパイルせずに使う利用者の想定) の回答 (リポジトリ内の同時の再ビルド) により、構造体の変更はできます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 知らせない (値だけで比べ、違いは文書に記載する)。
- ➖ B: 構造体に種別のメンバーを加える。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。切り替えて得た識別子であることは知らせず、値だけで比べます。FAT 系で識別子が時間とともに変わり得ることは、機能仕様の「プラットフォーム差」に記載します。構造体のメンバーは増えません。

**Recommendation**

推奨: A  
優先した基準: API の単純さ、Linux と Windows の形の一致、世間の実装との一致の順  
理由: 種別を使う利用箇所が今はありません。Linux には対応する区別がなく、B では Windows だけの事情が公開の型に現れます。誤る方向は「作り直された」と判定する側で、別のファイルを同じと判定する側ではありません。

**Related**

[Q-001](#q-001-ファイル識別子の構造体の大きさの変更)、[Q-002](#q-002-ファイル識別子の表現)、[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-020](#q-020-fileidinfo-から従来の照会へ切り替える条件)

### Q-022 FAT 系と ReFS の実ボリュームでの確認

**Status**

解決済み

**Question**

ファイル識別子の照会を、FAT 系と ReFS の実ボリュームで確かめることを、この案件の受入条件に含めますか。

**Context**

- **経緯と背景**: [Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い) の切り替えは、`FileIdInfo` を扱えないファイル システムで働きます。どのエラーで失敗するか ([Q-020](#q-020-fileidinfo-から従来の照会へ切り替える条件) の条件) は、実ボリュームでしか確かめられません。mock では、エラーの値を仮定して注入することになります。
- **推進計画の扱い**: 推進計画は、ReFS の実ボリュームでの確認を P04 の受入条件に含めず、機材待ちの残課題にしています (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:140`)。その後、[Q-018](#q-018-実際の昇格を含む往復の確認) と [Q-019](#q-019-unc-のパスの確認) の回答で、P04 の中で検証機 (管理者) を使うことになりました。
- **分からないこと**: c-mod-sub-win に FAT 系のボリューム (USB メモリなど) があるか、検証機の Windows の版で ReFS のボリュームを作れるかは、資料にありません。仮想ディスクを作って FAT 系や ReFS で初期化する操作は、管理者権限が要ると推測しています (未確認)。
- **案 A (FAT 系と ReFS の両方を検証機で確かめる) の場合**: 検証機で仮想ディスクを作り、FAT 系で切り替えの経路とエラーの値を、ReFS で 128 ビットの識別子を確かめます。推進計画の ReFS の扱い (残課題) を、P04 の受入条件へ変えます。検証機で ReFS を作れない場合は、その時点で報告します。
- **案 B (FAT 系だけを確かめる) の場合**: 切り替えの経路とエラーの値を実ボリュームで確かめます。ReFS は推進計画のとおり残課題にします。
- **案 C (どちらも mock だけにする) の場合**: 切り替えの経路は mock で確かめ、実ボリュームでの確認は残課題として記録します。エラーの値の仮定が外れていた場合、FAT 系のボリュームで失敗を返すことに、後で気付きます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) FAT 系と ReFS の両方を、検証機で確かめる。
- ➖ B: FAT 系だけを確かめ、ReFS は残課題にする。
- ➖ C: どちらも mock だけで確かめ、実ボリュームは残課題にする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: Hyper-V の VM でよければ、検証可能だと思う。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。補足は「Hyper-V の VM でよければ、検証可能だと思う」です。FAT 系と ReFS の実ボリュームでの確認を、Hyper-V の VM を検証機として行います。VM の仮想ディスクで両方のファイル システムを用意できるため、A の内容と矛盾しません。検証機の依頼は [Q-018](#q-018-実際の昇格を含む往復の確認)、[Q-030](#q-030-longpathsenabled-の両方の値での確認)、[Q-032](#q-032-unc-の共有を用意する方法) と 1 回にまとめます。

**Recommendation**

推奨: A  
優先した基準: 仮定に頼らない確認、検証機への依頼の回数を増やさないことの順  
理由: 切り替えの条件はエラーの値に依存し、実ボリュームでないと確かめられません。検証機は Q-018 と Q-019 で使うため、同じ依頼にまとめられます。ReFS も同じ機会に確かめれば、機材待ちの残課題が 1 つ減ります。推進計画の扱いを変える判断になるため、質問にしました。

**Related**

[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-018](#q-018-実際の昇格を含む往復の確認)、[Q-019](#q-019-unc-のパスの確認)、[Q-020](#q-020-fileidinfo-から従来の照会へ切り替える条件)、[Q-033](#q-033-検証機を待つ間の依存する案件の扱い)

### Q-023 crt 以外にある固定長のパスの扱い

**Status**

解決済み

**Question**

crt の公開 API のほかにある、`MAX_PATH` に縛られる固定長のパスの領域を、この案件でどこまで直しますか。

**Context**

- **経緯と背景**: [Q-006](#q-006-長いパスに対応させる-api-の範囲) の回答は「crt 全体。やりきって」です。調査で、crt の公開 API のほかにも、パスを `PLATFORM_PATH_MAX` (260 要素) または `PLATFORM_PATH_UTF8_MAX` (780 バイト) の固定長の領域で受ける箇所が見つかりました。crt の API が長いパスを扱えても、これらの箇所は長いパスを受け取れません。
- **cplat の製品コード (約 45 か所)**:
    - win32: `app/cplat/prod/libsrc/cplat/win32/file_api.c:209`
    - runtime: `runtime/elevated_process.c:388`、`:690`、`:1447` (自分の実行ファイルのパス)、`runtime/process.c:2092`、`:2320`
    - trace: `trace/tracer.c:561`、`:2136`、`:2185`、`:2240`、`:2277-2278`、`:2312`、`trace/backends/file/trace_file.c:350`、`:652`、`:914-915`、`:1081`、`trace/backends/eventlog/trace_eventlog.c:165`、`:548`
    - console: `console/console.c:861`
    - crt の表示用の領域: `crt/stdio_format.c:23`、`:59`、`crt/sys_stat_format.c:24`、`:58`、`crt/unistd_format.c:21`、`crt/fcntl_format.c:21`
    - コマンド: `prod/src/cmd/compress-cli/compress-cli.c:74-75`、`eventlog-register/eventlog-register.c:311-314`、`bench-io/bench_report.c:345-346`
- **ほかの app (約 12 か所)**: `app/override-sample` (`libbase_lifecycle.c:61`、`override-sample.c:86`、`:95` など)、`app/process-orchestration-sample` (`orchestrator-parent/main.c:51`、`:55`、`:386-387`)、`app/string-catalog-sample` (`string-catalog-filter-sample.c:181`、`:2374`)。porter の 2 か所は [Q-011](#q-011-porter-test-の一時ファイルのパスの扱い) と [Q-012](#q-012-長い一時ディレクトリでの-porter-の結合テスト) で対応します。
- **案 A (crt の公開 API だけ) の場合**: [Q-006](#q-006-長いパスに対応させる-api-の範囲) の選択肢の文面どおりです。例えば、トレースのファイル出力は、780 バイト以上の出力先を今と同じく拒否します (`trace_file.c:350`)。残りは新しい残課題として記録します。
- **案 B (cplat の製品コード全体) の場合**: 上の cplat の約 45 か所も直します。例えば、長いディレクトリに置いた実行ファイルから、トレースの既定の出力先 (`tracer.c:2277-2312`) を組み立てられるようになります。ほかの app は残課題として記録します。変更するディレクトリが trace、runtime、console、コマンドへ広がり、関係するテストが増えます。
- **案 C (cplat と、ほかの app) の場合**: 案 B に加えて、ほかの app の約 12 か所も直します。変更するリポジトリにルート (`app/override-sample` など) が加わります。
- **関係する規則**: cplat は「新しい機構の導入時に、既存の箇所の移行を先送りしない」方針です。領域の大きさの決め方を改める場合 ([Q-024](#q-024-長いパスを受け取る領域の大きさの契約)) は、規範の変更に当たり、既存のコードも同じ変更で移行する方針があります。
- **確認が要る点**: runtime の子プロセスの作業ディレクトリなど、接頭辞を付けても長さの制限を外せない操作があるかは、Windows の実機で確かめていません。外せない操作が見つかった場合は、その操作を制約として文書に記載する扱いになります。

**Answer**

選択方式: 単一選択

- ➖ A: crt の公開 API だけにし、残りは新しい残課題にする。
- ➖ B: cplat の製品コード全体 (win32、runtime、trace、console、コマンドを含む) にし、ほかの app は残課題にする。
- ✅ C: (推奨) cplat の製品コード全体と、ほかの app の固定長の領域にする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 変更量ではなく、最終理想形にすることを第一目標に置くこと。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

C を選択されました。補足は「変更量ではなく、最終理想形にすることを第一目標に置くこと」です。cplat の製品コード全体 (win32、runtime、trace、console、crt の表示用、コマンド) と、ほかの app (`app/porter`、`app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample`) の固定長のパスの領域を対象にします。変更するリポジトリに、これらの app が加わります。

**Recommendation**

推奨: C  
優先した基準: 既存の箇所の移行を先送りしない方針、利用者から見た一貫性、範囲の制御の順  
理由: 「やりきって」という補足と、移行を先送りしない方針に最も沿います。crt だけを直すと、同じ長いパスを crt は扱えてトレースは拒否する、という不揃いが残ります。ほかの app は約 12 か所で、cplat の変更に比べて小さい量です。変更の量が増えるため、範囲を小さく保つ場合は B を選んでください。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-010](#q-010-昇格プロセスの報告先のパスの保持)、[Q-024](#q-024-長いパスを受け取る領域の大きさの契約)

### Q-024 長いパスを受け取る領域の大きさの契約

**Status**

解決済み

**Question**

利用側が長いパスを受け取る領域の大きさを、どの方式で決められるようにしますか。

**Context**

- **経緯と背景**: cplat のパスを返す API (`cplat_path_get_full()`、`cplat_fopen_temp()`、一時ディレクトリの取得など) は、呼び出し側が用意した領域へ書き込みます。公開ヘッダーは、領域の大きさに `PLATFORM_PATH_UTF8_MAX` を使うよう案内しています (`app/cplat/prod/include/cplat/crt/path.h:64-67`)。Windows では 780 バイトです (`path.h:81-83`)。[Q-006](#q-006-長いパスに対応させる-api-の範囲) の B で API が長いパスを扱えても、この案内のままでは利用側が受け取れません。[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い) の Recommendation が「別に確かめる」とした、上限の値の公開マクロと同じ論点です。
- **現状**: cplat の内部には、長いパス用の上限 (32768 要素) がすでに 2 か所に別々に定義されています (`win32/file_api.c:30-33`、`runtime/process.c:76-78`)。公開のマクロはありません。
- **案 A (既存のマクロは変えず、拡張パスの上限の公開マクロを加える) の場合**: `PLATFORM_PATH_MAX` は「従来の短いパスの上限」のまま残します。拡張パスの上限を表すマクロを新しく公開します (名前は例です)。長いパスを扱う利用側は、新しいマクロの大きさをヒープに確保します。領域が足りない場合、API は今と同じく `CPLAT_ERR_BUFFER_TOO_SMALL` を返します。Linux では、新しいマクロは `PATH_MAX` と同じ値にします。

```c
/* 名前と値は例 */
#define PLATFORM_PATH_EXTENDED_MAX      32768           /* Windows。Linux は PATH_MAX */
#define PLATFORM_PATH_EXTENDED_UTF8_MAX (32768U * 3U)   /* Windows。Linux は PATH_MAX */

char *path = cplat_malloc(PLATFORM_PATH_EXTENDED_UTF8_MAX);
FILE *fp = cplat_fopen_temp("ptr", "wb", path, PLATFORM_PATH_EXTENDED_UTF8_MAX, &detail);
```

- **案 B (`PLATFORM_PATH_MAX` の値を Windows で拡張パスの上限へ変える) の場合**: 既存の利用側は、書き換えなしで長いパスを受け取れます。一方、スタック上の配列が大きくなります。`wchar_t` の配列 1 つが 65,536 バイト、`char` の配列 1 つが 98,304 バイトです。cplat の製品コードにはこのマクロを含む行が約 80 あり、1 つの関数に配列を 2 つ置く箇所もあります (`trace/tracer.c:2277-2278`)。Windows のスレッドのスタックの既定の大きさ (1 MB) に対して、余裕が小さくなります。
- **案 C (マクロは変えず、必要な大きさを照会できるようにする) の場合**: パスを返す API に、領域なしで呼ぶと必要な大きさを返す規則を加えます。利用側は 2 回呼びます。無駄な確保がありません。パスを返すすべての API の契約と mock を改める必要があります。`cplat_fopen_temp()` のように、呼ぶたびに結果が変わる API には使えません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 既存のマクロは変えず、拡張パスの上限を表す公開マクロを加える。
- ➖ B: `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` の値を、Windows で拡張パスの上限へ変える。
- ➖ C: マクロは変えず、必要な大きさを照会できる規則を API に加える。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: B は、ファイル パスを利用している箇所は多く、Windows の拡張パスの上限とすると、サイズが大きくなりすぎる懸念がある。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。補足は「B は、ファイル パスを利用している箇所は多く、Windows の拡張パスの上限とすると、サイズが大きくなりすぎる懸念がある」です。既存の `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` は変えず、拡張パスの上限を表す公開マクロを加えます。長いパスを受け取る利用側 (porter-test など) は新しいマクロを使います。補足の理由は A の選択と一致します。

**Recommendation**

推奨: A  
優先した基準: 正しさ (スタックの安全)、既存の API の形の維持、Linux と Windows の形の一致の順  
理由: A は既存の API の形 (領域と大きさを渡し、足りなければ `CPLAT_ERR_BUFFER_TOO_SMALL`) を変えずに、長いパスを受け取る方法を示せます。B は書き換えが要りませんが、スタックの使用量が大きく増えます。C は API の契約の変更が広く、一時ファイルの API には使えません。内部に 2 つある上限の定義は、A の公開マクロへまとめられます。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-011](#q-011-porter-test-の一時ファイルのパスの扱い)、[Q-023](#q-023-crt-以外にある固定長のパスの扱い)、[Q-025](#q-025-cplat-が返す長いパスの形)

### Q-025 cplat が返す長いパスの形

**Status**

解決済み

**Question**

cplat のパスを返す API は、Windows の長いパスをどの形で返しますか。

**Context**

- **経緯と背景**: [Q-006](#q-006-長いパスに対応させる-api-の範囲) の B の Context で、「`cplat_path_get_full()` と `cplat_path_equal()` は、返すパスの形 (`//?/` を返すか) を新たに設計する必要がある」としていました。現在、長いパスを返すのは `cplat_fopen_temp()` だけで、`//?/C:/...` の形で返します (`app/cplat/prod/libsrc/cplat/crt/stdio_temp.c:216`、`stdio.h:529-530`)。この形は、Win32 の API へそのまま渡すと長いパスとして扱われません (`stdio.h:530`)。cplat だけが解釈できる表記です。
- **Q-008 との関係**: [Q-008](#q-008-拡張パスの形の入力の受け付け) の回答は「抽象化層として理想の選択が A であれば A」でした。入力の受け付けは理想に合います。返す側の理想は、この Q で決まります。どの案でも、入力の受け付けは維持します。
- **世間の実装**: .NET、Rust、Go は、接頭辞を OS の呼び出しの直前に内部で付け、利用者へ返す絶対パスには付けません。Rust のソースは、通常のパスのほうが利用者に理解されやすく、多くのソフトウェアで扱えると説明しています。
- **案 A (接頭辞のない通常の形で返す) の場合**: 長さによらず同じ形で返します。接頭辞は cplat の内部だけで使います。`cplat_fopen_temp()` の返す形も、同じ変更で改めます。返したパスは、cplat の API へそのまま渡せます。cplat 以外のプログラムへ渡した場合に扱えるかは、相手が長いパスに対応しているかで決まります。

```text
短いパス: C:/work/a.txt
長いパス: C:/work/<長いディレクトリ>/a.txt
共有    : //server/share/<長いディレクトリ>/a.txt
```

- **案 B (`//?/` の形で返す) の場合**: 現在の `cplat_fopen_temp()` の形へ、ほかの API をそろえます。長いパスかどうかが、返ったパスの見た目で分かります。返した長いパスは cplat の API でだけ使え、ほかのプログラムや Win32 の API では、そのままでは使えません。長さによって形が変わります。

```text
短いパス: C:/work/a.txt
長いパス: //?/C:/work/<長いディレクトリ>/a.txt
共有    : //?/UNC/server/share/<長いディレクトリ>/a.txt
```

- **案 C (Windows の本来の形 `\\?\` で返す) の場合**: 長いパスだけ、区切りを `\` にした形で返します。Win32 のワイド文字の API へ、変換するだけで渡せます。cplat の「返すパスの区切りを `/` へそろえる」規則 (`path.h:199-200`) の例外になり、長さによって区切りが変わります。

```text
短いパス: C:/work/a.txt
長いパス: \\?\C:\work\<長いディレクトリ>\a.txt
```

- **影響**: 案 A では、`stdio.h:526-535` と `api-cheatsheet.md:140` の記載、`stdioTempLongPathTest.cc` の期待値を改めます。昇格プロセスの報告先のパスは、cplat の内部で `\\?\` を保ったまま受け渡しています (`runtime/elevated_process.c:744-748`)。これは内部の受け渡しのため、どの案でも変えません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 接頭辞のない通常の形で返す (接頭辞は cplat の内部だけで使う)。
- ➖ B: `//?/C:/...` の形で返す (現在の `cplat_fopen_temp()` の形にそろえる)。
- ➖ C: `\\?\C:\...` の形で返す。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。cplat が返すパスは接頭辞のない通常の形にし、接頭辞は cplat の内部で OS を呼び出す直前だけに付けます。`cplat_fopen_temp()` も通常の形を返すように改めます。入力の拡張パスの形は、[Q-008](#q-008-拡張パスの形の入力の受け付け) のとおり引き続き受け付けます。

**Recommendation**

推奨: A  
優先した基準: プラットフォームの抽象化、世間の実装との一致、API の単純さの順  
理由: 利用者が Windows の接頭辞を意識せずに済み、長さによって形が変わりません。.NET、Rust、Go と同じ扱いです。B の形は cplat だけの表記です。C は区切りの規則に例外を作ります。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-008](#q-008-拡張パスの形の入力の受け付け)、[Q-024](#q-024-長いパスを受け取る領域の大きさの契約)、[Q-026](#q-026-拡張パスの接頭辞を付ける条件)

### Q-026 拡張パスの接頭辞を付ける条件

**Status**

解決済み

**Question**

共通関数は、どの条件で `\\?\` を付けますか ([Q-007](#q-007-短いパスの扱い) の再質問)。

**Context**

- **経緯と背景**: [Q-007](#q-007-短いパスの扱い) の回答は、「既存の実装との一貫性 (API としての単純さ、最終実装の世間一般への適合、プラットフォームの抽象化) を優先した場合でも A かを再考する」でした。再考の結果を次に示します。
- **世間の実装** (公開のソースで確認):
    - .NET: 長い場合だけ付けます。しきい値は、ファイルが 260、ディレクトリが 248 です。
    - Rust: 長い場合だけ付けます。しきい値は一律に 248 です。
    - Go: 長い場合だけ付けます。しきい値は一律に 248 です。プロセスが長いパスを使える場合は付けません。
    - Node.js: 長さによらず、絶対パスには常に付けます。
- **元の案 A の不足**: Windows は、ディレクトリを作る場合のパスを、`MAX_PATH` から 12 を引いた長さ (248 文字未満) に制限します (Microsoft Learn の「Maximum Path Length Limitation」)。[Q-006](#q-006-長いパスに対応させる-api-の範囲) の B で `cplat_mkdir()` と `cplat_makedirs()` が対象になったため、しきい値が 260 だけでは、248 文字から 259 文字のディレクトリを作れません。
- **元の案 B の例の訂正**: 元の Q-007 は、常に付けると「`a.txt.` の末尾のドットが残る」としていました。共通関数は先に `GetFullPathNameW()` で絶対パスにするため、この例は当てはまらない見込みです (Windows の実機では未確認)。案の違いは、動作の違いより、接頭辞付きのパスを OS へ渡す頻度の違いです。
- **優先順位ごとの評価**: 「既存の実装との一貫性」は、長い場合だけ付ける案に合います (一時ファイルの作成 `temp_file_windows.c:266-288` と同じ方向)。「世間一般への適合」は、長い場合だけ付ける案が多数です。「プラットフォームの抽象化」は、どの案も長さの制限を利用者から隠せます。「API の単純さ」は、公開 API の形がどの案でも同じで、内部の経路の数だけが違います。
- **案 A (長い場合だけ付け、しきい値を一律に 248 にする) の場合**: 絶対パスにした長さが 248 文字以上なら付けます。操作の種類で分けません。248 文字から 259 文字のファイルにも付きますが、動作は長いパスと同じです。一時ファイルの作成の規則 (現在は 260) も、共通関数の規則へそろえます。

```text
完全なパスが 247 文字以下 -> 入力のまま渡す
完全なパスが 248 文字以上 -> \\?\C:\... (共有は \\?\UNC\server\share\...)
```

- **案 B (長い場合だけ付け、ファイルは 260、ディレクトリの作成は 248 にする) の場合**: .NET と同じです。必要な場合だけ付ける点で最も厳密です。共通関数が操作の種類 (ディレクトリの作成かどうか) を受け取る必要があり、境界が 2 つになります。
- **案 C (常に付ける) の場合**: すべてのパスを絶対パスにして付けます。内部の経路が 1 つになり、既存のテストがすべて接頭辞付きの経路を通ります。接頭辞付きのパスを正しく扱えないドライバーや共有があった場合、影響が短いパスにも及びます (具体例は確認していません)。一時ファイルの作成の規則も変えます。
- **採らない方式**: Go のように「プロセスが長いパスを使える場合は付けない」方式は、[Q-015](#q-015-マニフェストの手順の範囲) の B の後では、レジストリの値で経路が変わるため、案に入れていません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 長い場合だけ付け、しきい値を一律に 248 文字にする。
- ➖ B: 長い場合だけ付け、しきい値をファイルは 260 文字、ディレクトリの作成は 248 文字にする。
- ➖ C: 長さによらず、常に絶対パスにして付ける。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。接頭辞は長い場合だけ付け、しきい値はファイルとディレクトリで一律に 248 文字にします。[Q-007](#q-007-短いパスの扱い) の再考の依頼は、この回答で解決します。一時ファイルの作成の規則 (現在は 260) も同じしきい値にそろえます。

**Recommendation**

推奨: A  
優先した基準: 既存の実装との一貫性、世間一般への適合、規則の単純さ、プラットフォームの抽象化の順  
理由: ユーザーが示した優先順位で再考しても、「長い場合だけ付ける」が妥当でした。cplat の一時ファイルの作成と、.NET、Rust、Go が同じ方向です。そのうえで、しきい値は一律の 248 を推奨します。ディレクトリの作成の上限を満たし、境界が 1 つで済みます。Rust と Go が同じ値です。元の Q-007 の推奨 (しきい値 260) は、Q-006 の B の後では不足するため改めます。

**Related**

[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-007](#q-007-短いパスの扱い)、[Q-008](#q-008-拡張パスの形の入力の受け付け)、[Q-015](#q-015-マニフェストの手順の範囲)、[Q-025](#q-025-cplat-が返す長いパスの形)

### Q-027 ローダーの原因を特定する手段

**Status**

解決済み

**Question**

BL-024 のローダーの原因を、どの手段で特定しますか。

**Context**

- **経緯と背景**: [Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い) の回答は「ローダーの原因の特定まで行う。原因がわからないまま放置しない」です。Q-013 の Context に記載したとおり、Process Monitor の利用には管理者権限が要り、この案件で使う Windows のセッション (c-mod-sub-win) は一般ユーザーです。
- **前提の確認**: Q-013 の C は、案 A の内容 (現環境での観測と、回避策の `app/cplat/docs/prerequisites.md` への記載) を含むものとして扱います。対策元の BL-024 の「本来あるべき姿」が、文書への記載を求めているためです。異なる場合は、補足で指摘してください。
- **過去の観測**: 対策元の記録は、「マニフェストの `longPathAware` の有無で変わりません」としています (10.0.26100、`LongPathsEnabled=1`)。
- **分からないこと**: c-mod-sub-win にデバッガー (Windows SDK の Debugging Tools) があるか、一般ユーザーでローダーの記録を有効にできるかは、確かめていません。検証機を使える時期は、資料にありません。
- **案 A (一般ユーザーでできる手段から始め、特定できなければ検証機を使う) の場合**: c-mod-sub-win で、次の 2 つを行います。(1) 比較の実験を広げます ([Q-014](#q-014-cplat-に依存しない-dll-との比較) の 3 つの対象に、DLL の置き場所、起動の方法、マニフェストの組み合わせを加えます)。(2) デバッガーの下で起動し、ローダーの記録から、失敗するパスと状態コードを読みます。これで [Q-028](#q-028-ローダーの原因の特定の到達点) の到達点に届かない場合に、検証機で Process Monitor を使います。検証機を待たずに始められます。
- **案 B (最初から検証機で Process Monitor を使う) の場合**: 検証機 (管理者) で、ファイルの操作の記録を取ります。手段が 1 つで済みます。検証機が用意されるまで、BL-024 の調査は始まりません。
- **どちらの案でも**: 特定した原因が cplat の側で回避できるものだった場合の対策は、原因によって内容が変わるため、特定の後に改めて質問します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 一般ユーザーでできる手段 (比較の実験の拡張と、デバッガーによるローダーの記録) から始め、特定できなければ検証機で Process Monitor を使う。
- ➖ B: 最初から検証機で Process Monitor を使う。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。比較の実験の拡張と、デバッガーによるローダーの記録など、一般ユーザーでできる手段から始め、特定できなければ検証機で Process Monitor を使います。検証機は Hyper-V の VM です ([Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認) の補足)。

**Recommendation**

推奨: A  
優先した基準: 早く始められること、検証機への依存を小さくすることの順  
理由: 検証機を待たずに絞り込みを始められます。比較の実験は、Q-014 の観測と同じ作業の延長です。一般ユーザーの手段で特定できれば、検証機への依頼が 1 つ減ります。デバッガーを使えない場合は、その時点で報告し、検証機へ切り替えます。

**Related**

[Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い)、[Q-014](#q-014-cplat-に依存しない-dll-との比較)、[Q-028](#q-028-ローダーの原因の特定の到達点)、[Q-033](#q-033-検証機を待つ間の依存する案件の扱い)

### Q-028 ローダーの原因の特定の到達点

**Status**

解決済み

**Question**

BL-024 のローダーの原因は、どこまで分かれば「特定した」としますか。

**Context**

- **経緯と背景**: [Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い) の補足は「原因がわからないまま放置しない」です。Windows のローダーの内部の実装は公開されていないため、到達点を決めておかないと、調査の終わりが決まりません。
- **現状で分かっていること**: `CreateProcessW` は成功し、子プロセスが `0xC0000106` (`STATUS_NAME_TOO_LONG`) で終了します。`lpApplicationName` に `\\?\` 付きのパスを渡すと起動できます。DLL に依存しない実行ファイルは、同じ場所から起動できます (2026-11-26、10.0.26100)。
- **案 A (失敗する操作を記録で示せるまで) の場合**: 「ローダーが、どの DLL を、どのパスで開こうとして、どの状態コードで失敗するか」を、記録 (ローダーの記録または Process Monitor の記録) で示します。あわせて、cplat に固有か DLL への依存の一般の制約か ([Q-014](#q-014-cplat-に依存しない-dll-との比較))、cplat の側で回避できるかを判断します。結果は `prerequisites.md` に、観測した Windows の版とともに記載します。

```text
到達点の例: 「依存する DLL の検索で、<実行ファイルのディレクトリ>\libcplat.dll (2xx 文字) を
接頭辞なしで開こうとして STATUS_NAME_TOO_LONG になる。自作の DLL でも同じ」
```

- **案 B (Windows の内部の処理の説明まで) の場合**: 案 A に加えて、接頭辞の有無で結果が変わる理由を、ローダーの内部の処理 (どの関数が、どの条件で長さを制限するか) まで説明します。デバッガーでの追跡が要り、公開の資料がない場合は、説明が推測を含んだままになる場合があります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 失敗する操作 (対象、パス、状態コード) を記録で示し、cplat に固有か、回避できるかを判断できるまで。
- ➖ B: A に加えて、Windows の内部の処理の説明まで。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。失敗する操作 (対象、パス、状態コード) を記録で示し、cplat に固有か、回避できるかを判断できるところまでを到達点にします。回避できる場合の対策は、特定の後に改めて質問します。

**Recommendation**

推奨: A  
優先した基準: 対策を判断できること、終わりを決められることの順  
理由: 対策元の「本来あるべき姿」は、原因が特定されていれば cplat の側で回避できるかも判断されている状態です。A の到達点で、この判断ができます。B は、公開の資料がない部分で終わりを決められません。

**Related**

[Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い)、[Q-014](#q-014-cplat-に依存しない-dll-との比較)、[Q-027](#q-027-ローダーの原因を特定する手段)

### Q-029 longPathAware を既定にする方法

**Status**

解決済み

**Question**

`longPathAware` を、どの方法で既定にしますか。

**Context**

- **経緯と背景**: [Q-015](#q-015-マニフェストの手順の範囲) の回答は「`longPathAware` を既定で導入する」です。調査で、導入を見送るべき問題は見つかりませんでした。一方、既定にする方法が複数あり、対象になる実行ファイルの範囲が変わります。
- **現状**: makefw は、`WIN32_MANIFEST` が定義されている場合だけマニフェストを埋め込みます (`framework/makefw/makefiles/_flags.mk:155-178`)。値が `utf8` の場合は `utf8_manifest.manifest` (中身は `activeCodePage` だけ) を使います。`WIN32_MANIFEST = utf8` の指定は `app/makepart.mk:32` (ルートのリポジトリ) の 1 か所で、`app/` 配下の実行ファイル (テストを含む) に効きます。`framework/` 配下のテストの実行ファイルには、指定がありません。
- **案 A (既存の `utf8` のマニフェストに加える) の場合**: `utf8_manifest.manifest` に `longPathAware` の要素を加えます。`WIN32_MANIFEST = utf8` を指定している実行ファイル (`app/` 配下のすべて) に効きます。変更は makefw の 1 ファイルと文書だけです。指定の値 `utf8` が、UTF-8 と長いパスの 2 つを表すようになるため、文書にその旨を記載します。`framework/` 配下の実行ファイルには効きません。

```xml
<windowsSettings>
  <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
  <longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>
</windowsSettings>
```

- **案 B (指定がなくても makefw が埋め込む) の場合**: `WIN32_MANIFEST` を指定しない実行ファイルにも、makefw が `longPathAware` だけのマニフェストを埋め込みます。makefw でビルドするすべての実行ファイル (`framework/` 配下を含む) に効きます。`utf8` や独自のマニフェストを指定した場合は、2 つのマニフェストをリンカーに結合させる必要があります。独自のマニフェストがすでに `longPathAware` を含む場合の結合の動作は、確かめていません。
- **案 C (新しい指定の値を設ける) の場合**: 例えば `WIN32_MANIFEST = utf8-longpath` のような値を加え、`app/makepart.mk` をその値へ変えます。`utf8` の意味は変わりません。変更するリポジトリにルート (`app/makepart.mk`) が加わります。
- **どの案でも行うこと**: `framework/makefw/docs/windows-utf8-console.md` を改め、`mt -outputresource` を単独で使わないことと、`mt.exe` を長いパスのファイルに使わないことを記載します。組み込んだ後のマニフェストを取り出し、両方の要素が残ることを確かめます (BL-025 の「本来あるべき姿」)。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 既存の `utf8` のマニフェストに `longPathAware` を加える。
- ➖ B: `WIN32_MANIFEST` の指定がなくても、makefw が `longPathAware` のマニフェストを埋め込む。
- ➖ C: 新しい指定の値を設け、`app/makepart.mk` をその値へ変える。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: マニフェスト名 `utf8` は、今後も想定した適切な名称に変更すべきでは。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。既存の `utf8` のマニフェストに `longPathAware` を加えます。補足は「マニフェスト名 `utf8` は、今後も想定した適切な名称に変更すべきでは」です。名前を変える方針として受け止め、新しい名前を [Q-034](#q-034-マニフェストの既定の指定の名前)、従来の `utf8` の扱いを [Q-035](#q-035-従来の指定の値-utf8-の扱い) で確かめます。A の選択 (既存のマニフェストに加える方式) は確定です。

**Recommendation**

推奨: A  
優先した基準: 確実に両方の要素が残ること、変更の小ささ、対象の広さの順  
理由: 1 つのマニフェストに両方の要素を書くため、結合の動作に頼らず、`activeCodePage` が消えるおそれがありません。Q-015 の補足の「全実行ファイル」は、`app/` 配下のすべての実行ファイルとして満たせます。`framework/` 配下のテストの実行ファイルも対象にする場合は、B を選んでください。

**Related**

[Q-015](#q-015-マニフェストの手順の範囲)、[Q-030](#q-030-longpathsenabled-の両方の値での確認)、[Q-034](#q-034-マニフェストの既定の指定の名前)、[Q-035](#q-035-従来の指定の値-utf8-の扱い)

### Q-030 LongPathsEnabled の両方の値での確認

**Status**

解決済み

**Question**

レジストリの `LongPathsEnabled` が 0 の場合と 1 の場合の両方で動作を確かめることを、この案件の受入条件に含めますか。

**Context**

- **経緯と背景**: [Q-015](#q-015-マニフェストの手順の範囲) の B で `longPathAware` を既定にすると、レジストリの `LongPathsEnabled` の値によって、Windows の一部の関数の動作が変わります (Microsoft Learn の「Maximum Path Length Limitation」)。cplat の crt の API は、共通関数が接頭辞を付けるため、どちらの値でも同じ動作になる設計です。この「値によらず同じ」ことは、両方の値で動かさないと確かめられません。
- **制約**: この値は HKLM にあり、変更には管理者権限が要ります。一般ユーザーの c-mod-sub-win では、その機械の値での動作だけを確かめられます。過去の観測 (2026-11-26) の機械は 1 でした。CI のランナー (`windows-2025-vs2026`) の値は確かめていません。
- **案 A (両方の値で確かめる) の場合**: 検証機 (管理者) で値を 0 と 1 に切り替え、長いパスの単体テストと、[Q-014](#q-014-cplat-に依存しない-dll-との比較) の起動の観測を、それぞれの値で行います。[Q-018](#q-018-実際の昇格を含む往復の確認) と [Q-019](#q-019-unc-のパスの確認) の検証機への依頼にまとめます。値の切り替えの後に再起動が要る場合があります (Microsoft Learn)。
- **案 B (その環境の値だけで確かめる) の場合**: c-mod-sub-win と CI の値を読み取って記録し、その値での動作だけを確かめます。もう一方の値での確認は、残課題として記録します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 両方の値で確かめる (検証機への依頼にまとめる)。
- ➖ B: その環境の値だけで確かめ、もう一方は残課題にする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。レジストリの `LongPathsEnabled` の 0 と 1 の両方で確かめ、検証機 (Hyper-V の VM) への依頼にまとめます。

**Recommendation**

推奨: A  
優先した基準: 既定の動作の変更を確かめきること、検証機への依頼の回数を増やさないことの順  
理由: `longPathAware` の既定の導入は、すべての実行ファイルの動作に関わります。利用者の機械の値は 0 と 1 のどちらもあり得ます。検証機は Q-018 と Q-019 で使うため、同じ依頼にまとめられます。Q-015 の補足の「問題があったら報告する」ためにも、両方の値での結果が要ります。

**Related**

[Q-014](#q-014-cplat-に依存しない-dll-との比較)、[Q-015](#q-015-マニフェストの手順の範囲)、[Q-018](#q-018-実際の昇格を含む往復の確認)、[Q-029](#q-029-longpathaware-を既定にする方法)、[Q-033](#q-033-検証機を待つ間の依存する案件の扱い)

### Q-031 testfw に mock を加える API の範囲

**Status**

解決済み

**Question**

testfw に mock を加える Windows と CRT の API を、どの範囲にしますか。

**Context**

- **経緯と背景**: [Q-017](#q-017-testfw-の-windows-api-の-mock-の追加) の回答は「含める」で、補足は「ランタイムの API を利用する場合は、testfw の拡張を必ず行う運用である」です。[Q-006](#q-006-長いパスに対応させる-api-の範囲) の B で、変更する関数が crt 全体へ広がりました。
- **現状** (`framework/testfw/include/` を検索): mock があるのは、`CreateFileW`、`GetFileInformationByHandleEx`、`GetTempPathW`、`CloseHandle`、`GetLastError`、`_wfsopen`、`_wfopen_s` などです。mock がないのは、`GetFullPathNameW`、`GetFileInformationByHandle`、`MoveFileExW`、`DeleteFileW`、`_wremove`、`_wsopen_s`、`_waccess`、`_wstat64`、`_wmkdir`、`_wrmdir`、`GetFileAttributesExW` です。このうち `GetFullPathNameW` は、共通関数で新しく呼ぶ箇所が増える API です (現在の呼び出しは `crt/path.c` の 1 か所)。ほかは、すでに呼んでいて mock がない API です。
- **案 A (共通関数と切り替えに要る API だけ) の場合**: 共通関数が呼ぶ `GetFullPathNameW` と、[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い) の切り替えの確認に要る `GetFileInformationByHandle` の mock を加えます。実装の途中で CRT の関数を Win32 の API へ置き換えた場合は、その API も加えます。すでに呼んでいるほかの API の失敗の経路は、今と同じく確かめません。
- **案 B (変更する関数が呼ぶ API のうち、mock がないものすべて) の場合**: 上の「mock がない」API をすべて加え、変更する各関数の失敗の経路 (例: `_wremove` が失敗した場合のエラーの伝達) を確かめるテストを作ります。testfw の変更と、cplat のテストの件数が増えます。testfw を変更している間は、テストを実行するほかの案件と並行できません (推進計画の規則)。

**Answer**

選択方式: 単一選択

- ➖ A: 共通関数が呼ぶ `GetFullPathNameW` と、切り替えの確認に要る `GetFileInformationByHandle` だけにする。
- ✅ B: (推奨) この案件で変更する関数が呼ぶ API のうち、mock がないものすべてにする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

B を選択されました。この案件で変更する関数が呼ぶ Windows API のうち、testfw に mock がないものすべてに mock を加えます。[Q-023](#q-023-crt-以外にある固定長のパスの扱い) の C で対象が cplat の製品コード全体とほかの app に広がったため、対象の API は最終仕様で一覧にします。

**Recommendation**

推奨: B  
優先した基準: Q-017 の補足の運用 (必ず拡張する)、失敗の経路の確認、変更の量の順  
理由: 補足の「必ず行う」に沿うのは B です。長いパスへの対応で、各関数のパスの変換と失敗の扱いを書き換えるため、失敗の経路を確かめる必要があります。変更の量を抑える場合は A を選んでください。

**Related**

[Q-004](#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-006](#q-006-長いパスに対応させる-api-の範囲)、[Q-017](#q-017-testfw-の-windows-api-の-mock-の追加)

### Q-032 UNC の共有を用意する方法

**Status**

解決済み

**Question**

UNC の長いパスの確認に使う共有フォルダーを、どの方法で用意しますか。

**Context**

- **経緯と背景**: [Q-019](#q-019-unc-のパスの確認) の回答は「含め、共有を用意して P04 の中で確かめる」です。この案件で使う Windows のセッション (c-mod-sub-win) は一般ユーザーです。共有の作成は、管理者権限が要ると推測しています (未確認)。管理用の共有 (`C$`) も、管理者権限が要ると推測しています (未確認)。
- **分からないこと**: c-mod-sub-win から一般ユーザーで読み書きできる既存の共有 (別の機械やファイル サーバー) があるかは、資料にありません。
- **案 A (検証機で共有を作る) の場合**: 検証機 (管理者) で、その機械のフォルダーを共有にし、同じ機械から `\\<機械名>\<共有名>\...` で長いパスの作成、照会、削除を確かめます。[Q-018](#q-018-実際の昇格を含む往復の確認) の往復の確認と同じ依頼にまとめます。検証機が用意されるまで、UNC の確認は始まりません。
- **案 B (ユーザーが既存の共有を指定する) の場合**: c-mod-sub-win から一般ユーザーで読み書きできる共有を、ユーザーが指定します。検証機を待たずに確かめられます。共有の場所は、文書やコードに残しません。共有の側のファイル システムによって、結果が変わる場合があります。
- **どちらの案でも**: `\\server\share\...` から `\\?\UNC\server\share\...` への変換は、単体テストでも確かめます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 検証機で共有を作り、Q-018 の確認と同じ依頼にまとめる。
- ➖ B: c-mod-sub-win から使える既存の共有を、ユーザーが指定する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。検証機 (Hyper-V の VM) で共有を作り、[Q-018](#q-018-実際の昇格を含む往復の確認) の確認と同じ依頼にまとめます。

**Recommendation**

推奨: A  
優先した基準: 再現できる環境、検証機への依頼の回数を増やさないことの順  
理由: 自分の機械の共有を使うため、共有の側の条件 (ファイル システム、権限) を手順として記録でき、後で再現できます。既存の共有の有無は資料から分からないため、ある場合は B を選んでください。

**Related**

[Q-018](#q-018-実際の昇格を含む往復の確認)、[Q-019](#q-019-unc-のパスの確認)、[Q-033](#q-033-検証機を待つ間の依存する案件の扱い)

### Q-033 検証機を待つ間の依存する案件の扱い

**Status**

解決済み

**Question**

P04 が検証機での確認を待っている間、P04 に依存する案件 (P06 以降) を始めてよいことにしますか。

**Context**

- **経緯と背景**: [Q-018](#q-018-実際の昇格を含む往復の確認) の B と [Q-019](#q-019-unc-のパスの確認) の B により、検証機 (管理者) での確認が P04 の受入条件になりました。[Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い) の C、[Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認)、[Q-030](#q-030-longpathsenabled-の両方の値での確認) も、回答によっては検証機を使います。検証機が用意されるまで、P04 は完了できません。
- **推進計画の依存**: P06 は P04 に、P07 は P06 に、P08 は P07 に依存します (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md:178-180`)。P16 も P04 の完了に依存します (`:188`)。P04 が完了しないと、後続の案件の列が始まりません。検証機は、P15 の前提として「検証機の用意」と記載されているだけで (`:187`)、用意の時期は資料にありません。
- **案 A (一般ユーザーの環境での確認と CI が済めば、依存する案件を始めてよい) の場合**: P04 のコードの変更、WSL と c-mod-sub-win での確認、CI が済んだ時点で、P06 以降を始めます。P04 は、検証機での確認が済むまで完了にしません。検証機での確認で不具合が見つかった場合は、P04 として修正します。その修正が cplat に及ぶと、同じ cplat を変更している後続の案件と、順序の調整が要ります。
- **案 B (P04 が完了するまで、依存する案件を始めない) の場合**: 推進計画の依存を、そのまま守ります。検証機が用意されるまで、P06 以降は止まります。P04 に依存しない案件 (P05 など) は進められます。
- この判断は、推進計画 (261211-remaining-backlog-plan) の順序に関わります。P04 の回答から生じたため、ここで確かめます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 一般ユーザーの環境での確認と CI が済んだ時点で、依存する案件を始めてよい。P04 は検証機での確認が済むまで完了にしない。
- ➖ B: P04 が完了するまで、依存する案件を始めない。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:34:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。一般ユーザーの環境での確認と CI が済んだ時点で、P06 など依存する案件を始めてよいことにします。P04 は、検証機での確認が済むまで完了にしません。

**Recommendation**

推奨: A  
優先した基準: 後続の案件を環境待ちで止めないこと、確認を省かないことの順  
理由: 検証機での確認は、実際の昇格、UNC、ファイル システム、レジストリの値といった、環境に依存する動作の確認です。後続の案件が前提にするコードの変更は、一般ユーザーの環境と CI で確かめられます。P04 を完了にしないため、確認が省かれることはありません。検証機の用意の時期が資料にないため、B では後続の案件の開始の時期が決まりません。

**Related**

[Q-013](#q-013-dll-に依存する実行ファイルの配置の制約の扱い)、[Q-018](#q-018-実際の昇格を含む往復の確認)、[Q-019](#q-019-unc-のパスの確認)、[Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認)、[Q-027](#q-027-ローダーの原因を特定する手段)、[Q-030](#q-030-longpathsenabled-の両方の値での確認)、[Q-032](#q-032-unc-の共有を用意する方法)

### Q-034 マニフェストの既定の指定の名前

**Status**

解決済み

**Question**

`longPathAware` を加えた makefw の既定のマニフェストを、どの名前で指定するようにしますか。

**Context**

- **経緯と背景**: [Q-029](#q-029-longpathaware-を既定にする方法) で、既存の `utf8` のマニフェストに `longPathAware` を加えることに決まりました。補足で「マニフェスト名 `utf8` は、今後も想定した適切な名称に変更すべきでは」と指摘を受けました。加えた後のマニフェストは、UTF-8 (`activeCodePage`) と長いパス (`longPathAware`) の 2 つを設定します。今後、ほかの設定 (DPI の扱いなど) を加える可能性もあります。
- **現状**: 指定は `makepart.mk` の `WIN32_MANIFEST = utf8` で、makefw は値が `utf8` のとき `framework/makefw/makefiles/utf8_manifest.manifest` を使います (`framework/makefw/makefiles/_flags.mk:157-158`)。`utf8` 以外の値は、利用者が用意したマニフェストのパスとして扱います。`utf8` の指定はリポジトリ内で `app/makepart.mk:32` の 1 か所で、文書は `framework/makefw/docs/windows-utf8-console.md` です。
- **案 A (`default`) の場合**: 「makefw が推奨する既定のマニフェスト」を表す名前にします。設定を加えても名前は変わりません。

```make
WIN32_MANIFEST = default   # makefiles/default.manifest を使う
```

- **案 B (`standard`) の場合**: 意味は案 A と同じで、語だけが違います。

```make
WIN32_MANIFEST = standard  # makefiles/standard.manifest を使う
```

- **案 C (`utf8-longpath`) の場合**: 中身の設定を名前に並べます。何が入っているかは名前から分かりますが、設定を加えるたびに名前を変える必要があります。

```make
WIN32_MANIFEST = utf8-longpath  # makefiles/utf8-longpath.manifest を使う
```

- **どの案でも**: マニフェストのファイル名も同じ名前にそろえ、`_flags.mk`、`app/makepart.mk`、`windows-utf8-console.md` を改めます。従来の `utf8` を受け付け続けるかは [Q-035](#q-035-従来の指定の値-utf8-の扱い) で確かめます。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) `default` にする。
- ✅ B: `standard` にする。
- ➖ C: `utf8-longpath` にする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:52:16 JST (ファイルの最終保存日時)

**Assessment**

B を選択されました。makefw の既定のマニフェストの指定は `WIN32_MANIFEST = standard` とし、ファイル名も `standard.manifest` にそろえます。`_flags.mk`、`app/makepart.mk`、`framework/makefw/docs/windows-utf8-console.md` を改めます。

**Recommendation**

推奨: A  
優先した基準: 今後の設定の追加に耐える名前 (補足の「今後も想定した適切な名称」)  
理由: A と B は、設定を加えても名前を変えずに済みます。A の `default` は「指定しない場合との違い」を誤解させるおそれがありますが、makefw の利用者が選ぶ既定の構成であることを最も短く表します。C は中身が名前から分かる一方、設定を加えるたびに改名が要り、補足の趣旨に合いません。

**Related**

[Q-015](#q-015-マニフェストの手順の範囲)、[Q-029](#q-029-longpathaware-を既定にする方法)、[Q-035](#q-035-従来の指定の値-utf8-の扱い)

### Q-035 従来の指定の値 utf8 の扱い

**Status**

解決済み

**Question**

名前を変えた後、従来の `WIN32_MANIFEST = utf8` の指定を受け付け続けますか。

**Context**

- **経緯と背景**: [Q-034](#q-034-マニフェストの既定の指定の名前) で既定のマニフェストの名前を変えます。従来の `utf8` の指定をどう扱うかで、makefw を使うほかのリポジトリへの影響が変わります。
- **事実**: このリポジトリ内の `utf8` の指定は `app/makepart.mk:32` の 1 か所で、名前の変更と同じ変更で書き換えられます。`framework/makefw` はサブモジュールで、このリポジトリの外で makefw を使う利用者がいるかは、資料にありません。
- **案 A (受け付けない) の場合**: `utf8` を指定すると、makefw の規則では利用者のマニフェストのパスとして扱われ、`utf8` という名前のファイルがないためリンクで失敗します。古い指定が残っていれば、ビルドで気付けます。
- **案 B (同じマニフェストの別名として受け付ける) の場合**: `utf8` を指定しても新しい名前と同じマニフェストを使います。外の利用者は何も変えずに `longPathAware` が加わります。名前が 2 つ残ります。
- **案 C (受け付けるが、ビルドで警告を出す) の場合**: 案 B に加えて、`utf8` の指定に移行を促す警告を出します。将来の削除の時期は別に決める必要があります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 受け付けない (リポジトリ内の指定を同じ変更で書き換える)。
- ➖ B: 同じマニフェストの別名として受け付ける。
- ➖ C: 受け付けるが、ビルドで警告を出す。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 08:52:16 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。従来の `WIN32_MANIFEST = utf8` は受け付けず、リポジトリ内の指定 (`app/makepart.mk`) を同じ変更で `standard` へ書き換えます。

**Recommendation**

推奨: A  
優先した基準: 理想の最終形 (名前を 1 つにする) と、製造中の段階で互換性を優先しないこと  
理由: このリポジトリ内の指定は 1 か所で、同じ変更で書き換えられます。B と C は名前が 2 つ残り、C は削除の時期という別の判断を生みます。外の利用者の有無が資料にないため、いる場合は B か C を選ぶ理由になります。

**Related**

[Q-029](#q-029-longpathaware-を既定にする方法)、[Q-034](#q-034-マニフェストの既定の指定の名前)

### Q-036 拡張パスの上限のマクロの名前

**Status**

解決済み

**Question**

長いパスを受け取る領域の大きさに使う、新しい公開マクロの名前をどれにしますか。

**Context**

- **経緯と背景**: [Q-024](#q-024-長いパスを受け取る領域の大きさの契約) で、既存の `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` は変えず、拡張パスの上限を表す公開マクロを加えることに決まりました。最終仕様の作成で、名前が決まっていないことが分かりました。
- **事実**: 既存の公開マクロは `PLATFORM_PATH_MAX` (Windows は `MAX_PATH`、Linux は `PATH_MAX`) と `PLATFORM_PATH_UTF8_MAX` です (`app/cplat/prod/include/cplat/crt/path.h:76-85`)。cplat の内部には、32767 文字と終端 NUL に合わせた `CPLAT_WIN32_LONG_PATH_WCHAR_CAP` (32768) があります (`prod/libsrc/cplat/win32/file_api.c:30-33`)。値は、Windows では 32768 (UTF-16 の要素数、終端 NUL を含む)、Linux では `PATH_MAX` とします。
- **案 A (`PLATFORM_LONG_PATH_MAX`)**: 既存の `PLATFORM_PATH_MAX` と並べて「長いパス」と読めます。

```c
char path[PLATFORM_LONG_PATH_UTF8_MAX];   /* Q-037 で UTF-8 用も設ける場合 */
wchar_t wpath[PLATFORM_LONG_PATH_MAX];
```

- **案 B (`PLATFORM_EXTENDED_PATH_MAX`)**: Windows の「拡張パス」(`\\?\` 付きのパス) の用語に合わせます。Linux には拡張パスの概念がないため、名前が Windows に寄ります。
- **案 C (`PLATFORM_PATH_MAX_LONG`)**: 既存の名前の末尾に付けます。補完で既存のマクロと並びます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `PLATFORM_LONG_PATH_MAX` にする。
- ➖ B: `PLATFORM_EXTENDED_PATH_MAX` にする。
- ➖ C: `PLATFORM_PATH_MAX_LONG` にする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 09:06:47 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。新しい公開マクロの名前は `PLATFORM_LONG_PATH_MAX` とし、Windows では 32768 (UTF-16 の要素数、終端 NUL を含む)、Linux では `PATH_MAX` にします。

**Recommendation**

推奨: A  
優先した基準: プラットフォームの抽象化 (両 OS で意味が通る名前)、既存の名前との並び  
理由: A は Linux でも「長いパスを受け取れる大きさ」として読めます。B は Windows の用語で、Linux の値の説明が不自然になります。C は英語の語順として不自然です。

**Related**

[Q-024](#q-024-長いパスを受け取る領域の大きさの契約)、[Q-037](#q-037-utf-8-のバイト数のマクロの追加)

### Q-037 UTF-8 のバイト数のマクロの追加

**Status**

解決済み

**Question**

[Q-036](#q-036-拡張パスの上限のマクロの名前) のマクロ (UTF-16 の要素数) に加えて、長いパスを UTF-8 で受け取る領域の大きさのマクロも設けますか。

**Context**

- **経緯と背景**: cplat の公開 API はパスを UTF-8 の `char` で受け渡しします。既存の契約は「UTF-8 のパスを受け取るバッファーの大きさには `PLATFORM_PATH_UTF8_MAX` を使用してください」です (`path.h:64-67`)。長いパスでも同じ形にするかを決める必要があります。
- **案 A (設ける)**: `PLATFORM_LONG_PATH_UTF8_MAX` (案 A の名前の場合) を加えます。Windows の値は、既存の規則 (文字数の 3 倍) に合わせて 32768 × 3 = 98304 バイトです。Linux は `PATH_MAX` です。利用側は既存と同じ使い分けができます。
- **案 B (設けない)**: UTF-16 の要素数のマクロだけにし、UTF-8 の大きさは利用側が計算します。利用側で 3 倍の計算を誤るおそれがあります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) UTF-8 のバイト数のマクロも設ける。
- ➖ B: UTF-16 の要素数のマクロだけにする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 09:06:47 JST (ファイルの最終保存日時)

**Assessment**

A を選択されました。UTF-8 で受け取る領域の大きさのマクロ `PLATFORM_LONG_PATH_UTF8_MAX` も設けます。Windows では 32768 × 3 = 98304 バイト、Linux では `PATH_MAX` です。大きいため、利用側は必要な箇所で動的に確保することを文書に記載します。

**Recommendation**

推奨: A  
優先した基準: 既存の API の契約との一貫性  
理由: 公開 API は UTF-8 で受け渡すため、利用側が実際に使うのは UTF-8 の大きさです。既存の `PLATFORM_PATH_MAX` と `PLATFORM_PATH_UTF8_MAX` の組と同じ形にできます。98304 バイトは大きいため、利用側は必要な箇所だけで動的に確保することを文書に記載します。

**Related**

[Q-024](#q-024-長いパスを受け取る領域の大きさの契約)、[Q-036](#q-036-拡張パスの上限のマクロの名前)

### Q-038 検証機の VM の用意

**Status**

解決済み

**Question**

検証機 (Hyper-V の VM) を、誰が用意しますか。

**Context**

- **経緯と背景**: [Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認) の補足 (「Hyper-V の VM でよければ、検証可能だと思う」) で、検証機を Hyper-V の VM にしました。FAT 系と ReFS のボリューム、`LongPathsEnabled` の 0 と 1、UNC の共有、実際の昇格、必要な場合の Process Monitor を、1 回の依頼で確かめます。P04 は、この確認が済むまで完了にしません ([Q-033](#q-033-検証機を待つ間の依存する案件の扱い))。
- **必要な条件**: VM の中で管理者権限を使えること。ReFS のボリュームを作れる Windows のエディションであること (Windows 11 では Pro for Workstations や Enterprise など。ReFS の作成はエディションで制限されます)。c-mod-sub-win はホスト側で一般ユーザーとして動いており、Hyper-V の VM の作成と管理には、ホストの管理者権限か Hyper-V Administrators のグループが要ります。
- **案 A (ユーザーが用意し、用意できたら知らせる)**: VM の作成、OS の導入、リポジトリの取得まではユーザーが行います。確認の手順はまとめ役が文書で渡します。
- **案 B (ユーザーが VM を作り、その中の作業は c-mod-sub-win などのエージェントが行う)**: VM の中にエージェントを用意できる場合です。確認の作業をエージェントに任せられます。
- **案 C (確認を実施する時点で改めて決める)**: 実装と一般ユーザーでの確認を先に進め、検証機の段階 (最後) に入る時点で決めます。

**Answer**

選択方式: 単一選択

- ➖ A: ユーザーが用意し、確認の作業もユーザーが手順書に沿って行う。
- ✅ B: ユーザーが VM を用意し、その中の作業はエージェントが行う。
- ➖ C: (推奨) 検証機の段階に入る時点で改めて決める。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: test-bed マシンが利用できる。c-mod-sub-win に確認を依頼してください。

回答者: Tetsuo Honda  
回答日時: 2026-12-13 09:06:47 JST (ファイルの最終保存日時)

**Assessment**

B を選択されました。補足は「test-bed マシンが利用できる。c-mod-sub-win に確認を依頼してください」です。検証機は、利用できる test-bed マシンとし、その中の確認の作業はエージェントが行います。test-bed マシンの条件 (管理者権限、Windows のエディションと ReFS の作成可否、FAT 系のボリューム、UNC の共有、`LongPathsEnabled` の変更) は、c-mod-sub-win に確認を依頼します。Hyper-V の VM に限らず、条件を満たす test-bed マシンを検証機とする理解です。

**Recommendation**

推奨: C  
優先した基準: 実装の着手を妨げないこと  
理由: 検証機の確認は段階の最後で、それまでに実機で確かめる事項 (段階 0) の結果により、VM で確かめる項目が増減します。用意の方法を今決めなくても、後続の案件は一般ユーザーの環境と CI の確認で始められます ([Q-033](#q-033-検証機を待つ間の依存する案件の扱い))。

**Related**

[Q-022](#q-022-fat-系と-refs-の実ボリュームでの確認)、[Q-030](#q-030-longpathsenabled-の両方の値での確認)、[Q-032](#q-032-unc-の共有を用意する方法)、[Q-033](#q-033-検証機を待つ間の依存する案件の扱い)

### Q-039 昇格プロセスの報告先の領域を解放する時点

**Status**

取り下げ

**Question**

昇格プロセスの報告先のパスを入れる領域 (段階 5 で動的な確保に改めた領域) を、いつ解放しますか。

**Context**

- **経緯と背景**: 最終仕様は「解放は、cplat の内部の終了処理で行います。解放のための公開 API は加えません。」としています。段階 5 の実装で、cplat には、ライブラリ全体の後始末をまとめて行う内部の終了処理がないことが分かりました (2026-12-13 15:22:05 JST に確認)。終了に関わる既存の仕組みは、`runtime/shutdown.c` が登録する `atexit` の処理 (正常な終了で、利用者が登録した終了の処理を呼ぶもの) だけです。そのため、最終仕様の文面だけでは、解放をどこに置くかが一意に決まりません。
- **領域の性質**: 報告先のパスは、昇格して起動されたプロセスが、起動時の引数から 1 回だけ設定し、終了の直前に結果を書き込むときに読みます。再設定した場合は前の領域を解放して置き換えるので、残る領域はプロセスで最大 1 つです。
- **解放しない場合の影響**: プロセスの終了時に OS が回収するため、実害はありません。ただし、メモリ リークの検出ツール (Valgrind、MSVC の CRT のデバッグ ヒープなど) が、解放されていない領域として報告します。
- **シグナルなどでの終了の場合**: 終了の要求 (シグナルやコンソールの閉じる操作) で呼ばれる処理は、専用のスレッドで動きます。この経路で解放すると、結果を書き込んでいる途中のスレッドと競合するおそれがあります。正常な終了 (`atexit`) の時点では、結果の書き込みは済んでいます。

Table: 案ごとの違い

| 案 | 解放する時点 | 実装の場所 | リークの検出ツール |
| --- | --- | --- | --- |
| A | 正常な終了 (`atexit`) のとき | `shutdown.c` の `atexit` の処理から、内部の関数を呼ぶ | 正常な終了では報告されない |
| B | 正常な終了 (`atexit`) のとき | `elevated_process.c` が、最初に確保した時点で自分の `atexit` の処理を登録する | 正常な終了では報告されない |
| C | 解放しない (OS が回収する) | なし。最終仕様の記載を「プロセスの終了時に OS が回収する」に改める | 報告される |

- **案 A**: 終了の処理を `shutdown.c` の 1 か所にまとめられます。`shutdown.c` が昇格プロセスの内部の関数を知ることになります。
- **案 B**: `elevated_process.c` の中で完結します。`atexit` の登録が cplat の中で 2 か所になります。共有ライブラリを途中でアンロードする使い方では、`atexit` の処理がアンロード後に呼ばれないよう注意が要ります。
- **案 C**: 実装は今のままです。リークの検出ツールで、報告を除外する設定が要る場合があります。

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 正常な終了のとき、shutdown.c の atexit の処理から解放する。
- ➖ B: 正常な終了のとき、elevated_process.c が登録する atexit の処理で解放する。
- ➖ C: 解放せず、OS の回収に任せる (最終仕様の記載を改める)。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**History**

- 2026-12-13 16:28:12 JST: ユーザーの指示 (「q-039 だが、cplat にはライブラリのアンロード時に任意の後始末を行う基盤処理があったのではないか。atexit 側を拡張して抽象化、汎化する案と、らいぶらのアンロード側を抽象化、汎化する案を Fable に検討させより良い案を提示してください。」) で検討し直しました。選択肢に汎用の仕組みの案がないため、回答を受けずに取り下げ、[Q-040](#q-040-内部の後始末を行う仕組み) と [Q-041](#q-041-winsock-の後始末の扱い) に分けて質問し直しました (「40,41 を追加して」の指示による)。

**Recommendation**

推奨: A  
優先した基準: 最終仕様の意図 (cplat の内部の終了処理で解放する) を満たすこと、終了処理の登録を 1 か所にまとめること  
理由: 正常な終了の時点では結果の書き込みが済んでいるため、安全に解放できます。`atexit` の登録を増やさずに、既存の終了処理の流れに加えられます。シグナルなどの経路では解放しません。

**Related**

[Q-040](#q-040-内部の後始末を行う仕組み)、[Q-041](#q-041-winsock-の後始末の扱い)

### Q-040 内部の後始末を行う仕組み

**Status**

解決済み

**Question**

cplat の内部の資源 (昇格プロセスの報告先の領域など) を、プロセスの終了やライブラリのアンロードのときに解放する仕組みを、どの形にしますか。

**Context**

- **経緯と背景**: [Q-039](#q-039-昇格プロセスの報告先の領域を解放する時点) は、昇格プロセスの報告先の領域を解放する時点を問いました。ユーザーから「cplat にはライブラリのアンロード時に任意の後始末を行う基盤があったのではないか」との指摘を受け、atexit の側を汎用化する案と、アンロードの側を汎用化する案を比べました (2026-12-13 16:28:12 JST に指示を受領)。
- **調べた事実**:
    - アンロード時の基盤 `prod/include/cplat/base/shared_lib_lifecycle.h` (Windows の `DllMain`、Linux の destructor) は存在します。ただし同ヘッダーの 11 行目に「`cplat` 本体はこの仕組みを使用しません」とあり、利用者のライブラリ向けの補助です。cplat 本体は、コミット `6acc71cb` (終了処理の見直し) で、この基盤から `runtime/shutdown.c` へ移しています。
    - 現在、内部の後始末は公開 API の `cplat_shutdown_register()` に登録しています (`console.c`、`tracer.c`、`argparser.c`)。この登録は、正常な終了 (atexit) と、シグナルやコンソールを閉じる操作の経路 (専用のスレッド) の両方で呼ばれます。
    - 共有ライブラリの中で登録した atexit の処理は、Linux (glibc) でも Windows (MSVC の CRT) でも、ライブラリのアンロード時に実行されます。Windows では `DLL_PROCESS_DETACH` の中で動きます。
- **2 つの案の比較**:

Table: 汎用化する側の比較

| 観点 | atexit の側を汎用化 | アンロードの側を汎用化 |
| --- | --- | --- |
| 途中のアンロード | 拾える | 拾える |
| 利用者の終了処理との順序 | 両 OS で「利用者 → 内部」に固定できる | Windows では「内部 → 利用者」に逆転する |
| シグナルなどでの終了 | 実行しない (書き込み中のスレッドと競合しない) | 実行されない |
| テスト | 既存の atexit の mock で確かめられる | 実際のロードとアンロードが要る |
| これまでの判断との関係 | `DllMain` をやめた判断と合う | `DllMain` を復活させる |

- **案 A の内容**: `shutdown.c` に、正常な終了とアンロードのときだけ動く「内部の後始末の段」を設けます。内部の関数 (例: `cplat_internal_cleanup_register()`) で登録し、利用者の終了処理の後に、登録の逆順で実行します。シグナルの経路で利用者の終了処理を実行済みでも、この段は実行します。登録簿は固定長にし、登録簿自体が解放漏れにならないようにします。後始末の処理は、何度呼んでも安全にします。シグナルの経路では実行しません。同じ変更で、昇格プロセスの報告先の領域と、正常な終了のときだけ動いている既定の引数パーサーの破棄 (`argparser.c` の `argparser_default_dispose_on_shutdown`) をこの段へ移します。コンソールとトレースは、シグナルの経路でも必要なため、今の登録のまま残します。
- **共通の制約**: Windows でプロセスが終了するときは、どちらの案もローダー ロックの中で動き、ほかのスレッドは終了済みです。後始末では、排他ロックの取得、スレッドの待ち合わせ、DLL のロードを伴う処理を避けます (see: https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-best-practices)。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) shutdown.c に、正常な終了とアンロードのときだけ動く内部の後始末の段を新設し、昇格プロセスの報告先の領域と既定の引数パーサーの破棄を移す。
- ➖ B: shared_lib_lifecycle.h の仕組みを cplat 本体で使い、アンロードの側に内部の後始末の登録簿を設ける。
- ➖ C: 汎用の仕組みは設けず、昇格プロセスの報告先の領域は解放しない (OS の回収に任せ、最終仕様の記載を改める)。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 関連機能も最終形に移行すること

回答者: Tetsuo Honda (対話での回答を転記)  
回答日時: 2026-12-13 17:09:02 JST

**Assessment**

A を選択されました (対話での回答「Q40 は A: 関連機能も最終形に移行すること」)。shutdown.c に、正常な終了とアンロードのときだけ動く内部の後始末の段を新設し、昇格プロセスの報告先の領域と既定の引数パーサーの破棄を移します。補足の「関連機能も最終形に移行すること」は、プロセスの終了まで保持して OS の回収に任せている cplat の内部の資源 (調査で挙がった、once で作る排他ロックなどを持つ shutdown.c、tracer.c、trace_file.c、trace_eventlog.c、memory_lock.c、sync_linux.c、sync_windows.c、temp_dir_windows.c、cplat_ipc の ipc_transport_unix_windows.c) を同じ変更で調べ、正常な終了のときに解放してよい資源はこの段へ移すことと理解しました。シグナルの経路でも使う資源と、後始末の段そのものが使う資源は残し、その理由をコードのコメントに残します。あわせて、実態と合わない記載 (shared_lib_lifecycle.h、console/README.md、runtime/README.md) を直します。

**Recommendation**

推奨: A  
優先した基準: 両 OS で後始末の順序をそろえること、シグナルの経路との競合を避けること、既存の設計判断 (DllMain をやめたこと) との整合、テストのしやすさ  
理由: atexit の処理はアンロード時にも実行されるため、アンロードの側の利点はほぼ A で得られます。B は Windows で利用者の終了処理より先に内部の資源を解放する順序になり、トレースの書き出しなどと競合するおそれがあります。

**Related**

[Q-039](#q-039-昇格プロセスの報告先の領域を解放する時点)、[Q-041](#q-041-winsock-の後始末の扱い)

### Q-041 Winsock の後始末の扱い

**Status**

解決済み

**Question**

Winsock の後始末 (`cplat_internal_socket_cleanup()`、`WSACleanup` を呼ぶ処理) を、どう扱いますか。

**Context**

- **経緯と背景**: [Q-040](#q-040-内部の後始末を行う仕組み) の調査で、`prod/libsrc/cplat/net/socket_windows.c:113` の `cplat_internal_socket_cleanup()` が、製品コードから一度も呼ばれていないことが分かりました。宣言 (`prod/include_internal/cplat/net/socket_internal.h:46`) は「共有ライブラリのアンロード時に呼び出します」とし、`docs/coding-guideline.md:391` も「共有ライブラリのアンロード時に終了します」と記載しています。実際に呼んでいるのは、単体テスト (`socketTest.cc:239`) だけです。
- **後始末をしない場合の影響**: プロセスの終了時は、OS が Winsock の資源を回収します。途中で cplat をアンロードして再びロードする使い方では、`WSAStartup` の参照数が残ります (Winsock の内部の参照数で、再度の `WSAStartup` は成功します)。
- **後始末をする場合の制約**: `WSAStartup` と `WSACleanup` は、補助の DLL のロードとアンロードを伴うため、`DllMain` の中 (ローダー ロックの中) で呼ぶとデッドロックのおそれがあります (see: https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-wsastartup)。Windows でプロセスが終了するときの atexit の処理も、ローダー ロックの中で動きます。そのため、[Q-040](#q-040-内部の後始末を行う仕組み) の後始末の段に載せる場合も、プロセスの終了中 (`RtlDllShutdownInProgress()` などで判定) は呼ばないなどの条件が要ります。

Table: 案ごとの違い

| 案 | 後始末 | 変える箇所 |
| --- | --- | --- |
| A | プロセスの終了時は呼ばない。途中のアンロードだけ、内部の後始末の段から呼ぶ | `socket_windows.c` (登録と判定)、宣言と規範の記載 |
| B | 呼ばない (OS の回収に任せる) | `cplat_internal_socket_cleanup()` を削除し、宣言と規範の記載を実態に合わせる |
| C | 現状のまま (呼び出し元のない関数と、実態と合わない記載を残す) | なし |

**Answer**

選択方式: 単一選択

- ➖ A: 途中のアンロードのときだけ、内部の後始末の段から呼ぶ (プロセスの終了中は呼ばない)。
- ✅ B: (推奨) 呼ばない。関数を削除し、宣言と規範の記載を実態に合わせる。
- ➖ C: 現状のままにする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda (対話での回答を転記)  
回答日時: 2026-12-13 17:09:02 JST

**Assessment**

B を選択されました (対話での回答「Q41 は B」)。cplat_internal_socket_cleanup() を削除し、socket_internal.h の宣言と docs/coding-guideline.md の記載を、プロセスの終了時に OS が Winsock の資源を回収する実態に合わせます。

**Recommendation**

推奨: B  
優先した基準: ローダー ロックの中での危険を避けること、呼ばれない関数と実態と異なる記載を残さないこと  
理由: Winsock の資源はプロセスの終了時に OS が回収し、途中のアンロードで参照数が残っても、再度の初期化は成功します。A は、ローダー ロックの判定という壊れやすい条件を持ち込みます。C は、記載と実態の食い違いが残ります。

**Related**

[Q-040](#q-040-内部の後始末を行う仕組み)

### Q-042 マニフェストを埋め込んだ DLL の起動の制約への対策

**Status**

解決済み

**Question**

段階 9 で特定した「マニフェストを埋め込んだ DLL を長いパスに置くと、依存する実行ファイルが起動できない」制約に対して、cplat の側でどの対策を取りますか (最終仕様の未確定の事項 U-3)。

**Context**

- **経緯と背景**: 段階 9 の調査 (c-mod-sub-win、2026-12-13。Windows 10 Pro for Workstations 26H2、build 26300.10253、`LongPathsEnabled=1`、一般ユーザー) で、原因を特定しました。
    - ローダーは DLL の探索とマップには成功し、その後、DLL に埋め込まれたマニフェスト (`RT_MANIFEST` の id 2) のアクティベーション コンテキストを作る段で失敗します。ローダーの記録は `SXS: BasepCreateActCtx() Calling csrss server failed. Status = 0xc0000106` と `LdrpFindDllActivationContext - ERROR` です。
    - 失敗の境界は、実行ファイルではなく DLL の完全なパスの長さで決まります (250 文字以下は成功、251 文字以上は `0xC0000106`)。実行ファイルのパスが 248 文字でも、DLL のパスが 251 文字なら失敗します。
    - cplat に固有ではありません。cplat と無関係の自作の DLL にマニフェストだけを埋め込むと同じく失敗し、埋め込まない同じ DLL は成功します。
    - cplat の 3 つの DLL (`libcplat.dll`、`libcjson_app.dll`、`libzlib_app.dll`) からマニフェストだけを取り除いた複製では、長いパスから起動できました。
    - 子のマニフェスト (`longPathAware` の有無) は結果を変えません。`lpApplicationName` に `\\?\` 付きのパスを渡すと起動できます。DLL を短いパスの別のディレクトリに置き、`PATH` か `SetDllDirectory` で解決させても起動できます。
- **cplat の DLL にマニフェストが入る理由**: `app/makepart.mk` の `WIN32_MANIFEST = standard` を受けて、`framework/makefw/makefiles/_flags.mk` が `LDFLAGS += /MANIFEST:EMBED /MANIFESTINPUT:...` を加えます。同じファイルのコメントは「Windows EXE のみ」としていますが、DLL のリンクにも効いています。
- **DLL のマニフェストの役割**: マニフェストの `activeCodePage` と `longPathAware` は、プロセス全体の設定で、アプリケーション (EXE) のマニフェストに書く設定です (see: https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation と see: https://learn.microsoft.com/en-us/windows/apps/design/globalizing/use-utf8-code-page)。DLL に埋め込んでも効かないと考えられます (実験では確かめていません)。
- **makefw で EXE だけに埋め込む場合**: DLL のリンク (`LIB_TYPE` が `shared` または `both`) では `/MANIFEST:EMBED` を付けないようにします。cplat を含め、makefw でビルドするすべての DLL からマニフェストがなくなります。確認は、`framework/makefw` の単体テストと、cplat の DLL にマニフェストがないことの確認、長いパスからの起動の確認です。

Table: 案ごとの違い

| 案 | cplat の DLL | 利用側の制約 | 変える箇所 |
| --- | --- | --- | --- |
| A | マニフェストを埋め込まない | なくなる (マニフェストを埋め込んだ第三者の DLL には残る) | `framework/makefw` の `_flags.mk` とテスト、文書 |
| B | 今のまま | 残る。回避策 (`\\?\` 付きの起動、DLL を短いパスに置く) を文書に記載する | 文書だけ |

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) makefw で、マニフェストを EXE だけに埋め込み、DLL には埋め込まない。
- ➖ B: 対策せず、制約と回避策を文書に記載する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 20:42:49 JST (ファイルの保存時刻)

**Assessment**

A を選択されました。makefw で、マニフェストを EXE のリンクだけに埋め込み、DLL のリンク (`LIB_TYPE` が `shared` または `both`) には埋め込みません。cplat の DLL は長いパスに置いても、依存する実行ファイルの起動を妨げなくなります。最終仕様の未確定の事項 U-3 を、この回答で確定します。

**Recommendation**

推奨: A  
優先した基準: 利用側に制約を残さないこと、makefw の記載 (「Windows EXE のみ」) と動作を一致させること  
理由: DLL のマニフェストは、`activeCodePage` と `longPathAware` の目的に役立たず、長いパスでの起動を妨げるだけです。原因と回避の効果は実験で確かめています。B では、cplat を使うすべての利用者が、配置や起動の方法に制約を負います。

**Related**

[Q-043](#q-043-マニフェストを埋め込んだ-dll-の制約の記載先)

### Q-043 マニフェストを埋め込んだ DLL の制約の記載先

**Status**

解決済み

**Question**

「マニフェストを埋め込んだ DLL を長いパスに置くと、依存する実行ファイルが起動できない」という一般の制約を、どの文書に記載しますか。

**Context**

- **経緯と背景**: 最終仕様は、制約が DLL への依存の一般のものだった場合の記載先を、結果を示したうえでユーザーに確認するとしています。調査の結果は [Q-042](#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策) の Context のとおり、マニフェストを埋め込んだ DLL に一般の制約でした。
- **記載する内容**: 観測した Windows の版、失敗する条件 (DLL の完全なパスが 251 文字以上で、DLL にマニフェストが埋め込まれている)、回避策 (`lpApplicationName` に `\\?\` 付きのパスを渡す、DLL を短いパスに置く、DLL にマニフェストを埋め込まない)。
- **候補の文書**:
    - `framework/makefw/docs/path-restrictions.md`: Windows のパスの制約をまとめた makefw の文書です。マニフェストを埋め込む仕組みも makefw にあります。
    - `framework/makefw/docs/windows-utf8-console.md`: `standard.manifest` (`activeCodePage` と `longPathAware`) を説明する文書です。
    - `app/cplat/docs/prerequisites.md` の「アプリケーションへの制約」: cplat の利用者向けの前提条件です。[Q-042](#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策) で A を選んだ場合、cplat の DLL はこの制約を受けなくなります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `framework/makefw/docs/path-restrictions.md` に制約と回避策を記載し、`windows-utf8-console.md` のマニフェストの説明から参照する。
- ➖ B: `app/cplat/docs/prerequisites.md` の「アプリケーションへの制約」に記載する。
- ➖ C: A と B の両方に記載する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-13 20:42:49 JST (ファイルの保存時刻)

**Assessment**

A を選択されました。制約 (マニフェストを埋め込んだ DLL を、完全なパスが 251 文字以上の場所に置くと、依存する実行ファイルが `0xC0000106` で起動できない) と回避策を `framework/makefw/docs/path-restrictions.md` に記載し、`windows-utf8-console.md` のマニフェストの説明から参照します。`app/cplat/docs/prerequisites.md` には制約として記載しません。

**Recommendation**

推奨: A  
優先した基準: 制約の性質 (cplat に固有でない) に合った文書に置くこと、同じ内容を複数の正本に重ねないこと  
理由: 制約は DLL へのマニフェストの埋め込みという makefw の仕組みに関わり、cplat 以外の DLL にも当てはまります。[Q-042](#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策) で A を選んだ場合、cplat の利用者向けの文書に制約として書く対象がなくなります。B を選んだ場合 (cplat の DLL に制約が残る場合) は、cplat の利用者向けにも記載が要るため、C が適します。

**Related**

[Q-042](#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策)

### Q-044 長い TMP で一時ディレクトリの取得が戻らない問題への対策

**Status**

解決済み

**Question**

長いパスを宣言したプロセスで、TMP が 261 文字以上だと一時ディレクトリの取得が戻らない問題に、cplat でどう対処しますか。

**Context**

- **経緯と背景**: 段階 10 の Windows の一般ユーザーの環境での確認 (c-mod-sub-win、Windows 10.0.26300、`LongPathsEnabled=1`) で見つかりました。`longPathAware` を宣言したプロセスでは、TMP が 261 文字以上 (末尾の `\` を含む結果が 262 文字以上) のとき、`GetTempPath2W()` と `GetTempPathW()` が戻らず、CPU を使い続けます。TMP が 259 文字と 260 文字では正常に戻ります。宣言のないプロセスでは、同じ TMP で `C:\WINDOWS\TEMP\` にあたる 16 文字を返します。
- **影響**: makefw は既定で実行ファイルに `standard.manifest` (`longPathAware` を含む) を埋め込みます。そのため、TMP が長い環境では、`cplat_fopen_temp()` と `cplat_path_get_temp_dir()` が戻らなくなります。停止は OS の関数の中で、cplat の再確保の繰り返し (3 回まで) には入りません。
- **OS の仕様**: Microsoft の文書は、`GetTempPathW()` と `GetTempPath2W()` の戻り値の最大を `MAX_PATH + 1` (261) としています。長い TMP で戻らない動作は文書にありません。同じ条件の無限の繰り返し (1 文字の容量の誤りによる `STATUS_BUFFER_TOO_SMALL` の繰り返し) を報告した例が 1 件ありますが、Microsoft による確認は見つかりませんでした。
- **OS の関数が TMP を調べる順**: TMP、TEMP、USERPROFILE、Windows のディレクトリの順です。`GetTempPath2W()` は、SYSTEM として動くプロセスでは、環境変数によらず `C:\Windows\SystemTemp` を返します。
- **各案の具体像**:
    - A: cplat が TMP、TEMP の値を先に調べます。OS の関数が使う値が 260 文字以下なら、従来どおり OS の関数を呼びます。261 文字以上なら、OS の関数を呼ばずに、その値を完全なパスにして末尾に区切りを付けたものを返します。長い TMP でも一時ファイルを作れます。SYSTEM として動くプロセスで TMP が長い場合は、`SystemTemp` ではなく TMP を返す点が OS と異なります。
    - B: A と同じ事前の検査をし、261 文字以上なら OS の関数を呼ばずに、パスが長すぎることを表すエラー (`CPLAT_ERR_NAME_TOO_LONG`) を返します。戻らない状態は防げますが、長い TMP では一時ファイルを作れません。
    - C: cplat の実装は変えず、`app/cplat/docs/prerequisites.md` に「TMP は 260 文字以下にする」制約を記載します。戻らない状態は残ります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 長い TMP を cplat で扱う。260 文字以下は OS の関数に任せ、261 文字以上は環境変数の値を完全なパスにして返す。
- ➖ B: 長い TMP を誤り (`CPLAT_ERR_NAME_TOO_LONG`) として返し、OS の関数を呼ばない。
- ➖ C: 実装は変えず、TMP の長さの制約を文書に記載する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-14 11:43:52 JST (ファイルの保存時刻)

**Assessment**

A を選択されました。補足はありません。長いパスを宣言したプロセスで、OS の一時ディレクトリの取得が戻らない範囲だけを cplat が補います。OS が使う環境変数 (TMP、なければ TEMP) の値を完全なパスにし、末尾の区切りを含めて 261 文字以下なら従来どおり OS の関数を呼びます。262 文字以上なら OS の関数を呼ばずに、その値を返します。SYSTEM として動くプロセスで TMP が長い場合に `SystemTemp` ではなく TMP を返す違いは、関数の説明に記載します。決定は LADR-015 に記録し、最終仕様の改訂部分の承認を求めます。

**Recommendation**

推奨: A  
優先した基準: 案件の目的 (長いパスを Windows で扱えること) との一貫性、戻らない状態を確実に防ぐこと  
理由: この案件は、cplat の API が長いパスを扱えるようにすることが目的です。B と C は、長い TMP を扱えないまま残します。A は、OS の関数が正しく動く範囲では OS に任せ、動かない範囲だけを cplat が補います。SYSTEM として動くプロセスで TMP が長い場合の違いは、関数の説明に記載します。  
重要な制約: A と B は、OS の関数が環境変数を調べる順を cplat が再現します。テストでは、環境変数の値を変えて、OS の関数を呼ばないことを mock で確かめます。

**Related**

最終仕様の「Windows の一般ユーザーの環境での実機の確認」の「一時ファイル」の行。
