/**
 *******************************************************************************
 *  @file           trace_etw_session.c
 *  @brief          リアルタイム ETW セッションを操作する API を実装します。
 *
 *  ETW セッションの開始、イベント データの復元、ワーカー スレッドの停止を管理します。
 *
 *******************************************************************************
 */

#include <cplat/sync/sync_internal.h>
#include <cplat/base/platform.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>
    #include <stdint.h>
    #include <cplat/base/result.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/crt/string.h>
    #include <string.h> /* memset */
    #include <cplat/sync/atomic.h>
    #include <cplat/sync/sync.h>
    #include <evntcons.h>
    #include <evntrace.h>
    #include <tdh.h>
    #pragma comment(lib, "Tdh.lib")
    #include <cplat/trace/etw.h>
    #include <stdio.h>
    #include <stdlib.h>

/* Windows SDK にない場合の補完。see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-opentracew */
    #ifndef INVALID_PROCESSTRACE_HANDLE
        #define INVALID_PROCESSTRACE_HANDLE ((TRACEHANDLE)INVALID_HANDLE_VALUE)
    #endif /* INVALID_PROCESSTRACE_HANDLE */

    /** GUID 書式の 16 進項目数です。 */
    #define GUID_FIELD_COUNT 11
    /** GUID 文字列 "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx" の長さ [byte] (終端 NUL を含まない) です。 */
    #define GUID_TEXT_LEN 36U

    /**
     *  停止の要求とトレースを閉じる処理の両方が失敗した場合に、処理スレッドの終了を待つ上限 [ms] です。
     *  リアルタイム セッションのバッファーの書き出しの周期 (FlushTimer の 1 [s]) より十分に長くします。
     */
    #define STOP_ABANDON_TIMEOUT_MS 5000

/**
 *  @brief  ETW セッション構造体 (内部定義) です。
 */
struct cplat_etw_session
{
    /** トレース セッション ハンドル。 */
    TRACEHANDLE session_handle;

    /** トレース処理ハンドル。 */
    TRACEHANDLE trace_handle;

    /** ProcessTrace ワーカー スレッド。 */
    cplat_thread *thread_handle;

    /** イベント受信コールバック。 */
    cplat_etw_event_fn callback;

    /** コールバックに渡すユーザー データ。 */
    void *context;

    /** セッション プロパティ (可変長)。 */
    EVENT_TRACE_PROPERTIES *properties;

    /** セッション名 (ワイド文字列)。 */
    wchar_t *session_name_w;

    /** プロバイダー GUID (イベント フィルタリング用)。 */
    GUID provider_guid;

    /** トレース ハンドルを CloseTrace 済みなら 1、未クローズなら 0。 */
    int trace_closed;

    /** 利用側のコールバックの呼び出しを止めたら 1、呼び出せる間は 0。 */
    cplat_atomic_i32 callback_closed;

    /** 利用側のコールバックを実行中の数。 */
    cplat_atomic_i32 callback_active;

    /** 64 bit アーキテクチャーで構造体末尾の暗黙パディングを防ぐ。 */
    int pad;
};

/**
 *  @brief  構築途中のセッションが確保した資源を解放します。
 *  @param[in] session  解放するセッション。NULL の場合は何もしません。
 *
 *  トレース ハンドル、セッション ハンドル、ワイド文字列、プロパティ領域の順に解放する。\n
 *  未確保のメンバーは初期値のまま解放をスキップするため、構築のどの段階からでも呼び出せる。
 */
static void dispose_session(cplat_etw_session *session);

/**
 *  @brief  GUID 文字列 "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx" をパースします。
 *  @param[in]  str   解析する GUID 文字列。NULL の場合は失敗します。
 *  @param[out] guid  解析結果の書き込み先。NULL の場合は失敗します。
 *  @return 成功 0 / 失敗 -1。
 *
 *  36 文字の決まった形式だけを受け付けます。\n
 *  空白、符号、`0x`、末尾の余分な文字を含む文字列と、波括弧で囲んだ形式は失敗します。
 */
static int parse_guid(const char *str, GUID *guid);

