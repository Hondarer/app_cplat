/**
 *******************************************************************************
 *  @file           trace_file.c
 *  @brief          ファイルへトレースを出力するプロバイダーを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/04/03
 *  @version        1.0.0
 *
 *  ファイルへのトレース ログ書き込みプロバイダーを提供します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <assert.h>
#include <cplat/sync/sync_internal.h>
#include <cplat/base/result.h>
#include <cplat/crt/string.h>
#include <cplat/crt/stdlib.h>
#include <cplat/clock/timespan.h>
#include <cplat/clock/utc_time.h>
#include <cplat/crt/file.h>
#include <cplat/crt/path.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/sys/stat.h>
#include <cplat/sync/sync.h>
#include <cplat/trace/trace_file.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cplat/trace/trace_common.h>
#include <cplat/trace/backends/file/trace_file_internal.h>

/* ===== 内部定数 ===== */

/** 1 行分のスタック バッファーの容量 [byte] (終端 NUL を含む) です。 */
#define TRACE_FILE_LINE_SIZE 1100

/** ファイル書き込みロック取得のタイムアウト [ms]。 */
#define FILE_LOCK_TIMEOUT_MS 100

/** タイムスタンプ部分の文字数 ("YYYY-MM-DDTHH:MM:SS.sss+09:00" = 29 文字)。 */
#define TRACE_FILE_TS_LEN CPLAT_INTERNAL_TRACE_TIMESTAMP_LEN

/** タイムスタンプ部分の容量 [byte] (終端 NUL を含む)。 */
#define TRACE_FILE_TS_SIZE (TRACE_FILE_TS_LEN + 1U)

/** ローテーション排他用ロック ファイルのサフィックス。 */
#define TRACE_FILE_LOCK_SUFFIX ".lock"

/** パスに付加するサフィックスの容量 [byte] (終端 NUL を含む。".lock\0" = 6 文字 >= ".999\0" = 5 文字)。 */
#define TRACE_FILE_SUFFIX_SIZE sizeof(TRACE_FILE_LOCK_SUFFIX)

/** ファイル オープン失敗時のリトライ回数。 */
#define TRACE_FILE_OPEN_RETRY_COUNT 3

/** ファイル オープン失敗時のリトライ間隔 [ms]。 */
#define TRACE_FILE_OPEN_RETRY_INTERVAL_MS 3000

/** プロセス内 sink レジストリの初期容量。 */
#define SINK_REGISTRY_INITIAL_CAPACITY 4U

static_assert(TRACE_FILE_LINE_SIZE >= TRACE_FILE_TS_LEN + CPLAT_TRACER_MESSAGE_SIZE + 4U,
              "時刻と本文と区切りが 1 行の作業配列に収まること");
static_assert(TRACE_FILE_SUFFIX_SIZE >= sizeof(".999"), "世代サフィックスがロック用サフィックスの領域に収まること");
static_assert(SINK_REGISTRY_INITIAL_CAPACITY > 0U, "出力先レジストリの初期容量が正であること");

/** 出力先レジストリの容量を拡張する倍率です。 */
#define SINK_REGISTRY_GROWTH_FACTOR 2U

/* ===== 内部構造体 ===== */

/**
 *  @brief  ファイル トレース プロバイダー ハンドル構造体 (内部定義) です。
 */
struct cplat_trace_file_sink
{
    /** ヒープ確保済みファイル パス文字列。 */
    char *path;

    /** ローテーション排他用ロック ファイルのパス文字列 (共有モードのみ非 NULL)。 */
    char *lock_path;

    /** ファイル 1 世代あたりの最大バイト数。 */
    size_t max_size;

    /** 現ファイルへの書き込み済みバイト数 (単一プロセス モードのインメモリ追跡)。 */
    size_t current_size;

    /** スレッド安全のための mutex。 */
    cplat_local_lock *mutex;

    /** ローテーション排他用プロセス間ロック (共有モードのみ非 NULL)。 */
    cplat_interprocess_lock *rotate_lock;

    /** オープン中ファイルの同一性 (共有モードで使用)。 */
    cplat_file_id self_id;

    /** 低レベル ファイル I/O ハンドル。 */
    cplat_file file;

    /** 保持する旧世代数。 */
    int generations;

    /** sink の動作フラグ。 */
    int flags;

    /** 共有モードの場合 1 (CPLAT_TRACE_FILE_SINK_SHARED 指定時)。 */
    int shared;

    /** mutex が初期化済みかどうかのフラグ。 */
    int mutex_initialized;

    /** self_id が有効かどうかのフラグ。 */
    int self_id_valid;

    /** ファイルを開いている場合 1、未オープンの場合 0。 */
    int file_open;
};

/* ===== プロセス内 sink レジストリ ===== */

/**
 *  @brief  プロセス内で同一パスの sink を共有するためのレジストリ エントリです。
 */
