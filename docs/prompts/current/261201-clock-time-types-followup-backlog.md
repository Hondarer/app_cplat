<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-26 23:04:01 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261201-clock-time-types-followup-overview.md` (全体管理文書)、`261201-clock-time-types-followup-design.md` (最終仕様)、`261201-clock-time-types-followup-discussion.md` (検討用 Markdown)、`261201-clock-time-types-followup-lightadr.md` (簡易 ADR)、`261129-clock-time-types-backlog.md` (転記元の残課題一覧)。いずれも未作成の場合や、削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。 継続案件 (BL-003): `261205-service-dispatcher-testfw-mock-overview.md` (全体管理文書)、`261205-service-dispatcher-testfw-mock-discussion.md` (検討用 Markdown)、`261205-service-dispatcher-testfw-mock-lightadr.md` (簡易 ADR)、`261205-service-dispatcher-testfw-mock-design.md` (最終仕様)。 推進計画 (261211-remaining-backlog-plan): `../../../../general/docs/prompts/current/261211-remaining-backlog-plan-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (最終仕様)。 継続案件 261220-lab-vm-verification (BL-001): `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261220-lab-vm-verification-discussion.md` (検討用 Markdown)、`../../../../general/docs/prompts/current/261220-lab-vm-verification-lightadr.md` (簡易 ADR)。、`261226-cplat-service-suspend-overview.md` (全体管理文書。未作成・削除あり)、`261226-cplat-service-suspend-design.md` (最終仕様)
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。上流文書が存在する場合は、各課題の背景と見送りの判断を上流文書で確認します。存在しない場合は、この文書を単体の残課題一覧として扱います。このファイルの残課題を参照して新たな成果物の作成または更新を始めるときは、元案件の再開とは別の作業として扱い、新しい全体管理文書と検討用 Markdown から開始してください。継続作業でこのファイルの残課題を対策する場合は、項目を削除せず、状態と経緯を更新してください。
-->

# 261201 時計・時刻型の継続 残課題一覧

ファイル名: `261201-clock-time-types-followup-backlog.md`

## 案件の識別

案件名: `cplat` の時計・時刻型の継続 (元案件 `261129-clock-time-types` の残課題の対策)  
作成日: `2026-12-01`  
整理状態: 整理済み (第 3 ゲート前の整理。2026-12-02)

この文書は、この継続案件で見送ると決まった事項と、作業中に見つかった範囲外の事項を記録します。  
第 3 ゲートの前に再構築して整理します。

## 残課題一覧

Table: 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | システム休止を伴う待機の実機確認が未実施 | 過去 backlog からの転記 | 低 | 完了 (継続案件 261220-lab-vm-verification) |
| BL-002 | 送出可能キャッシュの格納、fallback、単調時刻の読み取りが旧版の 2 倍を超える | 作業中の気付き (性能測定) | 低 | 未着手 (保留) |
| BL-003 | serviceApiTest の StartServiceCtrlDispatcherW が testfw の mock でなく自前の fake のまま | 作業中の気付き (外部関数の mock の方針) | 低 | 対応済み (継続案件 261205-service-dispatcher-testfw-mock) |
| BL-004 | OS が休止の間も単調時計を進める環境があることが、契約に書かれていない | 継続案件での摘出 | 低 | 対応済み (継続案件 261226-cplat-service-suspend) |

## BL-001 システム休止を伴う待機の実機確認が未実施

### 概要と問題点

- **現状の事象**: 元案件の受入条件の「休止時間」は、模擬時計による局所テストで確認しています。実機のシステム休止 (スリープ、ハイバネーション) を伴う確認はしていません。
- **本来あるべき姿**: 元案件の最終仕様は、実機の休止を伴う検証を、範囲とコストを説明して確認を得てから行うと定めています。

### 経緯と見送り理由

