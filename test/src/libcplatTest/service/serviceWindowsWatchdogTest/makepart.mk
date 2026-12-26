# LINUX ではビルドをスキップ (Windows のサービス専用テスト)
SKIP_BUILD = LINUX

# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/service/service_windows_watchdog.c

# 進行の判定を行う共通層と、共通層が参照する実装を取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/service/service.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/service/service_windows.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/service/service_session_users.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/account/account_id.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
