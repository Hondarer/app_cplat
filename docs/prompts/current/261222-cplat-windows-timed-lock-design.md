<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-22 22:00:26 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261222-cplat-windows-timed-lock-overview.md`、`261222-cplat-windows-timed-lock-discussion.md`、`261222-cplat-windows-timed-lock-lightadr.md` (削除あり)
下流文書: `261222-cplat-windows-timed-lock-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はその `← **CURRENT**` から再開します。
-->

# 261222 cplat Windows の期限付きロック 最終仕様

## 目的

期限を付けてロックを待つ利用側が、期限までに空いたロックを取得できるようにします。Windows の実装は、残り時間の全部を 1 回で待つため、途中でロックが空いても取得できず、期限の後に時間切れを返します。

## 待ちと再試行の規則

期限付きの待ちは、次の順序を繰り返します。Windows と Linux で同じです。

1. 取得を試します。取得できたら成功を返します。
2. 期限 0 (待たない指定) なら、`CPLAT_ERR_BUSY` を返します。
3. 期限に達していれば、`CPLAT_ERR_TIMEOUT` を返します。
4. 残り時間と 1 ms の短いほうだけ待ち、1 に戻ります。

期限を確かめる前に必ず取得を試すため、最後に待っている間に空いたロックも取得できます。その場合は、期限を少し過ぎてから成功を返すことがあります。Windows の 1 ms の待ちは、OS の時計の刻みにより、既定で約 15.6 ms になることがあります。

```text
例: 期限 10 ms で待ち、3 ms 後にロックが空く場合
  Windows: 約 15.6 ms 後に成功を返す (修正の前は、約 15.6 ms 後に時間切れ)
  Linux  : 約 4 ms 後に成功を返す

例: 期限 1,000 ms で待ち、10 ms 後にロックが空く場合
  Windows: 約 15.6 ms 後に成功を返す (修正の前は、約 1,000 ms 後に時間切れ)
```

変えないこと: 期限 0 と無期限の動作、戻り値の種類、公開関数の引数。

## 対象

Table: 対象の関数

| ファイル | 関数 | 変更 |
| --- | --- | --- |
| `prod/libsrc/cplat/sync/sync_windows.c` | `cplat_local_lock_lock` (プロセス内のロック)、`app_lock_take` (プロセス間の読み書きロック)、`interprocess_lock_take` (プロセス間のロック) | 待つ長さを 1 ms 以下にし、上の順序にする。3 か所に重なっている期限の確認と待ちは、1 つの内部関数にまとめる |
| `prod/libsrc/cplat/sync/sync_linux.c` | `cplat_local_lock_lock`、`take_lock_file` (プロセス間の 2 種のロック) | 上の順序にする。待つ長さは変えない |
| 同上 | `cplat_thread_join` (スレッドの待ち合わせ) | 上の順序にする。Windows は、期限に達した時点の状態を OS が確かめるため、これで両 OS がそろう |

プロセス内の読み書きロックと条件待機は、OS の通知で起きるため、対象外です。待ちの精度の改善 (高分解能のタイマー) も対象外です。

## テスト

経過時間の上限では合否を決めず、戻り値と呼び出しの順序で判定します。

- **途中で空く場合** (3 種のロック、両 OS): 長い期限で待っている間にロックを空け、成功を返すこと。修正の前の Windows の実装では、時間切れになって失敗します。
- **最後の 1 回で取れる場合** (3 種のロック、両 OS。Linux はスレッドの待ち合わせも): 時計の mock で、待ちの後に期限を過ぎた状態を作り、その待ちの間に空いたロックを取得できること。修正の前の実装では、両 OS とも失敗します。
- **空かない場合**: 期限の後に `CPLAT_ERR_TIMEOUT` を返すこと。
- **期限 0**: 待たずに `CPLAT_ERR_BUSY` を返すこと。

時計の mock は、既存の `mock_cplat` の `cplat_monotonic_time_now` を使います。testfw に新しい mock は加えません。呼び出しの回数を定めた既存のテストは、新しい順序に合わせて直します。

## 永続的知見の反映

- `prod/include/cplat/sync/sync.h` の Doxygen コメントと `docs/functional-spec/sync.md`: 期限に達した時点でも取得できれば成功を返すことと、成功が期限より少し遅れる場合があることを記載します。
- `sync_windows.c` と `sync_linux.c` のコメント: 取得を期限の確認より先に行う理由を、現在の規則として記載します。

## 受入条件

| ID | 条件 |
| --- | --- |
| A-1 | Windows で、3 種のロックのそれぞれについて、期限までに空いたロックを取得できる |
| A-2 | Windows と Linux で、最後に待っている間に空いたロックを取得できる |
| A-3 | 空かない場合は `CPLAT_ERR_TIMEOUT`、期限 0 で取得できない場合は `CPLAT_ERR_BUSY` を返し、これまでと変わらない |
| A-4 | 新しいテストの A-1 と A-2 の分が、修正の前の実装で失敗し、修正の後に成功する |
| A-5 | `syncTest` が Linux (GCC) と Windows (MSVC) で成功し、警告と内容のある `.warn` がない |
