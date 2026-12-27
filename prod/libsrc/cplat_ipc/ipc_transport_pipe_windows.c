/**
 *******************************************************************************
 *  @file           ipc_transport_pipe_windows.c
 *  @brief          Windows の名前付きパイプ (IOCP) による、汎用 IPC 層のトランスポートを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_transport.h>

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>

    #include <cplat/account/account.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/string.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/sync/atomic.h>
    #include <cplat/sync/sync.h>
    #include <cplat/sync/wait_timer_windows.h>
    #include <cplat/win32/win32.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>

    #define CPLAT_IPC_INTERNAL_IOCP_KEY_ACCEPT ((ULONG_PTR)1U)
    #define CPLAT_IPC_INTERNAL_IOCP_KEY_WAKEUP ((ULONG_PTR)2U)

    /*
     * conn の寿命の状態 (ビット)。IOCP に投入した読み込みの完了通知が届くまで、conn を解放しない。
     * 取り消した読み込みの完了通知は、conn を完了キーとして後から届くため、完了通知を受け取った側 (リアクター) と
     * 閉じた側 (conn_close) のうち、後に動いた側が解放する。
     * 状態 (state) と未受け取りの読み込みの数 (pending_reads) のアトミック操作は、置き換える前の Interlocked* が
     * 完全な障壁であったことに合わせ、すべて SEQ_CST とする。I/O スレッドと閉じる側の間で、状態とともに conn の
     * 解放の責任を受け渡すためである。
     */
    #define CPLAT_IPC_INTERNAL_PIPE_STATE_READ_PENDING ((int32_t)0x1)
    #define CPLAT_IPC_INTERNAL_PIPE_STATE_CLOSING      ((int32_t)0x2)

    /* ERROR_PIPE_BUSY の後に、接続を再試行するまでの待機時間 [ms]。 */
    #define CPLAT_IPC_INTERNAL_PIPE_BUSY_RETRY_MS 5

    /*
     * 認証済みの全ユーザー (Authenticated Users) の SID。
     * see: https://learn.microsoft.com/en-us/windows/win32/secauthz/well-known-sids
     */
    #define CPLAT_IPC_INTERNAL_AUTHENTICATED_USERS_SID "S-1-5-11"

struct cplat_ipc_internal_transport_conn
{
    OVERLAPPED read_ov;
    HANDLE handle;
    cplat_internal_wait_timer wait_timer; /* 1 回の要求または応答の送受信の間、待機で使い回すタイマー */
    void *user_data;
    cplat_atomic_i32 state;
    int iocp_bound;
    int read_armed;
    int has_peek_byte;
    int accepted; /* 待ち受けで受け付けた接続は 1、接続した側は 0 */
    int received; /* 受け付けた接続が 1 [byte] 以上を受け取った後は 1 */
    uint8_t peek_byte;
    uint8_t pad[3];
};

struct cplat_ipc_internal_transport_listener
{
    char address[CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE];
    HANDLE first_pipe;
    cplat_account_id allowed_client; /* 接続を追加で許すアカウント。追加しない場合は、種別が未設定 */
    uint32_t pad;
};

struct cplat_ipc_internal_transport_reactor
{
    OVERLAPPED accept_ov;
    cplat_ipc_internal_transport_listener *listener;
    HANDLE iocp;
    HANDLE accept_pipe;
    HANDLE retired_pipe; /* 受け付けに失敗したパイプ。次のパイプを作るまで開いたままにし、名前が空くのを防ぐ */
    cplat_local_lock *lock;
    int accept_pending;
    cplat_atomic_i32 pending_reads; /* IOCP へ完了通知が届く読み込みのうち、まだ受け取っていない数 */
    int draining;                   /* reactor_drain を開始したら 1。受け付けを再開しない */
    int accept_stalled;             /* 受け付けの再開に失敗したら 1。次の reactor_wait で再試行する */
};

/**
 *  @brief          接続先へ期限まで接続を試み、接続ハンドルを返します。
 *  @param[in]      resolved    解決済みのエンドポイント。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     conn_out    接続したハンドルの格納先。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                                   cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out);

/**
 *  @brief          期限までに、指定した長さをすべて送信します。
 *  @param[in]      conn        対象の接続。
 *  @param[in]      buf         送信するデータ。
 *  @param[in]      size        長さ [byte]。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
                                  cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          期限までに、指定した長さをすべて受信します。
 *  @param[in]      conn        対象の接続。
 *  @param[out]     buf         受信したデータの格納先。
 *  @param[in]      size        長さ [byte]。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size,
                                  cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          待たずに、受信できる分だけを受信します。
 *  @param[in]      conn         対象の接続。
 *  @param[out]     buf          受信したデータの格納先。
 *  @param[in]      capacity     バッファーの容量 [byte]。
 *  @param[out]     received_out 受信したバイト数の格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        リアクターが先読みした 1 [byte] を、先頭に返します。
 *                  `PeekNamedPipe` で読み取れるバイト数を確かめてから読むため、読み込みは待たずに完了します。
 */
static int pipe_win_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity,
                                   size_t *received_out, cplat_error *detail_out);

/**
 *  @brief          送信の前に、相手が切断していないかを確かめます。
 *  @param[in]      conn 対象の接続。
 *  @return         再利用できる場合は 1、相手が切断したか想定外のデータがある場合は 0 を返します。
 *
 *  @details        切断されているか、想定外の受信済みデータがある場合は、接続を再利用できないと判断します。
 */
static int pipe_win_conn_peer_alive(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          接続相手のユーザーの識別子を取得します。
 *  @param[in]      conn       対象の接続。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        受け付けた側は、最後に読んだデータの相手を識別するため、まだ 1 [byte] も受け取っていない場合は
 *                  OS へ問い合わせずに `CPLAT_ERR_WOULD_BLOCK` を返します。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient
 */
static int pipe_win_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                       cplat_error *detail_out);

