<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-11-29 22:41:34 JST
最終更新エージェント: codex
稼働 OS: Linux (WSL)
上流文書: `261129-clock-time-types-overview.md`、`261129-clock-time-types-discussion.md`、`261129-clock-time-types-lightadr.md`。未作成の場合や削除されている場合があります。
下流文書: 承認後の実装、正本文書、テスト。未作成の場合があります。
検討 ID: CPLAT-CLOCK-TIME-TYPES-261129
前提の合意版: 16
最終仕様の版: 1
承認状態: 2026-11-30 の対話で版 1 を承認済み
再開手順: agree-before-implement スキルと overview を読み、最終仕様への承認を確認してください。承認前は対象成果物を変更せず、この文書と検討・管理文書だけを更新します。
-->

# 261129 時計・時刻型 最終仕様

## 時間幅と時刻点を分けて取得・演算・待機を統一する

時間幅、単調時刻、UTC 時刻、ローカル日時を異なる C の構造体として提供します。  
時間幅は有限値・ゼロ・無期限を同じ型で表し、待機 API に値渡しします。  
ローカル日時は UTC と年月日時分秒を両方保持し、未計算属性を必要時に補完して再利用します。

対象は cplat の型・演算・時計・待機 API と、その利用側の移行です。  
porter の設定と通信、process-orchestration-sample の IPC、string-catalog-sample の共有領域、service-sample の待機、cplat のトレース・ファイル日時・ハッシュ表・フィルター・計測ツールを含みます。  
公開ヘッダー、実装、モック、エクスポート確認、関連する正本文書と局所テストを同期します。

C/C++ のアプリ内部を意味に合う型へ移行します。  
OS・CRT・外部ライブラリ・C++ 標準ライブラリの境界は、その API の型と単位へ明示的に変換します。  
他言語のツール、CLI、設定、統計出力は、相互運用と解釈のしやすさに適した表現を使います。  
外部配布物と生成物は手動変更せず、必要な変更は第一者管理の生成元へ反映します。

## 時間幅・単調時刻・UTC 時刻は各 16 バイト、ローカル日時は 32 バイトとする

### 時間幅と 2 種類の時刻点

```c
typedef struct cplat_timespan
{
    int64_t tv_sec;
    int64_t tv_nsec;
} cplat_timespan;

typedef struct cplat_monotonic_time
{
    int64_t tv_sec;
    int64_t tv_nsec;
} cplat_monotonic_time;

typedef struct cplat_utc_time
{
    int64_t tv_sec;
    int64_t tv_nsec;
} cplat_utc_time;
```

各型はサイズ 16、アラインメント 8、秒の開始位置 0、ナノ秒の開始位置 8 とします。  
typedef の別名だけで同じ型を使い回さず、異なる構造体型にします。  
Linux x86-64 のネイティブ timespec とのレイアウト互換を検証します。  
型の意味と別名参照の規則は別に扱い、異なる構造体ポインターのキャストで型の区別を回避しません。  
Windows の timespec は値として変換します。

UTC は Unix/POSIX epoch からの秒です。  
秒部は負値も持て、ローカル日時の年代制限とは分けます。  
うるう秒を独立した値として保存せず、年月日時分秒の入力で秒 60 を拒否します。

単調時刻は同じ OS 起動内の時計の時刻点です。  
UTC、別の起動、別のマシンの単調時刻へ、同じ数値だからという理由で置き換えません。

### ローカル日時は両表現と曜日を保持する

```c
typedef struct cplat_local_time
{
    cplat_utc_time utc;
    int32_t utc_offset_seconds;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t weekday;
    int8_t is_dst;
    uint8_t ambiguous;
    uint8_t state;
    uint8_t reserved;
} cplat_local_time;
```

Table: ローカル日時のメンバー配置

| メンバー | 開始位置 | 幅 | 意味 |
| --- | --- | --- | --- |
| utc | 0 | 16 | UTC の秒と、両表現で共有するナノ秒 |
| utc_offset_seconds | 16 | 4 | local − UTC の秒数 |
| year | 20 | 2 | 1970 から 9999 |
| month、day、hour、minute、second | 22 から 26 | 各 1 | 月 1〜12、日 1〜月末、時 0〜23、分・秒 0〜59 |
| weekday | 27 | 1 | 日曜 0、月曜 1、…、土曜 6 |
| is_dst | 28 | 1 | -1 は未計算、0 は標準時、1 は夏時間 |
| ambiguous | 29 | 1 | 通常または先が 0、後が 1 |
| state | 30 | 1 | 属性の既知ビット |
| reserved | 31 | 1 | 0 固定 |

サイズは 32、アラインメントは 8 とします。  
暦は先発グレゴリオ暦を使い、年の範囲は分解日時が既知になった時点で検査します。  
UTC だけからの構築では分解を行わず、範囲外のローカル年になるかは補完時に検査します。  
境界のローカル日時に対応する UTC が 1969 年や 10000 年になっても、UTC の秒値自体の範囲とは混同しません。

Table: state の既知ビット

| 値 | 対象 |
| --- | --- |
| 0x01 | UTC の秒 |
| 0x02 | 年月日時分秒 |
| 0x04 | UTC オフセット |
| 0x08 | 実際の先後 |
| 0x10 | 曜日 |

