<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-20 17:01:59 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: `261205-systemd-live-verification-overview.md` (全体管理文書)、`261205-systemd-live-verification-design.md` (最終仕様)、`261205-systemd-live-verification-discussion.md` (検討用 Markdown)、`261205-systemd-live-verification-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。 推進計画 (261211-remaining-backlog-plan): `../../../../general/docs/prompts/current/261211-remaining-backlog-plan-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (最終仕様)。 継続案件 261220-lab-vm-verification (BL-002、BL-003、BL-004): `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md` (全体管理文書)、`../../../../general/docs/prompts/current/261220-lab-vm-verification-discussion.md` (検討用 Markdown)、`../../../../general/docs/prompts/current/261220-lab-vm-verification-lightadr.md` (簡易 ADR)。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。上流文書が存在する場合は、各課題の背景と見送りの判断を上流文書で確認します。存在しない場合は、この文書を単体の残課題一覧として扱います。
-->

# 261205 systemd の実機確認 残課題一覧

## 案件の識別

案件名: `261205-systemd-live-verification`  
作成日: `2026-12-07`  
整理状態: 整理済み

この文書は、作業中に判明したものの今回は対策しなかった問題点と、対策元から引き継いだ未対処の項目を記録します。作業の完了後に再構築して整理しました。

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | S7 の gdb のノンストップ モードによる確認の不成立 | 作業中摘出 | 中 | 未着手 |
| BL-002 | S2 の start-limit-hit が systemd 239 で示されない | 作業中摘出 | 低 | 未着手 (systemd 252 でも同じ事象を確認済み。合否の指標の見直しは未着手) |
| BL-003 | 実機でのサスペンドとシャットダウンの取り消しでのインヒビター ロックの確認 | 過去 backlog からの転記 | 低 | 検討中 (継続案件 261220-lab-vm-verification) |
| BL-004 | Windows の SCM でのサービス基盤 API の実機確認 | 過去 backlog からの転記 | 中 | 検討中 (継続案件 261220-lab-vm-verification) |

## BL-001 S7 の gdb のノンストップ モードによる確認の不成立

### 概要と問題点

- **現状の事象**: 最終仕様は、S7 (イベント監視スレッドの回収の期限の超過) を、`gdb` のノンストップ モードでイベント監視スレッドだけを止めて確かめると定めています。2026-12-07 の確認で、ノンストップ モードでは接続の直後にほかのスレッドの停止の通知が非同期に届き、スクリプトの `continue` がその通知で戻ったため、プロセスの終了まで待てませんでした。試験用のプロセスでは、detach の後に gdb が受けた SIGTERM が失われ、プロセスが停止 (T) のまま残る事象も起きました。
- 委譲先は、オール ストップ モードと `set scheduler-locking on` に切り替えて S7 を実施しました (停止の要求から 30.12 秒で status=6/ABRT とトレースの記録、90 秒の経路は 90.04 秒で stop-sigterm timed out と SIGKILL)。簡易 ADR の LADR-013 (代わりの方法はエージェントの判断で切り替えず、別の案件として合意を得る) により、この結果は参考の観察とし、S7 は未確認として残します。
- **本来あるべき姿**: 合意した方法で S7 を確かめるか、確かめる方法の変更を合意したうえで結果を確定させること。

### 経緯と見送り理由

- **摘出契機**: 作業 4.8 (S7) の実施中に発覚しました。
- **今回の見送り理由**: LADR-013 の決定により、方法の切り替えはこの案件の中で扱いません。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) の案件 P14 に割り当てました (状態: 未着手)。

### 影響範囲とリスク

- **影響対象**: 棚卸しの BL-012 (イベント監視スレッドの回収の期限) の実機での確認。手順書の S7。
- **放置した場合のリスク**: 回収の期限を過ぎた場合の終了の経路 (SIGABRT と、systemd の stop-sigterm の期限による SIGKILL) が、合意した方法では確かめられていないままになります。

