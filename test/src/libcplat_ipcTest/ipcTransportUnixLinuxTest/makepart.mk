# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c

# 確保の関数 (cplat_malloc、cplat_calloc、cplat_free) の呼び出しを、呼び出し元の情報を受け取る
# mock_cplat_<関数>_caller へ置き換え、呼び出し元の関数名と回数を指定して確保の失敗を注入する。
DEFINES += MOCK_CPLAT_ENABLE_CALLER

# 実ライブラリ (cplat_ipc、cplat) はリンクしない。
# cplat の実体は mock_cplat が既定で委譲して呼び出す。cplat を直接並べると、テスト対象の呼び出しが
# mock を通らずに実体へ解決されるため、並べない。
# mock_libc は、OS の API の失敗と遅延を注入するため、また testfw の置き換えのヘッダーがテスト対象の
# 標準関数と OS の API を mock へ置き換えるためにリンクする。
LIBS += mock_cplat mock_libc

ifdef PLATFORM_WINDOWS
    # cplat_ipc のソースをテスト実行体へ直接定義する (cplat の /DCPLAT_STATIC は test/makepart.mk が与える)。
    CFLAGS   += /DCPLAT_IPC_STATIC
    CXXFLAGS += /DCPLAT_IPC_STATIC

    LIBS += ws2_32
endif
