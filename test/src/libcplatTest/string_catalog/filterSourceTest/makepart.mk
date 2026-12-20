# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/filter/filter_source.c

# テスト対象が呼び出す依存実装、親ディレクトリで共有する補助ソース、および生成済みカタログ
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/filter/filter_slot.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/filter/filter_describe.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/filter/filter_compile.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/filter/filter_image.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/string_catalog_argument.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/string_catalog_catalog.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/string_catalog_format.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/string_catalog_language.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/string_catalog_render.c \
	$(_FILTER_TEST_SUPPORT_DIR)/filter_test_catalog.c \
	$(_FILTER_TEST_SUPPORT_DIR)/filter_test_context.c \
	$(_FILTER_TEST_SUPPORT_DIR)/gen/filter_test_trace.c \
	$(_FILTER_TEST_SUPPORT_DIR)/gen/filter_test_mixed.c

# モジュール私有ヘッダー、共有ヘッダー、親の補助ディレクトリ、および生成物の探索パス
INCDIR += \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog/filter \
	$(MYAPP_DIR)/prod/libsrc/cplat/string_catalog \
	$(MYAPP_DIR)/test/src/libcplatTest/string_catalog \
	$(MYAPP_DIR)/test/src/libcplatTest/string_catalog/filter_test_support \
	$(MYAPP_DIR)/test/src/libcplatTest/string_catalog/filter_test_support/gen

# スロットの同期失敗注入やトレーサー出力の mock のため mock_cplat をリンクする
LIBS += mock_libc mock_cplat