### 推奨される対応策

- **恒久対応案**: オール ストップ モードと `set scheduler-locking on` による方法を、S7 の確かめる方法として合意する別の案件を立て、参考の観察 (scratchpad の results.md の S7) を手順書の S7 に反映します。
- SIGABRT の終了がコア ダンプとして記録されない件 (`DefaultLimitCORESoft=0`) は、最終仕様の「未確認の事項」のとおり、観察した事実として手順書に記録します。

## BL-002 S2 の start-limit-hit が systemd 239 で示されない

### 概要と問題点

- **現状の事象**: 最終仕様は、S2 (起動回数の制限) の合否を、止まった状態で `systemctl show -p Result` が `start-limit-hit` を示すことで判定すると定めています。2026-12-07 に WSL の systemd 239 で確かめたところ、`Result` は `exit-code` のままでした。止まった時点は最初の起動から約 26 秒 (期待は約 20 秒) で、6 回目の起動の要求のときに journal へ `Start request repeated too quickly.` が記録されました。止まった状態での起動の拒否と、`reset-failed` の後の受け付けは期待どおりでした。
- **本来あるべき姿**: 対象の systemd の版で観察できる指標によって、起動回数の制限の動作を判定できること。

### 経緯と見送り理由

- **摘出契機**: 作業 4.3 (S2) の実施中に発覚しました。
- **今回の見送り理由**: 合否の指標の変更は最終仕様の変更に当たり、簡易 ADR の LADR-013 により、この案件の中では切り替えません。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) の案件 P14 に割り当てました (状態: 未着手)。 2026-12-20 17:01: 推進計画の順序を待たずに、継続案件 261220-lab-vm-verification (全体管理文書 `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md`) で、4 台の検証機での確認として検討を開始しました (状態: 検討中)。この案件で行うのは、S2 の systemd 252 での観察と結果の記録です。合否の指標の変更の合意は、この案件の決定に含まれていません。 2026-12-21 20:38: 継続案件 261220-lab-vm-verification の G4 で、Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252) で S2 を実施しました。systemd 239 と同じく、止まった状態の `Result` は `exit-code` のまま (`NRestarts=5`) で、`Start request repeated too quickly.` は最初の起動から約 26.2 秒に記録されました。拒否と `reset-failed` の後の受け付けは合格です。結果は systemd の実機検証手順の「結果の記録」に記録しました。この案件の作業 (観察と記録) は終わり、合否の指標の見直しは未着手のまま残します (状態: 未着手)。

### 影響範囲とリスク

- **影響対象**: 手順書の S2 の期待する結果と、棚卸しの BL-006 の完了の判定。
- **放置した場合のリスク**: systemd 239 の環境で S2 の手順を実施すると、制限の動作が正しくても不合格と判定されます。

### 推奨される対応策

- **恒久対応案**: `start-limit-hit` が `Result` に出る systemd の版を一次資料で確かめ、239 では journal の `Start request repeated too quickly.` を指標にするなど、版ごとの判定の基準を合意して手順書を改めます。

## BL-003 実機でのサスペンドとシャットダウンの取り消しでのインヒビター ロックの確認

### 概要と問題点

- **現状の事象**: インヒビター ロックの、サスペンドの開始での解放と復帰での再取得、シャットダウンの取り消しでの再取得は、専用のバス上の偽の logind が送るシグナルの模擬 (S5 の (4)) でだけ確かめています。WSL では実際のサスペンドが起きないためです。
- **本来あるべき姿**: 実機の Linux で、実際のサスペンドと復帰、シャットダウンの予約と取り消しを行い、ロックの解放と再取得を確かめてあること。

### 経緯と見送り理由

