# prompt_platform.c の端末判定 (prompt_platform_is_tty) と寸法補正 (既定の 80 列・24 行) を直接試験する。
# OS 固有処理は promptLinuxTest / promptWindowsTest が担当し、画面処理は pinnedPromptTest が mock_cplat で置き換えて試験する。
TEST_SRCS := $(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_platform.c
LIBS += mock_libc mock_cplat
