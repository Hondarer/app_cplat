/**
 *******************************************************************************
 *  @file           file_id.c
 *  @brief          ファイル識別子を照会する内部 API を実装します。
 *
 *  `cplat_file_get_id()`、`cplat_file_get_path_id()`、`cplat_path_is_same_file()` の 3 つが共有します。
 *
 *******************************************************************************
 */

#include <cplat/crt/file_id_internal.h>
#include <cplat/base/error_internal.h>
#include <cplat/base/result.h>

#include <errno.h>
#include <string.h>

#if defined(PLATFORM_LINUX)
    #include <sys/stat.h>
    #include <sys/types.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

#if defined(PLATFORM_LINUX)

int cplat_internal_file_id_from_handle(const int handle, cplat_file_id *const id_out, cplat_error *const detail_out)
{
    struct stat st;

    if (fstat(handle, &st) != 0)
    {
        return cplat_internal_error_report_errno(detail_out, errno);
    }

    id_out->volume = (uint64_t)st.st_dev;

    /* st_ino を uint64_t にして先頭 8 バイトへ格納し、残り 8 バイトは 0 にする。 */
    {
        const uint64_t ino_value = (uint64_t)st.st_ino;

        (void)memcpy(&id_out->index[0], &ino_value, sizeof(ino_value));
        (void)memset(&id_out->index[sizeof(ino_value)], 0, sizeof(id_out->index) - sizeof(ino_value));
    }

    return cplat_internal_error_report_success(detail_out);
}

#elif defined(PLATFORM_WINDOWS)

int cplat_internal_file_id_from_handle(const HANDLE handle, cplat_file_id *const id_out, cplat_error *const detail_out)
{
    FILE_ID_INFO file_id_info;
    BOOL got_info;

    /*
     * FileIdInfo は、ReFS の 128 ビットのファイル識別子を切り詰めずに返す。
     * GetFileInformationByHandle() の nFileIndexHigh と nFileIndexLow (64 ビット) は、ReFS で一意とは限らない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_info
     */
    got_info = GetFileInformationByHandleEx(handle, FileIdInfo, &file_id_info, (DWORD)sizeof(file_id_info));

    if (got_info)
    {
        id_out->volume = file_id_info.VolumeSerialNumber;
        (void)memcpy(id_out->index, file_id_info.FileId.Identifier, sizeof(id_out->index));
        return cplat_internal_error_report_success(detail_out);
    }

    /*
     * ERROR_NOT_SUPPORTED または ERROR_INVALID_PARAMETER で失敗した場合だけ、GetFileInformationByHandle() へ切り替える。
     * 切り替えを 2 つのエラーに限る理由は、ReFS で一時的な失敗が起きたときに 64 ビットの識別子へ落ちないようにするためである。
     * ReFS の 64 ビットの識別子は一意とは限らない。MSVC の標準ライブラリの std::filesystem::equivalent と同じ条件である。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information
     */
    {
        const DWORD error_code = GetLastError();

        if (error_code != ERROR_NOT_SUPPORTED && error_code != ERROR_INVALID_PARAMETER)
        {
            return cplat_internal_error_report_windows_error(detail_out, (unsigned long)error_code);
        }
    }

    /* GetFileInformationByHandle() へ切り替える。 */
    {
        BY_HANDLE_FILE_INFORMATION info;

        if (!GetFileInformationByHandle(handle, &info))
        {
            return cplat_internal_error_report_windows_error(detail_out, (unsigned long)GetLastError());
        }

        id_out->volume = (uint64_t)info.dwVolumeSerialNumber;

        /* nFileIndexHigh と nFileIndexLow を連結した uint64_t の値を先頭 8 バイトへ格納し、残り 8 バイトは 0 にする。 */
        {
            const uint64_t index_value = ((uint64_t)info.nFileIndexHigh << 32) | (uint64_t)info.nFileIndexLow;

            (void)memcpy(&id_out->index[0], &index_value, sizeof(index_value));
            (void)memset(&id_out->index[sizeof(index_value)], 0, sizeof(id_out->index) - sizeof(index_value));
        }

        return cplat_internal_error_report_success(detail_out);
    }
}

#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_file_id_equals(const cplat_file_id *const left, const cplat_file_id *const right)
{
    if (left == NULL || right == NULL)
    {
        return 0;
    }

    if (left->volume != right->volume)
    {
        return 0;
    }

    if (memcmp(left->index, right->index, sizeof(left->index)) != 0)
    {
        return 0;
    }

    return 1;
}