/**
 *  @brief          接続の送信側だけを閉じる操作です。名前付きパイプでは、何もせずに成功を返します。
 *  @param[in]      conn       対象の接続。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         常に `CPLAT_OK` を返します。
 *
 *  @details        名前付きパイプには、送信側だけを閉じる操作がありません。
 *                  呼び出し側は、受信したデータの読み捨てだけを行います。
 *                  `FlushFileBuffers` による相手の読み取りの待機は、I/O スレッドを止めるため行いません。
 */
static int pipe_win_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out);

/**
 *  @brief          待機で使い回したタイマーを閉じます。
 *  @param[in,out]  conn 対象の接続。
 */
static void pipe_win_conn_end_waits(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          接続を閉じ、ハンドルを解放します。
 *  @param[in]      conn 対象の接続。
 *
 *  @details        IOCP に投入した読み込みの完了通知が届いていない場合は、解放をリアクターへ任せます。
 *                  取り消した読み込みの完了通知が、解放済みの @p conn を完了キーとして後から届くことを防ぎます。
 */
static void pipe_win_conn_close(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          待ち受けを開き、同じ宛先の二重起動を排他します。
 *  @param[in]      resolved     解決済みのエンドポイント。
 *  @param[in]      policy       アクセス権ポリシー。NULL 可。
 *  @param[out]     listener_out 開いたリスナーの格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved,
                                  const cplat_ipc_access_policy *policy,
                                  cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out);

/**
 *  @brief          待ち受けを閉じます。
 *  @param[in]      listener 対象のリスナー。
 */
static void pipe_win_listener_close(cplat_ipc_internal_transport_listener *listener);

/**
 *  @brief          接続の監視 (リアクター) を作ります。
 *  @param[in]      listener        対象のリスナー。
 *  @param[in]      max_connections 最大同時接続数。
 *  @param[out]     reactor_out     作成したリアクターの格納先。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                                   cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out);

/**
 *  @brief          接続を監視対象に加えます。
 *  @param[in]      reactor    対象のリアクター。
 *  @param[in]      conn       対象の接続。
 *  @param[in]      user_data  登録時に渡した任意ポインター。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor,
                                     cplat_ipc_internal_transport_conn *conn, void *user_data, cplat_error *detail_out);

/**
 *  @brief          接続を監視対象から外します。
 *  @param[in]      reactor 対象のリアクター。
 *  @param[in]      conn    対象の接続。
 */
static void pipe_win_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor,
                                         cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          受け付けと読み取り可能のイベントを待ちます。
 *  @param[in]      reactor         対象のリアクター。
 *  @param[in]      timeout         待機時間。無期限を指定できます。
 *  @param[out]     events_out      イベントの格納先。
 *  @param[in]      max_events      @p events_out の要素数。
 *  @param[out]     event_count_out 返したイベントの件数の格納先。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                                 cplat_ipc_internal_reactor_event *events_out, size_t max_events,
                                 size_t *event_count_out, cplat_error *detail_out);

/**
 *  @brief          待機中のリアクターを起こします。
 *  @param[in]      reactor 対象のリアクター。
 */
static void pipe_win_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          取り消した入出力の完了通知を、期限まで受け取ります。
 *  @param[in]      reactor    対象のリアクター。
 *  @param[in]      deadline   単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int pipe_win_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                                  cplat_error *detail_out);

/**
 *  @brief          リアクターを破棄します。
 *  @param[in]      reactor 対象のリアクター。
 */
static void pipe_win_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          接続を許す範囲から、接続を追加で許すアカウントを求めます。
 *  @param[in]      policy     アクセス権ポリシー。NULL 可。
 *  @param[out]     client_out アカウントの格納先。追加しない場合は、種別を未設定にします。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int resolve_allowed_client(const cplat_ipc_access_policy *policy, cplat_account_id *client_out);

/**
 *  @brief          待ち受けの宛先のパイプを、接続を許す範囲に応じた権限で 1 つ作成します。
 *  @param[in]      listener   対象のリスナー。
 *  @param[in]      flags      所有者限定に加えて指定する `CPLAT_NAMED_PIPE_*` 。
 *  @param[out]     pipe_out   作成したハンドルの格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int create_listener_pipe(const cplat_ipc_internal_transport_listener *listener, uint32_t flags, HANDLE *pipe_out,
                                cplat_error *detail_out);

/**
 *  @brief          受け付けに失敗したパイプを、次のパイプを作るまで保持します。
 *  @param[in]      reactor 対象のリアクター。
 *  @param[in]      pipe    受け付けに失敗したパイプ。
 *
 *  @details        保持している間に新しいクライアントが接続しないよう、@p pipe を切断します。
 *                  すでに保持しているパイプがある場合は、名前が空くことはないため、@p pipe を閉じます。
 */
static void retire_pipe(cplat_ipc_internal_transport_reactor *reactor, HANDLE pipe);

/**
 *  @brief          保持しているパイプを閉じます。保持していない場合は、何もしません。
 *  @param[in]      reactor 対象のリアクター。
 */
