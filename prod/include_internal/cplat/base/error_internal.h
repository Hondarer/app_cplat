/**
 *******************************************************************************
 *  @file           error_internal.h
 *  @brief          詳細エラーの出力と TLS 記録を一体化する内部 API を提供します。
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_BASE_ERROR_INTERNAL_H
#define CPLAT_BASE_ERROR_INTERNAL_H

#include <cplat/base/error.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          errno と対応する共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      errno_value errno の値。
     *  @return         errno に対応する共通結果コードを返します。
     *
     *  結果コードへの変換は cplat_internal_result_from_errno() と同じです。`EAGAIN` は
     *  @ref CPLAT_ERR_BUSY になります。@ref CPLAT_ERR_WOULD_BLOCK が要るソケットの操作には
     *  cplat_internal_error_report_socket_errno() を使用します。
     */
    int cplat_internal_error_report_errno(cplat_error *detail_out, int errno_value);

    /**
     *  @brief          errno と指定された共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      errno_value errno の値。
     *  @param[in]      result 記録して返す共通結果コード。
     *  @return         @p result を返します。
     */
    int cplat_internal_error_report_errno_as(cplat_error *detail_out, int errno_value, int result);

    /**
     *  @brief          ソケット操作の errno と対応する共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      errno_value errno の値。
     *  @return         errno に対応する共通結果コードを返します。
     *
     *  @ref CPLAT_ERROR_DOMAIN_SOCKET_ERRNO として記録するため、EAGAIN の要因が
     *  @ref CPLAT_CAUSE_WOULD_BLOCK と解釈されます。
     */
    int cplat_internal_error_report_socket_errno(cplat_error *detail_out, int errno_value);

    /**
     *  @brief          ソケット操作の errno と指定された共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      errno_value errno の値。
     *  @param[in]      result 記録して返す共通結果コード。
     *  @return         @p result を返します。
     *
     *  ソケット操作が持つ生の errno を保持したまま、操作固有の結果コードを返す場合に使用します。
     *  非ブロッキング connect の EINPROGRESS は @ref CPLAT_ERR_IN_PROGRESS として記録します。
     */
    int cplat_internal_error_report_socket_errno_as(cplat_error *detail_out, int errno_value, int result);

    /**
     *  @brief          getaddrinfo のエラー コードと対応する共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      error_code getaddrinfo が返した EAI_* の値。
     *  @return         0 は CPLAT_OK、要因が見つからない場合は CPLAT_ERR_NOT_FOUND、
     *                  一時的な失敗の場合は CPLAT_ERR_BUSY、メモリ不足の場合は CPLAT_ERR_OUT_OF_MEMORY、
     *                  それ以外は CPLAT_ERR_UNKNOWN を返します。
     */
    int cplat_internal_error_report_gai_error(cplat_error *detail_out, int error_code);

#if defined(PLATFORM_WINDOWS)
    /**
     *  @brief          Win32 エラーと対応する共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      error_code GetLastError() が返した値。
     *  @return         Win32 エラーに対応する共通結果コードを返します。
     */
    int cplat_internal_error_report_windows_error(cplat_error *detail_out, unsigned long error_code);

    /**
     *  @brief          Win32 エラーと指定された共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      error_code GetLastError() が返した値。
     *  @param[in]      result 記録して返す共通結果コード。
     *  @return         @p result を返します。
     */
    int cplat_internal_error_report_windows_error_as(cplat_error *detail_out, unsigned long error_code, int result);

    /**
     *  @brief          Winsock エラーと対応する共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      error_code WSAGetLastError() が返した値。
     *  @return         Winsock エラーに対応する共通結果コードを返します。
     *
     *  Winsock のエラー番号空間は Win32 の GetLastError() と異なるため、
     *  cplat_internal_error_report_windows_error() では分類できません。
     */
    int cplat_internal_error_report_winsock_error(cplat_error *detail_out, unsigned long error_code);

    /**
     *  @brief          Winsock エラーと指定された共通結果コードを記録します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      error_code WSAGetLastError() が返した値。
     *  @param[in]      result 記録して返す共通結果コード。
     *  @return         @p result を返します。
     *
     *  Winsock の生のエラー番号を保持したまま、操作固有の結果コードを返す場合に使用します。
     *  非ブロッキング connect の WSAEWOULDBLOCK は @ref CPLAT_ERR_IN_PROGRESS として記録します。
     */
    int cplat_internal_error_report_winsock_error_as(cplat_error *detail_out, unsigned long error_code, int result);
#endif

    /**
     *  @brief          成功を記録し、詳細エラーをクリアします。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @return         CPLAT_OK を返します。
     */
    int cplat_internal_error_report_success(cplat_error *detail_out);

    /*
     * 委譲先の戻り値は記録の成否ではなく記録した値に対応する結果コードであり、
     * 記録専用の関数を使う呼び出し元は返す結果コードを別に決めるため、
     * 次の 3 つの関数の cplat_internal_error_report_* の戻り値は明示的に破棄する。
     */

    /**
     *  @brief          errno をエラーの詳細として記録します。結果コードは返しません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      errno_value errno の値。
     *
     *  エラーの詳細を記録するだけで、結果コードを返しません。
     *  結果コードが要る場合は cplat_internal_error_report_errno() を使用します。
     */
    static inline void cplat_internal_error_record_errno(cplat_error *detail_out, int errno_value)
    {
        (void)cplat_internal_error_report_errno(detail_out, errno_value);
    }

    /**
     *  @brief          成功を記録し、詳細エラーをクリアします。結果コードは返しません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *
     *  エラーの詳細を記録するだけで、結果コードを返しません。
     *  結果コードが要る場合は cplat_internal_error_report_success() を使用します。
     */
    static inline void cplat_internal_error_record_success(cplat_error *detail_out)
    {
        (void)cplat_internal_error_report_success(detail_out);
    }

#if defined(PLATFORM_WINDOWS)
    /**
     *  @brief          Win32 エラーをエラーの詳細として記録します。結果コードは返しません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *  @param[in]      error_code GetLastError() が返した値。
     *
     *  エラーの詳細を記録するだけで、結果コードを返しません。
     *  結果コードが要る場合は cplat_internal_error_report_windows_error() を使用します。
     */
    static inline void cplat_internal_error_record_windows_error(cplat_error *detail_out, unsigned long error_code)
    {
        (void)cplat_internal_error_report_windows_error(detail_out, error_code);
    }
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_BASE_ERROR_INTERNAL_H */
