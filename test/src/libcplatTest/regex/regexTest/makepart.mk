# テスト対象のソース ファイル
TEST_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/regex/regex.cc

# regex_utf8.cc の直接試験は regexUtf8Test が単独で担う。
# regex.cc が依存する regex_utf8.h の 5 つの内部関数は、
# mock_cplat の弱リンク mock とこのテスト専用の補助手順 (regexTestSupport.h) で置き換える。
ADD_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
