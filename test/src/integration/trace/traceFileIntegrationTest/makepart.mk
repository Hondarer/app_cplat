
# 統合テストはカバレッジの充足を目的としないため TEST_SRCS を宣言しない
# 各ソースのカバレッジは対応する単体テストが担う
# process.c が終了要求の中継の内部関数 (cplat_internal_shutdown_relay_*) を呼ぶため、shutdown.c も取り込む
# file.c と process.c が Windows の所有者限定とトークンの内部関数を呼ぶため、account_security_windows.c と account_id.c も取り込む
# process.c が優先度の内部関数 (cplat_internal_process_priority_*、cplat_internal_sched_*) を呼ぶため、process_priority.c と process_priority_linux.c も取り込む
# see: framework/testfw/docs/how-to-test.md の「統合テストは TEST_SRCS を宣言しない」
ADD_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/account/account_id.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/account/account_security_windows.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/native_path.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/tracer.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/runtime/process.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/runtime/process_priority.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/runtime/process_priority_linux.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/runtime/shutdown.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/time.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/file.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/file_id.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/owner_only_file_linux.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/stdio.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/backends/file/trace_file.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/backends/syslog/trace_syslog.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/backends/etw/trace_etw.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/trace_common.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/result.c \
    $(MYAPP_DIR)/test/libsrc/mock_cplat/trace/mock_cplat_eventlog_sink_dispose_on_unload.cc

# 引き込んだ crt/file.c のモジュール私有ヘッダーを参照する
INCDIR += \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt

# ライブラリの指定
LIBS += mock_libc cplat