- **摘出契機**: 過去 backlog からの引き継ぎです。転記元は `261129-clock-time-types-backlog.md` の BL-105 です。
- **今回の見送り理由**: 2026-12-01 の検討で、この継続案件で実施する検証として BL-104 (性能測定) だけが選ばれました。実機の休止の確認は、WSL 上では再現できず、Windows 側のセッションとユーザーによる休止の操作が必要です。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) で機材待ちとしました。システムの休止ができる Linux と Windows の実機が用意できた時点で着手します (状態: 未着手 (機材待ち))。 2026-12-20 17:01: 推進計画の順序を待たずに、継続案件 261220-lab-vm-verification (全体管理文書 `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md`) で、4 台の検証機での確認として検討を開始しました (状態: 検討中)。 2026-12-22 08:39: 検証機で、sleep、条件変数、競合するロック、join の 4 種類の有限待機を確かめました。Windows 11 (24H2) は休止状態の約 12 秒と約 62 秒、Oracle Linux 9.9 はカーネルのハイバネーションの試験機能による約 5 秒 (1 回と 2 回) で、どれも休止の時間を除いて待ちました。Windows の複数回の休止は、ゲストの OS が復帰に失敗して成立しませんでした。Linux の s2idle では OS が休止の間も単調時計を進め、cplat もその時計のとおりに待ちました (BL-004)。結果は継続案件の全体管理文書の「反映と検証の記録」にあります (状態: 完了)。

### 影響範囲とリスク

- **影響対象**: cplat の単調時計と有限待機 (Linux の `CLOCK_MONOTONIC`、Windows の `QueryUnbiasedInterruptTimePrecise`) を使うすべての待機です。
- **放置した場合のリスク**: 待機中にシステムが休止した場合の期限の扱いが、模擬時計による確認だけにとどまります。

### 推奨される対応策

- **恒久対応案**: Linux と Windows の実機で、有限待機の途中にシステムを休止させ、復帰後の残り時間が休止時間を除いた値になることを確認します。実施の前に、範囲とコストをユーザーに説明して確認を得ます。
- **参考情報**: 元案件の最終仕様 `261129-clock-time-types-design.md` の「単調時計と有限待機はシステム休止時間を除く」

### 着手前の調査 (2026-12-03)

- **前提の確認結果**: 実機検証が残っているという前提は成り立ちます。実装不足が確認されたわけではありません。正本は休止時間を除く単調時計と有限待機を定めています (`app/cplat/docs/functional-spec/clock.md:26`、`app/cplat/docs/functional-spec/sync.md:59`)。実装は Linux で `CLOCK_MONOTONIC`、Windows で `QueryUnbiasedInterruptTimePrecise` を使用し、後者を取得できない場合は `CPLAT_ERR_UNSUPPORTED` を返します (`app/cplat/prod/libsrc/cplat/clock/monotonic_time.c:98`)。共通の期限計算と sleep 後の再確認、模擬時計のテストもあります (`app/cplat/prod/include_internal/cplat/base/wait_deadline.h:89`、同 `:144`、`app/cplat/prod/libsrc/cplat/sync/sync_linux.c:935`、`app/cplat/prod/libsrc/cplat/sync/sync_windows.c:806`、`app/cplat/test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc:48`)。「WSL 上では再現できない」は限定して扱います。Windows ホストの休止による観測まで不可能とは未確認であり、ネイティブ Linux の検証とは区別します。
- **対策の選択肢**:
    - 案 A: 時計と `cplat_sleep` の手動検証手順と結果を追加します。環境準備後に半日〜1 日が目安です。両 OS の製品変更は不要ですが、条件変数、ロック、join の差を見逃すリスクがあります。
    - 案 B: 時計、sleep、条件変数、競合するロック、join の代表 API を段階的に検証します。環境準備に加えて 1〜2 日程度が目安です。両 OS の待機方式を確認できますが、代表 API の選定が必要です。
    - 案 C: ネットワークなどを含む全有限待機を検証します。数日以上が目安です。両 OS の確認範囲が広がる一方、実機操作と検証管理の負担が増えます。
