# テスト対象のソース ファイル
# file_id.c は crt/fileIdTest が単独で TEST_SRCS に指定するため含めない。
# 比較関数 cplat_internal_file_id_equals は両 OS で mock_cplat の mock とこのテストの補助手順に持つ。
# Linux の stat は path_identity.c が直接呼ぶため、testfw の mock (既定は実関数へ委譲) のまま実ファイルで試験する。
# Windows の cplat_internal_file_id_from_handle の結果は mock_cplat の mock で制御する。
# 識別子の OS 照会の引数と回数の直接確認は fileIdTest で確認する。
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/path_identity.c

# 詳細エラーの記録先と結果コード変換。テスト側で内容を検証するため実装を取り込む
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/crt/native_path.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ライブラリの指定
LIBS += mock_libc mock_cplat
