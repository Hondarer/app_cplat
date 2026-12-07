# テスト対象のソース ファイル
TEST_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/utc_time.c

# テスト対象ソースのモジュール私有ヘッダーを参照する
INCDIR += \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock

# OS時計のモック
LIBS += mock_libc

# Linux の時計取得エラーを共通結果コードへ変換する依存実装。暦の計算 (calendar.c) のカバレッジは calendarTest が担う
ADD_SRCS += \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/calendar.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/timespan.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/result.c