- **摘出契機**: 過去 backlog からの引き継ぎ (`app/general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` の BL-004 の (4))。
- **今回の見送り理由**: 最終仕様で、WSL では実際のサスペンドを再現せず、シグナルの模擬で代替すると合意したためです。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) で機材待ちとしました。実際のサスペンドができる Linux の実機または仮想マシンが用意できた時点で着手します (状態: 未着手 (機材待ち))。 2026-12-20 17:01: 推進計画の順序を待たずに、継続案件 261220-lab-vm-verification (全体管理文書 `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md`) で、4 台の検証機での確認として検討を開始しました (状態: 検討中)。 2026-12-20 18:07: 継続案件 261220-lab-vm-verification ([全体管理文書](../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md)) で、実際のサスペンド (`systemctl suspend`) とシャットダウンの予約と取り消し、および `Save-VM` と復元でのインヒビター ロックを確かめることに決まりました。恒久対応案と異なり、手順書の S5 の (4) に実際のサスペンドの手順を加えず、手順書の「結果の記録」にもこの確認の結果を書きません。手順と結果は、その案件の文書 (全体管理文書の「反映と検証の記録」) に残し、案件の完了後に past に保持します。同じ手順書の S2 (BL-002) の systemd 252 での観察の結果は、手順書に手順があるため、手順書の「結果の記録」にも書きます (状態: 検討中)。

### 影響範囲とリスク

- **影響対象**: `app/cplat/prod/libsrc/cplat/service/service_linux_events.c` のインヒビター ロックの処理。
- **放置した場合のリスク**: 実際の logind が送るシグナルの順序や時刻が模擬と異なる場合の不具合を見逃します。

### 推奨される対応策

- **恒久対応案**: systemd が有効な実機または仮想マシンで、手順書 `app/cplat/docs/service-systemd-manual-verification.md` の S5 の (4) を、実際のサスペンド (`systemctl suspend`) とシャットダウンの予約と取り消しで実施し、結果を手順書の「結果の記録」へ加えます。

## BL-004 Windows の SCM でのサービス基盤 API の実機確認

### 概要と問題点

- **現状の事象**: サービス基盤 API の Windows の SCM との実機確認 (`service-sample.exe` の `install` (UAC 昇格を含む)、`sc start`、`sc stop`、`sc qfailure`、`PRESHUTDOWN` の猶予、`uninstall`) が未実施です。
- **本来あるべき姿**: Windows の SCM で上記の操作を一度実行し、手順と結果を記録してあること。

### 経緯と見送り理由

- **摘出契機**: 過去 backlog からの引き継ぎ (`261130-cplat-service-backlog.md` の BL-001 の Windows の部分)。
- **今回の見送り理由**: 簡易 ADR の LADR-011 により、Windows の SCM の確認はこの案件の対象外としました。管理者権限が要ります。
- **継続作業での経緯と対処**: 2026-12-11: 推進計画 (261211-remaining-backlog-plan) の案件 P15 に割り当てました (状態: 未着手)。 2026-12-20 17:01: 推進計画の順序を待たずに、継続案件 261220-lab-vm-verification (全体管理文書 `../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md`) で、4 台の検証機での確認として検討を開始しました (状態: 検討中)。 2026-12-20 18:07: 継続案件 261220-lab-vm-verification ([全体管理文書](../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md)) で、cmk-lab3 (Windows の VM) で確かめることに決まりました。恒久対応案と異なり、systemd の手順書と対になる SCM の手順書を新設せず、残課題にも起票しません。手順と結果は、その案件の文書 (全体管理文書の「反映と検証の記録」) に残し、案件の完了後に past に保持します (状態: 検討中)。

### 影響範囲とリスク

- **影響対象**: `app/cplat/prod/libsrc/cplat/service/service_windows.c` と `service-sample`。
- **放置した場合のリスク**: SCM との実連携 (自動再起動の設定、事前シャットダウンの猶予) の不具合を見逃します。

### 推奨される対応策

- **恒久対応案**: 管理者権限のある Windows で確認する継続案件を立て、systemd の手順書と対になる手順書を作って結果を記録します。