- **推奨案**: 案 B を推奨します。時計と sleep から始め、異なる OS 待機方式との組み合わせを限定したコストで確認できます。失敗時は観測結果から対象実装を絞り、修正の要否を別途判断します。
- **着手前に確認する事項**:
    - 対象範囲をどこまでにしますか。A: 時計と sleep、B: 待機方式ごとの代表 API (推奨)、C: 全有限待機。
    - 休止方式をどうしますか。A: 両 OS のスリープから開始 (推奨)、B: 最初からハイバネーションも必須。
    - Linux と Windows の実機で休止・復帰を操作できますか。A: 使用可能な OS、機器、休止方式と操作担当を確認して日程と所要時間を決定 (推奨)、B: 環境を確保するまで実機検証を保留。
- **検証の環境と方法**: Linux 実機 / GCC と Windows 実機 / MSVC で、製品の時計と待機処理を直接使用します。例として 30 秒待機を開始し、約 5 秒後に 60 秒休止させ、復帰後も約 25 秒待機することを確認します。短い休止、複数回休止、休止なしの対照条件を設け、開始、休止直前、復帰直後、満了時の単調時刻と外部の経過時間を記録します。条件変数には通知せず、ロックは別スレッドが保持します。許容誤差は休止なしの測定と復帰遅延から事前に決めます。現在の Linux は WSL2 で GNOME がなく、ネイティブ Linux 実機の休止検証はできません。Windows は管理者権限なし、ドメイン未参加、別の一般ユーザーなし、10.0.26300 (26H2) のみです。利用できる休止方式は事前確認が必要で、他の Windows 版は確認できません。通常の CI は模擬時計の回帰確認に使用し、実機休止の代替結果にはしません。

## BL-002 送出可能キャッシュの格納、fallback、単調時刻の読み取りが旧版の 2 倍を超える

### 概要と問題点

- **現状の事象**: U4 の性能測定 (2026-12-02) で、現在の版の 1 操作あたりの時間の中央値が、旧版 (時刻型の移行の前) の 2 倍を超えました。C2 キャッシュの格納 (外側の関数の経路) は 4.466 ns から 73.571 ns (16.5 倍)、C4 fallback は 23.7 ns から 88.7〜92.2 ns (3.7〜3.9 倍)、C5 単調時刻の読み取りは 0.260 ns から 0.782 ns (3.0 倍) です。数値と測定環境は全体管理文書の「性能測定 (U4)」にあります。 U9 (2026-12-02 07:47) の移行の後の版でも、C2 は 74.7 ns (旧版の 16.8 倍)、C4 は 96.4 ns (4.1 倍)、C5 は 2.344 ns (9.0 倍。現在の版の 3.0 倍) で、2 倍を超えたままです。C5 の増加は、seqlock に有効状態の読み取りが加わったことによる見込みです。
- **本来あるべき姿**: 最終仕様は合否のしきい値を設けず、2 倍を超えた条件を気付きとして記録すると定めています。原因の切り分けと、対策の要否の判断が必要です。

### 経緯と見送り理由

- **摘出契機**: この案件の U4 の性能測定です。
- **今回の見送り理由**: この案件の範囲は測定と記録で、性能の改善は含みません。旧版はキャッシュが 64 slot で、期限をミリ秒の 64 ビット原子変数 1 個に保持していました。現在の版は 1024 slot で、秒とナノ秒を seqlock で保持します。差には、型の移行以外の変更 (slot 数、検証の追加) も含まれる見込みです。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) で保留としました。性能の要求が出るまで保留とし、案件 P16 (porter の性能の測定方法と再評価) の結果を見て着手するかを判断します (状態: 未着手 (保留))。

### 影響範囲とリスク

