# テスト用カタログの定義 (filter_test_trace.jsonc、filter_test_mixed.jsonc) から
# 親の filter_test_support/gen/ へ生成物を 1 か所で書き出す。
# 親の string_catalog/ から再帰したときは 1 回だけ生成して環境変数で子へ伝え、
# 並列の make で各テスト ディレクトリが同時に生成して競合するのを防ぐ。
# 個別のテスト ディレクトリを直接 make したときだけ、その場で --if-newer により生成する。
_FILTER_TEST_SUPPORT_DIR := $(MYAPP_DIR)/test/src/libcplatTest/string_catalog/filter_test_support
ifndef MAKEFW_SYNC_EVAL
    ifeq ($(origin _CPLAT_FILTER_TEST_GEN_DONE), undefined)
        _FILTER_TEST_STATUS := $(shell python3 "$(MYAPP_DIR)/bin_internal/string_catalog_gen.py" \
            "$(_FILTER_TEST_SUPPORT_DIR)/filter_test_trace.jsonc" \
            --out-dir "$(_FILTER_TEST_SUPPORT_DIR)/gen" --if-newer >&2; echo $$?)
        ifneq ($(_FILTER_TEST_STATUS),0)
            $(error カタログ定義からの生成に失敗しました。上記のメッセージを確認してください)
        endif
        _FILTER_TEST_MIXED_STATUS := $(shell python3 "$(MYAPP_DIR)/bin_internal/string_catalog_gen.py" \
            "$(_FILTER_TEST_SUPPORT_DIR)/filter_test_mixed.jsonc" \
            --out-dir "$(_FILTER_TEST_SUPPORT_DIR)/gen" --if-newer >&2; echo $$?)
        ifneq ($(_FILTER_TEST_MIXED_STATUS),0)
            $(error カタログ定義からの生成に失敗しました。上記のメッセージを確認してください)
        endif
        export _CPLAT_FILTER_TEST_GEN_DONE := 1
    endif
endif
