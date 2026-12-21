<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-21 17:33:39 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-pam-verification-overview.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-discussion.md`、`261220-cplat-account-pam-verification-lightadr.md` (削除あり)
下流文書: (未作成)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261220 cplat の資格の API の公開面の整理 残課題一覧

## 案件の識別

案件名: cplat の資格の API の公開面の整理  
作成日: 2026-12-20  
整理状態: 随時追記中

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | Linux で ID の切り替えに失敗した子の errno を親へ返さない | 検討時見送り | 低 | 未着手 |

## BL-001 Linux で ID の切り替えに失敗した子の errno を親へ返さない

### 概要と問題点

- **現状の事象**: Linux で、トークンを指定して別ユーザーとして子プロセスを起動するとき、子が ID の切り替え (補助グループ、gid、uid の設定) に失敗すると、標準エラー出力に失敗した関数名と errno を書いて、終了コード 127 で終わります。親の起動の関数は成功を返し、失敗の理由 (errno) は終了コードからは分かりません。
- **本来あるべき姿**: 子での切り替えの失敗を、起動の関数の戻り値と詳細 (`cplat_error`) で親が受け取れること。

### 経緯と見送り理由

- **摘出契機**: 前提検討時に見送り (最終仕様の「作業の順序と受入条件」の 6 で、本案件の範囲外と定めた)。
- **今回の見送り理由**: スコープ外。本案件は資格の API の公開面の整理で、子から親へ失敗を伝える仕組み (close-on-exec のパイプなど) の追加は別途設計が必要です。
- **継続作業での経緯と対処**: (未着手)

### 影響範囲とリスク

- **影響対象**: `prod/libsrc/cplat/runtime/process.c` の Linux の起動経路と、トークンを指定して起動する利用側。
- **放置した場合のリスク**: 利用側は、終了コード 127 が切り替えの失敗か、実行ファイルが見つからない場合かを区別できず、標準エラー出力を読まないと原因が分かりません。

### 推奨される対応策

- **恒久対応案**: fork の後、exec の前の子から、close-on-exec のパイプで errno と失敗した段階を親へ書き、親は exec の成否をパイプの EOF で判定して、失敗なら子を回収して `cplat_error` に errno を載せて返します。fork の子の契約 (async-signal-safe の範囲) に従います。
- **参考情報**: `261220-cplat-account-pam-verification-design.md` の「runtime/processTest の起動経路と入力検査」の節
