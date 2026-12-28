# テスト対象のソース ファイル
TEST_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/process.c

# テスト対象が依存するソース ファイル
# process.c が OS エラー値の共通結果コード変換関数を呼ぶため追加する
# (result.c 自体の試験は base/resultTest で行う)
# process.c が詳細エラーの記録関数 (cplat_internal_error_report_*) を呼ぶため、内部 API の実装を取り込む
# (error.c 自体の試験は base/errorTest で行う)
# 起動ユーザーの指定のため、識別子の変換 (OS の関数を呼ばない) を取り込む
# 終了要求の中継のため、内部の通知 (cplat_internal_shutdown_relay_*) を持つ終了処理を取り込む
# (shutdown.c 自体の試験は runtime/shutdownTest で行う)
# 子の優先度の設定のため、優先度の値の検査と変換 (cplat_internal_process_priority_*) を取り込む
# (process_priority.c 自体の試験は runtime/processPriorityTest で行う)
# Linux の sched_setattr() の呼び出し (cplat_internal_sched_*) は、失敗を注入するため、テスト コードで代役を定義する
ADD_SRCS := \
	$(MYAPP_DIR)/prod/libsrc/cplat/account/account_id.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/error.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/base/result.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/process_priority.c \
	$(MYAPP_DIR)/prod/libsrc/cplat/runtime/shutdown.c

# 期限の計算 (cplat_deadline_*) が呼ぶ cplat_monotonic_time_now() へ、テストから失敗と時刻を注入するため、実装を取り込む
# (deadline.c 自体の試験は clock/deadlineTest で行う)
ADD_SRCS += \
	$(MYAPP_DIR)/prod/libsrc/cplat/clock/deadline.c

# ライブラリの指定
LIBS += mock_libc mock_cplat

# テスト本体の gmock と照合の関数のテンプレート展開で、オブジェクトのセクション数が COFF の上限 (65535) を超え、
# C1128 で停止するため、上限を引き上げる。生成されるコードは変わらない。
# see: https://learn.microsoft.com/cpp/build/reference/bigobj-increase-number-of-sections-in-dot-obj-file
ifdef PLATFORM_WINDOWS
    CXXFLAGS += /bigobj
endif
