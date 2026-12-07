# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/locale/ui_language_tag.c

# ライブラリの指定
# テスト対象が cplat_strcpy、cplat_strcasecmp を使用するため、mock_cplat が必要
LIBS += mock_libc mock_cplat
