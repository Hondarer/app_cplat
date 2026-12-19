# テスト対象のソース ファイル
TEST_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/clock_local_rules_linux.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/clock_local_rules_windows.c

# テスト対象ソースのモジュール私有ヘッダーを参照する
INCDIR += \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock

# 環境変数、TZif 読み込み、OS エラー変換の実装を委譲する
LIBS += mock_libc mock_cplat

ADD_SRCS += \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

ADD_SRCS += \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/local_time.c

INCDIR += $(MYAPP_DIR)/test/src/libcplatTest/clock

ADD_SRCS += \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/calendar.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/utc_time.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/timespan.c
