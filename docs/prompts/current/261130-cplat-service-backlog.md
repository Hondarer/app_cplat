<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-07 09:30:00 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53QX58Mr98Ysb42caFt
稼働 OS: Linux (WSL)
上流文書: `../past/261127-service-commonization-overview.md` (全体管理文書)、`../past/261127-service-commonization-design.md` (最終仕様)。いずれも削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。 継続案件 (BL-001): `261205-systemd-live-verification-overview.md` (全体管理文書)、`261205-systemd-live-verification-discussion.md` (検討用 Markdown)、`261205-systemd-live-verification-lightadr.md` (簡易 ADR)、`261205-systemd-live-verification-design.md` (最終仕様)。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。上流文書が存在する場合は、各課題の背景と見送りの判断を上流文書で確認します。存在しない場合は、この文書を単体の残課題一覧として扱います。このファイルの残課題を参照して新たな成果物の作成または更新を始めるときは、元案件の再開とは別の作業として扱います。その開始には agree-before-implement を原則として使い、新しい全体管理文書と検討用 Markdown から開始してください。継続作業によってこのファイルの残課題を対策する場合は、このファイルや各項目の記載を削除することなく、継続作業の開始時 (全体管理文書と検討用 Markdown の作成時) から検討・設計・実装・整理の各段階において、このファイルのメタ情報、各項目の状態、および経緯と対処を随時更新することを原則とします。また、フェーズ分けした対策で対処できていない項目がある場合は、当該継続作業の backlog にも必ず転記し、最新作業の backlog を見れば残件が把握できるようにしてください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261130 cplat サービス基盤 残課題一覧

ファイル名: `261130-cplat-service-backlog.md`

## 案件の識別

案件名: `261130-cplat-service`  
作成日: `2026-11-30`  
整理状態: 整理済み

この文書は、見送る決定がなされた問題点や、作業中に潜在的な問題や別問題として判明したものの、今回は対策しなかった最終的な残渣 (残課題) を記録したものです。作業期間中は気付いた時点で随時追記し、設計および実装・検証作業がすべて完了した後に、再構築して整理しています。当該作業中に解消した問題や、仕様・制約として容認した問題点は整理時に除外しています。後続の継続作業でこの文書の残課題を対策する場合は、このファイルや記載を削除せず、継続作業の開始時から進行に応じて各項目の状態および経緯と対処を随時更新します。また、フェーズ分けした対策で未対処の項目がある場合は、最新作業の backlog にも転記します。各項目はチケット管理システム (GitHub Issues、Jira など) への起票にそのまま利用できる詳細度・具体性で記載されています。

この文書は、単体の残課題一覧です。案件 `261127-service-commonization` の受入条件 (4) で未確認事項として残した実機確認を、BL-001 に起票しています。上流文書は、全体管理文書 [261127 service-sample 共通化 全体管理](../past/261127-service-commonization-overview.md) と、最終仕様 [261127 service-sample 共通化 最終仕様](../past/261127-service-commonization-design.md) です。

## 残課題一覧

