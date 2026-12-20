# テスト対象のソース ファイル
# 端末処理の直接試験は promptPlatformTest / promptLinuxTest / promptWindowsTest が担い、
# このテストでは mock_cplat の内部関数 mock で端末依存を置き換えて pinned_prompt.c を試験する。
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/pinned_prompt.c

# 結果コード変換。行編集の内部 API は ADD_SRCS。prompt_edit.c のカバレッジは promptEditTest が担う
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/prompt/prompt_edit.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
