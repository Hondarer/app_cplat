/* テスト対象ソース ファイルの注入用追加ソース
 * このソースはテスト対象ソースの末尾に結合されます
 * 構造体のメンバーへのアクセサーによって
 * テスト プログラムから、公開 API では作れない状態 (無効なファイル記述子、ロックのないリアクター) を作れます
 */
#ifndef _IN_TEST_SRC
    #include "ipc_transport_unix_linux.c"
#endif /* _IN_TEST_SRC */

#if defined(PLATFORM_LINUX)

    #include "ipc_transport_unix_linux.inject.h"

int ipc_transport_unix_linux_inject_conn_fd(const cplat_ipc_internal_transport_conn *conn)
{
    return conn->fd;
}

void ipc_transport_unix_linux_inject_set_conn_fd(cplat_ipc_internal_transport_conn *conn, int fd)
{
    conn->fd = fd;
}

int ipc_transport_unix_linux_inject_listener_fd(const cplat_ipc_internal_transport_listener *listener)
{
    return listener->fd;
}

void ipc_transport_unix_linux_inject_set_listener_fd(cplat_ipc_internal_transport_listener *listener, int fd)
{
    listener->fd = fd;
}

int ipc_transport_unix_linux_inject_reactor_wakeup_fd(const cplat_ipc_internal_transport_reactor *reactor)
{
    return reactor->wakeup_fd;
}

void ipc_transport_unix_linux_inject_set_reactor_wakeup_fd(cplat_ipc_internal_transport_reactor *reactor, int fd)
{
    reactor->wakeup_fd = fd;
}

cplat_local_lock *ipc_transport_unix_linux_inject_take_reactor_lock(cplat_ipc_internal_transport_reactor *reactor)
{
    cplat_local_lock *lock = reactor->lock;

    reactor->lock = NULL;

    return lock;
}

#endif /* PLATFORM_LINUX */
