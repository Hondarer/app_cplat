<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-26 22:47:56 JST
最終更新エージェント: claude code (Opus 5.5、委譲先のサブエージェント) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-fork-child-contract-overview.md`、`261220-cplat-fork-child-contract-design.md`、`261220-cplat-fork-child-contract-discussion.md`、`261220-cplat-fork-child-contract-lightadr.md` (削除あり)
下流文書: `261226-cplat-service-suspend-overview.md` (全体管理文書。未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261220 cplat の fork 子契約と残課題 残課題一覧

## 案件の識別

案件名: cplat の fork 子契約と残課題  
作成日: 2026-12-21  
整理状態: 整理済み

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| [BL-001](#bl-001-付録の-cplatverify-の-service-events-と-m9-の手順の実機での未確認) | 付録の cplatverify の service-events と M9 の手順の実機での未確認 | 検討時見送り | 中 / 中 | 完了 (M9 は 2026-12-22 に両 OS で合格。継続案件 261220-lab-vm-verification) |
| [BL-002](#bl-002-processtest-の-windows-専用の区間に残る共通の補助と同じ補助関数) | processTest の Windows 専用の区間に残る共通の補助と同じ補助関数 | 作業中摘出 | 低 / 低 | 未着手 |
| [BL-003](#bl-003-fork-の子の契約の公開の経路を直接確かめるテストの不足) | fork の子の契約の公開の経路を直接確かめるテストの不足 | 作業中摘出 | 低 / 低 | 未着手 |

## BL-001 付録の cplatverify の service-events と M9 の手順の実機での未確認

### 概要と問題点

- **現状の事象**: `app/cplat/docs/account-session-manual-verification.md` の M9 を、個別 app (service-sample) から付録の検証用プログラム `cplatverify` の `service-events` サブコマンドへ置き換えました。付録のソース (`service-events` の分岐とイベントを書くコールバック) は文書の中のコードであり、ビルドも実行もしていません。M9 の新しい手順 (Windows のサービス `cplatverify-events` の登録と監視、Linux の `systemd-run --unit=cplatverify-events` による起動と監視、出力ファイルの行 `service_event: type=... session=... user=...` による判定) も、実機で通していません。
- **本来あるべき姿**: 付録のソースが Windows (MSVC) と Linux (GCC) でビルドでき、M9 の手順どおりにログオン、ログオフ、切断と再接続、ロックとロック解除のイベントが、セッション識別子とユーザーを伴って出力ファイルに出ることを、実機で確かめていること。

### 経緯と見送り理由

- **摘出契機**: 前提検討時に見送り。最終仕様の受入条件に「手動の M9 の実機検証は本案件では実施しません」と定めました ([Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲) の案 A)。
- **今回の見送り理由**: M9 は、サービスとして動くプロセス、別のユーザーのログオン、リモート デスクトップの切断と再接続を必要とし、WSL と管理者権限のない Windows のセッションでは実施できません。
- **継続作業での経緯と対処**: M9 を含む W14 の手動の検証は、`app/general/docs/prompts/current/261220-lab-vm-verification-overview.md` の案件 (4 台の検証機での確認) が対象にしています。同案件は既存の手順書の手順で確かめる方針のため、変更後の M9 の手順 (`service-events`) で実施されます。

### 影響範囲とリスク

- **影響対象**: `app/cplat/docs/account-session-manual-verification.md` の付録のソース、M9 の手順と判定、後始末の手順。
- **放置した場合のリスク**: 付録のソースにコンパイルの誤りや、イベントの書き出しの誤りがあると、検証機での M9 が手順の不具合で止まり、cplat のサービスのイベントの不具合と区別しにくくなります。

### 推奨される対応策

- **恒久対応案**: `261220-lab-vm-verification` の W14 の M9 の前に、付録のソースを両 OS でビルドし、`service-events` の起動と停止だけを先に確かめます。手順の誤りが見つかった場合は、`account-session-manual-verification.md` の付録と M9 の手順を直します。
- **参考情報**: 最終仕様の「account-session の手動検証を cplat 単独で完結させる変更」、[LADR-004](261220-cplat-fork-child-contract-lightadr.md#ladr-004-account-session-の検証用サービス)、`app/cplat/docs/prompts/current/261130-cplat-account-session-backlog.md` の BL-002。

### 継続作業での経緯と対処

- 2026-12-26: [261226-cplat-service-suspend](261226-cplat-service-suspend-overview.md) の調査で、M9 の実機での確認が 2026-12-22 に両 OS で合格していることを確かめました。根拠は `app/cplat/docs/account-session-manual-verification.md` の「結果の記録」です。Linux の確認は、付録のプログラムに `cplat_service_prepare_run()` を加えた複製で行いました。付録そのものの修正は、`261220-lab-vm-verification` の BL-004 で扱います。

## BL-002 processTest の Windows 専用の区間に残る共通の補助と同じ補助関数

### 概要と問題点

- **現状の事象**: `app/cplat/test/src/libcplatTest/runtime/processTest/processTest.cc` は、中継の 4 シナリオを両 OS 共通の役と補助 (`helper_*`、7289 行以降) へ統合しました。一方、Windows 専用の区間 (4812 行から 7281 行) の 6348 行以降には、共通の補助と本体が同じ補助が残っています。
    - 役の接頭辞の定数: `kWindowsRolePrefix` (6348 行) と `kHelperRolePrefix` (7289 行)。値はどちらも `"--cplat-process-test-role="`
    - argv の構造体と組み立て: `windows_argv` (6380 行) と `helper_argv` (7307 行)、`windows_build_argv()` (6402 行) と `helper_build_argv()` (7314 行)
    - 役の引数: `windows_role_arg()` (6424 行) と `helper_role_arg()` (7336 行)
    - 自身の実行ファイルのパス: `windows_self_path()` (6430 行) と `helper_self_path()` (7342 行)
    - 子孫の管理の起動の設定: `windows_managed_options()` (6800 行) と `helper_managed_options()` (7423 行)
- **本来あるべき姿**: Windows 専用のテスト (`probe`、`output`、`parent-timeout` の役と、それを使うテスト) も共通の補助を使い、同じ処理が 1 か所にだけあること。

### 経緯と見送り理由

- **摘出契機**: 第 3 ゲート前の受入条件の照合で、`processTest.cc` を確かめた際に発見しました。
- **今回の見送り理由**: 最終仕様が共通化の対象としたのは中継の 4 シナリオだけで、Windows 専用のテストの補助は変更の範囲に含まれていません。受入条件 (中継の 4 シナリオが両 OS 共通の役で動作する) は満たしています。

### 影響範囲とリスク

- **影響対象**: `processTest.cc` の Windows 専用の区間のテスト (`ManagedRunSyncLeavesNoGrandchildAfterTimeout` から `ManagedRunSyncRequestsTerminationAndLetsChildCleanUp` までの、Windows の自己再起動を使うテスト)。
- **放置した場合のリスク**: 製品の振る舞いには影響しません。役の引数の形や argv の組み立てを変える際に片方だけを直すと、Windows 専用のテストだけが補助のプロセスを起動できなくなります。

### 推奨される対応策

- **恒久対応案**: Windows 専用の区間の 5 組の補助を削除し、呼び出し (18 か所) を `helper_*` と `kHelperRolePrefix` へ置き換えます。Windows のセッションで `processTest` の `make` と `make test` を実行し、件数 (63 件) が変わらないことを確かめます。
- **参考情報**: 最終仕様の「processTest の中継の 4 シナリオの共通化」、[LADR-002](261220-cplat-fork-child-contract-lightadr.md#ladr-002-死亡テストの方式とテストの構成)。

## BL-003 fork の子の契約の公開の経路を直接確かめるテストの不足

### 概要と問題点

- **現状の事象**: `exec` しない `fork()` の子の契約のうち、次の 2 つの経路は、公開関数の呼び出しで直接確かめるテストがありません。
    - `cplat_exit()` で終了した子が、親の終了コールバックと内部の後始末を呼ばないこと。`shutdownTest` の `test_forked_child_exit_skips_parent_callbacks_and_internal_cleanup` は `exit(0)` だけを確かめます。`cplat_exit()` は `app/cplat/prod/libsrc/cplat/runtime/shutdown.c` の 289 行以降で終了コードを記録してから `exit()` を呼ぶため、同じ経路を通ります。
    - 子孫の管理を有効にした `cplat_process_run_sync()` と `cplat_process_run_shell_sync()` が、子プロセスを起動せずに `CPLAT_ERR_UNSUPPORTED` を返すこと。`shutdownTest` の `test_forked_child_rejects_register_and_relay_even_when_lock_held` は内部関数 `cplat_internal_shutdown_relay_begin()` を確かめ、`app/cplat/prod/libsrc/cplat/runtime/process.c` の 4426 行から 4433 行は、その戻り値が `CPLAT_OK` 以外なら起動の前に返します。
- **本来あるべき姿**: 公開の契約 (`shutdown.h`、`process.h`、`prerequisites.md`) に書いた振る舞いを、公開関数の呼び出しで確かめるテストがあること。

### 経緯と見送り理由

- **摘出契機**: 第 3 ゲート前の受入条件の照合で、受入条件の 1 番目 (`exit()` と `cplat_exit()`、中継の対象の同期の実行) と既存のテストを突き合わせた際に発見しました。
- **今回の見送り理由**: 最終仕様の「テストの追加と期待する結果」は、`exit()` と内部関数 `cplat_internal_shutdown_relay_begin()` による確認を定めており、作業はそのとおりに完了しています。公開の経路は、コードの読み取りで同じ経路を通ることを確かめました。

### 影響範囲とリスク

- **影響対象**: `app/cplat/test/src/libcplatTest/runtime/shutdownTest` (Linux 専用の fork テスト)、または `processTest`。
- **放置した場合のリスク**: 現状の実装では不具合はありません。将来、`cplat_exit()` が `exit()` 以外の終了の経路を持つ変更や、`process.c` の中継の開始の順序を変える変更 (起動の後に中継を登録するなど) が入った場合に、契約違反をテストで検出できません。

### 推奨される対応策

- **恒久対応案**: `shutdownTest` の fork テストに、子で `cplat_exit(0)` を呼ぶ場合と、子で子孫の管理を有効にした `cplat_process_run_sync()` を呼んで `CPLAT_ERR_UNSUPPORTED` が返り、子プロセスが起動しないことを確かめる場合を加えます。`processTest` は mock を使わない実プロセスのテストであるため、後者は `processTest` に置く方法も比較します。
- **参考情報**: 最終仕様の「受入条件」の 1 番目と「テストの追加と期待する結果」、[LADR-001](261220-cplat-fork-child-contract-lightadr.md#ladr-001-fork-の子の契約)。