未使用ビットは 0 とします。  
UTC の秒が不明でも utc.tv_nsec は有効で、0 から 999999999 です。  
ほかの未計算の数値欄を、対応する属性の値として読みません。  
ambiguous は先後が未解決の間だけ、0 または 1 の選択要求を保持します。  
既知ビットが立った後は実際の先後を表します。

値は構築 API で初期化します。  
全ゼロのローカル日時は未初期化であり、UTC の epoch を表す値とは扱いません。  
公開フィールドは参照用とし、更新は構築・更新 API を使います。  
getter のたびに、利用者による直接書き換えを OS 照会で検出する方式にはしません。

## 有限値と無期限を区別して数値演算する

### 正規形と構築の規則

有限値のナノ秒は 0 から 999999999 とします。  
例えば -0.5 秒は秒 -1・ナノ秒 500000000、-1 ナノ秒は秒 -1・ナノ秒 999999999 です。  
ゼロは秒 0・ナノ秒 0、無期限は timespan だけの予約表現である秒 0・ナノ秒 -1 です。  
UTC と単調時刻に無期限を持たせません。

from_parts は数値として渡された秒・ナノ秒を正規化して有限値を構築します。  
そのため from_parts(0, -1) は有限の -1 ナノ秒になります。  
timespan の normalize は既存の値の無期限表現を先に識別して維持し、それ以外を正規化します。  
一般の演算・変換は非正規化値を拒否し、暗黙に正規化しません。

### 演算と単位変換

Table: 型ごとの演算

| 入力 | 結果 |
| --- | --- |
| 時間幅 ± 時間幅 | 時間幅 |
| 時間幅の符号反転 | 時間幅 |
| UTC または単調時刻 ± 時間幅 | 元と同じ型の時刻点 |
| 同じ種類の時刻点 − 時刻点 | 時間幅 |
| 同じ型の compare | int の -1、0、1 |
| 同じ型の equals | bool |

異なる種類の時刻点同士を加減算・比較する API は設けません。  
compare は差分の算出で代用せず、差分が表現範囲を超える場合でも、値の順序自体を比較できます。  
UTC の差は POSIX 尺度の差であり、うるう秒を含む厳密な経過 SI 秒とは区別します。

無期限は生成、表現判定、等値判定、待機指定に使えます。  
数値の加減算、否定、順序比較、整数変換、時刻点への加算には使わず、入力不正にします。  
無期限同士の equals は true、無期限と有効な有限値の equals は false です。  
不正なもう一方の入力を、無期限との比較だからといって受理しません。

整数の ns・us・ms・s への変換は端数を 0 方向へ切り捨てます。  
待機の単位変換は別規則とし、正の端数を切り上げます。  
数値が表現範囲を超えた場合はエラーとし、飽和や無期限への置換は行いません。  
桁上がり・借りを含む数学的な結果が表現可能かで判断し、途中計算だけのオーバーフローで表現可能な結果を失いません。

### 時間幅・時刻点の公開関数

公開ヘッダーは clock/timespan.h、clock/monotonic_time.h、clock/utc_time.h、clock/local_time.h に分け、clock/clock.h と cplat.h から必要な型・API を公開します。  
暦補助は clock/local_time.h、RFC 3339 整形は対応する clock/utc_time.h と clock/local_time.h へ配置します。  
以下の宣言に、実装時には CPLAT_EXPORT・CPLAT_API と C++ 向けの extern "C" を適用します。