- **影響対象**: porter の N:1 の送出可能キャッシュ (`potr_internal_flow_control_peer_sync`、`potr_internal_flow_control_peer_state`) と、seqlock で保持する単調時刻の読み取り。
- **放置した場合のリスク**: 1 操作あたり数十〜百 ns 程度の差で、通常の送受信の頻度では影響は小さい見込みです。多数のピアへの高頻度の送出では、送出の経路の負荷が増えます。

### 推奨される対応策

- **恒久対応案**: perf などで C2 と C4 の経路の内訳を測り、slot 数の増加、seqlock、検証のどれが主因かを切り分けてから、対策の要否を判断します。
- **参考情報**: 全体管理文書の「性能測定 (U4)」と「性能測定 (U9)」。

### 着手前の調査 (2026-12-03)

- **前提の確認結果**: 過去の測定で 2 倍を超えた事実は成り立ちますが、現在の版の性能値、原因の寄与率、改善の必要性は未確定です。2 倍超は性能不合格の基準ではありません (`app/cplat/docs/prompts/current/261201-clock-time-types-followup-design.md:584`)。U9 の C2 は 74.736 ns (旧版比 16.8 倍)、C4 は 96.385〜96.407 ns (4.06〜4.07 倍)、C5 は 2.344 ns (9.02 倍) という記録であり、今回の再測定値ではありません。当時は並行負荷があり、現在配置されている版そのものの測定ではありません (`app/cplat/docs/prompts/current/261201-clock-time-types-followup-overview.md:189`、同 `:213`)。
    - 旧版 porter `470496e` の通常の格納は 1 回の release 書き込みで、周期更新時には全 slot の無効化もあります (`app/porter/prod/include_internal/porter/potr_context.h:662`、旧版)。現在の格納は世代番号の読み取りと 4 回の `SEQ_CST` 書き込みを行い、外側の処理では時刻演算を呼び出します (`app/porter/prod/include_internal/porter/potr_context.h:909`、同 `:1028`、`app/cplat/prod/libsrc/cplat/clock/monotonic_time.c:249`)。fallback も末尾で `peer_sync` に到達します (`app/porter/prod/libsrc/porter/potr_flow_control.c:1760`、同 `:3785`)。C5 相当は競合なしでも 5 回の原子読み取りと検査を行います (`app/porter/prod/include_internal/porter/potr_context.h:459`)。
    - 強い原子書き込み、時刻演算と検査、fallback での再公開、読み取りと値の組み立ての増加が費用を増やすという説明は推測です。64 slot の 512 byte から 1024 slot の約 24 KiB への配列拡大による影響も推測であり、slot 数だけで 16.8 倍を説明できるとは判断できません (`app/porter/prod/include_internal/porter/potr_flow_control.h:248`、旧版 `470496e`、同 `:261`、現在の版、`app/porter/prod/include_internal/porter/potr_context.h:312`)。GCC と MSVC の原子操作の実装が異なるため、生成命令と実コストの確認が必要です (`app/cplat/prod/include/cplat/sync/atomic.h:167`、同 `:657`)。
    - 測定を再現する際は、一時ファイルの測定プログラムに依存せず、条件を再構成する必要があります。C5 はメモリ上の保持値の読み取りで、OS の時計の取得や `QueryUnbiasedInterruptTimePrecise` の費用を含みません。C4 はピア検索を固定ピアを返す関数へ差し替えており、通常の検索費用を含みません。C1/C2 は版ごとの slot 数を使用し、処理方式と配列の大きさを同時に比較しています。C3/C6 の停止通知は `volatile int` であり、再利用時にはスレッド間同期を見直す必要があります。競合条件の過去の数値を、そのまま設計の優劣の証拠にはできません。
