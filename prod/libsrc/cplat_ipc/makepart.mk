# 生成するライブラリは動的ライブラリのみとする。
# cplat の機能のカテゴリ ipc を、libcplat とは別の共有ライブラリ libcplat_ipc として提供する。
LIB_TYPE = shared

ifdef PLATFORM_WINDOWS
    # DLL エクスポート定義
    # cplat の CPLAT_EXPORTS は指定しない。指定すると、取り込む libcplat の公開関数 (cplat_*) の宣言まで
    # dllexport になるため、cplat_ipc の公開関数は CPLAT_IPC_EXPORT (cplat/ipc/ipc_export.h) で公開する。
    CFLAGS   += /DCPLAT_IPC_EXPORTS
    CXXFLAGS += /DCPLAT_IPC_EXPORTS
endif

ifdef PLATFORM_LINUX
    # 実行ファイルと同じディレクトリへ同梱した libcplat.so を解決する。
    LDFLAGS += -Wl,-z,origin -Wl,-rpath,'$$ORIGIN'
    # 動的シンボル テーブルへ出す関数を、exports.map に名前で列挙した公開関数に限定する。
    LDFLAGS += -Wl,--version-script="$(CURDIR)/exports.map"
endif

# ライブラリの指定
LIBS += cplat
ifdef PLATFORM_WINDOWS
    LIBS += ws2_32
endif
