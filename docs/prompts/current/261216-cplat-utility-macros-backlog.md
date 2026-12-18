<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-19 08:11:00 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261216-cplat-utility-macros-overview.md`、`261216-cplat-utility-macros-design.md`、`261216-cplat-utility-macros-discussion.md`、`261216-cplat-utility-macros-lightadr.md` (削除あり)
下流文書: (この残課題一覧を対策する継続作業の生成物パスを追記。未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。「整理状態」が「随時追記中」なら第 3 ゲート前に整理します。残課題を対策する場合は新規案件として開始し、このファイルは削除せず継続作業の進行に合わせて随時更新します。
-->

# 261216 cplat 便利マクロ 残課題一覧

## 案件の識別

案件名: cplat 便利マクロ  
作成日: 2026-12-19  
整理状態: 随時追記中

## 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | testfw の printf 系の mock のトレースの null の参照 | 作業中摘出 | 中 | 未着手 |

## BL-001 testfw の printf 系の mock のトレースの null の参照

### 概要と問題点

- **現状の事象**: `framework/testfw/libsrc/mock_libc/` の `mock_printf.cc`、`mock_fprintf.cc`、`mock_vfprintf.cc` は、`allocvprintf` が失敗して `str` が `nullptr` のときも、トレースが有効 (`getTraceLevel() > TRACE_NONE`) なら `strlen(str)` を呼びます。また、`malloc` の結果を確かめる前に `memcpy(trimmed_str, str, len + 1)` を実行します。MSVC の `/analyze` は `mock_printf.cc` で C6387 を 3 件出します。
- **本来あるべき姿**: `str` が `nullptr` のときはトレースの出力を飛ばし、`malloc` の結果を確かめてから複写します。

### 経緯と見送り理由

- **摘出契機**: WBS 4.8 で、Windows 側のセッションが `mock_printf.cc` を `/analyze` でコンパイルして見つけました。同じ形の `mock_fprintf.cc` と `mock_vfprintf.cc` は、コードを読んで確かめました。
- **今回の見送り理由**: この案件の前からある不具合で、属性と便利マクロの範囲外です。
- **継続作業での経緯と対処**: なし。

### 影響範囲とリスク

- **影響対象**: testfw の printf 系の mock を使うすべてのテスト。
- **放置した場合のリスク**: メモリー不足などで `allocvprintf` か `malloc` が失敗し、トレースが有効だと、テストの実行ファイルが null の参照で異常終了します。

### 推奨される対応策

- **恒久対応案**: 3 つのファイルで、トレースの出力を `str != nullptr` のときだけ行い、`malloc` の結果を確かめてから `memcpy` します。共通の処理を 1 つの補助関数にまとめることも検討します。
- **参考情報**: `framework/testfw/libsrc/mock_libc/mock_printf.cc` の 30 行と 43 行から 48 行。