- **対策の選択肢**:
    - 案 A: 測定プログラム、手順、記録を整備し、再測定と原因分解を先行します。1〜2 日程度が目安です。製品変更なしで Linux/GCC と Windows/MSVC の命令と性能を比較しますが、改善不要という結論になる可能性もあります。
    - 案 B: 現在の表現とメモリ順序を維持し、測定結果に応じて重複演算や同値の再公開を削減します。2〜5 日程度が目安です。両 OS の porter と必要に応じて cplat の内部処理に影響し、更新省略条件を誤ると古い許可が残ります。
    - 案 C: 公開方式や表現、同期方式を再設計します。数日〜1 週間以上が目安です。両 OS の原子操作とデータ配置を再検証する必要があり、時刻の全域性、未設定、並行整合性を損なうリスクがあります。
- **推奨案**: 案 A を推奨します。同一 slot 数の比較と実際の版同士の比較を分け、実運用の送信頻度や CPU 使用量に影響する場合に案 B を検討します。`SEQ_CST` を単純に acquire/release へ変更する案は、既存の整合性説明と相反するため推奨しません (`app/porter/prod/include_internal/porter/potr_context.h:319`)。
- **着手前に確認する事項**:
    - 最初の作業範囲をどこまでにしますか。A: 再測定と原因分解のみ (推奨)、B: 調査後の局所最適化まで、C: 同期方式の再設計まで。
    - 改善の要否を何で判断しますか。A: 実運用の送信頻度と CPU 負荷への影響 (推奨)、B: 旧版比 2 倍以下を必須、C: 1 操作あたりの絶対時間上限。
    - 想定ピア数、毎秒の送信・状態更新回数、主対象の CPU を指定しますか。A: 代表負荷を指定、B: 未指定なら複数条件を測り、特定環境の値を合否基準にしない (未指定時の推奨)。
- **検証の環境と方法**: Linux/GCC では負荷を抑えて CPU を固定し、`perf stat` で cycles、instructions、分岐、キャッシュ ミスを取得して逆アセンブルと照合します。Windows/MSVC でも同等のループと最適化設定で生成命令とプロファイラーの結果を確認し、GCC の結果を外挿しません。旧版、U4 相当、現在の移行後について、コミット、追加差分、リンクするライブラリ、ビルド設定を固定します。C2 は公開処理と期限演算、C4 は miss、ロック、状態判定、再公開、C5 は原子読み取りと値の組み立てを分け、固定ピア検索版と通常検索版を区別します。現在の Linux は WSL2 で GNOME がなく、`perf` で必要なカウンターを取得できるかは未確認です。Windows は管理者権限なし、ドメイン未参加、別の一般ユーザーなし、10.0.26300 (26H2) のみのため、利用可能なプロファイラーの範囲を確認する必要があり、他の Windows 版での測定はできません。CI は改善時の正しさ、境界値、並行更新、両コンパイラのビルドを確認する場とし、共有 CI の所要時間を ns 単位の性能判定には使用しません。

## BL-003 serviceApiTest の StartServiceCtrlDispatcherW が testfw の mock でなく自前の fake のまま

### 概要と問題点

- **現状の事象**: `app/cplat/test/src/libcplatTest/win32/serviceApiTest` は、`service_api_fake.h` の置換マクロで `StartServiceCtrlDispatcherW` を自前の fake (`fake_StartServiceCtrlDispatcherW`) へ差し替えています。testfw の `mock_windows` には、この関数の mock がありません。
- **本来あるべき姿**: 外部関数 (OS の API) の mock は testfw で用意します ([Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方) の回答の補足)。

### 経緯と見送り理由

