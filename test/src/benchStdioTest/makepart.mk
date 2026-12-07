TEST_SRCS := $(MYAPP_DIR)/prod/src/cmd/bench-io/bench_stdio.c
INCDIR += $(MYAPP_DIR)/prod/src/cmd/bench-io
LIBS += mock_cplat mock_libc
