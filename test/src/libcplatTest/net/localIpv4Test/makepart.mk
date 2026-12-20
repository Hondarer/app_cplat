# テスト対象のソース ファイル
# プラットフォーム別実装のため 2 本を指定する。実際にコンパイルされるのは実行環境側だけ
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/net/local_ipv4_linux.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/net/local_ipv4_windows.c

ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

LIBS += mock_libc