/**
 *  @brief  文字列が GUID の決まった形式であるかを判定します。
 *  @param[in] str  判定する文字列。NULL を渡してはなりません。
 *  @return 長さが 36 文字で、先頭から 9、14、19、24 文字目が `-`、
 *          それ以外の 32 文字が 16 進数字の場合は 1、それ以外は 0。
 *
 *  16 進数字の判定は文字の範囲の比較で行い、ロケールに依存する関数を使いません。
 */
static int guid_text_is_well_formed(const char *str);

/**
 *  @brief  GUID 一致判定です。
 *  @param[in] a  比較する 1 つ目の GUID。
 *  @param[in] b  比較する 2 つ目の GUID。
 *  @return 一致する場合は 1、一致しない場合は 0 を返します。
 */
static int guid_equal(const GUID *a, const GUID *b);

/**
 *  @brief  TRACE_EVENT_INFO を取得します。
 *  @param[in] pEvent  対象のイベント レコード。
 *  @return 成功時は確保済みポインター。失敗時は NULL。呼び出し元が `cplat_free` で解放します。
 */
static TRACE_EVENT_INFO *get_trace_event_info(PEVENT_RECORD pEvent);

/**
 *  @brief  TRACE_EVENT_INFO からイベント名を取得します。
 *  @param[in] info  対象のイベント情報。NULL の場合は NULL を返します。
 *  @return イベント名。取得できない場合は NULL。
 */
static const wchar_t *get_event_name(const TRACE_EVENT_INFO *info);

/**
 *  @brief  UserData 上の null 終端 ANSI 文字列を 1 つ読み取ります。
 *  @param[in]  cursor        読み取り開始位置。NULL の場合は失敗します。
 *  @param[in]  remaining     読み取り可能な残りサイズ [byte]。
 *  @param[out] text_out      読み取った文字列の書き込み先。cursor 内を指します。NULL の場合は失敗します。
 *  @param[out] consumed_out  消費したサイズ [byte] の書き込み先。終端の NUL を含みます。NULL の場合は失敗します。
 *  @return 成功 0 / 失敗 -1。
 */
static int read_ansi_string_field(const unsigned char *cursor, const USHORT remaining, const char **text_out,
                                  USHORT *consumed_out);

/**
 *  @brief  UserData 上の uint32 値を 1 つ読み取ります。
 *  @param[in]  cursor        読み取り開始位置。NULL の場合は失敗します。
 *  @param[in]  remaining     読み取り可能な残りサイズ [byte]。4 [byte] 未満の場合は失敗します。
 *  @param[out] value_out     読み取った値の書き込み先。NULL の場合は失敗します。
 *  @param[out] consumed_out  消費したサイズ [byte] の書き込み先。NULL の場合は失敗します。
 *  @return 成功 0 / 失敗 -1。
 */
static int read_uint32_field(const unsigned char *cursor, const USHORT remaining, uint32_t *value_out,
                             USHORT *consumed_out);

/**
 *  @brief  TraceLogging payload から Service / Message を復元します。
 *  @param[in]  pEvent          対象のイベント レコード。NULL の場合は復元しません。
 *  @param[in]  info            イベント情報。NULL の場合は復元しません。
 *  @param[out] service_out     Service 文字列の書き込み先。引数が NULL のときは書き込みません。
 *  @param[out] message_out     Message 文字列の書き込み先。引数が NULL のときは復元しません。
 *  @param[out] process_id_out  ProcessId の書き込み先。引数が NULL のときは書き込みません。
 *
 *  TdhGetEventInformation で得たプロパティ順に ANSI 文字列を読み進める。
 *  Service / Message が存在しないイベントは out_* を NULL のまま返します。
 */
static void extract_event_fields(PEVENT_RECORD pEvent, const TRACE_EVENT_INFO *info, const char **service_out,
                                 const char **message_out, uint32_t *process_id_out);

/**
 *  @brief  ETW イベント レコード コールバック (ProcessTrace から呼び出される) です。
 *  @param[in] pEvent  対象のイベント レコード。NULL の場合は何もしません。
 *
 *  プロバイダー GUID でフィルタリングし、UserData を null 終端文字列として読み取ります。
 *  TraceLoggingString は UserData に null 終端 ANSI 文字列を直接格納します。
 */
static VOID WINAPI event_record_callback(PEVENT_RECORD pEvent);

