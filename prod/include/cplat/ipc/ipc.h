/**
 *******************************************************************************
 *  @file           ipc.h
 *  @brief          C 関数から同期的に特定プロセスへ要求を送り応答を受け取る汎用ローカル IPC API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *  @version        1.0.0
 *
 *  結果コード (`cplat/base/result.h`)、詳細エラー (`cplat/base/error.h`)、
 *  および共通時間幅型 (`cplat/clock/timespan.h`) に準拠した汎用同期要求応答 IPC 層です。\n
 *  固定長バイナリ ヘッダー + 不透明バイト列ペイロードにより、上位層は任意のペイロード形式を利用できます。\n
 *  呼び出し元は用途に応じて単発接続 (@ref cplat_ipc_call) と持続接続 (@ref cplat_ipc_client_open /
 *  @ref cplat_ipc_client_call / @ref cplat_ipc_client_close) を選択できます。\n
 *  サーバー側は I/O 多重化 (Linux は `poll`、Windows は I/O 完了ポート) と固定数ワーカー スレッド プールにより、
 *  待機中の持続接続と受信途中の接続がワーカー スレッドを占有しない構成とします。\n
 *  I/O スレッドが、接続ごとのバッファーへ非ブロッキングでフレームを受信し、フレームがそろった接続だけをワーカーへ渡します。
 *
 *  Table: OS ごとの通信方式と保護
 *
 *  | OS      | 通信方式                             | 保護 |
 *  | ------- | ------------------------------------ | ---- |
 *  | Linux   | 抽象名前空間の Unix ドメイン ソケット。@ref CPLAT_IPC_SCOPE_SYSTEM では `/run` の下のソケット ファイル | 接続の両側が、相手の実効ユーザーを確認します。ソケット ファイルには、接続を許す範囲に応じた権限を設定します。 |
 *  | Windows | 名前付きパイプ                       | サーバーのユーザー、LocalSystem、Administrators と、接続を許したアカウントだけがパイプを開けます。リモートからは接続できません。接続の両側が、相手のユーザーを確認します。 |
 *
 *  @ref CPLAT_IPC_SCOPE_USER と @ref CPLAT_IPC_SCOPE_CUSTOM では、同じユーザーのプロセスだけと通信します。Linux の root、
 *  Windows の LocalSystem と Administrators も例外ではありません。\n
 *  @ref CPLAT_IPC_SCOPE_SYSTEM では、OS のサービスと一般ユーザーのコマンドのように、異なるユーザーの間で通信します。
 *  接続を許すユーザーは、@ref cplat_ipc_access_policy で指定します。\n
 *  クライアントは、サーバーのユーザーを確認できるまで要求を送りません。サーバーは、クライアントのユーザーを確認できるまで
 *  要求を解釈せず、確認できない相手には、応答を返さずに切断します。\n
 *  Windows のサーバーは、最初の 1 [byte] を受け取るまで相手のユーザーを識別できません。何も送らない相手は、期限が経過するまで、
 *  同時接続数を 1 つ使います。期限は @ref cplat_ipc_server_options で説明します。\n
 *  ほかのユーザーが同じ宛先の名前を先に作ると、サーバーは `CPLAT_ERR_BUSY` で起動できません。この場合も、両側が相手の
 *  ユーザーを確認するため、要求がほかのユーザーへ渡ることはありません。Linux の @ref CPLAT_IPC_SCOPE_SYSTEM では、
 *  ほかのユーザーは宛先を作れません。\n
 *  Linux の抽象名前空間は、ネットワーク名前空間ごとに分かれます。ネットワーク名前空間が異なる環境とは通信できません。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

#ifndef CPLAT_IPC_IPC_H
#define CPLAT_IPC_IPC_H

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/ipc/ipc_export.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

/** @ingroup CPLAT_IPC */
/** @{ */

/** @brief 汎用 IPC が既定で許可する最大ペイロード サイズ [byte] (1 MiB)。 */
#define CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE (1024U * 1024U)

/** @brief サーバーの既定ワーカー スレッド数。 */
#define CPLAT_IPC_DEFAULT_WORKER_COUNT 4U

