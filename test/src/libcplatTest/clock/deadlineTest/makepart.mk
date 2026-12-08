# テスト対象のソース ファイル
TEST_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/deadline.c

# 時計の取得の失敗を mock_cplat で注入し、ほかの時計の関数は実ライブラリへ委譲する
LIBS += mock_cplat
