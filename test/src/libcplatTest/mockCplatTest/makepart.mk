LIBS += mock_cplat

# API の表の全関数の gmock と記録用のテンプレートの展開で、オブジェクトのセクション数が COFF の上限 (65535) を超え、
# C1128 で停止するため、上限を引き上げる。生成されるコードは変わらない。
# see: https://learn.microsoft.com/cpp/build/reference/bigobj-increase-number-of-sections-in-dot-obj-file
ifdef PLATFORM_WINDOWS
    CXXFLAGS += /bigobj
endif
