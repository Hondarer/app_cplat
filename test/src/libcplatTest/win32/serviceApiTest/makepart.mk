# テスト対象のソース ファイル
TEST_SRCS := $(MYAPP_DIR)/prod/libsrc/cplat/win32/service_api.c

ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/wchar_conv.c

LIBS += mock_libc mock_cplat
