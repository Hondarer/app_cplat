# テスト対象のソース ファイル
TEST_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/sync/sync_linux.c \
    $(MYAPP_DIR)/prod/libsrc/cplat/sync/sync_windows.c

# 期限の計算 (cplat_deadline_*) が呼ぶ cplat_monotonic_time_now() へ、テストから失敗と時刻を注入するため、実装を取り込む
# (deadline.c 自体の試験は clock/deadlineTest で行う)
ADD_SRCS += \
    $(MYAPP_DIR)/prod/libsrc/cplat/clock/deadline.c

# Windows の待機の失敗を共通の結果コードへ変換する内部関数の実装
ADD_SRCS += \
    $(MYAPP_DIR)/prod/libsrc/cplat/base/result.c

# ディスクリプター直列化の内部 API は stub_cplat。sync_descriptor.c のカバレッジは syncDescriptorTest が担う
# CreateFileU は mock_cplat から実ライブラリへ委譲する
# stub が mock_cplat の公開 API を参照するため、アーカイブは stub を先に置く
LIBS += mock_libc stub_cplat mock_cplat