/**
 *  @brief  停止が処理スレッドを切り離していなければ、利用側のコールバックを呼び出します。
 *  @param[in,out] session  対象のセッション。
 *  @param[in]     event    渡すイベント。
 *
 *  実行中の数を増やしてから停止の印を読み、停止側は印を立ててから実行中の数を読む。\n
 *  どちらも逐次一貫の順序で行うため、停止側が実行中の数を 0 と読んだ後に、利用側のコールバックが始まることはない。
 */
static void deliver_event(cplat_etw_session *session, const cplat_etw_event *event);

/**
 *  @brief  ProcessTrace ワーカー スレッド関数です。
 *  @param[in] param  セッションを指す引数。
 */
static void trace_thread_proc(void *param);

/**
 *  @brief  トレース ハンドルを一度だけ閉じます。
 *  @param[in,out] session  対象のセッション。NULL、未オープン、または閉じ済みの場合は成功を返します。
 *  @return 成功またはすでに閉じ済みの場合は @ref CPLAT_OK 、失敗時は @ref CPLAT_ERR_UNKNOWN 。
 *
 *  別スレッドで ProcessTrace() が &session->trace_handle を参照しているため、
 *  session->trace_handle 自体は書き換えず、trace_closed フラグで二重クローズを防ぎます。\n
 *  リアルタイム トレースの実行中に呼んだ場合、CloseTrace() は ERROR_CTX_CLOSE_PENDING を返しますが、
 *  これは成功を表します。
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-closetrace
 */
static int close_trace_handle(cplat_etw_session *session);

/** 停止の要求とトレースを閉じる処理の両方が失敗した場合に、処理スレッドの終了を待つ上限 [ms]。単体テストは短くする。 */
static int s_stop_abandon_timeout_ms = STOP_ABANDON_TIMEOUT_MS;

/* Doxygen コメントは、宣言に記載 */

