# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/hashtable/hashtable_arena.c

# テスト対象が呼び出す依存実装と、複数ディレクトリで共有する内部状態操作の補助ソース
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/hashtable/hashtable_key.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/hashtable/hashtable_layout.c

# テスト対象ソースのモジュール私有ヘッダーを参照する
INCDIR += \
	$(MYAPP_DIR)/prod/libsrc/cplat/hashtable

# ライブラリの指定
LIBS += mock_libc mock_cplat