Table: cplat サービス基盤の残課題

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| [BL-001](#bl-001-サービス基盤-api-の実機での動作確認) | サービス基盤 API の実機での動作確認 | 作業中摘出 | 中 | 次フェーズへ転記 (systemd の部分は S1 で合格。Windows の部分は 261205-systemd-live-verification の BL-004) |

## BL-001 サービス基盤 API の実機での動作確認

### 概要と問題点

- **現状の事象**: 案件 `261127-service-commonization` の受入条件 (4) で未確認事項として残した、OS のサービス管理との実機確認が未実施です。単体テストと CI (Linux の 3 環境と Windows) は合格しています。未確認の操作は次のとおりです。
    - Windows の SCM: `service-sample.exe` の `install` (UAC 昇格を含む)、`sc start`、`sc stop`、`sc qfailure` (自動再起動の設定)、`PRESHUTDOWN` の猶予、`uninstall`。
    - systemd が動く Linux: `install` で生成した unit、`systemctl start`、`reload` (`SIGHUP`)、`stop`、watchdog、`StartLimit`、`OOMScoreAdjust`、`uninstall`。WSL や CI のコンテナーでは systemd が動かないため、実機か、systemd が有効な仮想マシンが必要です。
- **本来あるべき姿**: Windows の SCM と、systemd が有効な Linux で、上記の操作を一度実行し、結果を記録してあること。

### 経緯と見送り理由

- **摘出契機**: 作業中摘出 (受入条件の未確認事項からの起票)。全体管理文書の [対象成果物と合意版](../past/261127-service-commonization-overview.md#対象成果物と合意版) にある受入条件 (4) と、[反映と検証の記録](../past/261127-service-commonization-overview.md#反映と検証の記録) の残る未確認事項です。最終仕様は [CI・ユーザー環境へ委ねる確認範囲](../past/261127-service-commonization-design.md#ciユーザー環境へ委ねる確認範囲) に、Windows SCM と systemd が有効な Linux での `install` / `start` / `reload` / `stop` / `uninstall` を置いています。ユーザー環境へ委ねる判断は [Q-013](../past/261127-service-commonization-discussion.md#q-013-検証範囲と-windows-確認の扱い) と [LADR-013](../past/261127-service-commonization-lightadr.md#ladr-013-検証範囲と-windows-確認の扱い) です。
- **今回の見送り理由**: 受入条件 (4) は、ワークスペース全体テストと Windows 側のビルド・テスト・実機確認を未確認事項として明示し、CI とユーザー環境へ委ねることを案件完了の条件にしています。単体テストと CI の合格を記録したあと、SCM と systemd の実連携はユーザー環境の確認として残しています。WSL や CI のコンテナーでは systemd が動きません。
- **継続作業での経緯と対処**: 2026-12-05 に継続案件 `261205-systemd-live-verification` (全体管理文書 `261205-systemd-live-verification-overview.md`) で検討を開始しました (状態: 検討中。systemd の部分。次のイテレーションに向けて検討文書を先行して作成し、確認項目の回答待ちです)。 2026-12-05 12:40 に全 11 問の回答に基づく方針を合意し、最終仕様 `261205-systemd-live-verification-design.md` を作成しました (状態: 対応中。最終仕様の承認待ち)。合意した方針: systemd の部分は、公開 API を呼ぶ確認用プログラムを `cplat-verify-*` の名前で `install` して確認し、手順と結果を `app/cplat/docs/service-systemd-manual-verification.md` (新設) に載せます。Windows の SCM の部分は、この継続案件の対象外とし、この項目に残します。 2026-12-07 に WSL の systemd 239 で S1 (生成した unit の install、start、OOMScoreAdjust、reload、stop、uninstall) を確かめ、合格しました。結果は手順書 `app/cplat/docs/service-systemd-manual-verification.md` の S1 に記録しました。Windows の SCM の部分は、継続案件の残課題一覧 `261205-systemd-live-verification-backlog.md` の BL-004 へ転記しました。

### 影響範囲とリスク

- **影響対象**: `app/cplat` のサービス基盤 (`cplat/service/service.h`) と、その API を呼ぶ `service-sample`。Windows では SCM に登録する `service-sample.exe`、Linux では `install` が生成する systemd の unit です。
- **放置した場合のリスク**: 登録、起動、停止、解除、自動再起動、`PRESHUTDOWN` の猶予、watchdog、`StartLimit`、`OOMScoreAdjust`、UAC 昇格が、実在のサービス管理と一致しているかは未確認のままです。不一致があっても、合格済みの単体テストと CI では検出されません。

### 推奨される対応策

- **恒久対応案**: cplat の docs か service-sample の README に確認手順を書きます。その手順で、Windows の SCM と、systemd が動く Linux を一度確かめます。Linux は、実機か、systemd が有効な仮想マシンを使います。確認した結果を記録します。
- **参考情報**:
    - 全体管理文書の受入条件 (4): [対象成果物と合意版](../past/261127-service-commonization-overview.md#対象成果物と合意版)
    - 残る未確認事項: [反映と検証の記録](../past/261127-service-commonization-overview.md#反映と検証の記録)
    - 最終仕様の確認範囲: [CI・ユーザー環境へ委ねる確認範囲](../past/261127-service-commonization-design.md#ciユーザー環境へ委ねる確認範囲)、[受入条件](../past/261127-service-commonization-design.md#受入条件)
    - 手順の記載先の候補: [service-sample の README](../../../../service-sample/prod/src/cmd/service-sample/README.md)、[service-sample の app README](../../../../service-sample/README.md)、[cplat の文書入口](../../README.md)
    - 確認対象の仕様: [サービス イベント](../../service-events.md)、[systemd の OOM killer 対策](../../systemd-oomkiller-advisory.md)

### 着手前の調査 (2026-12-03)

- **前提の確認結果**:
    - 有効です。SCM と systemd の実連携の確認は、後続の `261130-cplat-account-session-overview.md` でも未着手として参照されています。Windows の登録の実装は、`prod/libsrc/cplat/service/service_windows.c` でサービスの作成に SCM の権限を要求します。
    - 補正: 本項目の「WSL や CI のコンテナーでは systemd が動かないため」は、この WSL には当てはまりません。この WSL (Oracle Linux 8.10) では systemd 239 が PID 1 で動き、パスワードなしの `sudo` が使えます (GNOME のセッションはありません)。ユーザーが `sudo` の利用を許可しているのは、テスト用のユーザーや systemd のユニットの作成と後片付けに限ります。Linux 側の実連携は、systemd が有効な別の仮想マシンを用意しなくても、この WSL で確認できます。CI のコンテナーで systemd が動かない点は変わりません。
    - Windows は管理者権限なし、ドメイン未参加、別の一般ユーザーなしの 10.0.26300 だけです。SCM への登録、起動停止、自動再起動、`PRESHUTDOWN` を一連で完遂できません。
- **`app/general` の過去の記録との関係**:
    - `app/general/docs/prompts/past/261123-remaining-backlog-items-backlog.md` の BL-014 (systemd 239 の D-Bus の呼び出しとインヒビター fd)、BL-015 (停止の後に届いた通知の扱い)、BL-016 (unit の起動回数の制限)、BL-017 (Windows の制御ハンドラーの直列実行)、BL-022 (イベント監視スレッドの起動失敗と watchdog)、BL-023 (切り離したイベント監視スレッドの異常終了)、BL-027 (`sd_notify()` のブロックと通知の直列化) は、この BL-001 と内容が重なります。いずれも確認対象のコードは、`service-sample` から `app/cplat` のサービス基盤 (`prod/libsrc/cplat/service/service_linux.c`、`service_linux_events.c`、`service_windows.c`) へ移っています。記録にある `service-sample_linux*.c` のパスは、もう存在しません。
    - 重なり方: BL-001 の Linux の操作 (`install`、`start`、`reload`、`stop`、watchdog、`StartLimit`、`uninstall`) の一部が、BL-016 (`StartLimit`)、BL-022 (watchdog)、BL-014 と BL-015 と BL-023 と BL-027 (systemd との通知と D-Bus の経路) の確認に当たります。Windows の操作は BL-017 (制御ハンドラー) と同じ実機の条件を必要とします。
    - 扱い: BL-001 を、実機の環境と手順をそろえる包括の項目とし、上記の個別の項目は、その手順の中で個別に判定します。実験環境が共通なので、1 回の実機作業にまとめます。`app/general` 側の移管は別の担当が行います。
- **対策の選択肢**:
    - A: 管理可能な Windows と、systemd が有効な Linux を用意し、実連携を確認する。
    - B: 現環境で手順、期待結果、通常ユーザーの失敗の経路を整え、実連携の残件を明示する。
    - C: Linux の実連携をこの WSL で先に完了させ、Windows の SCM は環境の確保を待つ。
- **推奨案**: C。Linux は、この WSL の systemd で今すぐ確認できます。Windows は B の準備 (手順と期待結果) を進め、管理者権限のある環境が得られた時点で A として完了します。
- **着手前に確認する事項**:
    - (1) Linux の確認で `install` を使ってよいか。`install` は `/etc/systemd/system` へ unit を書くため、後片付け (`uninstall` と `daemon-reload` の確認) まで 1 回の作業として行います。推奨は、テスト用のユニット名を使い、`uninstall` の後に残留がないことを確認することです。`systemd-run` による一時的な unit は、生成した unit の確認にはならないため、補助に留めます。
    - (2) 停止と再起動を伴う確認 (`PRESHUTDOWN`、再起動後の自動起動) を、この環境で行ってよいか。推奨は、WSL 全体の再起動を伴う確認を行わず、Windows の検証機を確保してから行うことです。
    - (3) Windows の検証環境を、管理者権限のある別の機器にするか、手動実行 (`workflow_dispatch`) だけの CI のジョブにするか。後者を使う場合は、結果を「ランナー上の Windows で確認」と明記して受け入れます。
- **検証の環境と方法**:
    - Linux: この WSL で、`sudo` で `service-sample install` を実行し、生成した unit、`systemctl start`、`reload` (`SIGHUP`)、`stop`、watchdog、`StartLimit` (`start-limit-hit` と `reset-failed`)、`OOMScoreAdjust`、`uninstall` を確認します。`systemctl status` と `journalctl` で結果を保存し、確認の後に unit の残留を点検します。通常実行や mock の成功を、実連携の確認済みとは扱いません。
    - Windows: 現在の権限では、サービスの登録、起動停止、自動再起動、`PRESHUTDOWN` を完遂できません。通常ユーザーの失敗の経路 (UAC の昇格の拒否、権限不足のエラー) の確認までを、現環境の範囲とします。

### 着手前の調査の追記 (2026-12-05)

継続案件の検討文書の作成に伴う読み取りの調査です (ルート 6284ce14 の作業ツリー)。対策や検証を実行した結果ではありません。

- systemd の部分の関数の位置と環境の確認結果は、`../../../../general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` の BL-004、BL-005、BL-006、BL-011、BL-012 の追記 (2026-12-05) に記載しました。
