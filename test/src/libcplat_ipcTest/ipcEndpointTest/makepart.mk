# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_endpoint.c

# 実ライブラリ (cplat_ipc、cplat) はリンクしない。
# cplat の実体は mock_cplat が既定で委譲して呼び出す。cplat を直接並べると、テスト対象の呼び出しが
# mock を通らずに実体へ解決されるため、並べない。
# mock_libc は、testfw の置き換えのヘッダーがテスト対象の標準関数と OS の API を mock へ置き換えるためにリンクする。
LIBS += mock_cplat mock_libc

# 対象のソースが使うほかの cplat_ipc のソースを、テスト実行体へ直接取り込む。
# cplat_ipc の内部関数は共有ライブラリの外に見えず、実ライブラリもリンクしないため。
# OS ごとの操作の表 (cplat_ipc_internal_transport_*_ops) を参照するため、トランスポートのソースを並べる。
ADD_SRCS += \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_protocol.c

# トランスポートは OS ごとに実装が分かれるため、ビルドする OS のソースだけを取り込む。
ifdef PLATFORM_LINUX
    ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c
endif
ifdef PLATFORM_WINDOWS
    ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c
endif

ifdef PLATFORM_WINDOWS
    # cplat_ipc のソースをテスト実行体へ直接定義する (cplat の /DCPLAT_STATIC は test/makepart.mk が与える)。
    CFLAGS   += /DCPLAT_IPC_STATIC
    CXXFLAGS += /DCPLAT_IPC_STATIC
endif
