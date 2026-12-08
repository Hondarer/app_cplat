# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_server.c

# 確保の関数 (cplat_malloc、cplat_calloc、cplat_free) の呼び出しを、呼び出し元の情報を受け取る
# mock_cplat_<関数>_caller へ置き換え、呼び出し元の関数名と回数を指定して確保の失敗を注入する。
DEFINES += MOCK_CPLAT_ENABLE_CALLER

# 実ライブラリ (cplat_ipc、cplat) はリンクしない。
# cplat の実体は mock_cplat が既定で委譲して呼び出す。cplat を直接並べると、テスト対象の呼び出しが
# mock を通らずに実体へ解決されるため、並べない。
# mock_libc は、testfw の置き換えのヘッダーがテスト対象の標準関数と OS の API を mock へ置き換えるためにリンクする。
LIBS += mock_cplat mock_libc

# 対象のソースが使うほかの cplat_ipc のソースを、テスト実行体へ直接取り込む。
# cplat_ipc の内部関数は共有ライブラリの外に見えず、実ライブラリもリンクしないため。
# 置き換えのヘッダーは適用されないため、これらのソースの中の確保は、*_caller の注入の対象にならない。
# 生成される .gitignore を OS で揃えるため、OS を問わず指定する。
ADD_SRCS += \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_client.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_endpoint.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_protocol.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_transport_unix_windows.c \
	$(MYAPP_DIR)/prod/libsrc/cplat_ipc/ipc_win_security.c

# 期限の計算 (cplat_deadline_*) が呼ぶ cplat_monotonic_time_now() と cplat_monotonic_time_add_timespan() へ、
# テストから失敗を注入するため、実装を取り込む。取り込まない場合、期限の計算は mock_cplat の既定の委譲で
# 実 libcplat の中で行われ、その中の時計の呼び出しは mock を通らない (deadline.c 自体の試験は
# libcplatTest/clock/deadlineTest で行う)。
ADD_SRCS += \
	$(MYAPP_DIR)/prod/libsrc/cplat/clock/deadline.c

ifdef PLATFORM_WINDOWS
    # cplat_ipc のソースをテスト実行体へ直接定義する (cplat の /DCPLAT_STATIC は test/makepart.mk が与える)。
    CFLAGS   += /DCPLAT_IPC_STATIC
    CXXFLAGS += /DCPLAT_IPC_STATIC

    LIBS += ws2_32
endif
