# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/hashtable/hashtable_key.c

# テスト対象ソースのモジュール私有ヘッダーを参照する
INCDIR += \
	$(MYAPP_DIR)/prod/libsrc/cplat/hashtable

# ライブラリの指定
LIBS += mock_libc mock_cplat
