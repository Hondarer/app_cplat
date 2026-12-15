# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/string.c

# 項目分割と組み合わせて使う数値変換。使用例の関数をテスト コードに実装して確かめるため実装を取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/stdlib.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
# mock_cplat は、定義ファイルを読む使用例のテストが行の読み取りと一時ファイルの操作に使う。
# Windows で実装オブジェクトを取り込むため、テストの翻訳単位は mock_cplat.h をインクルードする
LIBS += mock_libc mock_cplat
