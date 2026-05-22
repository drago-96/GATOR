BITS ?= 512

CC ?= cc
CXX ?= c++
PYTHON ?= python3
PKG_CONFIG ?= pkg-config
CSIDH_BUILD_TYPE ?= Release
CSIDH_USE_ASM ?= auto

UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)

CSIDH_ASM_UINT := p$(BITS)/uint.s
CSIDH_ASM_FP := p$(BITS)/fp.s
CSIDH_ASM_FILES_AVAILABLE := $(and $(wildcard $(CSIDH_ASM_UINT)),$(wildcard $(CSIDH_ASM_FP)))
CSIDH_ASM_PLATFORM_SUPPORTED :=
ifneq (,$(filter x86_64 amd64 AMD64,$(UNAME_M)))
ifneq ($(UNAME_S),Darwin)
CSIDH_ASM_PLATFORM_SUPPORTED := 1
endif
endif
CSIDH_ASM_AVAILABLE := $(and $(CSIDH_ASM_FILES_AVAILABLE),$(CSIDH_ASM_PLATFORM_SUPPORTED))

ifeq ($(CSIDH_USE_ASM),auto)
ifeq ($(CSIDH_ASM_AVAILABLE),1)
UINT_IMPL ?= $(CSIDH_ASM_UINT)
FP_IMPL ?= $(CSIDH_ASM_FP)
else
UINT_IMPL ?= uint.c
FP_IMPL ?= fp.c
endif
else ifneq (,$(filter 1 yes YES on ON true TRUE,$(CSIDH_USE_ASM)))
ifeq ($(CSIDH_ASM_AVAILABLE),)
$(error CSIDH_USE_ASM=$(CSIDH_USE_ASM) requested, but p$(BITS)/uint.s and p$(BITS)/fp.s are not available for $(UNAME_S)/$(UNAME_M))
endif
UINT_IMPL ?= $(CSIDH_ASM_UINT)
FP_IMPL ?= $(CSIDH_ASM_FP)
else ifneq (,$(filter 0 no NO off OFF false FALSE,$(CSIDH_USE_ASM)))
UINT_IMPL ?= uint.c
FP_IMPL ?= fp.c
else
$(error CSIDH_USE_ASM must be auto, 1/ON/yes/true, or 0/OFF/no/false)
endif

PYBIND11_INCLUDES := $(shell $(PYTHON) -m pybind11 --includes 2>/dev/null)
PYTHON_INCLUDES := $(shell $(PYTHON)-config --includes 2>/dev/null)
EXT_SUFFIX := $(shell $(PYTHON) -c "import sysconfig; print(sysconfig.get_config_var('EXT_SUFFIX') or '.so')")

# Optional user overrides:
#   make OPENSSL_ROOT_DIR=/path/to/openssl GMP_ROOT_DIR=/path/to/gmp
#   make OPENSSL_DIR=/path/to/openssl GMP_DIR=/path/to/gmp
OPENSSL_ROOT_DIR ?= $(OPENSSL_DIR)
GMP_ROOT_DIR ?= $(GMP_DIR)

# Homebrew fallback for macOS only
ifeq ($(UNAME_S),Darwin)
ifeq ($(OPENSSL_ROOT_DIR),)
OPENSSL_ROOT_DIR := $(shell command -v brew >/dev/null 2>&1 && brew --prefix openssl@3 2>/dev/null)
endif
ifeq ($(GMP_ROOT_DIR),)
GMP_ROOT_DIR := $(shell command -v brew >/dev/null 2>&1 && brew --prefix gmp 2>/dev/null)
endif
endif

# pkg-config first; explicit root dirs second; plain -l fallback last.
OPENSSL_CFLAGS := $(shell $(PKG_CONFIG) --cflags libcrypto 2>/dev/null || $(PKG_CONFIG) --cflags openssl 2>/dev/null)
OPENSSL_LIBS := $(shell $(PKG_CONFIG) --libs libcrypto 2>/dev/null || $(PKG_CONFIG) --libs openssl 2>/dev/null || echo -lcrypto)

GMP_CFLAGS := $(shell $(PKG_CONFIG) --cflags gmp 2>/dev/null)
GMP_LIBS := $(shell $(PKG_CONFIG) --libs gmp 2>/dev/null || echo -lgmp)

ifneq ($(OPENSSL_ROOT_DIR),)
OPENSSL_CFLAGS += -I$(OPENSSL_ROOT_DIR)/include
OPENSSL_LIBS += -L$(OPENSSL_ROOT_DIR)/lib
endif

ifneq ($(GMP_ROOT_DIR),)
GMP_CFLAGS += -I$(GMP_ROOT_DIR)/include
GMP_LIBS += -L$(GMP_ROOT_DIR)/lib
endif

# Keep native CPU tuning optional. Use:
#   make ARCH_FLAGS=-march=native
ARCH_FLAGS ?=

CPPFLAGS += -I ./ -I ../ -I ../../ -I p$(BITS)/ $(OPENSSL_CFLAGS) $(GMP_CFLAGS) -Drandombytes=csidh_randombytes
ifeq ($(CSIDH_BUILD_TYPE),Debug)
CFLAGS += -std=c11 -pedantic -Wall -Wextra -g -DDEBUG -fPIC $(ARCH_FLAGS)
CXXFLAGS += -std=c++17 -g -DDEBUG -Wall -fPIC $(ARCH_FLAGS)
else
CFLAGS += -std=c11 -pedantic -Wall -Wextra -O3 -DNDEBUG -fPIC $(ARCH_FLAGS)
CXXFLAGS += -std=c++17 -O3 -DNDEBUG -Wall -fPIC $(ARCH_FLAGS)
endif