struct sink_registry_entry
{
    /** 正規化済みパス文字列 (ヒープ確保)。 */
    char *key;

    /** 共有対象の sink。 */
    cplat_trace_file_sink *sink;

    /** 参照カウント。0 になったら解放する。 */
    int refcount;

    /** 明示的アラインメント。 */
    unsigned int pad;
};

struct sink_registry
{
    struct sink_registry_entry *items;
    size_t count;
    size_t capacity;
};

static void init_sink_registry_lock(void);

/**
 *  @brief  sink レジストリの排他ロックを取得します。
 *  @return 成功時は @ref CPLAT_OK 、ロックの初期化に失敗した場合はその結果コードを返します。
 */
static int sink_registry_lock(void);

/**
 *  @brief  sink レジストリの排他ロックを解放します。
 */
static void sink_registry_unlock(void);

/**
 *  @brief          レジストリ キー用にパスを正規化した文字列を確保します。
 *  @param[in]      path  対象のファイル パス。
 *  @return         ヒープ確保された正規化済みパス。呼び出し元が free すること。失敗時 NULL。
 *
 *  cplat_path_get_full で絶対化する。絶対化に失敗した場合は元のパス文字列をそのまま使用します。
 */
static char *build_registry_key(const char *path);

/**
 *  @brief          レジストリ キー同士を比較します。
 *  @param[in]      lhs  比較する 1 つ目のキー。
 *  @param[in]      rhs  比較する 2 つ目のキー。
 *  @return         一致時 1、不一致時 0。
 *
 *  Windows ではファイル システムの慣習に合わせて大文字小文字を区別しません。
 */
static int registry_key_equals(const char *lhs, const char *rhs);

/**
 *  @brief          キーが一致するレジストリ エントリを検索する (ロック保持中) です。
 *  @param[in]      key  検索する正規化済みパス。
 *  @return         一致したエントリ。見つからない場合 NULL。
 */
static struct sink_registry_entry *sink_registry_find_by_key_locked(const char *key);

/**
 *  @brief          sink ポインターが一致するレジストリ エントリを検索する (ロック保持中) です。
 *  @param[in]      sink  検索する sink。
 *  @return         一致したエントリ。見つからない場合 NULL。
 */
static struct sink_registry_entry *sink_registry_find_by_sink_locked(const cplat_trace_file_sink *sink);

/**
 *  @brief          sink をレジストリへ登録する (ロック保持中) です。
 *  @param[in]      key   正規化済みパス。成功時はレジストリが所有権を持つ。
 *  @param[in]      sink  登録する sink。
 *  @return         成功時 0、メモリ確保失敗時 -1。
 */
static int sink_registry_register_locked(char *key, cplat_trace_file_sink *sink);

/**
 *  @brief          レジストリ エントリを削除する (ロック保持中)。key の解放は呼び出し元が行います。
 *  @param[in]      entry  削除するエントリ (レジストリ配列内を指すこと)。
 */
static void sink_registry_remove_locked(struct sink_registry_entry *entry);

/**
 *  @brief  基本オープン フラグを返します。
 *  @return `CPLAT_FILE_OPEN_CREATE` と `CPLAT_FILE_OPEN_APPEND` を組み合わせた値を返します。
 *
 *  `cplat_file_open()` は排他的オープンを提供しません。
 *  単一プロセス モードではプロセス間の調停を行わないため、呼び出し側が他プロセスから
 *  同一パスへ書き込まないことを保証する必要があります。
 */
static int base_open_flags(void);

/**
 *  @brief  ファイルを追記モードで 1 回だけ開き current_size を初期サイズで初期化します。
 *  @param[in,out]  p  ファイル sink。
 *  @return 成功 0 / 失敗 -1。
 *
 *  親ディレクトリの生成は、初回に呼び出し元が行います。\n
 *  共有モードではオープンしたファイルの同一性を self_id にキャッシュする
 *  (取得失敗時は self_id_valid = 0 とし、次回書き込み時に開き直す)。
 */
static int open_file(cplat_trace_file_sink *p);

/**
 *  @brief  ファイルを追記モードで開き、失敗時は一定間隔で再試行します。
 *  @param[in,out]  p  ファイル sink。
 *  @return 成功 0 / 失敗 -1。
 *
 *  sink の生成中だけ使用し、生成後のローカル mutex を保持した処理からは呼び出しません。
 */
static int open_file_with_retry(cplat_trace_file_sink *p);

/**
 *  @brief  ローテーション後の新規ファイルを空で作成して 1 回だけ開く (単一プロセス モード用) です。
 *  @param[in,out]  p  ファイル sink。
 *  @return 成功 0 / 失敗 -1。
 *
 *  current_size は必ず 0 に設定されます。
 */
static int open_file_truncate(cplat_trace_file_sink *p);

