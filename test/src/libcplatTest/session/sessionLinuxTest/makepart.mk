# WINDOWS ではビルドをスキップ (Linux systemd 専用テスト)
SKIP_BUILD = WINDOWS

# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/session/session_linux.c

# 識別子の変換と内部エラー報告の実装を取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/account/account_id.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat mock_systemd systemd
