# 統合テストはカバレッジの充足を目的としないため TEST_SRCS を宣言しない
# sync_windows.c が Windows の所有者限定の内部関数を呼ぶため、account_security_windows.c と、それが使う account_id.c、error.c も取り込む
# see: framework/testfw/docs/how-to-test.md の「統合テストは TEST_SRCS を宣言しない」
ADD_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/account/account_id.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/account/account_security_windows.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/sync/sync_descriptor.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/sync/sync_windows.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/result.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/backends/etw/trace_etw.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/backends/etw/trace_etw_session.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/crt/string.c

# ライブラリの指定
LIBS += mock_libc cplat