PY_CPPFLAGS := $(CPPFLAGS) $(PYTHON_INCLUDES) $(PYBIND11_INCLUDES)

LDLIBS := $(GMP_LIBS) $(OPENSSL_LIBS) -lm

ifeq ($(UNAME_S),Darwin)
PY_SO_LDFLAGS := -bundle -undefined dynamic_lookup
else
PY_SO_LDFLAGS := -shared
endif

PY_MODULE = csidh_py$(EXT_SUFFIX)

WRAPPER_C_OBJS = p$(BITS)/constants.o rng.o uint.o fp.o mont.o csidh.o reduce.o classgroup.o
WRAPPER_CPP_OBJS = group_wrapper.o wrapper_test.o

PY_C_OBJS = p$(BITS)/constants.o rng.o uint.o fp.o mont.o csidh.o reduce.o classgroup.o
PY_CPP_OBJS = group_wrapper_py.o CSIDHBindings.o CSIDHAction.o CSIFiShAction.o

.PHONY: all debug wrapper_test csidh_py clean print-config

all:
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		p$(BITS)/constants.c \
		rng.c \
		$(UINT_IMPL) $(FP_IMPL) \
		mont.c \
		classgroup.c \
		csidh.c \
		main.c \
		reduce.c \
		-o main $(LDLIBS)

debug:
	$(CC) $(CPPFLAGS) \
		-std=c11 -pedantic -Wall -Wextra -g \
		p$(BITS)/constants.c \
		rng.c \
		$(UINT_IMPL) $(FP_IMPL) \
		mont.c \
		csidh.c \
		main.c \
		-o main $(LDLIBS)

csidh_py: $(PY_MODULE)

wrapper_test: $(WRAPPER_C_OBJS) $(WRAPPER_CPP_OBJS)
	$(CXX) $(WRAPPER_CPP_OBJS) $(WRAPPER_C_OBJS) -o wrapper_test $(LDLIBS)

$(PY_MODULE): $(PY_C_OBJS) $(PY_CPP_OBJS)
	$(CXX) $(PY_SO_LDFLAGS) $(PY_CPP_OBJS) $(PY_C_OBJS) -o $(PY_MODULE) $(LDLIBS)

p$(BITS)/constants.o: p$(BITS)/constants.c
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

rng.o: rng.c
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

uint.o: $(UINT_IMPL)
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

fp.o: $(FP_IMPL)
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

mont.o: mont.c
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

csidh.o: csidh.c
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

reduce.o: reduce.c
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

classgroup.o: classgroup.c
	$(CC) -c $< $(CPPFLAGS) $(CFLAGS) -o $@

group_wrapper.o: group_wrapper.cpp group_wrapper.hpp
	$(CXX) -c $< $(CPPFLAGS) $(CXXFLAGS) -o $@

group_wrapper_py.o: group_wrapper.cpp group_wrapper.hpp
	$(CXX) -c $< $(PY_CPPFLAGS) $(CXXFLAGS) -o $@

wrapper_test.o: wrapper_test.cpp group_wrapper.hpp
	$(CXX) -c $< $(CPPFLAGS) $(CXXFLAGS) -o $@

CSIDHBindings.o: ../CSIDHBindings.cpp group_wrapper.hpp ../CSIDHAction.hpp ../CSIFiShAction.hpp
	$(CXX) -c $< $(PY_CPPFLAGS) $(CXXFLAGS) -o $@

CSIDHAction.o: ../CSIDHAction.cpp ../CSIDHAction.hpp
	$(CXX) -c $< $(PY_CPPFLAGS) $(CXXFLAGS) -o $@

CSIFiShAction.o: ../CSIFiShAction.cpp ../CSIFiShAction.hpp ../CSIDHAction.hpp
	$(CXX) -c $< $(PY_CPPFLAGS) $(CXXFLAGS) -o $@

print-config:
	@echo "UNAME_S=$(UNAME_S)"
	@echo "UNAME_M=$(UNAME_M)"
	@echo "CC=$(CC)"
	@echo "CXX=$(CXX)"
	@echo "PYTHON=$(PYTHON)"
	@echo "BITS=$(BITS)"
	@echo "CSIDH_USE_ASM=$(CSIDH_USE_ASM)"
	@echo "CSIDH_ASM_AVAILABLE=$(if $(CSIDH_ASM_AVAILABLE),1,0)"
	@echo "UINT_IMPL=$(UINT_IMPL)"
	@echo "FP_IMPL=$(FP_IMPL)"
	@echo "EXT_SUFFIX=$(EXT_SUFFIX)"
	@echo "OPENSSL_ROOT_DIR=$(OPENSSL_ROOT_DIR)"
	@echo "GMP_ROOT_DIR=$(GMP_ROOT_DIR)"
	@echo "OPENSSL_CFLAGS=$(OPENSSL_CFLAGS)"
	@echo "OPENSSL_LIBS=$(OPENSSL_LIBS)"
	@echo "GMP_CFLAGS=$(GMP_CFLAGS)"
	@echo "GMP_LIBS=$(GMP_LIBS)"
	@echo "PYBIND11_INCLUDES=$(PYBIND11_INCLUDES)"
	@echo "PY_SO_LDFLAGS=$(PY_SO_LDFLAGS)"

clean:
	@rm -f main bench testcsifish wrapper_test $(PY_MODULE) *.o p$(BITS)/*.o
