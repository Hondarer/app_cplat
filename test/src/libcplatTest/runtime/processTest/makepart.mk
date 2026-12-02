# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/process.c

# テスト対象が依存するソース ファイル
# process.c が OS エラー値の共通結果コード変換関数を呼ぶため追加する
# (result.c 自体の試験は base/resultTest で行う)
# process.c が詳細エラーの記録関数 (cplat_internal_error_report_*) を呼ぶため、内部 API の実装を取り込む
# (error.c 自体の試験は base/errorTest で行う)
# 起動ユーザーの指定のため、識別子の変換 (OS の関数を呼ばない) を取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/account/account_id.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
