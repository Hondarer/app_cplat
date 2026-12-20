# テスト対象のソース ファイル
# file_id.c は crt/fileIdTest が単独で TEST_SRCS に指定する。
# 識別子の OS 照会 (fstat / GetFileInformationByHandleEx / GetFileInformationByHandle) は fileIdTest で確認し、
# このテストでは mock_cplat の内部関数 mock で file.c の公開 API の振る舞いを確認する。
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/file.c

# テスト対象が依存するソース ファイル
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/native_path.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# テスト対象ソースのモジュール私有ヘッダーを参照する
INCDIR += \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt

# ライブラリの指定
LIBS += mock_libc mock_cplat