```c
cplat_timespan cplat_timespan_zero(void);
cplat_timespan cplat_timespan_infinity(void);
bool cplat_timespan_is_zero(cplat_timespan value);
bool cplat_timespan_is_infinity(cplat_timespan value);
int cplat_timespan_from_parts(int64_t seconds, int64_t nanoseconds, cplat_timespan *value_out);
int cplat_timespan_normalize(const cplat_timespan *value, cplat_timespan *value_out);
int cplat_timespan_from_nanoseconds(int64_t value, cplat_timespan *span_out);
int cplat_timespan_to_nanoseconds(const cplat_timespan *span, int64_t *value_out);
int cplat_timespan_from_microseconds(int64_t value, cplat_timespan *span_out);
int cplat_timespan_to_microseconds(const cplat_timespan *span, int64_t *value_out);
int cplat_timespan_from_milliseconds(int64_t value, cplat_timespan *span_out);
int cplat_timespan_to_milliseconds(const cplat_timespan *span, int64_t *value_out);
int cplat_timespan_from_seconds(int64_t value, cplat_timespan *span_out);
int cplat_timespan_to_seconds(const cplat_timespan *span, int64_t *value_out);
int cplat_timespan_add(const cplat_timespan *left, const cplat_timespan *right, cplat_timespan *span_out);
int cplat_timespan_subtract(const cplat_timespan *left, const cplat_timespan *right, cplat_timespan *span_out);
int cplat_timespan_negate(const cplat_timespan *value, cplat_timespan *span_out);
int cplat_timespan_compare(const cplat_timespan *left, const cplat_timespan *right, int *order_out);
int cplat_timespan_equals(const cplat_timespan *left, const cplat_timespan *right, bool *equal_out);

int cplat_monotonic_time_from_parts(int64_t seconds, int64_t nanoseconds, cplat_monotonic_time *value_out);
int cplat_monotonic_time_normalize(const cplat_monotonic_time *value, cplat_monotonic_time *value_out);
int cplat_monotonic_time_now(cplat_monotonic_time *value_out);
int cplat_monotonic_time_add_timespan(const cplat_monotonic_time *value, const cplat_timespan *span, cplat_monotonic_time *value_out);
int cplat_monotonic_time_subtract_timespan(const cplat_monotonic_time *value, const cplat_timespan *span, cplat_monotonic_time *value_out);
int cplat_monotonic_time_difference(const cplat_monotonic_time *left, const cplat_monotonic_time *right, cplat_timespan *span_out);
int cplat_monotonic_time_compare(const cplat_monotonic_time *left, const cplat_monotonic_time *right, int *order_out);
int cplat_monotonic_time_equals(const cplat_monotonic_time *left, const cplat_monotonic_time *right, bool *equal_out);

int cplat_utc_time_from_parts(int64_t seconds, int64_t nanoseconds, cplat_utc_time *value_out);
int cplat_utc_time_normalize(const cplat_utc_time *value, cplat_utc_time *value_out);
int cplat_utc_time_now(cplat_utc_time *value_out);
int cplat_utc_time_add_timespan(const cplat_utc_time *value, const cplat_timespan *span, cplat_utc_time *value_out);
int cplat_utc_time_subtract_timespan(const cplat_utc_time *value, const cplat_timespan *span, cplat_utc_time *value_out);
int cplat_utc_time_difference(const cplat_utc_time *left, const cplat_utc_time *right, cplat_timespan *span_out);
int cplat_utc_time_compare(const cplat_utc_time *left, const cplat_utc_time *right, int *order_out);
int cplat_utc_time_equals(const cplat_utc_time *left, const cplat_utc_time *right, bool *equal_out);
```

zero・infinity は値を返します。  
is_zero・is_infinity は値渡しの表現判定で、正規化や OS 照会を行いません。  
対応する表現でない場合、不正表現も含め false を返します。  
ほかの公開関数は int の共通結果コードを返し、計算・判定の結果を出力引数へ分けます。

## ローカル日時を必要時に補完し、結果を再利用する

### 生成・取得・共有の規則

from_civil は年月日時分秒とナノ秒だけを保持し、先後の要求は 0 にします。  
from_civil_with_ambiguous は 0 または 1 の要求も保持します。  
入力は狭いメンバー型へ変換する前に検査し、曜日は入力として受け取りません。  
暦として正しいが時差の切り替えで存在しない日時も、この段階では構築できます。

from_utc と now は UTC だけを既知にし、分解日時を計算しません。  
get_nanosecond と、既知の年月日時分秒の getter は、OS の規則を必要としません。  
曜日と年内通算日は、既知の分解日時から OS 照会なしで求められます。  
曜日は計算結果を保持し、年内通算日は保持メンバーを追加せずに返します。

UTC と分解日時の対応付けが必要になったときは、解決時点の OS の規則を取得します。  
UTC、分解日時、オフセット、夏時間、実際の先後を同じ規則でまとめて確定します。  
その組を確定できなければ失敗とし、一部だけを対象へ反映しません。  
通常時刻へ先後 1 を要求した場合、解決後の実際の値は 0 にします。  
UTC が既知の入力では、その瞬間から先後を判定し、先の瞬間へ置き換えません。  
不存在日時は UTC の解決時に入力不正として拒否します。

既知の値は OS の設定変更だけを理由に再計算しません。  
構築 API による再構築、先後指定の変更、演算で新しい日時にした場合は、それぞれの更新規則を適用します。  
構築関数の出力先には既存オブジェクトも指定できるため、重複する set_civil・set_utc は設けません。

complete は全既知ビットと is_dst の 0 または 1 を成功条件にします。  
成功後、値を変更しない間の getter は追加の補完と書き換えを行いません。  
更新を伴う同一オブジェクトの共有アクセスは呼び出し側で排他します。  
型内にロックを持たせず、共有前の排他中に complete を呼べるようにします。

### 暦演算と固定時間幅を使い分ける

非ゼロの add_timespan・subtract_timespan は UTC を基準にし、結果では UTC とナノ秒を既知にします。  
非ゼロの add_days・add_months・add_years は分解日時を基準にし、結果では分解日時とナノ秒を既知にします。  
これらの演算では、反対側と派生属性を不明にし、必要時に求めます。  
非ゼロの暦演算の先後要求は既定の 0 とし、遅い瞬間が必要なら明示的に指定します。

暦日の加算は見た目の時分秒・ナノ秒を保ちます。  
夏時間をまたぐ場合、UTC 上の差が常に 86400 秒になることは保証しません。  
月・年の加算先に同じ日がなければ月末に丸めます。  
例えば 2027-01-31 に 1 か月を加えると 2027-02-28、2028-02-29 に 1 年を加えると 2029-02-28 です。  
負の加算量で減算し、範囲外の年になる結果はエラーにします。  
暦演算自体では時差による不存在を検査せず、結果の UTC が必要になった時に検査します。

