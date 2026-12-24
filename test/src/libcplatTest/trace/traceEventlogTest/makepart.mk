# LINUX ではビルドをスキップ (Windows 専用テスト)
SKIP_BUILD = LINUX

# テスト対象のソース ファイル
TEST_SRCS := \
    $(MYAPP_DIR)/prod/libsrc/cplat/trace/backends/eventlog/trace_eventlog.c

# ライブラリの指定
# イベント ログの API の失敗と引数を mock_libc で確かめる
LIBS += mock_libc mock_cplat