- **摘出契機**: Q-016 の回答 B で testfw に `ChangeServiceConfig2W` の mock を加えたところ、serviceApiTest の自前の fake と置換マクロが重なり、Windows で警告 C4005 が出ました (2026-12-02 の依頼 C3)。`ChangeServiceConfig2W` の分は、testfw の mock へ置き換えました。
- **今回の見送り理由**: 統括の判断で、この案件で置き換えるのは `ChangeServiceConfig2W` に限りました。`StartServiceCtrlDispatcherW` は testfw に mock を加える作業を伴い、この案件の範囲 (時間項目の移行) の外です。
- **継続作業での経緯と対処**: 2026-12-05 に継続案件 `261205-service-dispatcher-testfw-mock` (全体管理文書 `261205-service-dispatcher-testfw-mock-overview.md`) で検討を開始しました (状態: 検討中。次のイテレーションに向けて検討文書を先行して作成し、確認項目の回答待ちです)。 2026-12-05 11:55 に確認項目の回答を受け、方針を合意しました。自前の fake を testfw の `mock_windows` の mock へ置き換え、既存の 3 件の確認を保ち、W 版が `FALSE` と LastError を返した場合の伝播を確かめるテストを 1 件加えます (複数の要素のテーブルの確認は加えません)。Linux 側のエージェントが実装し、push の前に Windows 側のセッションへ局所検証を依頼します。決定は簡易 ADR `261205-service-dispatcher-testfw-mock-lightadr.md` の LADR-001 と LADR-002 に記録しました。 同日に最終仕様 `261205-service-dispatcher-testfw-mock-design.md` を作成しました (状態: 対応中。最終仕様のユーザーの承認待ちで、実装は未着手です)。書き込み先は、testfw の `include/mock_windows.h`、`libsrc/mock_libc/mock_windows.cc`、新規の `libsrc/mock_libc/mock_StartServiceCtrlDispatcherW.cc` と、cplat の `serviceApiTest` の `serviceApiTest.cc`、`makepart.mk`、`service_api_fake.h` (削除) です。 2026-12-07 に、testfw の mock_windows へ StartServiceCtrlDispatcherW の mock を追加し (testfw fcc83cb)、cplat の serviceApiTest の自前の fake を Mock_windows への ON_CALL と記録用の関数へ置き換えました (cplat 2660abaa)。W 版の失敗の伝播を確かめるテストを 1 件追加しています。Windows で serviceApiTest 11 件と serviceWindowsTest 29 件の合格、警告 C4005 と未解決シンボルがないことを確かめました。

### 影響範囲とリスク

- **影響対象**: `serviceApiTest` の `ConvertsServiceTable` などのサービス テーブルの変換のテスト。
- **放置した場合のリスク**: testfw に同じ関数の mock が加わると、今回と同じ置換マクロの重なりが起きます。

### 推奨される対応策

- **恒久対応案**: create-testfw-mock スキルで `mock_windows` に `StartServiceCtrlDispatcherW` の mock を加え、`service_api_fake.h` と `fake_StartServiceCtrlDispatcherW` を廃止して、Mock_windows の既定動作 (記録用の関数への Invoke) に置き換えます。
- **参考情報**: 同じテストの `ChangeServiceConfig2W` の置き換え (cplat の serviceApiTest.cc の `record_change_service_config2w`)。

### 着手前の調査 (2026-12-03)

- **前提の確認結果**: `StartServiceCtrlDispatcherW` の自前の fake が残り、testfw に対応する mock がないという前提は成り立ちます (`app/cplat/test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc:30`、同 `:69`、`framework/testfw/include/mock_windows.h:648`、`framework/testfw/libsrc/mock_libc/mock_windows.cc:126`)。`ChangeServiceConfig2W` の testfw mock への移行は cplat `09eb0cf0` として origin/main に push 済みです。強制インクルードは CFLAGS と CXXFLAGS の双方にあります (`app/cplat/test/src/libcplatTest/win32/serviceApiTest/makepart.mk:7`)。将来のマクロ重複は懸念ですが、この関数で現在 C4005 が発生していると確認したわけではありません。
- **対策の選択肢**:
    - 案 A: testfw のヘッダー、既定動作、新規 mock 実装と cplat のテスト、makepart を変更し、自前の fake ヘッダーを削除します。半日〜1 日程度が目安です。Windows が主対象で、Linux は条件分岐とビルドの回帰確認が必要です。マクロ、C リンケージ、Advapi32 のリンク漏れがリスクです。
    - 案 B: 案 A に複数エントリ、失敗戻り値、LastError の確認を追加します。1〜2 日程度が目安です。Windows の保証範囲が広がり、Linux の回帰確認も必要ですが、初回の変更範囲が増えます。
    - 案 C: 自前の fake を維持します。両 OS の製品と testfw の変更は不要ですが、外部 API mock の統一方針を満たさず、重複リスクが残ります。
