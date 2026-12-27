# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/owner_only_file_linux.c

# ライブラリの指定
LIBS += mock_libc