演算の入力は const とし、必要な補完は一時コピーで行います。  
入力のキャッシュは変更しません。  
繰り返し演算する入力を補完しておきたい場合は、先に getter または complete を使います。  
加減算量がゼロなら、有効な入力を OS 照会なしで複製し、既知属性と先後の値・要求を維持します。  
difference・compare・equals は UTC の瞬間を基準にし、必要なら一時コピーの UTC を解決します。

set_ambiguous は必要な分解日時を一時コピーで求め、その分解日時を既知として対象に保持します。  
そのうえで先後の要求を保持し、UTC・オフセット・夏時間・先後の解決結果を不明にします。  
補完が失敗した場合は対象を変更しません。  
分解日時の曜日が既知なら維持します。

### ローカル日時と暦補助の公開関数

```c
int cplat_local_time_from_civil(int year, int month, int day, int hour, int minute, int second, int64_t nanosecond, cplat_local_time *value_out);
int cplat_local_time_from_civil_with_ambiguous(int year, int month, int day, int hour, int minute, int second, int64_t nanosecond, int ambiguous, cplat_local_time *value_out);
int cplat_local_time_from_utc(const cplat_utc_time *utc, cplat_local_time *value_out);
int cplat_local_time_now(cplat_local_time *value_out);
int cplat_local_time_get_year(cplat_local_time *value, int *year_out);
int cplat_local_time_get_month(cplat_local_time *value, int *month_out);
int cplat_local_time_get_day(cplat_local_time *value, int *day_out);
int cplat_local_time_get_hour(cplat_local_time *value, int *hour_out);
int cplat_local_time_get_minute(cplat_local_time *value, int *minute_out);
int cplat_local_time_get_second(cplat_local_time *value, int *second_out);
int cplat_local_time_get_weekday(cplat_local_time *value, int *weekday_out);
int cplat_local_time_get_is_dst(cplat_local_time *value, int *is_dst_out);
int cplat_local_time_get_ambiguous(cplat_local_time *value, int *ambiguous_out);
int cplat_local_time_get_nanosecond(cplat_local_time *value, int64_t *nanosecond_out);
int cplat_local_time_get_offset_seconds(cplat_local_time *value, int32_t *offset_out);
int cplat_local_time_get_utc(cplat_local_time *value, cplat_utc_time *utc_out);
int cplat_local_time_get_civil(cplat_local_time *value, int *year_out, int *month_out, int *day_out, int *hour_out, int *minute_out, int *second_out, int64_t *nanosecond_out);
int cplat_local_time_complete(cplat_local_time *value);
int cplat_local_time_set_ambiguous(cplat_local_time *value, int ambiguous);
int cplat_local_time_add_timespan(const cplat_local_time *value, const cplat_timespan *span, cplat_local_time *value_out);
int cplat_local_time_subtract_timespan(const cplat_local_time *value, const cplat_timespan *span, cplat_local_time *value_out);
int cplat_local_time_add_days(const cplat_local_time *value, int64_t days, cplat_local_time *value_out);
int cplat_local_time_add_months(const cplat_local_time *value, int64_t months, cplat_local_time *value_out);
int cplat_local_time_add_years(const cplat_local_time *value, int64_t years, cplat_local_time *value_out);
int cplat_local_time_difference(const cplat_local_time *left, const cplat_local_time *right, cplat_timespan *span_out);
int cplat_local_time_compare(const cplat_local_time *left, const cplat_local_time *right, int *order_out);
int cplat_local_time_equals(const cplat_local_time *left, const cplat_local_time *right, bool *equal_out);
int cplat_local_time_get_day_of_year(cplat_local_time *value, int *day_out);
int cplat_calendar_days_in_month(int year, int month, int *days_out);
int cplat_calendar_is_leap_year(int year, bool *leap_out);
```

get_is_dst の成功時の値は 0 または 1 です。  
解決できないことを、成功と不明値 -1 の組で通知しません。  
get_day_of_year は 1 月 1 日を 1 とする 1〜365 または 366 を返します。  
暦補助の年の入力も 1970〜9999 とし、営業日・祝日の規則は提供しません。

## OS の既存規則を取得して先後と不存在を判定する

### 規則の取得元

