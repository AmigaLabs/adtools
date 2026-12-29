#
# Makefile to compile binutils cross
#
# Use SRC_DIR to alter the path of the source (default ../binutils)
#
# Use BINUTILS_VERSION to specify the version (alters the name of the
# created drawer)

ifeq ($(BINUTILS_VERSION),)
$(error BINUTILS_VERSION is a required variable)
endif

SRC_DIR=../binutils/repo
CROSS_BUILD_DIR=cross-$(BINUTILS_VERSION)
NATIVE_BUILD_DIR=cross-$(BINUTILS_VERSION)
PREFIX=/usr/local/amiga
REAL_SRC_DIR=$(realpath $(SRC_DIR))
EXTRA_CXXFLAGS :=
EXTRA_LDFLAGS :=
EXTRA_CONFIGURE_ARGUMENTS :=


############################
### BEGIN: SETUP OPTIONS ###
############################
ifeq ($(BINUTILS_VERSION),2.23.2)
CROSS_CFLAGS=CFLAGS="					\
				-Wno-switch		\
				-Wno-unused		\
				-Wno-error=discarded-qualifiers \
							"
CROSS_CONFIGURE_ARGUMENTS=				\
				--enable-plugins	\
				--target=ppc-amigaos	\
				--prefix=$(PREFIX)
NATIVE_CFLAGS=CFLAGS="					\
				-Wno-switch		\
				-Wno-unused		\
							"
NATIVE_LDFLAGS=LDFLAGS="				\
				-lunix			\
							"
NATIVE_CONFIGURE_ARGUMENTS=				\
				--target=ppc-amigaos	\
				--host=ppc-amigaos	\
				--disable-nls		\
				--prefix=/gcc
else
ifneq ($(BINUTILS_VERSION),2.40)
$(error Unexpected binutils version)
else
CLIB ?= clib4
ifeq ($(CLIB),clib4)
	EXTRA_CXXFLAGS += -athread=native
	EXTRA_LDFLAGS += -pthread
	EXTRA_CONFIGURE_ARGUMENTS = --with-gmp=$(abspath ../native-build/root-cross/clib4) --with-mpfr=$(abspath ../native-build/root-cross/clib4)
endif

CROSS_CFLAGS=CFLAGS="					\
				-Wno-sign-compare	\
							"
CROSS_CONFIGURE_ARGUMENTS=				\
				--disable-plugins	\
				--disable-gdb		\
				--disable-sim		\
				--target=ppc-amigaos	\
				--with-python=no	\
				--prefix=$(PREFIX)
NATIVE_CFLAGS=CFLAGS="					\
				-mcrt=$(CLIB)		\
				-Wno-sign-compare	\
				-std=gnu11		\
							"
NATIVE_CXXFLAGS=CXXFLAGS="				\
				-mcrt=$(CLIB)		\
				$(EXTRA_CXXFLAGS)	\
							"
NATIVE_LDFLAGS=LDFLAGS="				\
				-mcrt=$(CLIB)		\
				$(EXTRA_LDFLAGS)	\
							"
NATIVE_CONFIGURE_ARGUMENTS=				\
				--target=ppc-amigaos	\
				--host=ppc-amigaos	\
				--disable-plugins	\
				--disable-sim		\
				--disable-nls		\
				--enable-shared=no	\
				--with-python=no	\
				--prefix=/gcc		\
				$(EXTRA_CONFIGURE_ARGUMENTS)
endif
endif
############################
### ENDER: SETUP OPTIONS ###
############################

.PHONY: cross native

cross:
	mkdir -p $(CROSS_BUILD_DIR)
	cd $(CROSS_BUILD_DIR);			\
		$(CROSS_CFLAGS)			\
		$(REAL_SRC_DIR)/configure	\
		$(CROSS_CONFIGURE_ARGUMENTS)
	$(MAKE) -C $(CROSS_BUILD_DIR)

native:
	mkdir -p $(NATIVE_BUILD_DIR)
	cd $(NATIVE_BUILD_DIR);			\
		$(NATIVE_LDFLAGS)		\
		$(NATIVE_CFLAGS)		\
		$(NATIVE_CXXFLAGS)		\
		$(REAL_SRC_DIR)/configure	\
		$(NATIVE_CONFIGURE_ARGUMENTS)
	$(MAKE) -C $(NATIVE_BUILD_DIR)