int cplat_etw_session_check_access(void)
{
    static const wchar_t probe_name[] = L"EtwUtil_AccessProbe";
    size_t props_size;
    EVENT_TRACE_PROPERTIES *props;
    TRACEHANDLE handle = 0;
    ULONG status;
    int result;

    props_size = sizeof(EVENT_TRACE_PROPERTIES) + sizeof(probe_name);
    props = (EVENT_TRACE_PROPERTIES *)cplat_malloc(props_size);
    if (props == NULL)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    memset(props, 0, props_size);
    props->Wnode.BufferSize = (ULONG)props_size;
    props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    props->Wnode.ClientContext = 1;
    props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

    /*
     * セッションを開始できるかどうかで権限を判定する。
     * 開始できた場合は直ちに停止する。
     */
    status = StartTraceW(&handle, probe_name, props);

    if (status == ERROR_SUCCESS)
    {
        /* 権限の判定は開始の成否で確定しており、停止の失敗で判定の結果が変わらないため、戻り値は明示的に破棄する。 */
        (void)ControlTraceW(handle, NULL, props, EVENT_TRACE_CONTROL_STOP);
        result = CPLAT_OK;
    }
    else if (status == ERROR_ACCESS_DENIED)
    {
        result = CPLAT_ERR_PERMISSION_DENIED;
    }
    else
    {
        result = CPLAT_ERR_UNKNOWN;
    }

    cplat_free(props);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_etw_session_start(const char *session_name, const char *provider_guid_str, cplat_etw_event_fn callback,
                            void *context, cplat_etw_session **session_out)
{
    cplat_etw_session *session = NULL;
    GUID provider_guid;
    ULONG status;
    size_t name_len_w;
    size_t props_size;
    ENABLE_TRACE_PARAMETERS etp = {0};

    if (session_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *session_out = NULL;

    if (session_name == NULL || provider_guid_str == NULL || callback == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (parse_guid(provider_guid_str, &provider_guid) != 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    session = (cplat_etw_session *)cplat_malloc(sizeof(cplat_etw_session));
    if (session == NULL)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    memset(session, 0, sizeof(cplat_etw_session));
    session->callback = callback;
    session->context = context;
    session->session_handle = 0;
    session->trace_handle = INVALID_PROCESSTRACE_HANDLE;
    session->thread_handle = NULL;
    session->properties = NULL;
    session->session_name_w = NULL;
    session->provider_guid = provider_guid;

    {
        int result = cplat_utf8_to_wstr_alloc(&session->session_name_w, session_name);
        if (result != CPLAT_OK)
        {
            dispose_session(session);
            return result;
        }
    }

    if (session->session_name_w == NULL)
    {
        dispose_session(session);
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    name_len_w = wcslen(session->session_name_w) + 1;

    /*
     * EVENT_TRACE_PROPERTIES の直後にセッション名を置く領域を含めて確保する。
     * セッション名は StartTraceW() が LoggerNameOffset の位置へコピーする。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/ns-evntrace-event_trace_properties
     */
    props_size = sizeof(EVENT_TRACE_PROPERTIES) + (name_len_w * sizeof(wchar_t));
    session->properties = (EVENT_TRACE_PROPERTIES *)cplat_malloc(props_size);
    if (session->properties == NULL)
    {
        dispose_session(session);
        return CPLAT_ERR_UNKNOWN;
    }

    /* リアルタイム セッションを開始する。 */
    memset(session->properties, 0, props_size);
    session->properties->Wnode.BufferSize = (ULONG)props_size;
    session->properties->Wnode.Flags = WNODE_FLAG_TRACED_GUID;

    /*
     * ClientContext は性能カウンター (QPC) を時刻源にする。
     * see: https://learn.microsoft.com/en-us/windows/win32/etw/wnode-header
     */
    session->properties->Wnode.ClientContext = 1;

    session->properties->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    session->properties->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

    /*
     * FlushTimer の単位は秒であり、指定値は仕様が定める最小間隔である。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/ns-evntrace-event_trace_properties
     */
    session->properties->FlushTimer = 1;

    status = StartTraceW(&session->session_handle, session->session_name_w, session->properties);

    if (status == ERROR_ACCESS_DENIED)
    {
        session->session_handle = 0; /* 失敗したハンドルを停止対象にしない */
        dispose_session(session);
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    if (status != ERROR_SUCCESS)
    {
        session->session_handle = 0; /* 失敗したハンドルを停止対象にしない */
        dispose_session(session);
        return CPLAT_ERR_UNKNOWN;
    }

    /*
     * プロバイダーを有効化する。
     * Level は VERBOSE 以下を通す。
     * MatchAnyKeyword はレガシと TraceLogging の両方ですべてのキーワードを有効にする。
     * MatchAllKeyword は追加のキーワード条件を付けず、Timeout はコールバックの完了を待たない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-enabletraceex2
     */
    etp.Version = ENABLE_TRACE_PARAMETERS_VERSION_2;
    status = EnableTraceEx2(session->session_handle, &provider_guid, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                            TRACE_LEVEL_VERBOSE, 0xFFFFFFFFFFFFFFFF, 0, 0, &etp);
    if (status != ERROR_SUCCESS)
    {
        dispose_session(session);
        return CPLAT_ERR_UNKNOWN;
    }

    /* リアルタイムの EventRecord コールバックでトレースを開く。 */
    {
        EVENT_TRACE_LOGFILEW trace_logfile = {0};
        trace_logfile.LoggerName = session->session_name_w;
        trace_logfile.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
        trace_logfile.EventRecordCallback = event_record_callback;
        trace_logfile.Context = session;

        session->trace_handle = OpenTraceW(&trace_logfile);
    }

    if (session->trace_handle == INVALID_PROCESSTRACE_HANDLE)
    {
        dispose_session(session);
        return CPLAT_ERR_UNKNOWN;
    }

    /*
     * ProcessTrace() は処理が終わるまでブロックするため、別スレッドで実行する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-processtrace
     */
    if (cplat_thread_create(&session->thread_handle, trace_thread_proc, session) != CPLAT_OK)
    {
        dispose_session(session);
        return CPLAT_ERR_UNKNOWN;
    }

    *session_out = session;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_etw_session_stop(cplat_etw_session *session)
{
    ULONG stop_status = ERROR_SUCCESS;
    int close_result = CPLAT_OK;

    if (session == NULL)
    {
        return;
    }

    /*
     * リアルタイム セッションの停止により ProcessTrace() が残イベント処理後に戻るため、
     * 先に EVENT_TRACE_CONTROL_STOP でセッションを停止してからスレッドを join する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-processtrace
     */
    if (session->session_handle != 0 && session->properties != NULL)
    {
        stop_status = ControlTraceW(session->session_handle, NULL, session->properties, EVENT_TRACE_CONTROL_STOP);
    }

    /*
     * 停止の要求が失敗すると、ProcessTrace() が戻らず、続く join が終わらない。
     * リアルタイムのトレースは、ProcessTrace() が戻る前でも CloseTrace() で閉じられるため、先に閉じて戻らせる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-closetrace
     */
    if (stop_status != ERROR_SUCCESS && session->trace_closed == 0)
    {
        close_result = close_trace_handle(session);
    }

    if (session->thread_handle != NULL)
    {
        if (stop_status != ERROR_SUCCESS && close_result != CPLAT_OK)
        {
            /*
             * 停止の要求とトレースを閉じる処理の両方が失敗すると、ProcessTrace() が戻る契機がない。
             * 期限までに終了しなければ、利用側のコールバックを止め、実行中のコールバックの終了を 1 [ms] ごとの
             * 確認で待ってからスレッドを切り離す。処理スレッドがあとで戻っても参照先が有効なままになるよう、
             * セッションの構造体、名前、プロパティは解放しない。
             */
            cplat_timespan abandon_timeout;

            if (cplat_timespan_from_milliseconds(s_stop_abandon_timeout_ms, &abandon_timeout) != CPLAT_OK ||
                cplat_thread_join(session->thread_handle, abandon_timeout) != CPLAT_OK)
            {
                cplat_atomic_store_i32(&session->callback_closed, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

                while (cplat_atomic_load_i32(&session->callback_active, CPLAT_MEMORY_ORDER_SEQ_CST) != 0)
                {
                    cplat_timespan poll_interval;

                    if (cplat_timespan_from_milliseconds(1, &poll_interval) != CPLAT_OK ||
                        cplat_sleep(poll_interval) != CPLAT_OK)
                    {
                        cplat_thread_yield();
                    }
                }

                cplat_thread_detach(session->thread_handle);
                return;
            }
        }
        else
        {
            cplat_internal_thread_join_or_abort(session->thread_handle);
        }
    }

    /*
     * 停止の要求が成功した場合は、join 後にトレースを閉じる。すでに閉じていれば何もしない。
     * 停止の関数は失敗を通知せず、破棄の後に失敗を受けても取れる行動がないため、戻り値は明示的に破棄する。
     */
    (void)close_trace_handle(session);

    cplat_free(session->session_name_w);
    cplat_free(session->properties);
    cplat_free(session);
}

/* Doxygen コメントは、宣言に記載 */

static void dispose_session(cplat_etw_session *session)
{
    if (session != NULL)
    {
        /*
         * 開始の失敗を返す経路の後始末であり、呼び出し元はすでに失敗を返すため、
         * この関数の CloseTrace と ControlTraceW の戻り値は明示的に破棄する。
         */
        if (session->trace_handle != INVALID_PROCESSTRACE_HANDLE)
        {
            (void)CloseTrace(session->trace_handle);
        }

        if (session->session_handle != 0)
        {
            (void)ControlTraceW(session->session_handle, NULL, session->properties, EVENT_TRACE_CONTROL_STOP);
        }

        cplat_free(session->session_name_w);
        cplat_free(session->properties);
        cplat_free(session);
    }
}

/* Doxygen コメントは、宣言に記載 */

static int parse_guid(const char *str, GUID *guid)
{
    unsigned int d[GUID_FIELD_COUNT];
    int n;

    if (str == NULL || guid == NULL)
    {
        return -1;
    }

    /* sscanf の数値の変換は、先頭の空白、符号、0x を受け付け、末尾の余りを無視する。形式を先に検査して拒否する。 */
    if (guid_text_is_well_formed(str) == 0)
    {
        return -1;
    }

    /* 安全な scanf 書式: すべての変換に幅があり、8 桁以下の 16 進数は unsigned int に収まる。文字列は格納しない。 */
    n = cplat_sscanf(str, "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x", &d[0], &d[1], &d[2], &d[3], &d[4], &d[5], &d[6],
                     &d[7], &d[8], &d[9], &d[10]);

    if (n != GUID_FIELD_COUNT)
    {
        return -1;
    }

    guid->Data1 = (ULONG)d[0];
    guid->Data2 = (USHORT)d[1];
    guid->Data3 = (USHORT)d[2];
    guid->Data4[0] = (UCHAR)d[3];
    guid->Data4[1] = (UCHAR)d[4];
    guid->Data4[2] = (UCHAR)d[5];
    guid->Data4[3] = (UCHAR)d[6];
    guid->Data4[4] = (UCHAR)d[7];
    guid->Data4[5] = (UCHAR)d[8];
    guid->Data4[6] = (UCHAR)d[9];
    guid->Data4[7] = (UCHAR)d[10];

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int guid_text_is_well_formed(const char *str)
{
    size_t index;

    for (index = 0U; index < GUID_TEXT_LEN; index++)
    {
        const char ch = str[index];

        /* 36 文字に満たない文字列は、終端の NUL がどちらの検査にも合格しないため、ここで失敗する。 */
        if (index == 8U || index == 13U || index == 18U || index == 23U)
        {
            if (ch != '-')
            {
                return 0;
            }
        }
        else if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F')))
        {
            return 0;
        }
    }

    return (str[GUID_TEXT_LEN] == '\0') ? 1 : 0;
}

/* Doxygen コメントは、宣言に記載 */

static int guid_equal(const GUID *a, const GUID *b)
{
    return a->Data1 == b->Data1 && a->Data2 == b->Data2 && a->Data3 == b->Data3 && a->Data4[0] == b->Data4[0] &&
           a->Data4[1] == b->Data4[1] && a->Data4[2] == b->Data4[2] && a->Data4[3] == b->Data4[3] &&
           a->Data4[4] == b->Data4[4] && a->Data4[5] == b->Data4[5] && a->Data4[6] == b->Data4[6] &&
           a->Data4[7] == b->Data4[7];
}

/* Doxygen コメントは、宣言に記載 */

static TRACE_EVENT_INFO *get_trace_event_info(PEVENT_RECORD pEvent)
{
    TRACE_EVENT_INFO *info = NULL;
    ULONG size = 0;
    ULONG status;

    /*
     * バッファーが足りないとき、戻り値は ERROR_INSUFFICIENT_BUFFER になり、必要サイズが書き込まれる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/tdh/nf-tdh-tdhgeteventinformation
     */
    status = TdhGetEventInformation(pEvent, 0, NULL, NULL, &size);
    if (status != ERROR_INSUFFICIENT_BUFFER || size == 0)
    {
        return NULL;
    }

    info = (TRACE_EVENT_INFO *)cplat_malloc(size);
    if (info == NULL)
    {
        return NULL;
    }

    status = TdhGetEventInformation(pEvent, 0, NULL, info, &size);
    if (status != ERROR_SUCCESS)
    {
        cplat_free(info);
        return NULL;
    }

    return info;
}

/* Doxygen コメントは、宣言に記載 */

static const wchar_t *get_event_name(const TRACE_EVENT_INFO *info)
{
    if (info == NULL || info->EventNameOffset == 0)
    {
        return NULL;
    }

    return (const wchar_t *)((const unsigned char *)info + info->EventNameOffset);
}

/* Doxygen コメントは、宣言に記載 */

static int read_ansi_string_field(const unsigned char *cursor, const USHORT remaining, const char **text_out,
                                  USHORT *consumed_out)
{
    USHORT i;

    if (cursor == NULL || text_out == NULL || consumed_out == NULL)
    {
        return -1;
    }

    for (i = 0; i < remaining; i++)
    {
        if (cursor[i] == '\0')
        {
            *text_out = (const char *)cursor;
            *consumed_out = (USHORT)(i + 1U);
            return 0;
        }
    }

    return -1;
}

/* Doxygen コメントは、宣言に記載 */

static int read_uint32_field(const unsigned char *cursor, const USHORT remaining, uint32_t *value_out,
                             USHORT *consumed_out)
{
    if (cursor == NULL || value_out == NULL || consumed_out == NULL || remaining < sizeof(uint32_t))
    {
        return -1;
    }

    /*
     * 直前の ANSI 文字列プロパティは任意長であり、後続 uint32 の整列境界は保証されない。
     * uint32_t * へのキャストを避け、リトル エンディアンとしてバイト単位で読み取る。
     */
    *value_out =
        (uint32_t)cursor[0] | ((uint32_t)cursor[1] << 8) | ((uint32_t)cursor[2] << 16) | ((uint32_t)cursor[3] << 24);
    *consumed_out = (USHORT)sizeof(uint32_t);

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static void extract_event_fields(PEVENT_RECORD pEvent, const TRACE_EVENT_INFO *info, const char **service_out,
                                 const char **message_out, uint32_t *process_id_out)
{
    const unsigned char *cursor;
    USHORT remaining;
    ULONG count;
    ULONG i;

    if (service_out != NULL)
    {
        *service_out = NULL;
    }

    if (message_out != NULL)
    {
        *message_out = NULL;
    }

    if (process_id_out != NULL)
    {
        *process_id_out = 0U;
    }

    if (pEvent == NULL || message_out == NULL)
    {
        return;
    }

    if (pEvent->UserData == NULL || pEvent->UserDataLength == 0)
    {
        return;
    }

    if (info == NULL || info->TopLevelPropertyCount == 0)
    {
        return;
    }

    cursor = (const unsigned char *)pEvent->UserData;
    remaining = pEvent->UserDataLength;
    count = info->TopLevelPropertyCount;

    for (i = 0; i < count && remaining > 0; i++)
    {
        const EVENT_PROPERTY_INFO *prop;
        const wchar_t *name;
        const char *text;
        uint32_t process_id_value;
        USHORT consumed;

        prop = &info->EventPropertyInfoArray[i];

        /*
         * 構造体、配列、名前なし、カスタム スキーマ、および長さの属性を持つプロパティは、
         * UserData 上の大きさをこの関数では求められないため、読み取りを打ち切る。
         * - 構造体は PropertyStruct が立ち、メンバーは StructStartIndex から NumOfStructMembers 個の要素で表される。
         * - 配列は PropertyParamCount または PropertyParamFixedCount が立つか、count が 2 以上になる。
         * - NameOffset が 0 の場合の仕様は定義されておらず、スキップに必要なサイズも確定できない。
         * - PropertyHasCustomSchema が立つ場合、nonStructType ではなく customSchemaType が使用される。
         * - PropertyParamLength や PropertyParamFixedLength が立つ文字列、または length != 0 の文字列は NUL 終端ではない。
         * cplat_etw_provider_write() が書くイベントは、ANSI 文字列と uint32 だけを持つ。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/tdh/ns-tdh-event_property_info
         * see: https://learn.microsoft.com/en-us/windows/win32/api/tdh/ne-tdh-property_flags
         */
        if (((prop->Flags & (PropertyStruct | PropertyParamCount | PropertyParamFixedCount | PropertyParamLength |
                             PropertyParamFixedLength | PropertyHasCustomSchema)) != 0) ||
            (prop->count > 1U) || (prop->NameOffset == 0U))
        {
            break;
        }

        name = (const wchar_t *)((const unsigned char *)info + prop->NameOffset);
        if (name == NULL)
        {
            continue;
        }

        if (prop->nonStructType.InType == TDH_INTYPE_ANSISTRING)
        {
            if (prop->length != 0U)
            {
                break;
            }

            if (read_ansi_string_field(cursor, remaining, &text, &consumed) != 0)
            {
                break;
            }

            if (wcscmp(name, L"Service") == 0)
            {
                if (service_out != NULL)
                {
                    *service_out = text;
                }
            }
            else if (wcscmp(name, L"Message") == 0)
            {
                *message_out = text;
            }
        }
        else if (prop->nonStructType.InType == TDH_INTYPE_UINT32)
        {
            if (read_uint32_field(cursor, remaining, &process_id_value, &consumed) != 0)
            {
                break;
            }

            if (wcscmp(name, L"ProcessId") == 0 && process_id_out != NULL)
            {
                *process_id_out = process_id_value;
            }
        }
        else
        {
            /* 消費バイト数を決められない型のため、解析を打ち切る。 */
            break;
        }

        cursor += consumed;
        remaining = (USHORT)(remaining - consumed);
    }
}

/* Doxygen コメントは、宣言に記載 */

static VOID WINAPI event_record_callback(PEVENT_RECORD pEvent)
{
    cplat_etw_session *session;
    cplat_etw_event event;
    TRACE_EVENT_INFO *info;
    const wchar_t *event_name_w;
    char *event_name_utf8;
    const char *service;
    const char *message;
    uint32_t payload_process_id;

    if (pEvent == NULL)
    {
        return;
    }

    session = (cplat_etw_session *)pEvent->UserContext;
    if (session == NULL || session->callback == NULL)
    {
        return;
    }

    /* プロバイダー GUID が一致しないイベントを捨てる。 */
    if (!guid_equal(&pEvent->EventHeader.ProviderId, &session->provider_guid))
    {
        return;
    }

    info = get_trace_event_info(pEvent);
    event_name_w = get_event_name(info);

    /* 書き込み側が付けるイベント名 Trace 以外は捨てる。 */
    if (event_name_w == NULL || wcscmp(event_name_w, L"Trace") != 0)
    {
        cplat_free(info);
        return;
    }

    {
        int conversion_result = cplat_wstr_to_utf8_alloc(&event_name_utf8, event_name_w);

        /* 変換できないイベント名は既存の契約どおり NULL としてコールバックへ渡します。 */
        if (conversion_result != CPLAT_OK)
        {
            event_name_utf8 = NULL;
        }
    }

    service = NULL;
    message = NULL;
    payload_process_id = 0U;
    extract_event_fields(pEvent, info, &service, &message, &payload_process_id);
    cplat_free(info);

    event.level = pEvent->EventHeader.EventDescriptor.Level;

    /* extract_event_fields は未取得と 0 値の双方で payload PID を 0 として返すため、0 の場合はイベント ヘッダーの値を使う。 */
    if (payload_process_id != 0U)
    {
        event.process_id = payload_process_id;
    }
    else
    {
        event.process_id = pEvent->EventHeader.ProcessId;
    }

    event.event_name = event_name_utf8;
    event.service = service;
    event.message = message;
    event.timestamp_100ns = pEvent->EventHeader.TimeStamp.QuadPart;

    deliver_event(session, &event);
    cplat_free(event_name_utf8);
}

/* Doxygen コメントは、宣言に記載 */

static void deliver_event(cplat_etw_session *session, const cplat_etw_event *event)
{
    /* 戻り値は加算前の値であり、失敗を表さないため、戻り値は明示的に破棄する。 */
    (void)cplat_atomic_fetch_add_i32(&session->callback_active, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

    if (cplat_atomic_load_i32(&session->callback_closed, CPLAT_MEMORY_ORDER_SEQ_CST) == 0)
    {
        session->callback(event, session->context);
    }

    /* 戻り値は減算前の値であり、失敗を表さないため、戻り値は明示的に破棄する。 */
    (void)cplat_atomic_fetch_sub_i32(&session->callback_active, 1, CPLAT_MEMORY_ORDER_SEQ_CST);
}

/* Doxygen コメントは、宣言に記載 */

static void trace_thread_proc(void *param)
{
    cplat_etw_session *session = (cplat_etw_session *)param;

    /* 戻り値のないスレッドの関数であり、失敗を伝える先がないため、戻り値は明示的に破棄する。 */
    (void)ProcessTrace(&session->trace_handle, 1, NULL, NULL);

    return;
}

/* Doxygen コメントは、宣言に記載 */

static int close_trace_handle(cplat_etw_session *session)
{
    ULONG close_status;

    if (session == NULL || session->trace_handle == INVALID_PROCESSTRACE_HANDLE || session->trace_closed != 0)
    {
        return CPLAT_OK;
    }

    close_status = CloseTrace(session->trace_handle);
    session->trace_closed = 1;

    if (close_status == ERROR_SUCCESS || close_status == ERROR_CTX_CLOSE_PENDING)
    {
        return CPLAT_OK;
    }

    return CPLAT_ERR_UNKNOWN;
}

#endif /* PLATFORM_WINDOWS */
