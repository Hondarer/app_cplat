<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-26 23:06:38 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53UCcynRuFpvpHwADCx
稼働 OS: Linux (WSL)
上流文書: `261226-cplat-service-suspend-overview.md`、`261226-cplat-service-suspend-design.md`、`261226-cplat-service-suspend-discussion.md`、`261226-cplat-service-suspend-lightadr.md` (削除あり)
下流文書: (この残課題一覧を対策する継続作業の生成物パスを追記。未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261226 休止からの復帰とサービスの実機検証 残課題一覧

## 案件の識別

案件名: 休止からの復帰とサービスの実機検証  
作成日: 2026-12-26  
整理状態: 整理済み

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| [BL-001](#bl-001-windows-の異常終了の値が終了コード-1-に変わる) | Windows の異常終了の値が終了コード 1 に変わる | 作業中摘出 | 低 | 未着手 |

## BL-001 Windows の異常終了の値が終了コード 1 に変わる

### 概要と問題点

- **現状の事象**: Windows で、子プロセスの終了コードが `INT_MAX` を超えると、cplat は `EXIT_FAILURE` (1) に変えて返します。異常終了の値 (アクセス違反の `0xC0000005`、DLL の初期化の失敗の `0xC0000142` など) は、すべて 1 になります。この動作は、公開ヘッダーにも機能仕様にも書かれていません。
- **本来あるべき姿**: 利用者が、プログラムが 1 を返した場合と、OS が異常終了させた場合を区別できること。少なくとも、値が変わることが公開ヘッダーから分かること。

### 経緯と見送り理由

- **摘出契機**: 受入条件 8 の確認で、SSH のセッションから起動した子が `0xC0000142` で終わり、cplat では 1 と表示されたため発見
- **今回の見送り理由**: 休止とサービスの監視とは別の問題で、公開 API の変更を伴う可能性があるため

### 影響範囲とリスク

- **影響対象**: `app/cplat/prod/libsrc/cplat/runtime/process.c` の Windows の終了コードの取得、`cplat_process_wait()` と `cplat_process_run_sync()` などの利用者
- **放置した場合のリスク**: 子の異常終了の原因を、終了コードから調べられません。

### 推奨される対応策

- **恒久対応案**: 異常終了の値を取得する方法を、Linux のシグナルによる終了の扱いと合わせて設計します。それまでは、値が変わることを `process.h` に書きます。
- **参考情報**: [GetExitCodeProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess)
