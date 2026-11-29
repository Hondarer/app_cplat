<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-11-30 07:36:47 JST
最終更新エージェント: grok / セッション ID: 01a2296e-a69b-7552-814f-2fefc65532fa
稼働 OS: Linux (WSL)
上流文書: `../past/261127-service-commonization-overview.md` (全体管理文書)、`../past/261127-service-commonization-design.md` (最終仕様)。いずれも削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。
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
| [BL-001](#bl-001-サービス基盤-api-の実機での動作確認) | サービス基盤 API の実機での動作確認 | 作業中摘出 | 中 | 未着手 |

## BL-001 サービス基盤 API の実機での動作確認

### 概要と問題点

- **現状の事象**: 案件 `261127-service-commonization` の受入条件 (4) で未確認事項として残した、OS のサービス管理との実機確認が未実施です。単体テストと CI (Linux の 3 環境と Windows) は合格しています。未確認の操作は次のとおりです。
    - Windows の SCM: `service-sample.exe` の `install` (UAC 昇格を含む)、`sc start`、`sc stop`、`sc qfailure` (自動再起動の設定)、`PRESHUTDOWN` の猶予、`uninstall`。
    - systemd が動く Linux: `install` で生成した unit、`systemctl start`、`reload` (`SIGHUP`)、`stop`、watchdog、`StartLimit`、`OOMScoreAdjust`、`uninstall`。WSL や CI のコンテナーでは systemd が動かないため、実機か、systemd が有効な仮想マシンが必要です。
- **本来あるべき姿**: Windows の SCM と、systemd が有効な Linux で、上記の操作を一度実行し、結果を記録してあること。

### 経緯と見送り理由

- **摘出契機**: 作業中摘出 (受入条件の未確認事項からの起票)。全体管理文書の [対象成果物と合意版](../past/261127-service-commonization-overview.md#対象成果物と合意版) にある受入条件 (4) と、[反映と検証の記録](../past/261127-service-commonization-overview.md#反映と検証の記録) の残る未確認事項です。最終仕様は [CI・ユーザー環境へ委ねる確認範囲](../past/261127-service-commonization-design.md#ciユーザー環境へ委ねる確認範囲) に、Windows SCM と systemd が有効な Linux での `install` / `start` / `reload` / `stop` / `uninstall` を置いています。ユーザー環境へ委ねる判断は [Q-013](../past/261127-service-commonization-discussion.md#q-013-検証範囲と-windows-確認の扱い) と [LADR-013](../past/261127-service-commonization-lightadr.md#ladr-013-検証範囲と-windows-確認の扱い) です。
- **今回の見送り理由**: 受入条件 (4) は、ワークスペース全体テストと Windows 側のビルド・テスト・実機確認を未確認事項として明示し、CI とユーザー環境へ委ねることを案件完了の条件にしています。単体テストと CI の合格を記録したあと、SCM と systemd の実連携はユーザー環境の確認として残しています。WSL や CI のコンテナーでは systemd が動きません。
- **継続作業での経緯と対処**: 未着手。継続作業は開始していません。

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
