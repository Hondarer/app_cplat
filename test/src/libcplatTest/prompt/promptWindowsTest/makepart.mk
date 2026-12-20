# テスト対象のソース ファイル
# prompt_windows.c のコンソール照会 / 端末判定 / raw モード / UTF-8 4 バイト入力を直接試験する。
# 共通層の端末判定・寸法補正は promptPlatformTest、Linux 実装は promptLinuxTest、
# 画面処理は pinnedPromptTest が mock_cplat で端末依存を置き換えて試験する。
# Windows 専用実装のため、Linux では中身が空になる。
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_windows.c

# ライブラリの指定
LIBS += mock_libc mock_cplat

ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_edit.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_platform.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_linux.c
