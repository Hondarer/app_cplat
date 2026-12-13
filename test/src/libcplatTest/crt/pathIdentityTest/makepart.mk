# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/path_identity.c

# 詳細エラーの記録先と結果コード変換。テスト側で内容を検証するため実装を取り込む
# path_identity.c が file_id.c の内部関数を使うため取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/file_id.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/native_path.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
