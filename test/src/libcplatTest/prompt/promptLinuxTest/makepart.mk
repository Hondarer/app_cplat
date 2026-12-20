# Windows では Linux 専用 API を使うテストをビルドしない
SKIP_BUILD = WINDOWS

# テスト対象のソース ファイル
# prompt_linux.c の ioctl / SIGWINCH / poll / raw モード / 実パイプ入力待ち解除を直接試験する。
# 共通層の端末判定・寸法補正は promptPlatformTest、Windows 実装は promptWindowsTest、
# 画面処理は pinnedPromptTest が mock_cplat で端末依存を置き換えて試験する。
# Linux 専用実装のため、Windows では中身が空になる。
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_linux.c

# ライブラリの指定
# read の失敗と EINTR を注入するため mock_libc を使用する
# CPLAT_FD_SET() が展開する cplat_abort_at() は mock_cplat から実 libcplat へ委譲する
LIBS += mock_libc mock_cplat

ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_platform.c
ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_windows.c $(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_edit.c
