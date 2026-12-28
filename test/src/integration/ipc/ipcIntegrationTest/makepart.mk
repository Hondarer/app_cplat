# 統合テストはカバレッジの充足を目的としないため TEST_SRCS を宣言しない
# 各ソースのカバレッジは対応する単体テストが担う
# see: framework/testfw/docs/how-to-test.md の「統合テストは TEST_SRCS を宣言しない」

# ライブラリの指定
LIBS += cplat_ipc cplat

# テストが内部関数 cplat_ipc_internal_endpoint_resolve を呼ぶため、ipc_endpoint.c と、その参照を満たす
# ソースをテスト実行体へ直接取り込む。cplat_ipc の内部関数は、共有ライブラリの外に見えないため。
ADD_SRCS += \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_endpoint.c

# トランスポートは OS ごとに実装が分かれるため、ビルドする OS のソースだけを取り込む。
ifdef PLATFORM_LINUX
    ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c
endif
ifdef PLATFORM_WINDOWS
    ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c
endif

ifdef PLATFORM_WINDOWS
    # ADD_SRCS の cplat_ipc のソースをテスト実行体へ直接定義する。
    CFLAGS   += /DCPLAT_IPC_STATIC
    CXXFLAGS += /DCPLAT_IPC_STATIC
endif