/** @brief サーバーの既定最大同時接続数。 */
#define CPLAT_IPC_DEFAULT_MAX_CONNECTIONS 128U

/** @brief 持続接続の既定アイドル切断タイムアウトを組み立てる秒数。 */
#define CPLAT_IPC_DEFAULT_IDLE_TIMEOUT_SECONDS 30

/** @brief サーバー側 1 要求あたりの既定 I/O タイムアウトを組み立てる秒数。 */
#define CPLAT_IPC_DEFAULT_IO_TIMEOUT_SECONDS 5

/** @brief サーバー停止 (@ref cplat_ipc_server_stop) に渡す既定タイムアウトを組み立てる秒数。 */
#define CPLAT_IPC_DEFAULT_STOP_TIMEOUT_SECONDS 10

/** @brief サーバーへ登録できる最大メソッド ハンドラー数。 */
#define CPLAT_IPC_MAX_HANDLERS 64U

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          エンドポイントの空間スコープ。
     *
     *  @warning        @ref CPLAT_IPC_SCOPE_USER では、Windows の昇格の有無とログオンを区別しません。
     *                  昇格したサーバーが提供する操作は、昇格していない同じユーザーのプログラムも、昇格の確認を経ずに
     *                  使えます。管理者だけに許す操作は、サービスが @ref CPLAT_IPC_SCOPE_SYSTEM の宛先を
     *                  @ref CPLAT_IPC_ACCESS_CURRENT_USER で待ち受けて提供してください。
     */
    typedef enum cplat_ipc_scope
    {
        CPLAT_IPC_SCOPE_USER = 0,   /**< 同一ユーザー空間。 */
        CPLAT_IPC_SCOPE_SYSTEM = 1, /**< 共通サービス空間。サービスと、異なるユーザーのプロセスが通信する。 */
        CPLAT_IPC_SCOPE_CUSTOM = 2  /**< 呼び出し側指定の任意ベース ディレクトリ (テスト隔離向け)。 */
    } cplat_ipc_scope;
    static_assert(sizeof(cplat_ipc_scope) == sizeof(int), "cplat_ipc_scope must be int-sized");

    /**
     *  @brief          サーバー側エンドポイントのアクセス権ポリシー種別。
     *
     *  @ref CPLAT_IPC_SCOPE_SYSTEM では、Linux の root、Windows の LocalSystem と昇格した管理者は、どの種別でも接続できます。\n
     *  範囲の外のユーザーの接続は、OS が拒否します。グループの所属も、OS が判定します。
     */
    typedef enum cplat_ipc_access_mode
    {
        CPLAT_IPC_ACCESS_CURRENT_USER = 0, /**< サーバーと同じユーザーに許可 (既定)。 */
        CPLAT_IPC_ACCESS_GROUP = 1, /**< サーバーと同じユーザーと、指定したグループに許可 (SYSTEM スコープ専用)。 */
        CPLAT_IPC_ACCESS_AUTHENTICATED_USERS =
            2 /**< その PC の全ユーザーに許可。Windows は Authenticated Users (SYSTEM スコープ専用)。 */
    } cplat_ipc_access_mode;
    static_assert(sizeof(cplat_ipc_access_mode) == sizeof(int), "cplat_ipc_access_mode must be int-sized");

    /** @brief サーバー側エンドポイントのアクセス権ポリシー。 */
    typedef struct cplat_ipc_access_policy
    {
        cplat_ipc_access_mode mode; /**< アクセス権ポリシー種別。 */
        cplat_account_id group;     /**< CPLAT_IPC_ACCESS_GROUP で許可するグループ。ほかの種別では未設定にする。 */
    } cplat_ipc_access_policy;

    /**
     *  @brief          IPC 接続先エンドポイントの論理指定。
     *
     *  `namespace_name`、`instance_name`、`target_name` には `[A-Za-z0-9_-]` のみ使用できます。\n
     *  3 つの名前の組が異なれば、異なる宛先になります。@ref CPLAT_IPC_SCOPE_CUSTOM でも、`instance_name` が異なる
     *  サーバーを同時に動かせます。\n
     *  Windows のパイプの名前は大文字と小文字を区別しないため、大文字と小文字だけが異なる組は、同じ宛先になります。
     *  Linux では異なる宛先です。\n
     *  `custom_dir` は、宛先の名前の算出にだけ使います。ディレクトリの有無は確かめず、ファイルも作りません。\n
     *  Windows では、`custom_dir` のバックスラッシュと `/` を同じ文字として扱います。大文字と小文字の違いと、末尾の区切り文字の有無は、
     *  別の宛先として扱います。
     *
     *  @par            宛先の名前の長さ
     *  @parblock
     *  OS の宛先の名前は、3 つの名前を `.` で区切って作ります。省略した名前は、既定の名前に置き換えます。\n
     *  名前空間、インスタンス名、宛先名の長さの合計が、次の表の上限を超える場合は、サーバーの作成と接続の関数が
     *  `CPLAT_ERR_INVALID_ARGUMENT` を返します。名前を切り詰めることはありません。
     *
     *  Table: 宛先の名前と、名前の長さの合計の上限
     *
     *  | OS と空間スコープ | 宛先の名前 | OS の上限 | 合計の上限 |
     *  | --- | --- | --- | --- |
     *  | Linux の USER | `cplat-ipc-u<euid>.<namespace>.<instance>.<target>` | 107 バイト | 93 から euid の桁数を引いた値 |
     *  | Linux の CUSTOM | `cplat-ipc-c-<hash>.<namespace>.<instance>.<target>` | 107 バイト | 76 |
     *  | Linux の SYSTEM | `/run/<namespace>/<instance>/<target>/socket` | 107 バイト | 93 |
     *  | Windows の USER | `\\.\pipe\<namespace>.u.<SID>.<instance>.<target>` | 256 文字 | 242 から SID の長さを引いた値 |
     *  | Windows の CUSTOM | `\\.\pipe\<namespace>.c.<hash>.<instance>.<target>` | 256 文字 | 226 |
     *  | Windows の SYSTEM | `\\.\pipe\<namespace>.s.<instance>.<target>` | 256 文字 | 243 |
     *
     *  `<hash>` は、`custom_dir` から計算する 16 桁の 16 進数です。\n
     *  see: https://man7.org/linux/man-pages/man7/unix.7.html
     *  see: https://learn.microsoft.com/en-us/windows/win32/ipc/pipe-names
     *  @endparblock
     *
     *  @par            共通サービス空間のソケット ファイル
     *  @ref CPLAT_IPC_SCOPE_SYSTEM では、Linux は `/run/<namespace>/<instance>/<target>/socket` のソケット ファイルを使います。\n
     *  サーバーは、ディレクトリの所有者が root かサーバーのユーザーで、ほかのユーザーが書けないことを確かめます。
     *  root のサーバーは、ディレクトリがなければ作ります。専用のユーザーのサーバーでは、管理者が systemd の
     *  `RuntimeDirectory=<namespace>/<instance>/<target>` で用意します。
     *
     *  @par            サーバーのユーザー
     *  `server_user` は、@ref CPLAT_IPC_SCOPE_SYSTEM のサーバーを専用のユーザーで動かす場合に、サーバーとクライアントの
     *  両方で指定します。種別が @ref CPLAT_ACCOUNT_KIND_NONE の場合は、Linux の root、Windows の LocalSystem を
     *  サーバーのユーザーとみなします。ほかの空間スコープでは指定できず、`CPLAT_ERR_INVALID_ARGUMENT` を返します。
     */
    typedef struct cplat_ipc_endpoint
    {
        cplat_ipc_scope scope;        /**< 空間スコープ。 */
        cplat_account_id server_user; /**< CPLAT_IPC_SCOPE_SYSTEM で期待するサーバーのユーザー (未設定時は既定)。 */
        const char *namespace_name;   /**< 名前空間 (NULL または空文字列時は既定 "cplat-ipc")。 */
        const char *instance_name;    /**< インスタンス識別子 (NULL または空文字列時は既定 "default")。 */
        const char *target_name;      /**< 宛先プロセス識別名 (NULL・空文字列不可)。 */
        const char *custom_dir; /**< CPLAT_IPC_SCOPE_CUSTOM 時のベース ディレクトリ (UTF-8。NULL と空文字列は不可)。 */
    } cplat_ipc_endpoint;

    /** @brief 持続接続クライアント ハンドル (不透明型)。 */
    typedef struct cplat_ipc_client cplat_ipc_client;

    /** @brief 汎用 IPC サーバー ハンドル (不透明型)。 */
    typedef struct cplat_ipc_server cplat_ipc_server;

    /**
     *  @brief          サーバー側メソッド ハンドラー関数型。
     *  @param[in]      method_id         呼び出されたメソッド ID。
     *  @param[in]      peer_user         要求を送ったユーザーの識別子。NULL にはならず、種別は常に
     *                                    @ref CPLAT_ACCOUNT_KIND_USER です。ハンドラーが戻るまで有効です。
     *  @param[in]      request_data      要求ペイロード。`request_size == 0` の場合は NULL 可。
     *  @param[in]      request_size      要求ペイロード長 [byte]。
     *  @param[out]     response_buffer   応答ペイロードの格納先。
     *  @param[in]      response_size     @p response_buffer の容量 [byte]。
     *  @param[out]     response_size_out 書き込んだ応答ペイロード長 [byte] の格納先。
     *  @param[in]      user_context      登録時に渡した任意コンテキスト。
     *  @return         処理結果コード (`CPLAT_OK` または `CPLAT_ERR_*`)。クライアントの `status_out` へ返却されます。
     *                  任意の `CPLAT_ERR_*` を返してよく、IPC 層の判断には影響しません。
     *
     *  ハンドラーは、有限の時間で戻る必要があります。戻らないハンドラーは、サーバーの停止 (@ref cplat_ipc_server_stop) を
     *  `CPLAT_ERR_TIMEOUT` にします。
     *
     *  @ref CPLAT_IPC_SCOPE_USER と @ref CPLAT_IPC_SCOPE_CUSTOM の @p peer_user は、サーバーと同じユーザーです。
     *
     *  @par            スレッド セーフ
     *  ハンドラーは複数のワーカー スレッドから同時に呼び出されるため、共有状態は呼び出し側で同期してください。
     */
    typedef int (*cplat_ipc_handler_fn)(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                                        size_t request_size, void *response_buffer, size_t response_size,
                                        size_t *response_size_out, void *user_context);

    /**
     *  @brief          サーバー生成オプション。整数の項目は 0 の場合に、時間の項目はゼロ初期化の場合に、既定値を適用します。
     *
     *  受信中の接続の数だけ、ペイロードの領域が必要です。合計の受信バイト数の上限は設けません。
     *  メモリの最悪値は `max_connections` × `max_payload_size` です (既定で 128 MiB)。
     *  必要に応じて、これらのオプションで調整してください。
     *  idle_timeout と io_timeout は、制御種別が `CPLAT_TIMESPAN_CONTROL_VALUE` の場合に、正規形の正の有限時間を指定します。
     *  時間幅 0、負値、無期限、および制御種別の `CPLAT_TIMESPAN_CONTROL_DISABLED` は指定できません。ゼロ初期化した項目には既定値を適用します。
     *
     *  @ref CPLAT_IPC_SCOPE_SYSTEM では、1 人のユーザーが使い切ってほかのユーザーが接続できなくなるのを防ぐため、次の動作が加わります。\n
     *  `max_connections_per_user` を超えた接続は、応答を返さずに切断します。`max_connections` より大きい値も指定できますが、
     *  その場合は `max_connections` が先に働きます。\n
     *  接続してから最初のデータが届くまでの期限は、`idle_timeout` ではなく `io_timeout` です。最初の要求の後は `idle_timeout` に戻ります。\n
     *  ほかの空間スコープでは、`max_connections_per_user` を使わず、最初のデータが届くまでの期限も `idle_timeout` です。
     */
    typedef struct cplat_ipc_server_options
    {
        cplat_ipc_access_policy access_policy; /**< アクセス権ポリシー。 */
        uint32_t worker_count;                 /**< 固定ワーカー スレッド数 (0 時は既定値)。 */
        uint32_t max_connections;              /**< 最大同時接続数上限 (0 時は既定値)。 */
        uint32_t max_connections_per_user;     /**< 1 人のユーザーの最大同時接続数 (0 時は全体の 1/4。最小 1)。 */
        uint32_t max_payload_size;             /**< 最大ペイロード長 [byte] (0 時は既定値)。 */
        cplat_timespan_setting idle_timeout;   /**< 持続接続アイドル切断期限 (既定 30 [s])。 */
        cplat_timespan_setting io_timeout;     /**< 1 要求の送受信タイムアウト (既定 5 [s])。 */
    } cplat_ipc_server_options;

    /**
     *  @brief          単発接続で同期要求を送信し応答を受け取ります。
     *  @param[in]      endpoint          接続先エンドポイント。NULL 不可。
     *  @param[in]      method_id         呼び出すメソッド ID。
     *  @param[in]      request_data      要求ペイロード。`request_size == 0` の場合のみ NULL 可。
     *  @param[in]      request_size      要求ペイロード長 [byte]。
     *  @param[out]     response_buffer   応答ペイロード格納先。`response_size == 0` の場合のみ NULL 可。
     *  @param[in]      response_size     @p response_buffer の容量 [byte]。
     *  @param[out]     response_size_out 応答ペイロード長 [byte] の格納先。NULL 可。
     *                                    `CPLAT_ERR_BUFFER_TOO_SMALL` 時には必要なバイト数を格納します。
     *  @param[out]     status_out        サーバーの処理側の関数が返した結果コードの格納先。NULL 可。
     *                                    戻り値が `CPLAT_OK` の場合だけ書き込みます。
     *  @param[in]      timeout           呼び出し全体の待機時間。無期限は `cplat_timespan_infinity()`、即時判定は
     *                                    `cplat_timespan_zero()` を渡します。有限値は正規形の非負値にしてください。
     *                                    接続から応答受信までの合計時間です。
     *  @param[out]     detail_out        詳細エラーの格納先。NULL 可。
     *  @return         IPC 層の結果 (`CPLAT_OK` または `CPLAT_ERR_*`) を返します。タイムアウトが負値または
     *                  非正規形の場合は `CPLAT_ERR_INVALID_ARGUMENT` を返します。
     *
     *  正しい応答を受け取った場合は、処理側の関数が返した結果にかかわらず `CPLAT_OK` を返し、処理側の結果を
     *  @p status_out へ格納します。サーバーの IPC 層が処理側を呼ばずに返した結果 (未登録のメソッドの
     *  `CPLAT_ERR_NOT_FOUND`、応答が大きすぎる場合の `CPLAT_ERR_LIMIT_EXCEEDED`) は、戻り値として返します。
     *
     *  クライアントの要求と応答のペイロードの上限は、@ref CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE (1 MiB) に固定されています。
     *  サーバーの `max_payload_size` を大きくしても、この上限は変わりません。@p request_size が上限を超える場合は
     *  送信せずに `CPLAT_ERR_LIMIT_EXCEEDED` を返します。上限を超える応答は不正なフレームとして扱い、
     *  `CPLAT_ERR_CORRUPT_DATA` を返します。
     *
     *  接続したサーバーのユーザーが期待するユーザーと異なる場合と、サーバーのユーザーを取得できない場合は、要求を送らずに
     *  接続を閉じ、`CPLAT_ERR_PERMISSION_DENIED` を返します。期待するユーザーは、@ref CPLAT_IPC_SCOPE_SYSTEM では
     *  @ref cplat_ipc_endpoint の `server_user`、ほかの空間スコープでは自身と同じユーザーです。\n
     *  サーバーが接続を許していないユーザーから呼び出した場合も、`CPLAT_ERR_PERMISSION_DENIED` を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_call(const cplat_ipc_endpoint *endpoint, uint32_t method_id,
                                                      const void *request_data, size_t request_size,
                                                      void *response_buffer, size_t response_size,
                                                      size_t *response_size_out, int *status_out,
                                                      cplat_timespan timeout, cplat_error *detail_out);

    /**
     *  @brief          持続接続クライアントを開きます。
     *  @param[in]      endpoint   接続先エンドポイント。NULL 不可。
     *  @param[in]      timeout    接続待機時間。正規形の非負時間または無期限を指定します。ゼロは即時判定です。
     *                             無期限は `cplat_timespan_infinity()` を渡します。
     *  @param[out]     client_out 生成したクライアント ハンドルの格納先。NULL 不可。失敗時は NULL。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。タイムアウトが負値または非正規形の場合は
     *                  `CPLAT_ERR_INVALID_ARGUMENT` を返します。
     *
     *  接続したサーバーのユーザーが期待するユーザーと異なる場合と、サーバーのユーザーを取得できない場合は、要求を送らずに
     *  接続を閉じ、`CPLAT_ERR_PERMISSION_DENIED` を返します。期待するユーザーは、@ref CPLAT_IPC_SCOPE_SYSTEM では
     *  @ref cplat_ipc_endpoint の `server_user`、ほかの空間スコープでは自身と同じユーザーです。\n
     *  サーバーが接続を許していないユーザーから呼び出した場合も、`CPLAT_ERR_PERMISSION_DENIED` を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_client_open(const cplat_ipc_endpoint *endpoint, cplat_timespan timeout,
                                                             cplat_ipc_client **client_out, cplat_error *detail_out);

    /**
     *  @brief          持続接続上で同期要求を送信し応答を受け取ります。
     *  @param[in]      client            開いた持続接続ハンドル。NULL 不可。
     *  @param[in]      method_id         呼び出すメソッド ID。
     *  @param[in]      request_data      要求ペイロード。`request_size == 0` の場合のみ NULL 可。
     *  @param[in]      request_size      要求ペイロード長 [byte]。
     *  @param[out]     response_buffer   応答ペイロード格納先。`response_size == 0` の場合のみ NULL 可。
     *  @param[in]      response_size     @p response_buffer の容量 [byte]。
     *  @param[out]     response_size_out 応答ペイロード長 [byte] の格納先。NULL 可。
     *                                    `CPLAT_ERR_BUFFER_TOO_SMALL` 時には必要なバイト数を格納します。
     *  @param[out]     status_out        サーバーの処理側の関数が返した結果コードの格納先。NULL 可。
     *                                    戻り値が `CPLAT_OK` の場合だけ書き込みます。
     *  @param[in]      timeout           呼び出し全体の待機時間。正規形の非負時間または無期限を指定します。
     *                                    ゼロは即時判定です。必要な場合の接続し直しを含みます。
     *                                    無期限は `cplat_timespan_infinity()` を渡します。
     *  @param[out]     detail_out        詳細エラーの格納先。NULL 可。
     *  @return         IPC 層の結果 (`CPLAT_OK` または `CPLAT_ERR_*`) を返します。タイムアウトが負値または
     *                  非正規形の場合は `CPLAT_ERR_INVALID_ARGUMENT` を返します。
     *
     *  呼び出しが IPC 層の失敗 (期限切れ、接続の切断、不正なフレーム、版の不一致) で終わった場合は、
     *  その失敗の結果コードを返し、接続を閉じます。次の呼び出しは、送信の前に接続し直します。\n
     *  接続が生きているように見えても、送信の前に相手の切断を確かめ、切断されていれば接続し直します。\n
     *  失敗した要求は再送しません。\n
     *  送信の直後に相手が切断した場合は、要求が処理されたかを判断できないため `CPLAT_ERR_EOF` を返し、再送しません。
     *  サーバーのアイドル切断の境界では、まれに 1 回この結果になる場合があります。\n
     *  `CPLAT_ERR_BUFFER_TOO_SMALL`、サーバーの IPC 層の判定 (`CPLAT_ERR_NOT_FOUND` など)、および処理側の結果は、
     *  接続を閉じません。
     *
     *  クライアントの要求と応答のペイロードの上限は、@ref CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE (1 MiB) に固定されています。
     *  サーバーの `max_payload_size` を大きくしても、この上限は変わりません。@p request_size が上限を超える場合は
     *  送信せずに `CPLAT_ERR_LIMIT_EXCEEDED` を返します。上限を超える応答は不正なフレームとして扱い、
     *  `CPLAT_ERR_CORRUPT_DATA` を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。同一 @p client に対する複数スレッドからの呼び出しは内部ロックで直列化します。
     *  ただし @ref cplat_ipc_client_close との同時呼び出しはできません。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_client_call(cplat_ipc_client *client, uint32_t method_id,
                                                             const void *request_data, size_t request_size,
                                                             void *response_buffer, size_t response_size,
                                                             size_t *response_size_out, int *status_out,
                                                             cplat_timespan timeout, cplat_error *detail_out);

    /**
     *  @brief          持続接続クライアントを閉じて破棄します。
     *  @param[in]      client 破棄するハンドル。NULL 可。
     *
     *  @par            スレッド セーフ
     *  異なるハンドルに対する呼び出しは同時に実行できます。同一ハンドルに対する他操作との同時呼び出しはできません。
     */
    CPLAT_IPC_EXPORT void CPLAT_IPC_API cplat_ipc_client_close(cplat_ipc_client *client);

    /**
     *  @brief          汎用 IPC サーバーを生成します (まだ待ち受けは開始しません)。
     *  @param[in]      endpoint   待ち受けエンドポイント。NULL 不可。
     *  @param[in]      options    サーバー オプション。NULL の場合はすべて既定値を使用します。
     *  @param[out]     server_out 生成したサーバー ハンドルの格納先。NULL 不可。失敗時は NULL。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。オプションの時間幅が 0、負値、非正規形、
     *                  無期限、または制御種別が無効 (`CPLAT_TIMESPAN_CONTROL_DISABLED` 等) の場合は
     *                  `CPLAT_ERR_INVALID_ARGUMENT` を返します。
     *
     *  次の指定も `CPLAT_ERR_INVALID_ARGUMENT` を返します。
     *  - @ref CPLAT_IPC_SCOPE_SYSTEM 以外で、@ref CPLAT_IPC_ACCESS_GROUP か @ref CPLAT_IPC_ACCESS_AUTHENTICATED_USERS を指定した。
     *  - @ref CPLAT_IPC_ACCESS_GROUP で、`group` の種別が @ref CPLAT_ACCOUNT_KIND_GROUP ではない。
     *  - @ref CPLAT_IPC_ACCESS_GROUP 以外で、`group` を設定した。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_server_create(const cplat_ipc_endpoint *endpoint,
                                                               const cplat_ipc_server_options *options,
                                                               cplat_ipc_server **server_out, cplat_error *detail_out);

    /**
     *  @brief          サーバーへメソッド ハンドラーを登録します。
     *  @param[in]      server       対象のサーバー。NULL 不可。@ref cplat_ipc_server_start 前に呼び出してください。
     *  @param[in]      method_id    登録するメソッド ID。
     *  @param[in]      handler      ハンドラー関数。NULL 不可。
     *  @param[in]      user_context ハンドラーへ渡す任意コンテキスト。NULL 可。
     *  @return         `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_BUSY` (起動済み)、
     *                  `CPLAT_ERR_DUPLICATE_DEFINITION`、`CPLAT_ERR_LIMIT_EXCEEDED` のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  同一サーバーに対する操作は呼び出し側で直列化してください。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_server_register_handler(cplat_ipc_server *server, uint32_t method_id,
                                                                         cplat_ipc_handler_fn handler,
                                                                         void *user_context);

    /**
     *  @brief          サーバーの待ち受けとワーカー スレッド プールを開始します。
     *  @param[in]      server     対象のサーバー。NULL 不可。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
     *                  すでに起動済みのサーバー、または同一エンドポイントで別サーバーが稼働中の場合は
     *                  `CPLAT_ERR_BUSY` を返します。
     *
     *  @ref CPLAT_IPC_SCOPE_SYSTEM では、次の場合にも失敗します。
     *  - 自身のユーザーが、期待するサーバーのユーザーと異なる場合は `CPLAT_ERR_PERMISSION_DENIED` を返します。
     *  - Linux で、宛先のディレクトリの所有者か権限が安全ではない場合は `CPLAT_ERR_PERMISSION_DENIED` を返します。
     *  - Linux で、root 以外のユーザーのサーバーに、宛先のディレクトリが用意されていない場合は `CPLAT_ERR_NOT_FOUND` を返します。
     *
     *  Windows では、スレッドが別のユーザーを偽装している間は起動できません。
     *
     *  @warning        Windows の @ref CPLAT_IPC_SCOPE_USER では、昇格の有無とログオンを区別しません。
     *                  昇格したサーバーが提供する操作は、昇格していない同じユーザーのプログラムも、昇格の確認を経ずに
     *                  使えます。管理者だけに許す操作は、サービスが @ref CPLAT_IPC_SCOPE_SYSTEM の宛先を
     *                  @ref CPLAT_IPC_ACCESS_CURRENT_USER で待ち受けて提供してください。接続できるのは、Windows では
     *                  LocalSystem と昇格した管理者、Linux では root だけになります。
     *
     *  @par            スレッド セーフ
     *  同一サーバーに対する操作は呼び出し側で直列化してください。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_server_start(cplat_ipc_server *server, cplat_error *detail_out);

    /**
     *  @brief          サーバーを停止し、稼働中のスレッドの終了を期限付きで待機します。
     *  @param[in]      server     対象のサーバー。NULL 不可。
     *  @param[in]      timeout    停止待機時間。ゼロは即時判定、無期限は `cplat_timespan_infinity()` です。
     *                             終了処理では @ref CPLAT_IPC_DEFAULT_STOP_TIMEOUT_SECONDS 秒から時間幅を構築して渡します。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。タイムアウトが負値または非正規形の場合は
     *                  `CPLAT_ERR_INVALID_ARGUMENT` を返します。未起動または停止済みなら `CPLAT_OK` を返します。
     *                  期限までに、スレッドの終了、または取り消した入出力の完了を確認できなかった場合は
     *                  `CPLAT_ERR_TIMEOUT` を返します。
     *
     *  待ち受けとすべての接続を閉じ、スレッドの終了と、取り消した入出力の完了を待ちます。\n
     *  `CPLAT_ERR_TIMEOUT` の場合、サーバーは停止が未完了の状態で残り、再度この関数を呼んで続きを待てます。
     *  スレッドがサーバーを参照し続けるため、呼び出し側は資源を解放できません。
     *  期限なしで待つ @ref cplat_ipc_server_dispose も、呼ばないでください。
     *  終了処理では、ログを残して、@ref cplat_ipc_server_dispose を呼ばずにプロセスを終了してください
     *  (資源のリークより、終了処理が停止しないことを優先します)。\n
     *  ハンドラーが戻らない場合が、期限切れの主な原因です。
     *
     *  @par            スレッド セーフ
     *  同一サーバーに対する操作は呼び出し側で直列化してください。
     */
    CPLAT_IPC_EXPORT int CPLAT_IPC_API cplat_ipc_server_stop(cplat_ipc_server *server, cplat_timespan timeout,
                                                             cplat_error *detail_out);

    /**
     *  @brief          サーバー ハンドルを破棄します。稼働中の場合は、期限なしで停止を待ってから解放します。
     *  @param[in]      server 破棄するサーバー。NULL 可。
     *
     *  停止が完了しなかった場合は、資源を解放せずに戻ります。
     *
     *  @par            スレッド セーフ
     *  異なるサーバーに対する呼び出しは同時に実行できます。同一サーバーに対する他操作との同時呼び出しはできません。
     */
    CPLAT_IPC_EXPORT void CPLAT_IPC_API cplat_ipc_server_dispose(cplat_ipc_server *server);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_IPC_IPC_H */