/**
 *  @brief  オープン中のファイルが path の現在の実体を指しているか判定する (共有モード用) です。
 *  @param[in] p  判定するファイル sink。
 *  @return 一致 1 / 不一致または判定不能 0。
 *
 *  他プロセスのローテーションで path がリネームされると、自ハンドルは旧世代を指したままになる。\n
 *  パスの現在の同一性とオープン時にキャッシュした self_id を比較して検出します。
 */
static int sink_points_to_current_file(const cplat_trace_file_sink *p);

/**
 *  @brief  開いているファイルを閉じます。未開の場合は何もしません (べき等です)。
 *  @param[in,out] p  対象のファイル sink。
 *  @return 閉じる処理が失敗した場合は @ref CPLAT_ERR_UNKNOWN 、それ以外の場合は @ref CPLAT_OK を返します。
 *
 *  cplat_file_close() は閉じる前にハンドルを無効な値へ書き換えるため、失敗した後も続けて開き直せます。\n
 *  失敗した場合は、成功を返した過去の行が保存されていない可能性があります。
 */
static int close_file(cplat_trace_file_sink *p);

/**
 *  @brief  トレース ファイルをローテーションします。
 *  @param[in,out] p  対象のファイル sink。
 *
 *  ローカル mutex 保持中から呼び出される。ファイルの再オープンは 1 回だけ試行する。\n
 *  世代パス生成、最古世代の削除 (`CPLAT_ERR_NOT_FOUND` 以外)、または名前変更 (`CPLAT_ERR_NOT_FOUND` 以外) が
 *  失敗した場合は、後続の世代移動と新しいファイルの open を行わず、sink を未オープンのままにして
 *  @ref CPLAT_ERR_UNKNOWN を返す (単一プロセス モードでは旧 path を切り詰めない)。\n
 *  `CPLAT_ERR_NOT_FOUND` は削除対象または移動元がない正常な状態として続行する。\n
 *  閉じる処理が失敗しても世代の移動と新しいファイルを開く処理は続け、最後に閉じる処理の失敗を返す。\n
 *  全世代の処理が成功した後に新しい現在ファイルを開き、その open だけが単独で失敗した場合は、
 *  未オープンのまま次の書き込みで開き直すため結果を破棄する。
 *
 *  @return 閉じる処理、世代パス生成、削除、名前変更のいずれかが失敗した場合は @ref CPLAT_ERR_UNKNOWN 、
 *          それ以外の場合は @ref CPLAT_OK を返します。
 */
static int rotate_file(cplat_trace_file_sink *p);

/**
 *  @brief          共有モードのローテーション判定と実行を行います。
 *  @param[in,out]  p   ローテーション対象の出力先。
 *  @return         ファイル サイズの取得、非ブロッキングのロック取得 (@ref CPLAT_ERR_BUSY 以外)、
 *                  ファイルを閉じる処理、世代パス生成、削除/名前変更、プロセス間ロック解放のいずれかが
 *                  失敗した場合は @ref CPLAT_ERR_UNKNOWN 、それ以外の場合は @ref CPLAT_OK を返します。
 *
 *  ローカル mutex 保持中、書き込み成功直後に呼び出される。\n
 *  全プロセス合計の実サイズ (ハンドル基準) が max_size 未満なら何もしない。\n
 *  しきい値以上の場合はプロセス間ロックの取得を非ブロッキングで試行し、ロック下で同一性と実サイズを
 *  再確認してからローテーションする。他プロセスがローテーション済みの場合は
 *  再度開くだけにとどめる。\n
 *  プロセス間ロックの取得が @ref CPLAT_ERR_BUSY で失敗した場合はローテーションを見送る
 *  (次回書き込み時に再試行するため、肥大化は一時的に留まる)。\n
 *  プロセス間ロックの解放に失敗した場合は、新しい現在ファイルの open 失敗より優先して
 *  @ref CPLAT_ERR_UNKNOWN を返す。
 */
static int check_rotate_shared(cplat_trace_file_sink *p);

/**
 *  @brief  ハンドルが保持する資源を解放します。
 *  @param[in] p  解放するファイル sink。
 *
 *  create 失敗時と dispose 系の共通処理。\n
 *  未確保 (NULL) のメンバーは何もしません。
 */
static void free_sink(cplat_trace_file_sink *p);

/**
 *  @brief          新規 sink を生成してファイルを開く (レジストリ登録は行わない) です。
 *  @param[in]      path         出力ファイル パス。
 *  @param[in]      path_len     path のバイト数。
 *  @param[in]      max_size     1 ファイルあたりの最大バイト数。0 で既定値を使用。
 *  @param[in]      generations  保持する旧世代数。0 以下で既定値を使用。
 *  @param[in]      flags        動作フラグ。
 *  @return         成功時: ハンドル。失敗時: NULL。
 */
static cplat_trace_file_sink *create_new_sink(const char *path, const size_t path_len, const size_t max_size,
                                              const int generations, const int flags);

static struct sink_registry s_sink_registry = {0};

