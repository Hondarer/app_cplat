# テスト対象のソース ファイル
# process_priority.c は両 OS で共通の API の実装である
# ほかの 2 本はプラットフォーム別実装であり、実際にコンパイルされるのは実行環境側だけ
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/process_priority.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/process_priority_linux.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/process_priority_windows.c

# 詳細エラーの記録と結果コード変換。内部 API のため実装を取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