- **推奨案**: 案 A を基本とし、FALSE と LastError の伝播確認を加える案を推奨します。testfw では呼び出し元情報を渡す既存の override 分岐と Mock クラスへの委譲方式を使用し、既定動作は real delegate とします (`framework/testfw/docs/how-to-mock.md:9`、同 `:163`、`framework/testfw/include/mock_windows.h:152`、`framework/testfw/libsrc/mock_libc/mock_SetServiceStatus.cc:1`)。記録関数は cplat テスト側の `ON_CALL` に設定し、名前、関数ポインター、終端を呼び出し中にコピーします。製品が呼び出し後にテーブルを解放するため、後からポインターを参照してはいけません (`app/cplat/prod/libsrc/cplat/win32/service_api.c:211`、同 `:254`)。自前の fake、`service_api_fake.h`、両方の `/FI` 指定は同時に除去します。
- **着手前に確認する事項**:
    - 確認の追加範囲をどこまでにしますか。A: 置換と既存確認の維持、B: A に FALSE と LastError の伝播確認を追加 (推奨)、C: 複数エントリの確認も追加。
    - 実装の基準版をどうしますか。A: push 済みの cplat `09eb0cf0` と対応する testfw の移行を含む版を基準に独立した追加変更にする (推奨)、B: 別の基準版を指定する。
- **検証の環境と方法**: Windows/MSVC で対象 mock を再生成し、`serviceApiTest` と `serviceWindowsTest` を局所実行します。名前変換、関数ポインター、終端、呼び出し回数、NULL 入力時の非呼び出し、FALSE と LastError の伝播に加え、C4005、未解決シンボル、シグネチャ不一致を確認します (`app/cplat/test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc:189`)。Linux/GCC では Windows 型と実装の条件分岐と既存構成への影響を局所確認します。現在の Linux は WSL2 で GNOME がなく、Windows は管理者権限なし、ドメイン未参加、別の一般ユーザーなし、10.0.26300 (26H2) のみです。mock による変換確認にはサービス登録や実ディスパッチャーの起動が不要なため、管理者権限や追加ユーザーは不要ですが、他の Windows 版は確認できません。CI は影響範囲を確認して両 OS の回帰検証に使用します。全体テストは所要時間を説明して確認を得てから実行し、ビルド後は内容のある `.warn` を確認します。

### 着手前の調査の追記 (2026-12-05)

継続案件の検討文書の作成に伴う読み取りの調査です (ルート 6284ce14 の作業ツリー)。対策や検証を実行した結果ではありません。

- cplat 797d22a3、testfw 7d70776 でも前提は成り立ちます。fake は `serviceApiTest.cc` の 69〜76 行目、置換は `service_api_fake.h`、強制インクルードは `makepart.mk` の `CFLAGS` と `CXXFLAGS` です。
- 基準版の確認事項は解消済みです。`ChangeServiceConfig2W` の置き換え (cplat 09eb0cf0) と clang-format の適用 (4b966274) は、現在の main に含まれます。
- ディスパッチャーの既存のテストは 3 件です (`ConvertsServiceTable`、`RejectsNullServiceTable`、`RealDelegateRejectsNullTable`)。W 版が FALSE を返した場合の伝播と、2 要素以上のテーブルは未確認です。
- `StartServiceCtrlDispatcherW` を呼ぶ製品のコードは、`prod/libsrc/cplat/win32/service_api.c` の 262 行目だけです。
- 案件 `261204-managed-system` で testfw に OS の関数の mock を加える場合 (同案件の Q-021) は、同じ `mock_windows.h` と `mock_windows.cc` を変えるため、書き込みを直列にします。

