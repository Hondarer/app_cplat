ifdef PLATFORM_WINDOWS
    # mock の関数ラッパーが cplat_ipc の公開関数を定義するため、公開ヘッダーの宣言から dllimport を外す。
    CFLAGS   += /DCPLAT_IPC_STATIC
    CXXFLAGS += /DCPLAT_IPC_STATIC
endif