Linux は TZ・TZDIR・/etc/localtime を使い、OS の TZif の切り替え情報、将来の POSIX 規則、TZ の POSIX 形式を解釈します。  
独自のゾーン データベースは同梱せず、任意のゾーン名を選ぶ公開 API は設けません。  
設定形式は [tzset](https://man7.org/linux/man-pages/man3/tzset.3.html)、ファイル形式は [tzfile](https://man7.org/linux/man-pages/man5/tzfile.5.html) に従います。

Windows は Win32 の現在のタイム ゾーン情報と、対象年・年境界に必要な年別規則を取得します。  
CRT の TZ 環境変数による切り替えや、CRT の変換可能年代へ依存しません。  
年別規則の対象年はローカル年として扱います。  
根拠は [GetTimeZoneInformationForYear](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-gettimezoneinformationforyear) です。

両 OS で同じ過去の規則が存在することは保証しません。  
解決の途中では同じ内部スナップショットを使い、OS 依存属性が異なる規則を参照する部分更新を防ぎます。  
規則の取得・解析は、構築や既知属性の取得のたびには行いません。

### UTC 候補を同じ規則で検査する

分解日時を秒値のラベルとし、規則に含まれるオフセットから UTC 候補を作ります。  
同じ規則で分解日時へ戻して元の年月日時分秒に一致する候補だけを残し、重複を除いて UTC 順に並べます。  
夏時間の 0・1 を先後の代わりには使いません。  
ナノ秒はこの処理でも保持します。

Table: 候補数ごとの扱い

| 候補数・状態 | 結果 |
| --- | --- |
| 0 個 | 不存在として CPLAT_ERR_INVALID_ARGUMENT |
| 1 個 | 通常時刻として ambiguous=0 |
| 2 個 | 先が 0、後が 1。要求または既知 UTC に一致する方を採用 |
| 3 個以上 | 0・1 で表せないため CPLAT_ERR_UNSUPPORTED |
| 未対応形式、うるう秒補正付き right 系の TZif | CPLAT_ERR_UNSUPPORTED |
| 規則の取得失敗 | 共通結果コード。別のゾーンへの黙示置換は行わない |

Windows の逆変換 API の成功だけを不存在の証明にしません。  
その API は不存在時刻を補正するため、元の分解日時との一致を検査します。  
根拠は [TzSpecificLocalTimeToSystemTimeEx](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtimeex) です。

## 単調時計と有限待機はシステム休止時間を除く

Linux は CLOCK_MONOTONIC、Windows は QueryUnbiasedInterruptTimePrecise を使います。  
Windows のこの取得方式は Windows 10・Windows Server 2016 以降を対応対象とし、利用不能なら CPLAT_ERR_UNSUPPORTED を返します。  
休止を含む時計へ黙示に切り替えません。  
通常のスレッドの sleep やブロック中も時計は進み、OS 全体のスリープ・ハイバネーションの時間は除きます。  
根拠は [Linux の時計](https://man7.org/linux/man-pages/man2/clock_gettime.2.html) と [Windows の unbiased 時計](https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttimeprecise) です。

UTC の取得と時刻同期の補正は、単調期限の基準に混ぜません。  
格納単位がナノ秒でも、時計の実際の分解能は OS とハードウェアに依存します。

## 待機関数を通常名と timespan 引数へ統合する

```c
int cplat_local_lock_lock(cplat_local_lock *mtx, cplat_timespan timeout);
int cplat_condvar_wait(cplat_condvar *cv, cplat_local_lock *mtx, cplat_timespan timeout);
int cplat_local_rwlock_lock_shared(cplat_local_rwlock *rwlock, cplat_timespan timeout);
int cplat_local_rwlock_lock_exclusive(cplat_local_rwlock *rwlock, cplat_timespan timeout);
int cplat_thread_join(cplat_thread *thread, cplat_timespan timeout);
int cplat_interprocess_lock_lock(cplat_interprocess_lock *lock, cplat_timespan timeout);
int cplat_interprocess_rwlock_lock_shared(cplat_interprocess_rwlock *lock, cplat_timespan timeout);
int cplat_interprocess_rwlock_lock_exclusive(cplat_interprocess_rwlock *lock, cplat_timespan timeout);
int cplat_process_wait(cplat_process *process, cplat_timespan timeout);
int cplat_process_run_sync(const cplat_process_options *options, cplat_timespan timeout, int *exit_code_out);
int cplat_socket_wait_readable(cplat_socket sock, cplat_timespan timeout, cplat_error *detail_out);
int cplat_socket_wait_writable(cplat_socket sock, cplat_timespan timeout, cplat_error *detail_out);
int cplat_socket_wait_readable_multi(const cplat_socket *socks, size_t count, cplat_timespan timeout, unsigned char *ready_out, cplat_error *detail_out);
int cplat_socket_watch_wait_readable_multi(cplat_socket_watch *const *watches, size_t count, cplat_socket_wait_cancel *cancel, cplat_timespan timeout, unsigned char *ready_out, cplat_error *detail_out);
int cplat_socket_watch_wait_writable(cplat_socket_watch *watch, cplat_socket_wait_cancel *cancel, cplat_timespan timeout, cplat_error *detail_out);
int cplat_socket_watch_send_all(cplat_socket_watch *watch, const void *buf, size_t len, cplat_socket_wait_cancel *cancel, cplat_timespan timeout, size_t *sent_out, cplat_error *detail_out);
int cplat_socket_watch_recv_all(cplat_socket_watch *watch, void *buf, size_t len, cplat_socket_wait_cancel *cancel, cplat_timespan timeout, size_t *received_out, cplat_error *detail_out);
int cplat_socket_watch_connect(cplat_socket_watch *watch, const cplat_ipv4_endpoint *endpoint, cplat_socket_wait_cancel *cancel, cplat_timespan timeout, cplat_error *detail_out);
int cplat_service_wait_for_stop(cplat_timespan timeout);
int cplat_sleep(cplat_timespan duration);
```

公開の timed 名・try 名、整数の CPLAT_WAIT_FOREVER・CPLAT_NO_WAIT は廃止します。  
無期限は cplat_timespan_infinity()、即時は cplat_timespan_zero() を渡します。  
対象ハンドル、キャンセル、転送量、詳細エラーなど、時間以外の引数と役割は維持します。

Table: 待機値と結果

| 指定 | 扱い |
| --- | --- |
| 正の有限値 | 有限待機。OS 単位への正の端数は切り上げ |
| ゼロ | 条件を即時確認。競合するロックは CPLAT_ERR_BUSY、ほかの待機の条件不成立は CPLAT_ERR_TIMEOUT |
| 無期限 | 期限なしの待機 |
| 有限負値・不正表現 | CPLAT_ERR_INVALID_ARGUMENT |
| 有限の期限到達 | CPLAT_ERR_TIMEOUT |

cplat_sleep のゼロは OS の待機を行わず成功します。  
有限正値は指定時間の待機、無期限は期限なしの待機とします。

有限待機の開始時に単調期限を一度だけ算出し、割り込みや再試行でも同じ期限から残時間を求めます。  
期限自体の加算が表現不能なら範囲超過にします。  
OS の単発上限を超える有限待機は分割し、無期限の整数値へ丸めません。  
正の残時間は、OS の待機単位へ切り上げてから単発上限と区別します。  
必要なロックの再取得、送受信の部分転送通知、キャンセル、成功時の資源回収の契約は維持します。

## 失敗時に時刻値と出力を変更しない

取得、構築、正規化、演算、変換、getter、完全補完、日時整形は、一時領域で結果を作ってから反映します。  
失敗時は出力引数と、更新対象の値・既知ビットを呼び出し前のまま維持します。  
同型の入力と出力先が同じ場合も、この保証を守ります。  
この時刻 API の保証と、送受信の部分転送量を通知する契約は区別します。

Table: 共通結果コードの対応

| 条件 | 結果コード |
| --- | --- |
| 必須ポインターが NULL、不正表現、許されない無期限操作、無効な暦、不存在日時 | CPLAT_ERR_INVALID_ARGUMENT |
| 数値・年代・出力形式の表現範囲超過 | CPLAT_ERR_OUT_OF_RANGE |
| 必要な属性・方式・規則を対応範囲内で確定できない | CPLAT_ERR_UNSUPPORTED |
| 文字列のバッファー不足 | CPLAT_ERR_BUFFER_TOO_SMALL |
| OS の取得失敗 | 共通の OS エラー変換による結果コード |

## RFC 3339 の表示精度を 0〜9 桁で選べるようにする

```c
int cplat_utc_time_format_rfc3339(const cplat_utc_time *value,
                                int fractional_digits,
                                char *buffer_out, size_t buffer_size);
int cplat_local_time_format_rfc3339(cplat_local_time *value,
                                  int fractional_digits,
                                  char *buffer_out, size_t buffer_size);
```

0 桁では小数点を出さず、1〜9 桁ではその桁数を固定で出します。  
下位の小数桁を切り捨て、四捨五入や秒への繰り上げは行いません。  
元の型の精度は変更しません。

UTC は YYYY-MM-DDTHH:MM:SS と小数部に Z を付け、出力年は 1〜9999 とします。  
ローカルは小数部と符号付き HH:MM を付け、0 オフセットも +00:00 とします。  
秒単位の時差が分の倍数でない場合や、HH:MM に収まらない場合は範囲超過にします。  
その型の値は引き続き有効で、UTC として整形する方法も使えます。  
時差だけを丸めた文字列を出しません。  
根拠は [RFC 3339 の形式](https://www.rfc-editor.org/rfc/rfc3339#section-5.6) です。

ローカルの整形では必要な OS 依存属性を一括確定しますが、曜日の算出は必要ありません。  
成功時は null 終端し、9 桁の場合は終端込みで UTC が 31 バイト、ローカルが 36 バイトです。  
バッファー不足でも元のバッファーとローカル日時を変更しません。  
日時文字列を解析する新しい公開 API は追加しません。

## 設定の時間幅と制御指定を分離する

porter の時間設定キーから _ms を除き、有限値を十進数と ns・us・ms・s の組で指定します。  
例えば "250ms"、"1.5s"、"0s" とし、無期限の構文は "infinity" です。  
浮動小数点を介さずナノ秒まで正確に変換します。  
指数表記、空白、ナノ秒未満の端数、表現範囲超過を拒否します。

inherit・disabled・os-default は、その意味を持つ設定だけが受理する制御指定です。  
例えばサービス単位の health_timeout の inherit は上位値を選び、reconnect_interval の disabled は再接続を無効にします。  
C 側でも制御種別と時間幅を別に保持し、解決後の待機 API には timespan を渡します。  
これらの制御指定を timespan の特殊値として追加しません。

構文を受理した後、負値・無期限・周期の正値・設定間の関係など、その機能が必要とする制約を検査します。  
health_timeout・connect_timeout・group_failback に実時間幅 0s は許可しません。  
service の health_interval・health_timeout は disabled を受理し、サービス単位で無効にできます。  
周期の有限値は引き続き正値に制限します。  
既定値・継承・無効・OS 既定値を、実際の時間幅ゼロと混同しません。  
単発の OS 待機上限だけに由来する上限は、内部の分割待機の扱いと区別します。  
旧キーと旧数値形式は受理せず、配布設定、生成スクリプト、試験用入力を同時に移行します。

他のツールの CLI・出力・設定へ、この文字列表現を一律に強制しません。  
service の登録設定や IPC の既定値選択も、その制御状態と実効の時間幅を分けます。

## porter は 88 バイトの通信ヘッダーと版 5 へ移行する

### 明示的な直列化と取得状態

開始 UTC、送出 UTC は秒・ナノ秒各符号付き 64 ビットとします。  
セッション経過時間も各符号付き 64 ビットとし、非負の有限値だけを受理します。  
ナノ秒は 0〜999999999 とします。  
各数値をネットワーク バイト順で明示的に読み書きし、ホスト構造体のメモリを直接送信しません。

time_state の bit 0 は送出 UTC、bit 1 は経過時間が有効であることを示します。  
欠測の項目は対応するビットを 0 にし、その数値欄も 0 にします。  
有効な epoch やゼロの経過時間と区別し、欠測を infinity として扱いません。  
未知ビット、不正な正規形、負・無期限の経過時間、欠測欄への非ゼロ値を受信時に拒否します。

セッション識別に必要な開始 UTC が取得できなければセッション生成を失敗させます。  
任意の送出メタデータが取得できない場合は、欠測を通知して送信を継続します。  
経過時間は送信セッション内の差分であり、受信側の単調時刻点と比較しません。  
認証 nonce、送出カウンター、再送判定の役割は維持します。

### 版の欄を共通位置に置いて旧版を拒否する

Table: 版 5 の固定ヘッダー

| フィールド | 開始位置 | 幅 |
| --- | --- | --- |
| service_id | 0 | 8 |
| セッション UTC 秒 | 8 | 8 |
| session_id | 16 | 4 |
| seq_num | 20 | 4 |
| ack_num | 24 | 4 |
| flags | 28 | 2 |
| payload_len | 30 | 2 |
| time_state | 32 | 4 |
| protocol_version | 36 | 4 |
| セッション UTC ナノ秒 | 40 | 8 |
| tx_counter | 48 | 8 |
| 送出 UTC 秒 | 56 | 8 |
| 送出 UTC ナノ秒 | 64 | 8 |
| 経過時間の秒 | 72 | 8 |
| 経過時間のナノ秒 | 80 | 8 |

固定ヘッダーは 88 バイトとし、protocol_version は 5 にします。  
先頭 40 バイトで版を検査してから残りを読み取り、旧版を新しいヘッダー長まで待ち続けません。  
TCP の先頭部分・残りのヘッダー・本文の読み取りでも、同じ操作の単調期限を引き継ぎます。  
旧版との混在を拒否します。

セッション識別子は、UTC 秒 8 バイト、UTC ナノ秒 8 バイト、ID 4 バイトの順で 20 バイトです。  
UDP のペイロード上限、認証対象ヘッダー長、暗号タグを含む上限計算、TCP のフレーム処理、識別子を含む制御パケットと導出文脈を同期します。  
IPv4 UDP のデータグラム ペイロード上限 65507 バイトから固定ヘッダーを引いた残りは 65419 バイトです。

## 互換層を残さず利用側と検証を同期する

cplat_timespec、旧 clock 取得・計算・整形 API、整数ミリ秒の待機 API は新しい API へ置換します。  
同じ構造体の別名や旧公開関数の薄い互換層を追加して、型の混同を温存しません。  
OS を模した CRT・Win32・外部ライブラリの互換ラッパーは、境界としての役割を維持します。

Table: 主な移行対象と操作

| 対象 | 操作 |
| --- | --- |
| cplat/prod/include/cplat/clock、cplat/prod/libsrc/cplat/clock | 4 型、暦、時計、整形と内部の規則解決を実装 |
| cplat の sync・net・runtime・service・console・prompt | 待機統合、単調期限と時間幅、結果コード処理を同期 |
| cplat の trace | 記録時刻を UTC 化し、syslog の再接続期限を単調時計へ移行 |
| cplat の crt/file_timestamp と sys_stat | 公開日時を UTC 化し、OS 型との範囲・精度の変換を境界へ集約 |
| cplat の hashtable と string_catalog/filter | 更新・公開時刻を UTC 化し、共有領域や未公開状態との対応を維持 |
| cplat の bench-io・bench-tracer・ETW 表示など | 内部の計測と待機を型別にし、CLI・統計・OS の単位を境界で変換 |
| porter の設定・protocol・packet_seal・security・thread・flow control | 制御種別、時間幅、単調時刻、UTC、版 5 の通信へ移行 |
| porter の試験・ベンチマーク・設定生成 | 配布設定と生成入力、受信・送信・認証・版照合を同期 |
| process-orchestration-sample | 公開待機引数と内部の期限を移し、期限なしと既定値選択を分離 |
| string-catalog-sample、service-sample | 排他、定期処理、停止待機、時刻引数を同期 |
| 全対象のモック・実委譲・エクスポート確認 | 追加と削除、シグネチャ、既定の実ライブラリ委譲を同期 |
| 第一者管理のコード例 | 新しい公開型と API へ例示を同期 |

未使用・未受信・期限なしの状態を、単調時刻の数値 0 だけで表しません。  
フィルターの未公開は published_revision=0 などの既存の制御状態で判定します。  
ハッシュ表の lifetime は世代数、UDP の TTL はホップ数であり、時間幅へ変換しません。  
OpenSSL の timeval、CRT の time_t・tm、ETW の 100 ns 値、OS 固有設定の単位は、その境界で正しく対応させます。  
C++ の標準待機 API に渡す chrono の値へ、不要な C ライブラリ依存を追加しません。  
テスト用に生成された製品ソースのコピーは編集せず、TEST_SRCS・ADD_SRCS が指す正本を変更して再生成します。

## 正本文書へ恒久的な契約を反映する

Table: 知見と仕様の反映先

| 反映先 | 内容 |
| --- | --- |
| cplat/docs/functional-spec/clock.md | 時間幅・時刻点の区別、暦計算、ローカル解決、休止時間、失敗時不変という機能要件 |
| cplat の sync・net・runtime・service などの機能仕様 | 有限・即時・無期限の待機、期限とキャンセルなど利用者の契約 |
| cplat/docs/coding-guideline.md、docs/api-cheatsheet.md | 型の使い分け、公開 API、境界変換、参照・更新・同期の指針 |
| 公開ヘッダーの Doxygen | 引数、値域、戻り値、失敗時、キャッシュ更新、共有条件 |
| clock の内部コメント | 正規化、桁上がりと範囲、OS 規則と候補検査、非自明な OS 仕様の see URL |
| porter/docs/config.md、docs/protocol.md、docs/api.md と該当機能仕様 | 設定の制御指定、時間幅、版 5 のレイアウト、欠測、上限と相互運用 |
| IPC・共有領域・サービス・計測ツールの関連文書 | 型と境界、既定値・期限・計測結果の意味 |

機能仕様には関数名、型名、公開ヘッダーやテスト手順を混ぜず、要件と利用者から見た振る舞いを記載します。  
API・実装・テストには、それぞれ必要な下流の詳細を記載します。  
判断のやり取りや訂正の経緯は正本文書へ転記しません。

## 受入条件を両 OS の局所検証で確認する

Table: 実装後の受入条件

| 対象 | 確認する結果 |
| --- | --- |
| ABI | Linux/GCC と Windows/MSVC で 3 型が 16 バイト、ローカルが 32 バイト、アラインメントと各開始位置が一致 |
| 型の区別 | 時刻点同士の加算、UTC と単調時刻の混用などの不正な呼び出しを C/C++ のコンパイルで検出 |
| 特殊値 | ゼロ、無期限、有限の -1 ナノ秒、数値構築と値の正規化を区別 |
| 数値演算 | INT64_MIN/MAX 付近の桁上がり・借り・否定・変換と、結果が表現可能な相殺を検証 |
| 比較 | 差分が表現不能でも順序比較できることと、無期限の許可範囲を検証 |
| 遅延計算 | 構築で反対側を計算せず、既知属性の反復参照で OS 照会・分解・書き換えを行わない |
| ローカルの規則 | 通常・先後・不存在、夏時間状態が同じ重複、設定変更前後の既知値と未計算値を検証 |
| 年代と暦 | 1970・9999 の境界、対応する UTC の 1969・10000 年、うるう年、月末、負とゼロの加算、暦日と固定時間幅の差を検証 |
| 失敗時 | 全出力とキャッシュを維持し、同一の入力・出力先でも保証を維持 |
| 整形 | 0・3・9 桁、下位桁の切り捨て、秒単位の時差、年の範囲、バッファー不足と null 終端を検証 |
| 待機 | 即時・無期限・負値・1 ns・OS 単発上限の前後、分割、割り込み、同じ期限の維持を検証 |
| 休止時間 | 模擬時計でシステム休止を除く期限管理を確認し、通常のスレッド待機中は時計が進むことを確認 |
| 設定 | 単位と小数、正確な ns、端数・指数・空白・範囲超過、制御指定、旧形式の拒否と生成入力を検証 |
| 通信 | 全開始位置、88/20 バイト、ネットワーク順の既知バイト列と値の往復、欠測・不正形・未知ビット・版 4 の拒否・TCP の先頭部分の処理を検証 |
| 利用側 | モック・実委譲・エクスポート、トレース、ファイル、ハッシュ表、フィルター、IPC、共有、サービス、認証と送受信の影響する局所テストを同期 |

実装前の一時試案による配置や OS 変換の確認と、実装後のテスト結果を区別します。  
局所テストは変更したソースと依存する呼び出し元に対応するものを選び、失敗の修正と再検証まで行います。  
ビルド後は対象範囲の内容がある .warn を確認します。  
Markdown は対象ファイルごとに dry-run を確認して整形します。  
複数 app や framework の全体テスト、実機の休止を伴う検証は、範囲とコストを説明して確認を得てから行います。

最終仕様への承認後に対象成果物を作成・更新し、局所検証と正本文書への反映を終えてから成果物の受入確認を受けます。
