# 統合テストはカバレッジの充足を目的としないため TEST_SRCS を宣言しない
# 各ソースのカバレッジは対応する単体テストが担う
# see: framework/testfw/docs/how-to-test.md の「統合テストは TEST_SRCS を宣言しない」

# ライブラリの指定
LIBS += cplat_ipc cplat

# テストが内部関数 cplat_ipc_internal_endpoint_resolve を呼ぶため、ipc_endpoint.c と、その参照を満たす
# ソースをテスト実行体へ直接取り込む。cplat_ipc の内部関数は、共有ライブラリの外に見えないため。
# 生成される .gitignore を OS で揃えるため、OS を問わず指定する。
ADD_SRCS += \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_endpoint.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_windows.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_win_security.c

ifdef PLATFORM_WINDOWS
    # ADD_SRCS の cplat_ipc のソースをテスト実行体へ直接定義する。
    CFLAGS   += /DCPLAT_IPC_STATIC
    CXXFLAGS += /DCPLAT_IPC_STATIC

    LIBS += ws2_32
endif