## 着手の順序の提案 (2026-12-03 の調査)

- 3 件に直接の実装依存はありません。BL-003 の mock 追加は、BL-001 の実機休止確認や BL-002 の測定の前提ではありません。
- 最初に対象版を固定します。cplat `09eb0cf0` の `ChangeServiceConfig2W` 移行は push 済みとして扱い、対応する testfw と porter の MSVC 対応を含む版を明確にします。
- BL-002 の再測定と原因分解を先行し、製品の最適化が必要かを判断します。
- 次に BL-003 の mock 統一を進めます。変更範囲が明確で、Windows の局所検証で確認できます。
- BL-001 は機器と操作担当の確保を先に進め、実施日を別に設定します。BL-002 で時刻処理や待機処理を変更する場合は、その変更を確定してから実機検証を行うと、やり直しを減らせます。

## BL-004 OS が休止の間も単調時計を進める環境があることが、契約に書かれていない

### 概要と問題点

- **現状の事象**: 機能仕様の `CPLAT-CLOCK-FUNC-007` は「OS の休止時間を含めず」単調時刻を提供するとしています。cplat は OS の時計 (Linux の `CLOCK_MONOTONIC`、Windows の `QueryUnbiasedInterruptTimePrecise`) に従うため、OS 自身が停止の間も時計を進める環境では、停止の時間が経過に含まれます。検証機の Oracle Linux 9.9 (Hyper-V の仮想マシン、CPU のアイドル用のドライバーなし) の `systemctl suspend` (s2idle) では、約 11 秒から約 143 秒の停止の間も `CLOCK_MONOTONIC` が進み、30 秒の待機は、約 61 秒の停止の復帰の直後に満了しました。
- **本来あるべき姿**: 「OS が休止とみなした時間を除く」ことと、OS が休止とみなさない停止 (s2idle の一部の環境など) では停止の時間が含まれることが、機能仕様と公開ヘッダーから分かること。

### 経緯と見送り理由

- **摘出契機**: 継続案件 261220-lab-vm-verification の G4 と G5 で確認しました (2026-12-22)。
- **今回の見送り理由**: 継続案件は、定めた項目を除いて契約の記載を変えない定めです。
- **継続作業での経緯と対処**: 未着手。

### 影響範囲とリスク

- **影響対象**: 単調時刻と有限待機を使うすべての利用側。特に、サスペンドする Linux の機器で、待機や監視の期限を使うサービス。systemd のウォッチドッグの期限切れ (`261205-systemd-live-verification-backlog.md` の BL-005) も、同じ時計の進み方が原因です。
- **放置した場合のリスク**: 復帰の直後に待機や監視の期限が一斉に切れ、利用側が通信の切断や異常と判断します。

### 推奨される対応策

- **恒久対応案**: `docs/functional-spec/clock.md` の要件の文と「前提と制約」、`monotonic_time.h` の説明、`docs/functional-spec/sync.md` の期限の説明に、OS が休止とみなした時間だけを除くことを書きます。実装は変えません。
- **参考情報**: 継続案件の全体管理文書の「G5 時計の休止」。see: https://github.com/torvalds/linux/blob/v5.14/kernel/time/tick-common.c

### 継続作業での経緯と対処

- 2026-12-26: [261226-cplat-service-suspend](261226-cplat-service-suspend-overview.md) で検討を始めました。
- 2026-12-26: 公開ヘッダー、機能仕様、API の一覧に、時計を止めない休止では、休止の時間も経過に含まれることを書きました。実装は変えていません。