/*
 * sink レジストリの排他ロック。シグナルの経路 (invoke_shutdown_callbacks_once → trace_shutdown_callback
 * → trace_handle_release_on_shutdown → cplat_trace_file_sink_release) で使うため、内部の後始末の段で
 * 解放しない。once の状態を戻せないため、解放後の再初期化は安全ではない。
 */
static cplat_local_lock *s_sink_registry_lock;
static int s_sink_registry_lock_result = CPLAT_ERR_UNKNOWN;
static cplat_once_flag s_sink_registry_lock_once = {0};

/* ===== 公開 API ===== */

/* Doxygen コメントは、宣言に記載 */

cplat_trace_file_sink *cplat_trace_file_sink_create(const char *path, const size_t max_size, const int generations,
                                                    const int flags)
{
    cplat_trace_file_sink *handle;
    struct sink_registry_entry *entry;
    size_t path_len;
    int requested_shared = 0;
    char *key;

    if (path == NULL || flags < 0)
    {
        return NULL;
    }

    path_len = strlen(path);

    /* パスが長すぎてローテーションやロック ファイルのサフィックスを付加できない場合は拒否する。 */
    if (path_len + TRACE_FILE_SUFFIX_SIZE >= (size_t)PLATFORM_LONG_PATH_UTF8_SIZE)
    {
        return NULL;
    }

    if ((flags & CPLAT_TRACE_FILE_SINK_SHARED) != 0)
    {
        requested_shared = 1;
    }

    key = build_registry_key(path);
    if (key == NULL)
    {
        return NULL;
    }

    /*
     * プロセス内で同一パスの sink を共有する (占有モードのプロセス内調停)。
     * 生成自体もロック内で行い、同一パスの並行生成を直列化する。
     */
    if (sink_registry_lock() != CPLAT_OK)
    {
        cplat_free(key);
        return NULL;
    }

    entry = sink_registry_find_by_key_locked(key);
    if (entry != NULL)
    {
        /* 占有モードと共有モードの混在は意味的に矛盾するため拒否する。 */
        if (entry->sink->shared != requested_shared)
        {
            sink_registry_unlock();
            cplat_free(key);
            return NULL;
        }

        entry->refcount++;
        handle = entry->sink;
        sink_registry_unlock();
        cplat_free(key);
        return handle;
    }

    handle = create_new_sink(path, path_len, max_size, generations, flags);
    if (handle == NULL)
    {
        sink_registry_unlock();
        cplat_free(key);
        return NULL;
    }

    if (sink_registry_register_locked(key, handle) != 0)
    {
        sink_registry_unlock();
        free_sink(handle);
        cplat_free(key);
        return NULL;
    }

    sink_registry_unlock();

    return handle;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_trace_file_sink_write_text(cplat_trace_file_sink *handle, const cplat_trace_level level,
                                              const cplat_utc_time *timestamp, const char *timestamp_text,
                                              const char *message)
{
    char buf[TRACE_FILE_LINE_SIZE];
    int len;
    int ret;
    int rotate_ret;
    int reopen_ret;
    cplat_timespan lock_timeout;

    (void)timestamp;

    if (handle == NULL || message == NULL)
    {
        return CPLAT_OK;
    }

    if (timestamp_text == NULL)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    /* 1 行全体をスタック バッファーへフォーマットする。syscall 回数を最小化する。 */
    len = snprintf(buf, sizeof(buf), "%s %c %s\n", timestamp_text, cplat_internal_trace_level_char(level),
                   message); /* 置換対象外: 意図的な切り詰め */
    if (len <= 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    if (len >= (int)sizeof(buf))
    {
        /* 切り詰めた場合は、バッファー末尾を改行で終端する。 */
        len = (int)sizeof(buf) - 1;
        buf[len - 1] = '\n';
    }

    if (cplat_timespan_from_milliseconds(FILE_LOCK_TIMEOUT_MS, &lock_timeout) != CPLAT_OK ||
        cplat_local_lock_lock(handle->mutex, lock_timeout) != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    /* 未オープンなら開き直す。共有モードは、他プロセスのローテーションで実体が入れ替わった場合も開き直す。 */
    reopen_ret = CPLAT_OK;

    if (handle->file_open == 0 || (handle->shared != 0 && sink_points_to_current_file(handle) == 0))
    {
        reopen_ret = close_file(handle);

        if (open_file(handle) != 0)
        {
            cplat_local_lock_unlock(handle->mutex);
            return CPLAT_ERR_UNKNOWN;
        }
    }

    /* OS バッファーを利用しない場合は、オープン時に指定した永続化設定で書き込む。 */
    ret = cplat_file_write(&handle->file, buf, (size_t)len, NULL);
    rotate_ret = CPLAT_OK;

    /* 書き込み成功時は、サイズを追跡しローテーションしきい値を確認する。 */
    if (ret == 0)
    {
        if (handle->shared != 0)
        {
            rotate_ret = check_rotate_shared(handle);
        }
        else
        {
            /* size_t のオーバーフローを防ぐ。実用上は発生しないが防御的に扱う。 */
            if (handle->current_size <= (size_t)-1 - (size_t)len)
            {
                handle->current_size += (size_t)len;
            }

            if (handle->current_size >= handle->max_size)
            {
                rotate_ret = rotate_file(handle);
            }
        }
    }

    cplat_local_lock_unlock(handle->mutex);

    if (ret != 0 || rotate_ret != CPLAT_OK || reopen_ret != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }
    else
    {
        return CPLAT_OK;
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_trace_file_sink_write(cplat_trace_file_sink *handle, const cplat_trace_level level,
                                const cplat_utc_time *timestamp, const char *message)
{
    char timestamp_text[TRACE_FILE_TS_SIZE];
    cplat_utc_time resolved;
    int fallback_used = 0;
    int ret;

    if (handle == NULL || message == NULL)
    {
        return CPLAT_OK;
    }

    if (cplat_internal_trace_resolve_timestamp(timestamp, &resolved, &fallback_used) != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    if (cplat_internal_trace_format_local_timestamp(timestamp_text, sizeof(timestamp_text), &resolved) != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    ret = cplat_internal_trace_file_sink_write_text(handle, level, timestamp, timestamp_text, message);
    if (ret != CPLAT_OK || fallback_used != 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_trace_file_sink_dispose(cplat_trace_file_sink *handle)
{
    struct sink_registry_entry *entry;
    char *key_to_free = NULL;
    int should_free = 1;

    if (handle == NULL)
    {
        return;
    }

    if (sink_registry_lock() != CPLAT_OK)
    {
        return;
    }

    entry = sink_registry_find_by_sink_locked(handle);
    if (entry != NULL)
    {
        entry->refcount--;

        if (entry->refcount > 0)
        {
            should_free = 0;
        }
        else
        {
            key_to_free = entry->key;
            sink_registry_remove_locked(entry);
        }
    }

    sink_registry_unlock();

    cplat_free(key_to_free);

    if (should_free)
    {
        free_sink(handle);
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_trace_file_sink_dispose_on_shutdown(cplat_trace_file_sink *handle)
{
    struct sink_registry_entry *entry;

    if (handle == NULL)
    {
        return;
    }

    /* shutdown 経路ではロックを取得しない。呼び出し側がスレッドの静止を保証する。 */
    entry = sink_registry_find_by_sink_locked(handle);
    if (entry != NULL)
    {
        entry->refcount--;

        if (entry->refcount > 0)
        {
            return;
        }

        cplat_free(entry->key);
        sink_registry_remove_locked(entry);
    }

    free_sink(handle);
}

static void init_sink_registry_lock(void)
{
    s_sink_registry_lock_result = cplat_local_lock_create(&s_sink_registry_lock);
}

/* Doxygen コメントは、宣言に記載 */

static int sink_registry_lock(void)
{
    cplat_call_once(&s_sink_registry_lock_once, init_sink_registry_lock);

    if (s_sink_registry_lock_result != CPLAT_OK)
    {
        return s_sink_registry_lock_result;
    }

    cplat_internal_local_lock_lock_or_abort(s_sink_registry_lock);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void sink_registry_unlock(void)
{
    cplat_local_lock_unlock(s_sink_registry_lock);
}

/* Doxygen コメントは、宣言に記載 */

static char *build_registry_key(const char *path)
{
    char *full;
    const char *src = path;
    char *key;
    size_t len;

    /* 確保の失敗で絶対化を省くと、同じファイルが別のキーになるため、失敗として扱う。 */
    full = (char *)cplat_malloc((size_t)PLATFORM_LONG_PATH_UTF8_SIZE);
    if (full == NULL)
    {
        return NULL;
    }

    if (cplat_path_get_full(full, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, NULL, path) == CPLAT_OK)
    {
        src = full;
    }

    len = strlen(src);
    key = (char *)cplat_malloc(len + 1);
    if (key == NULL)
    {
        cplat_free(full);
        return NULL;
    }

    memcpy(key, src, len + 1);
    cplat_free(full);

    return key;
}

/* Doxygen コメントは、宣言に記載 */

static int registry_key_equals(const char *lhs, const char *rhs)
{
#if defined(PLATFORM_WINDOWS)
    return cplat_strcasecmp(lhs, rhs) == 0;
#else  /* PLATFORM_WINDOWS */
    return strcmp(lhs, rhs) == 0;
#endif /* PLATFORM_WINDOWS */
}

/* Doxygen コメントは、宣言に記載 */

static struct sink_registry_entry *sink_registry_find_by_key_locked(const char *key)
{
    size_t i;

    for (i = 0; i < s_sink_registry.count; i++)
    {
        if (registry_key_equals(s_sink_registry.items[i].key, key))
        {
            return &s_sink_registry.items[i];
        }
    }

    return NULL;
}

/* Doxygen コメントは、宣言に記載 */

static struct sink_registry_entry *sink_registry_find_by_sink_locked(const cplat_trace_file_sink *sink)
{
    size_t i;

    for (i = 0; i < s_sink_registry.count; i++)
    {
        if (s_sink_registry.items[i].sink == sink)
        {
            return &s_sink_registry.items[i];
        }
    }

    return NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int sink_registry_register_locked(char *key, cplat_trace_file_sink *sink)
{
    if (s_sink_registry.count == s_sink_registry.capacity)
    {
        struct sink_registry_entry *new_items;
        size_t new_capacity;

        if (s_sink_registry.capacity == 0)
        {
            new_capacity = SINK_REGISTRY_INITIAL_CAPACITY;
        }
        else
        {
            new_capacity = s_sink_registry.capacity * SINK_REGISTRY_GROWTH_FACTOR;
        }

        new_items = (struct sink_registry_entry *)cplat_realloc(s_sink_registry.items, new_capacity,
                                                                sizeof(struct sink_registry_entry));
        if (new_items == NULL)
        {
            return -1;
        }

        s_sink_registry.items = new_items;
        s_sink_registry.capacity = new_capacity;
    }

    s_sink_registry.items[s_sink_registry.count].key = key;
    s_sink_registry.items[s_sink_registry.count].sink = sink;
    s_sink_registry.items[s_sink_registry.count].refcount = 1;
    s_sink_registry.items[s_sink_registry.count].pad = 0;
    s_sink_registry.count++;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static void sink_registry_remove_locked(struct sink_registry_entry *entry)
{
    s_sink_registry.count--;
    *entry = s_sink_registry.items[s_sink_registry.count];
    s_sink_registry.items[s_sink_registry.count].key = NULL;
    s_sink_registry.items[s_sink_registry.count].sink = NULL;
    s_sink_registry.items[s_sink_registry.count].refcount = 0;
    s_sink_registry.items[s_sink_registry.count].pad = 0;
}

/* ===== 内部ヘルパー関数 ===== */

/* Doxygen コメントは、宣言に記載 */

static int base_open_flags(void)
{
    return CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_APPEND;
}

/* Doxygen コメントは、宣言に記載 */

static int open_file(cplat_trace_file_sink *p)
{
    int flags = base_open_flags();

    if ((p->flags & CPLAT_TRACE_FILE_SINK_OS_BUFFERED) == 0)
    {
        flags |= CPLAT_FILE_OPEN_WRITE_THROUGH;
    }

    p->self_id_valid = 0;

    if (cplat_file_open(&p->file, p->path, flags, NULL) != CPLAT_OK)
    {
        p->file_open = 0;
        p->current_size = 0;
        return -1;
    }

    p->file_open = 1;

    if (cplat_file_get_size(&p->file, &p->current_size, NULL) != CPLAT_OK)
    {
        p->current_size = 0;
    }

    if (p->shared != 0)
    {
        if (cplat_file_get_id(&p->file, &p->self_id, NULL) == CPLAT_OK)
        {
            p->self_id_valid = 1;
        }
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int open_file_with_retry(cplat_trace_file_sink *p)
{
    int retry_count;

    if (open_file(p) == 0)
    {
        return 0;
    }

    for (retry_count = 0; retry_count < TRACE_FILE_OPEN_RETRY_COUNT; retry_count++)
    {
        cplat_timespan retry_interval;

        if (cplat_timespan_from_milliseconds(TRACE_FILE_OPEN_RETRY_INTERVAL_MS, &retry_interval) != CPLAT_OK ||
            cplat_sleep(retry_interval) != CPLAT_OK)
        {
            return -1;
        }

        if (open_file(p) == 0)
        {
            return 0;
        }
    }

    return -1;
}

/* Doxygen コメントは、宣言に記載 */

static int open_file_truncate(cplat_trace_file_sink *p)
{
    int flags = base_open_flags() | CPLAT_FILE_OPEN_TRUNCATE;

    if ((p->flags & CPLAT_TRACE_FILE_SINK_OS_BUFFERED) == 0)
    {
        flags |= CPLAT_FILE_OPEN_WRITE_THROUGH;
    }

    p->current_size = 0;

    if (cplat_file_open(&p->file, p->path, flags, NULL) != CPLAT_OK)
    {
        p->file_open = 0;
        return -1;
    }

    p->file_open = 1;

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int sink_points_to_current_file(const cplat_trace_file_sink *p)
{
    cplat_file_id path_id;

    if (p->self_id_valid == 0)
    {
        return 0;
    }

    if (cplat_file_get_path_id(p->path, &path_id, NULL) != CPLAT_OK)
    {
        return 0;
    }

    if (cplat_file_id_equals(&path_id, &p->self_id))
    {
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int close_file(cplat_trace_file_sink *p)
{
    int result = CPLAT_OK;

    if (cplat_file_close(&p->file, NULL) != CPLAT_OK)
    {
        result = CPLAT_ERR_UNKNOWN;
    }

    p->file_open = 0;

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int rotate_file(cplat_trace_file_sink *p)
{
    char *old_path = NULL;
    char *new_path = NULL;
    int gen;
    cplat_error detail;
    int close_ret;
    int result = CPLAT_OK;

    close_ret = close_file(p);

    old_path = (char *)cplat_malloc((size_t)PLATFORM_LONG_PATH_UTF8_SIZE);
    if (old_path == NULL)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    new_path = (char *)cplat_malloc((size_t)PLATFORM_LONG_PATH_UTF8_SIZE);
    if (new_path == NULL)
    {
        cplat_free(old_path);
        return CPLAT_ERR_UNKNOWN;
    }

    /* 最老世代のファイルを削除する。削除対象がない (CPLAT_ERR_NOT_FOUND) 場合は正常な不在として続行する。 */
    /* 文字列の大きさの例外: capacity-constant - 書き込み先は cplat_malloc で確保したポインターのため、sizeof では容量を得られない。 */
    if (cplat_snprintf(new_path, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, "%s.%d", p->path, p->generations) != CPLAT_OK)
    {
        result = CPLAT_ERR_UNKNOWN;
        goto cleanup;
    }

    cplat_error_clear(&detail);

    if (cplat_remove(new_path, &detail) != 0 && detail.result != CPLAT_ERR_NOT_FOUND)
    {
        result = CPLAT_ERR_UNKNOWN;
        goto cleanup;
    }

    /* path.(gen-1) を path.gen へ順にリネームする。 */
    for (gen = p->generations; gen >= 1; gen--)
    {
        /* 文字列の大きさの例外: capacity-constant - 書き込み先は cplat_malloc で確保したポインターのため、sizeof では容量を得られない。 */
        if (cplat_snprintf(new_path, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, "%s.%d", p->path, gen) != CPLAT_OK)
        {
            result = CPLAT_ERR_UNKNOWN;
            goto cleanup;
        }

        /* gen が 1 の移動元は、世代番号を付けない path そのものである。 */
        if (gen == 1)
        {
            /* 文字列の大きさの例外: capacity-constant - 書き込み先は cplat_malloc で確保したポインターのため、sizeof では容量を得られない。 */
            if (cplat_snprintf(old_path, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, "%s", p->path) != CPLAT_OK)
            {
                result = CPLAT_ERR_UNKNOWN;
                goto cleanup;
            }
        }
        else
        {
            /* 文字列の大きさの例外: capacity-constant - 書き込み先は cplat_malloc で確保したポインターのため、sizeof では容量を得られない。 */
            if (cplat_snprintf(old_path, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, "%s.%d", p->path, gen - 1) != CPLAT_OK)
            {
                result = CPLAT_ERR_UNKNOWN;
                goto cleanup;
            }
        }

        cplat_error_clear(&detail);

        if (cplat_rename(old_path, new_path, &detail) != 0)
        {
            if (detail.result == CPLAT_ERR_NOT_FOUND)
            {
                continue;
            }

            /* 名前変更に失敗したため、後続の世代移動と新規ファイルの open を行わず失敗を返す。 */
            result = CPLAT_ERR_UNKNOWN;
            goto cleanup;
        }
    }

    /*
     * 全世代の移動後に新規ファイルを作成して開く。
     * ローテーションを起こした書き込みは完了しており、新しい現在ファイルを開けないことだけが
     * 単独の失敗である場合は未オープンのまま次の書き込みで開き直すため、
     * この分岐の open_file と open_file_truncate の戻り値は明示的に破棄する。
     */
    if (p->shared != 0)
    {
        /*
         * 共有モード: リネーム直後に他プロセスの writer が path を再作成して
         * 書き込んでいる場合があるため、切り詰めずに追記モードで開く。
         */
        (void)open_file(p);
    }
    else
    {
        (void)open_file_truncate(p);
    }

    result = close_ret;

cleanup:
    cplat_free(new_path);
    cplat_free(old_path);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

static int check_rotate_shared(cplat_trace_file_sink *p)
{
    size_t real_size;
    int lock_ret;
    int ret = CPLAT_OK;

    /* インメモリ集計ではなく実サイズで判定する。複数 writer の合計を反映する。 */
    if (cplat_file_get_size(&p->file, &real_size, NULL) != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    if (real_size < p->max_size)
    {
        return CPLAT_OK;
    }

    lock_ret = cplat_interprocess_lock_lock(p->rotate_lock, cplat_timespan_zero());
    if (lock_ret != CPLAT_OK)
    {
        if (lock_ret == CPLAT_ERR_BUSY)
        {
            return CPLAT_OK;
        }

        return CPLAT_ERR_UNKNOWN;
    }

    if (sink_points_to_current_file(p) == 0)
    {
        /* 他プロセスが先にローテーションしているため、開き直すだけにする。 */
        ret = close_file(p);
        (void)open_file(p); /* 開けない場合は次の書き込みで開き直すため、戻り値は明示的に破棄する */
    }
    else
    {
        /* ロック下で実サイズを再確認してからローテーションする。 */
        if (cplat_file_get_size(&p->file, &real_size, NULL) != CPLAT_OK)
        {
            ret = CPLAT_ERR_UNKNOWN;
        }
        else if (real_size >= p->max_size)
        {
            ret = rotate_file(p);
        }
    }

    if (cplat_interprocess_lock_unlock(p->rotate_lock) != CPLAT_OK)
    {
        ret = CPLAT_ERR_UNKNOWN;
    }

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static void free_sink(cplat_trace_file_sink *p)
{
    (void)close_file(p); /* 破棄の後に失敗を受けても、呼び出し元が取れる行動がないため、戻り値は明示的に破棄する */

    if (p->rotate_lock != NULL)
    {
        cplat_interprocess_lock_dispose(p->rotate_lock);
        p->rotate_lock = NULL;
    }

    if (p->mutex_initialized != 0)
    {
        cplat_local_lock_dispose(p->mutex);
        p->mutex_initialized = 0;
    }

    cplat_free(p->lock_path);
    cplat_free(p->path);
    cplat_free(p);
}

/* Doxygen コメントは、宣言に記載 */

static cplat_trace_file_sink *create_new_sink(const char *path, const size_t path_len, const size_t max_size,
                                              const int generations, const int flags)
{
    cplat_trace_file_sink *handle;
    char *dir = NULL;

    handle = (cplat_trace_file_sink *)cplat_malloc(sizeof(cplat_trace_file_sink));
    if (handle == NULL)
    {
        return NULL;
    }

    /* 失敗パスで free_sink() を使えるよう、先にすべてのメンバーを安全な値にする。 */
    handle->path = NULL;
    handle->lock_path = NULL;
    handle->mutex = NULL;
    handle->rotate_lock = NULL;
    handle->mutex_initialized = 0;
    handle->self_id_valid = 0;
    handle->file_open = 0;
    handle->current_size = 0;
    handle->flags = flags;
    cplat_file_init(&handle->file);

    handle->shared = 0;

    if ((flags & CPLAT_TRACE_FILE_SINK_SHARED) != 0)
    {
        handle->shared = 1;
    }

    if (max_size > 0)
    {
        handle->max_size = max_size;
    }
    else
    {
        handle->max_size = CPLAT_TRACE_FILE_SINK_DEFAULT_MAX_SIZE;
    }

    if (generations > 0)
    {
        handle->generations = generations;
    }
    else
    {
        handle->generations = CPLAT_TRACE_FILE_SINK_DEFAULT_GENERATIONS;
    }

    handle->path = (char *)cplat_malloc(path_len + 1);
    if (handle->path == NULL)
    {
        free_sink(handle);
        return NULL;
    }

    memcpy(handle->path, path, path_len + 1);

    if (cplat_local_lock_create(&handle->mutex) != CPLAT_OK)
    {
        free_sink(handle);
        return NULL;
    }

    handle->mutex_initialized = 1;

    /* 親ディレクトリの確認と生成は初回だけ行う。ローテーション後の再オープンでは繰り返さない。 */
    dir = (char *)cplat_malloc((size_t)PLATFORM_LONG_PATH_UTF8_SIZE);
    if (dir != NULL)
    {
        if (cplat_path_dirname(dir, (size_t)PLATFORM_LONG_PATH_UTF8_SIZE, NULL, handle->path) == CPLAT_OK &&
            strcmp(dir, ".") != 0)
        {
            (void)cplat_makedirs(dir, NULL); /* 失敗は直後のオープンで判定するため、戻り値は明示的に破棄する */
        }

        cplat_free(dir);
    }

    if (open_file_with_retry(handle) != 0)
    {
        free_sink(handle);
        return NULL;
    }

    /* 共有モードでは、ローテーション排他用のプロセス間ロックを開く。 */
    if (handle->shared != 0)
    {
        handle->lock_path = (char *)cplat_malloc(path_len + sizeof(TRACE_FILE_LOCK_SUFFIX));
        if (handle->lock_path == NULL)
        {
            free_sink(handle);
            return NULL;
        }

        /* 宛先長は path とサフィックスの和であり、切り詰めで失敗しないため、戻り値は明示的に破棄する。 */
        (void)cplat_snprintf(handle->lock_path, path_len + sizeof(TRACE_FILE_LOCK_SUFFIX), "%s%s", path,
                             TRACE_FILE_LOCK_SUFFIX);

        if (cplat_interprocess_lock_open(handle->lock_path, 0U, &handle->rotate_lock) != CPLAT_OK)
        {
            handle->rotate_lock = NULL;
            free_sink(handle);
            return NULL;
        }
    }

    return handle;
}