static void close_retired_pipe(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          次の接続の受け付けを、IOCP で非同期に開始します。
 *  @param[in]      reactor       対象のリアクター。
 *  @param[in]      existing_pipe 受け付けに使う既存のパイプ。INVALID_HANDLE_VALUE の場合は新しく作る。
 *  @param[out]     detail_out    詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        成功した場合は、以前に受け付けに失敗したパイプを閉じます。
 *                  失敗した場合は、宛先の名前をほかのユーザーが使えないよう、受け付けに失敗したパイプを 1 つ保持します。
 */
static int start_async_accept(cplat_ipc_internal_transport_reactor *reactor, HANDLE existing_pipe,
                              cplat_error *detail_out);

/**
 *  @brief          1 回の重ね合わせ読み込みまたは書き込みを行い、完了まで待ちます。
 *  @param[in,out]  conn            対象の接続。
 *  @param[in]      is_write        0 以外なら書き込み、0 なら読み込み。
 *  @param[in,out]  buf             送受信するデータ。
 *  @param[in]      size            長さ [byte]。
 *  @param[out]     transferred_out 転送したバイト数の格納先。
 *  @param[in]      deadline        単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        IOCP に関連付け済みのハンドルでも、同期待ちへ完了を閉じ込めるため、イベントの下位ビット 1 を立てます。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus
 */
static int run_overlapped(cplat_ipc_internal_transport_conn *conn, int is_write, void *buf, DWORD size,
                          DWORD *transferred_out, cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          重ね合わせ入出力の完了を期限まで待ち、期限切れでは取り消して完了を待ってから戻ります。
 *  @param[in,out]  conn            対象の接続。待機のタイマーを使い回します。
 *  @param[in]      ov              対象の OVERLAPPED 構造体。
 *  @param[out]     transferred_out 転送したバイト数の格納先。
 *  @param[in]      deadline        単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        `OVERLAPPED` 構造体とバッファーは呼び出し元のスタック上にあるため、取り消した入出力の完了前には戻りません。
 *                  取り消しより先に入出力が完了していた場合は、その転送量を @p transferred_out へ反映して成功を返します。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/fileio/canceling-pending-i-o-operations
 */
static int wait_overlapped_io(cplat_ipc_internal_transport_conn *conn, OVERLAPPED *ov, DWORD *transferred_out,
                              cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          Win32 のエラーを cplat の結果コードへ変換します。
 *  @param[in]      err        Win32 のエラー値。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         対応する cplat の結果コードを返します。
 */
static int map_win32_result(DWORD err, cplat_error *detail_out);

/**
 *  @brief          32 ビット整数のビットを、アトミックに立てます。
 *  @param[in,out]  atomic 操作する値。
 *  @param[in]      bits   立てるビット。
 *  @return         変更の前の値を返します。
 *
 *  @details        cplat のアトミック操作に論理和がないため、比較交換の繰り返しで実装します。
 *                  `InterlockedOr` と同じく完全な障壁とするため、メモリ順序は SEQ_CST です。
 */
static int32_t atomic_fetch_or_i32(cplat_atomic_i32 *atomic, int32_t bits);

/**
 *  @brief          32 ビット整数とマスクの論理積を、アトミックに格納します。
 *  @param[in,out]  atomic 操作する値。
 *  @param[in]      mask   残すビットのマスク。
 *  @return         変更の前の値を返します。
 *
 *  @details        cplat のアトミック操作に論理積がないため、比較交換の繰り返しで実装します。
 *                  `InterlockedAnd` と同じく完全な障壁とするため、メモリ順序は SEQ_CST です。
 */
static int32_t atomic_fetch_and_i32(cplat_atomic_i32 *atomic, int32_t mask);

static const cplat_ipc_internal_transport_ops g_pipe_win_ops = {
    pipe_win_client_connect,   pipe_win_conn_send_all,       pipe_win_conn_recv_all,      pipe_win_conn_recv_some,
    pipe_win_conn_peer_alive,  pipe_win_conn_get_peer_user,  pipe_win_conn_shutdown_send, pipe_win_conn_end_waits,
    pipe_win_conn_close,       pipe_win_listener_open,       pipe_win_listener_close,     pipe_win_reactor_create,
    pipe_win_reactor_add_conn, pipe_win_reactor_remove_conn, pipe_win_reactor_wait,       pipe_win_reactor_wakeup,
    pipe_win_reactor_drain,    pipe_win_reactor_destroy};

/* Doxygen コメントは、宣言に記載 */

const cplat_ipc_internal_transport_ops *cplat_ipc_internal_transport_pipe_windows_ops(void)
{
    return &g_pipe_win_ops;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                                   cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out)
{
    HANDLE handle = INVALID_HANDLE_VALUE;
    cplat_ipc_internal_transport_conn *conn = NULL;
    int rc;

    *conn_out = NULL;

    for (;;)
    {
        /*
         * 偽装レベルを識別に制限し、パイプ名を先に取得した偽のサーバーが、クライアントの権限で処理できないようにする。
         * see: https://learn.microsoft.com/en-us/windows/win32/ipc/impersonating-a-named-pipe-client
         *
         * サーバーが接続を許したアカウントには、読み書きの権利だけがある。GENERIC_WRITE は、パイプのインスタンスを
         * 追加で作る権利も要求して拒否されるため、すべての宛先で、読み書きに要る権利だけを要求する。
         * see: https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights
         */
        handle = CreateFileU(resolved->address, FILE_GENERIC_READ | FILE_WRITE_DATA, 0U, NULL, OPEN_EXISTING,
                             FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
        if (handle != INVALID_HANDLE_VALUE)
        {
            break;
        }

        {
            DWORD err = GetLastError();
            if (err == ERROR_PIPE_BUSY)
            {
                int32_t remaining_ms;
                cplat_timespan retry_wait;

                /* 残り時間を求められない場合は、期限切れと同じく扱う。 */
                if ((cplat_deadline_remaining_wait_milliseconds(&deadline, &remaining_ms) != CPLAT_OK) ||
                    (remaining_ms == 0))
                {
                    return CPLAT_ERR_TIMEOUT;
                }

                rc = cplat_timespan_from_milliseconds(CPLAT_IPC_INTERNAL_PIPE_BUSY_RETRY_MS, &retry_wait);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }

                rc = cplat_sleep(retry_wait);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }

                continue;
            }

            return map_win32_result(err, detail_out);
        }
    }

    conn = (cplat_ipc_internal_transport_conn *)cplat_calloc(1U, sizeof(*conn));
    if (conn == NULL)
    {
        CloseHandle(handle);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    conn->handle = handle;
    cplat_internal_wait_timer_init(&conn->wait_timer);
    *conn_out = conn;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
                                  cplat_deadline deadline, cplat_error *detail_out)
{
    const uint8_t *ptr = (const uint8_t *)buf;
    size_t sent = 0U;

    while (sent < size)
    {
        DWORD written = 0U;
        size_t chunk = size - sent;
        DWORD write_len = (chunk > (size_t)INT32_MAX) ? (DWORD)INT32_MAX : (DWORD)chunk;
        int rc = run_overlapped(conn, 1, (void *)(uintptr_t)(ptr + sent), write_len, &written, deadline, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        sent += (size_t)written;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size,
                                  cplat_deadline deadline, cplat_error *detail_out)
{
    uint8_t *ptr = (uint8_t *)buf;
    size_t received = 0U;

    if ((size > 0U) && (conn->has_peek_byte != 0))
    {
        ptr[0] = conn->peek_byte;
        conn->has_peek_byte = 0;
        received = 1U;
    }

    while (received < size)
    {
        DWORD nread = 0U;
        size_t chunk = size - received;
        DWORD read_len = (chunk > (size_t)INT32_MAX) ? (DWORD)INT32_MAX : (DWORD)chunk;
        int rc = run_overlapped(conn, 0, ptr + received, read_len, &nread, deadline, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        if (nread == 0U)
        {
            return CPLAT_ERR_EOF;
        }

        received += (size_t)nread;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity,
                                   size_t *received_out, cplat_error *detail_out)
{
    uint8_t *ptr = (uint8_t *)buf;
    size_t got = 0U;
    DWORD available = 0U;

    *received_out = 0U;

    if (capacity == 0U)
    {
        return CPLAT_OK;
    }

    if (conn->has_peek_byte != 0)
    {
        ptr[0] = conn->peek_byte;
        conn->has_peek_byte = 0;
        got = 1U;
    }

    if (got < capacity)
    {
        if (!PeekNamedPipe(conn->handle, NULL, 0U, NULL, &available, NULL))
        {
            DWORD err = GetLastError();

            if (got > 0U)
            {
                *received_out = got;
                return CPLAT_OK;
            }

            if ((err == ERROR_BROKEN_PIPE) || (err == ERROR_PIPE_NOT_CONNECTED))
            {
                return CPLAT_ERR_EOF;
            }

            return map_win32_result(err, detail_out);
        }

        if (available > 0U)
        {
            DWORD nread = 0U;
            size_t want = capacity - got;
            DWORD read_len = (want > (size_t)available) ? available : (DWORD)want;
            const cplat_deadline deadline = {{0, 0}, 1, 0};
            int rc = run_overlapped(conn, 0, ptr + got, read_len, &nread, deadline, detail_out);
            if (rc != CPLAT_OK)
            {
                return rc;
            }

            got += (size_t)nread;
        }
    }

    *received_out = got;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_conn_peer_alive(cplat_ipc_internal_transport_conn *conn)
{
    DWORD available = 0U;

    if (!PeekNamedPipe(conn->handle, NULL, 0U, NULL, &available, NULL))
    {
        return 0;
    }

    return (available == 0U) ? 1 : 0;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                       cplat_error *detail_out)
{
    if ((conn->accepted != 0) && (conn->received == 0))
    {
        cplat_error_clear(detail_out);

        return CPLAT_ERR_WOULD_BLOCK;
    }

    return cplat_named_pipe_get_peer_account(conn->handle, CPLAT_ACCOUNT_KIND_USER, id_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out)
{
    (void)conn;
    (void)detail_out;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void pipe_win_conn_end_waits(cplat_ipc_internal_transport_conn *conn)
{
    cplat_internal_wait_timer_dispose(&conn->wait_timer);
}

/* Doxygen コメントは、宣言に記載 */

static void pipe_win_conn_close(cplat_ipc_internal_transport_conn *conn)
{
    int32_t previous;

    if (conn == NULL)
    {
        return;
    }

    /* 閉じる状態にした後は、完了通知を受け取った側が conn を解放することがあるため、先にタイマーを閉じる。 */
    pipe_win_conn_end_waits(conn);
    previous = atomic_fetch_or_i32(&conn->state, CPLAT_IPC_INTERNAL_PIPE_STATE_CLOSING);

    if (conn->handle != INVALID_HANDLE_VALUE)
    {
        (void)CancelIoEx(conn->handle, NULL);
        CloseHandle(conn->handle);
        conn->handle = INVALID_HANDLE_VALUE;
    }

    if ((previous & CPLAT_IPC_INTERNAL_PIPE_STATE_READ_PENDING) == 0)
    {
        cplat_free(conn);
    }
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved,
                                  const cplat_ipc_access_policy *policy,
                                  cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out)
{
    cplat_ipc_internal_transport_listener *listener = NULL;
    int rc;

    *listener_out = NULL;

    listener = (cplat_ipc_internal_transport_listener *)cplat_calloc(1U, sizeof(*listener));
    if (listener == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    listener->first_pipe = INVALID_HANDLE_VALUE;
    rc = cplat_strcpy(listener->address, sizeof(listener->address), resolved->address);
    if (rc == CPLAT_OK)
    {
        rc = resolve_allowed_client(policy, &listener->allowed_client);
    }

    /* 最初のインスタンスとして作成し、同じ宛先のサーバーが稼働中なら CPLAT_ERR_BUSY で失敗させる。 */
    if (rc == CPLAT_OK)
    {
        rc = create_listener_pipe(listener, CPLAT_NAMED_PIPE_FIRST_INSTANCE, &listener->first_pipe, detail_out);
    }

    if (rc != CPLAT_OK)
    {
        pipe_win_listener_close(listener);
        return rc;
    }

    *listener_out = listener;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void pipe_win_listener_close(cplat_ipc_internal_transport_listener *listener)
{
    if (listener == NULL)
    {
        return;
    }

    if (listener->first_pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(listener->first_pipe);
        listener->first_pipe = INVALID_HANDLE_VALUE;
    }

    cplat_free(listener);
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                                   cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out)
{
    cplat_ipc_internal_transport_reactor *reactor = NULL;
    HANDLE first_pipe;
    int rc;

    (void)max_connections;
    *reactor_out = NULL;

    reactor = (cplat_ipc_internal_transport_reactor *)cplat_calloc(1U, sizeof(*reactor));
    if (reactor == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    reactor->listener = listener;
    reactor->accept_pipe = INVALID_HANDLE_VALUE;
    reactor->retired_pipe = INVALID_HANDLE_VALUE;
    reactor->iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0U, 1U);
    if (reactor->iocp == NULL)
    {
        DWORD err = GetLastError();
        cplat_free(reactor);
        return map_win32_result(err, detail_out);
    }

    rc = cplat_local_lock_create(&reactor->lock);
    if (rc != CPLAT_OK)
    {
        CloseHandle(reactor->iocp);
        cplat_free(reactor);
        return rc;
    }

    first_pipe = listener->first_pipe;
    listener->first_pipe = INVALID_HANDLE_VALUE;

    rc = start_async_accept(reactor, first_pipe, detail_out);
    if (rc != CPLAT_OK)
    {
        pipe_win_reactor_destroy(reactor);
        return rc;
    }

    *reactor_out = reactor;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor,
                                     cplat_ipc_internal_transport_conn *conn, void *user_data, cplat_error *detail_out)
{
    DWORD nread = 0U;

    cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());
    conn->user_data = user_data;

    if (conn->iocp_bound == 0)
    {
        if (CreateIoCompletionPort(conn->handle, reactor->iocp, (ULONG_PTR)conn, 0U) == NULL)
        {
            DWORD err = GetLastError();
            cplat_local_lock_unlock(reactor->lock);
            return map_win32_result(err, detail_out);
        }

        conn->iocp_bound = 1;
    }

    memset(&conn->read_ov, 0, sizeof(conn->read_ov));
    conn->read_armed = 1;

    /*
     * 完了通知が届くまで conn を解放できないことを、読み込みを投入する前に記録する。
     * 戻り値は変更の前の値で、失敗を表さないため、受け取らない。
     */
    atomic_fetch_or_i32(&conn->state, CPLAT_IPC_INTERNAL_PIPE_STATE_READ_PENDING);
    cplat_atomic_fetch_add_i32(&reactor->pending_reads, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

    /*
     * パイプのハンドルに FILE_SKIP_COMPLETION_PORT_ON_SUCCESS を設定していないため、同期的に成功した読み込みにも
     * 完了通知が IOCP に届く。このため、同期的な成功では pending_reads を戻さない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes
     */
    if (!ReadFile(conn->handle, &conn->peek_byte, 1U, &nread, &conn->read_ov))
    {
        DWORD err = GetLastError();
        if (err != ERROR_IO_PENDING)
        {
            /* 同期的に失敗した読み込みには、完了通知が届かない。戻り値は失敗を表さないため、受け取らない。 */
            atomic_fetch_and_i32(&conn->state, ~CPLAT_IPC_INTERNAL_PIPE_STATE_READ_PENDING);
            cplat_atomic_fetch_sub_i32(&reactor->pending_reads, 1, CPLAT_MEMORY_ORDER_SEQ_CST);
            conn->read_armed = 0;
            cplat_local_lock_unlock(reactor->lock);
            return map_win32_result(err, detail_out);
        }
    }

    cplat_local_lock_unlock(reactor->lock);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void pipe_win_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor,
                                         cplat_ipc_internal_transport_conn *conn)
{
    cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

    if ((conn != NULL) && (conn->read_armed != 0))
    {
        (void)CancelIoEx(conn->handle, &conn->read_ov);
        conn->read_armed = 0;
    }

    cplat_local_lock_unlock(reactor->lock);
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                                 cplat_ipc_internal_reactor_event *events_out, size_t max_events,
                                 size_t *event_count_out, cplat_error *detail_out)
{
    DWORD bytes = 0U;
    ULONG_PTR key = 0U;
    LPOVERLAPPED ov = NULL;
    DWORD wait_ms;
    BOOL ok;

    (void)detail_out;
    *event_count_out = 0U;

    {
        int32_t timeout_ms;

        /* 不正な時間幅は、ミリ秒への変換が CPLAT_ERR_INVALID_ARGUMENT で拒否する。 */
        if (cplat_timespan_to_wait_milliseconds(&timeout, &timeout_ms) != CPLAT_OK)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        wait_ms = (timeout_ms < 0) ? INFINITE : (DWORD)timeout_ms;
    }

    /*
     * 受け付けが止まっている場合は、再開を試みる。失敗した場合は、止まっている状態のまま通常の待機へ進み、
     * 次の呼び出しで再び試みる。reactor_drain の開始後は、受け付けを再開しない。
     */
    if ((reactor->accept_stalled != 0) && (reactor->draining == 0))
    {
        if (start_async_accept(reactor, INVALID_HANDLE_VALUE, NULL) == CPLAT_OK)
        {
            reactor->accept_stalled = 0;
        }
    }

    if (max_events == 0U)
    {
        return CPLAT_OK;
    }

    ok = GetQueuedCompletionStatus(reactor->iocp, &bytes, &key, &ov, wait_ms);
    if ((!ok) && (ov == NULL))
    {
        return CPLAT_OK;
    }

    if ((key == CPLAT_IPC_INTERNAL_IOCP_KEY_WAKEUP) || (ov == NULL))
    {
        return CPLAT_OK;
    }

    /*
     * 受け付けたパイプは、受け付け時の完了キーのまま IOCP に関連付けられており、関連付けは変更できない。
     * このため、完了キーではなく OVERLAPPED のアドレスで、受け付けと接続の読み込みを見分ける。
     * see: https://learn.microsoft.com/en-us/windows/win32/fileio/createiocompletionport
     */
    if (ov == &reactor->accept_ov)
    {
        HANDLE accepted_handle = reactor->accept_pipe;
        reactor->accept_pipe = INVALID_HANDLE_VALUE;
        reactor->accept_pending = 0;

        if (ok && (accepted_handle != INVALID_HANDLE_VALUE))
        {
            cplat_ipc_internal_transport_conn *conn =
                (cplat_ipc_internal_transport_conn *)cplat_calloc(1U, sizeof(*conn));
            if (conn != NULL)
            {
                conn->handle = accepted_handle;
                conn->accepted = 1;
                cplat_internal_wait_timer_init(&conn->wait_timer);
                conn->iocp_bound = 1;
                memset(&events_out[0], 0, sizeof(events_out[0]));
                events_out[0].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT;
                events_out[0].accepted_conn = conn;
                *event_count_out = 1U;
            }
            else
            {
                retire_pipe(reactor, accepted_handle);
            }
        }
        else if (accepted_handle != INVALID_HANDLE_VALUE)
        {
            retire_pipe(reactor, accepted_handle);
        }

        /*
         * reactor_drain の開始後は、受け付けを再開しない。
         * 受け付けに失敗したパイプは、ほかの接続がないと宛先の名前が一瞬空くため、次のパイプを作った後に閉じる。
         * 再開に失敗した場合は、受け付けが止まっている状態にし、次の reactor_wait で再試行する。
         */
        if (reactor->draining == 0)
        {
            if (start_async_accept(reactor, INVALID_HANDLE_VALUE, NULL) != CPLAT_OK)
            {
                reactor->accept_stalled = 1;
            }
        }

        return CPLAT_OK;
    }

    {
        cplat_ipc_internal_transport_conn *conn = CONTAINING_RECORD(ov, cplat_ipc_internal_transport_conn, read_ov);
        int emit = 0;
        void *user_data = NULL;
        const int32_t previous = atomic_fetch_and_i32(&conn->state, ~CPLAT_IPC_INTERNAL_PIPE_STATE_READ_PENDING);

        /* 戻り値は減算の前の値で、失敗を表さないため、受け取らない。 */
        cplat_atomic_fetch_sub_i32(&reactor->pending_reads, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

        /* 取り消した読み込みを含め、完了通知を受け取った時点で、閉じられた接続を解放する。 */
        if ((previous & CPLAT_IPC_INTERNAL_PIPE_STATE_CLOSING) != 0)
        {
            cplat_free(conn);
            return CPLAT_OK;
        }

        cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

        if (conn->read_armed != 0)
        {
            conn->read_armed = 0;
            user_data = conn->user_data;
            emit = 1;
        }

        cplat_local_lock_unlock(reactor->lock);

        if (emit != 0)
        {
            memset(&events_out[0], 0, sizeof(events_out[0]));
            events_out[0].user_data = user_data;

            if (ok && (bytes == 1U))
            {
                conn->has_peek_byte = 1;
                conn->received = 1;
                events_out[0].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE;
            }
            else
            {
                events_out[0].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED;
            }

            *event_count_out = 1U;
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void pipe_win_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor)
{
    if ((reactor != NULL) && (reactor->iocp != NULL))
    {
        (void)PostQueuedCompletionStatus(reactor->iocp, 0U, CPLAT_IPC_INTERNAL_IOCP_KEY_WAKEUP, NULL);
    }
}

/* Doxygen コメントは、宣言に記載 */

static int pipe_win_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                                  cplat_error *detail_out)
{
    /*
     * CancelIoEx は取り消しの完了を待たないため、取り消した入出力の完了通知を受け取るまで、OVERLAPPED を含む
     * 領域を解放しない。受け付けのパイプのハンドルも、完了通知を受け取った後に閉じる。
     * see: https://learn.microsoft.com/en-us/windows/win32/fileio/cancelioex-func
     */
    if (reactor->draining == 0)
    {
        reactor->draining = 1;

        if ((reactor->accept_pending != 0) && (reactor->accept_pipe != INVALID_HANDLE_VALUE))
        {
            (void)CancelIoEx(reactor->accept_pipe, &reactor->accept_ov);
        }
    }

    while ((reactor->accept_pending != 0) ||
           (cplat_atomic_load_i32(&reactor->pending_reads, CPLAT_MEMORY_ORDER_SEQ_CST) != 0))
    {
        DWORD bytes = 0U;
        ULONG_PTR key = 0U;
        LPOVERLAPPED ov = NULL;
        int32_t remaining_ms;
        DWORD wait_ms;
        BOOL ok;

        /* 残り時間を求められない場合は、期限切れと同じく待たずに取り出す。 */
        if (cplat_deadline_remaining_wait_milliseconds(&deadline, &remaining_ms) != CPLAT_OK)
        {
            remaining_ms = 0;
        }

        wait_ms = (remaining_ms < 0) ? INFINITE : (DWORD)remaining_ms;

        /*
         * 戻り値が偽で lpOverlapped が NULL の場合は、完了通知を取り出せなかったことを示す。
         * 期限切れ (残り 0) の場合も、待たずに 1 回だけ取り出しを試みる。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus
         */
        ok = GetQueuedCompletionStatus(reactor->iocp, &bytes, &key, &ov, wait_ms);
        if ((!ok) && (ov == NULL))
        {
            const DWORD err = GetLastError();

            if (err == WAIT_TIMEOUT)
            {
                return CPLAT_ERR_TIMEOUT;
            }

            return map_win32_result(err, detail_out);
        }

        if ((key == CPLAT_IPC_INTERNAL_IOCP_KEY_WAKEUP) || (ov == NULL))
        {
            continue;
        }

        if (ov == &reactor->accept_ov)
        {
            /* 受け付けが接続を確立していた場合も、受け付けを再開しない。 */
            reactor->accept_pending = 0;

            if (reactor->accept_pipe != INVALID_HANDLE_VALUE)
            {
                CloseHandle(reactor->accept_pipe);
                reactor->accept_pipe = INVALID_HANDLE_VALUE;
            }

            continue;
        }

        {
            cplat_ipc_internal_transport_conn *conn = CONTAINING_RECORD(ov, cplat_ipc_internal_transport_conn, read_ov);
            const int32_t previous = atomic_fetch_and_i32(&conn->state, ~CPLAT_IPC_INTERNAL_PIPE_STATE_READ_PENDING);

            /* 戻り値は減算の前の値で、失敗を表さないため、受け取らない。 */
            cplat_atomic_fetch_sub_i32(&reactor->pending_reads, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

            if ((previous & CPLAT_IPC_INTERNAL_PIPE_STATE_CLOSING) != 0)
            {
                cplat_free(conn);
            }
            else
            {
                /* 閉じていない接続が残るのは契約違反のため、完了通知を読み捨てる。 */
                conn->read_armed = 0;
            }
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void pipe_win_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor)
{
    if (reactor == NULL)
    {
        return;
    }

    /* 未完了の入出力が残る場合は、OS が書き込みうる領域を解放しないため、何も解放せずに戻る。 */
    if ((reactor->accept_pending != 0) ||
        (cplat_atomic_load_i32(&reactor->pending_reads, CPLAT_MEMORY_ORDER_SEQ_CST) != 0))
    {
        return;
    }

    if (reactor->accept_pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(reactor->accept_pipe);
        reactor->accept_pipe = INVALID_HANDLE_VALUE;
    }

    close_retired_pipe(reactor);

    if (reactor->iocp != NULL)
    {
        CloseHandle(reactor->iocp);
        reactor->iocp = NULL;
    }

    if (reactor->lock != NULL)
    {
        cplat_local_lock_dispose(reactor->lock);
    }

    cplat_free(reactor);
}

/* Doxygen コメントは、宣言に記載 */

static int resolve_allowed_client(const cplat_ipc_access_policy *policy, cplat_account_id *client_out)
{
    memset(client_out, 0, sizeof(*client_out));

    if ((policy == NULL) || (policy->mode == CPLAT_IPC_ACCESS_CURRENT_USER))
    {
        return CPLAT_OK;
    }

    if (policy->mode == CPLAT_IPC_ACCESS_GROUP)
    {
        *client_out = policy->group;
        return CPLAT_OK;
    }

    return cplat_account_id_from_string(client_out, CPLAT_IPC_INTERNAL_AUTHENTICATED_USERS_SID,
                                        CPLAT_ACCOUNT_KIND_GROUP);
}

/* Doxygen コメントは、宣言に記載 */

static int create_listener_pipe(const cplat_ipc_internal_transport_listener *listener, uint32_t flags, HANDLE *pipe_out,
                                cplat_error *detail_out)
{
    const cplat_account_id *allowed_client =
        (listener->allowed_client.kind != CPLAT_ACCOUNT_KIND_NONE) ? &listener->allowed_client : NULL;

    return cplat_named_pipe_create(listener->address, CPLAT_NAMED_PIPE_OWNER_ONLY | flags, allowed_client, pipe_out,
                                   detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static void retire_pipe(cplat_ipc_internal_transport_reactor *reactor, HANDLE pipe)
{
    if (reactor->retired_pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(pipe);
        return;
    }

    /*
     * 作成しただけのパイプにも、ConnectNamedPipe の前からクライアントは接続できる。受け付けないパイプへの接続を
     * 成功させないよう切断し、次のパイプを作るまでクライアントを待たせる。失敗しても、名前を保持する目的は満たす。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-disconnectnamedpipe
     */
    (void)DisconnectNamedPipe(pipe);
    reactor->retired_pipe = pipe;
}

/* Doxygen コメントは、宣言に記載 */

static void close_retired_pipe(cplat_ipc_internal_transport_reactor *reactor)
{
    if (reactor->retired_pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(reactor->retired_pipe);
        reactor->retired_pipe = INVALID_HANDLE_VALUE;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int start_async_accept(cplat_ipc_internal_transport_reactor *reactor, HANDLE existing_pipe,
                              cplat_error *detail_out)
{
    HANDLE pipe = existing_pipe;

    if (pipe == INVALID_HANDLE_VALUE)
    {
        const int rc = create_listener_pipe(reactor->listener, 0U, &pipe, detail_out);

        if (rc != CPLAT_OK)
        {
            return rc;
        }
    }

    if (CreateIoCompletionPort(pipe, reactor->iocp, CPLAT_IPC_INTERNAL_IOCP_KEY_ACCEPT, 0U) == NULL)
    {
        DWORD err = GetLastError();
        retire_pipe(reactor, pipe);
        return map_win32_result(err, detail_out);
    }

    memset(&reactor->accept_ov, 0, sizeof(reactor->accept_ov));
    reactor->accept_pipe = pipe;
    reactor->accept_pending = 1;

    if (!ConnectNamedPipe(pipe, &reactor->accept_ov))
    {
        DWORD err = GetLastError();
        if (err == ERROR_IO_PENDING)
        {
            close_retired_pipe(reactor);
            return CPLAT_OK;
        }

        /*
         * ConnectNamedPipe の前に接続済みの場合は、完了通知が届かないため、自分で投入する。
         * 投入に失敗すると受け付けの完了を受け取れず、受け付けが止まるため、失敗として後始末する。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-connectnamedpipe
         */
        if (err == ERROR_PIPE_CONNECTED)
        {
            if (PostQueuedCompletionStatus(reactor->iocp, 0U, CPLAT_IPC_INTERNAL_IOCP_KEY_ACCEPT, &reactor->accept_ov))
            {
                close_retired_pipe(reactor);
                return CPLAT_OK;
            }

            err = GetLastError();
        }

        retire_pipe(reactor, pipe);
        reactor->accept_pipe = INVALID_HANDLE_VALUE;
        reactor->accept_pending = 0;
        return map_win32_result(err, detail_out);
    }

    close_retired_pipe(reactor);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int run_overlapped(cplat_ipc_internal_transport_conn *conn, int is_write, void *buf, DWORD size,
                          DWORD *transferred_out, cplat_deadline deadline, cplat_error *detail_out)
{
    OVERLAPPED ov;
    HANDLE evt;
    BOOL ok;
    int rc = CPLAT_OK;

    *transferred_out = 0U;

    /* 名前のないイベントで文字列が関与せず、cplat に CreateEventU もないため、*W を直接使う。 */
    evt = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (evt == NULL)
    {
        return map_win32_result(GetLastError(), detail_out);
    }

    memset(&ov, 0, sizeof(ov));
    ov.hEvent = (HANDLE)((uintptr_t)evt | (uintptr_t)1U);

    ok = (is_write != 0) ? WriteFile(conn->handle, buf, size, transferred_out, &ov)
                         : ReadFile(conn->handle, buf, size, transferred_out, &ov);
    if (!ok)
    {
        DWORD err = GetLastError();
        if (err == ERROR_IO_PENDING)
        {
            rc = wait_overlapped_io(conn, &ov, transferred_out, deadline, detail_out);
        }
        else if ((err == ERROR_BROKEN_PIPE) || (err == ERROR_PIPE_NOT_CONNECTED) || (err == ERROR_NO_DATA))
        {
            rc = CPLAT_ERR_EOF;
        }
        else
        {
            rc = map_win32_result(err, detail_out);
        }
    }

    CloseHandle(evt);

    return rc;
}

/* Doxygen コメントは、宣言に記載 */

static int wait_overlapped_io(cplat_ipc_internal_transport_conn *conn, OVERLAPPED *ov, DWORD *transferred_out,
                              cplat_deadline deadline, cplat_error *detail_out)
{
    HANDLE evt = (HANDLE)((uintptr_t)ov->hEvent & ~(uintptr_t)1U);
    cplat_timespan remaining;
    DWORD wait_rc;

    /* タイマーが期限より前に起きた場合は、残り時間で待ち直す。 */
    do
    {
        /* 残り時間を求められない場合は、期限切れと同じく待たずに確かめる。 */
        if (cplat_deadline_remaining(&deadline, &remaining) != CPLAT_OK)
        {
            remaining = cplat_timespan_zero();
        }

        wait_rc = cplat_internal_wait_timer_wait(&conn->wait_timer, &evt, 1U, &remaining, INFINITE);
    } while (wait_rc == WAIT_TIMEOUT && !cplat_timespan_is_zero(remaining));

    if (wait_rc != WAIT_OBJECT_0)
    {
        DWORD wait_err = (wait_rc == WAIT_FAILED) ? GetLastError() : 0U;

        (void)CancelIoEx(conn->handle, ov);

        if (GetOverlappedResult(conn->handle, ov, transferred_out, TRUE))
        {
            /* 取り消しより先に完了していた。転送した分を、そのまま結果として扱う。 */
            return CPLAT_OK;
        }

        if (wait_rc == WAIT_FAILED)
        {
            return map_win32_result(wait_err, detail_out);
        }

        return CPLAT_ERR_TIMEOUT;
    }

    if (!GetOverlappedResult(conn->handle, ov, transferred_out, FALSE))
    {
        DWORD err = GetLastError();
        if ((err == ERROR_BROKEN_PIPE) || (err == ERROR_PIPE_NOT_CONNECTED))
        {
            return CPLAT_ERR_EOF;
        }

        return map_win32_result(err, detail_out);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int map_win32_result(DWORD err, cplat_error *detail_out)
{
    cplat_error_capture_windows_error(detail_out, (unsigned long)err);

    if ((err == ERROR_FILE_NOT_FOUND) || (err == ERROR_PATH_NOT_FOUND))
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    if (err == ERROR_ACCESS_DENIED)
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    if ((err == ERROR_TIMEOUT) || (err == WAIT_TIMEOUT))
    {
        return CPLAT_ERR_TIMEOUT;
    }

    if (err == ERROR_PIPE_BUSY)
    {
        return CPLAT_ERR_BUSY;
    }

    if ((err == ERROR_BROKEN_PIPE) || (err == ERROR_PIPE_NOT_CONNECTED))
    {
        return CPLAT_ERR_EOF;
    }

    return cplat_error_to_result(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int32_t atomic_fetch_or_i32(cplat_atomic_i32 *atomic, int32_t bits)
{
    int32_t expected = cplat_atomic_load_i32(atomic, CPLAT_MEMORY_ORDER_SEQ_CST);

    /* 交換しなかった場合は、expected に現在の値が入るため、その値から計算し直す。 */
    while (cplat_atomic_compare_exchange_i32(atomic, &expected, expected | bits, CPLAT_MEMORY_ORDER_SEQ_CST) == 0)
    {
    }

    return expected;
}

/* Doxygen コメントは、宣言に記載 */

static int32_t atomic_fetch_and_i32(cplat_atomic_i32 *atomic, int32_t mask)
{
    int32_t expected = cplat_atomic_load_i32(atomic, CPLAT_MEMORY_ORDER_SEQ_CST);

    /* 交換しなかった場合は、expected に現在の値が入るため、その値から計算し直す。 */
    while (cplat_atomic_compare_exchange_i32(atomic, &expected, expected & mask, CPLAT_MEMORY_ORDER_SEQ_CST) == 0)
    {
    }

    return expected;
}
#else

typedef int cplat_ipc_internal_transport_pipe_windows_unused_t;

#endif /* PLATFORM_WINDOWS */
