TEST_SRCS := $(MYAPP_DIR)/prod/libsrc/cplat/crypto/hkdf.c
LIBS += mock_libc mock_cplat
ifdef PLATFORM_LINUX
    LIBS += crypto_app
endif
