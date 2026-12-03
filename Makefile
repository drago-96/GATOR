PYTHON ?= python3
CMAKE ?= cmake

PYBIND11_CMAKE_DIR ?= $(shell $(PYTHON) -m pybind11 --cmakedir 2>/dev/null)

PPRF_DIR := Puncturable_PRF
ADAPTOR_C_DIR := AdaptorSignatureC
NATIVE_BUILD_DIR ?= build/native
ADAPTOR_C_BUILD_DIR := $(NATIVE_BUILD_DIR)
ADAPTOR_C_BUILD_TYPE ?= Release
GROUP_ACTION_BUILD_TYPE ?= $(ADAPTOR_C_BUILD_TYPE)
NATIVE_BUILD_TYPE ?= $(GROUP_ACTION_BUILD_TYPE)
NATIVE_CFLAGS ?= -O3 -march=native -mtune=native -funroll-loops -ftree-vectorize
NATIVE_CXXFLAGS ?= -O3 -march=native -mtune=native -funroll-loops -ftree-vectorize

CSIDH_DIR := GroupActions/CSIDH/implementation
CSIDH_BITS ?= 512
CSIDH_USE_ASM ?= auto
MEDS_DIR := GroupActions/MEDS/ref
MEDS_PARAM ?= MEDS9923
LESS_DIR := GroupActions/LESS/implementation
LESS_CATEGORY ?= 252
LESS_TARGET ?= 192
LESS_IMPLEMENTATION ?= auto
ALTEQ_DIR := GroupActions/ALTEQ/implementation
ALTEQ_API ?= lp1
# Lanes used for a single ALTEQ action (1 is fastest on the tested CPUs).
ALTEQ_SINGLE_ACTION_LANES ?= 1

# Try to find OpenSSL - works on macOS with Homebrew, Linux with system package, or OpenSSL_DIR env var
OPENSSL_ROOT_DIR ?= $(shell \
	if [ -n "$$OPENSSL_DIR" ]; then \
		echo "$$OPENSSL_DIR"; \
	elif command -v brew >/dev/null 2>&1; then \
		brew --prefix openssl@3 2>/dev/null || echo ""; \
	else \
		echo ""; \
	fi)

NATIVE_CMAKE_ARGS := -S . -B $(NATIVE_BUILD_DIR) \
	-DPYBIND11_FINDPYTHON=ON \
	-DPython_EXECUTABLE=$(shell command -v $(PYTHON)) \
	-DCMAKE_C_FLAGS="$(NATIVE_CFLAGS)" \
	-DCMAKE_CXX_FLAGS="$(NATIVE_CXXFLAGS)" \
	-DMEDS_PARAM=$(MEDS_PARAM) \
	-DCSIDH_BITS=$(CSIDH_BITS) \
	-DCSIDH_USE_ASM=$(CSIDH_USE_ASM) \
	-DLESS_CATEGORY=$(LESS_CATEGORY) \
	-DLESS_TARGET=$(LESS_TARGET) \
	-DLESS_IMPLEMENTATION=$(LESS_IMPLEMENTATION) \
	-DALTEQ_API=$(ALTEQ_API) \
	-DALTEQ_SINGLE_ACTION_LANES=$(ALTEQ_SINGLE_ACTION_LANES) \
	-DCMAKE_BUILD_TYPE=$(NATIVE_BUILD_TYPE)


ifeq ($(PYBIND11_CMAKE_DIR),)
$(error pybind11 CMake config not found. Install it with: $(PYTHON) -m pip install pybind11)
endif

ifneq ($(PYBIND11_CMAKE_DIR),)
NATIVE_CMAKE_ARGS += -Dpybind11_DIR=$(PYBIND11_CMAKE_DIR)
endif

ifneq ($(OPENSSL_ROOT_DIR),)
NATIVE_CMAKE_ARGS += -DOPENSSL_ROOT_DIR=$(OPENSSL_ROOT_DIR)
endif

.PHONY: build-golden test-golden golden-generate
.PHONY: build build-pprf build-adaptor-c build-csidh build-meds build-less build-alteq build-all test test-adaptor-c test-csidh test-csifish test-meds test-less test-alteq test-interop test-all test-pprf perf perf-c perf-csidh perf-csifish perf-meds perf-less perf-alteq perf-c-meds perf-c-less perf-c-alteq clean clean-pprf clean-adaptor-c clean-csidh clean-meds clean-less clean-alteq

build: build-pprf

build-pprf:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(NATIVE_BUILD_DIR) --target pprf_native

# Builds the per-action modules adaptor_signature_c_<action> (and removes the
# former combined module adaptor_signature_c.*.so left by older builds).
build-adaptor-c:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(ADAPTOR_C_BUILD_DIR) --target adaptor_signature_c
	rm -f $(ADAPTOR_C_DIR)/adaptor_signature_c.*.so

build-csidh:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(NATIVE_BUILD_DIR) --target csidh_py

build-meds:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(NATIVE_BUILD_DIR) --target meds_action_py

build-less:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(NATIVE_BUILD_DIR) --target less_action_py

build-alteq:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(NATIVE_BUILD_DIR) --target alteq_action_py

build-all: build-pprf build-adaptor-c build-csidh build-meds build-less build-alteq

test: build-pprf
	$(PYTHON) -m unittest tests.test_zpstar

test-csidh: build-pprf build-csidh
	$(PYTHON) -m unittest tests.test_csidh

test-csifish: build-pprf build-csidh
	$(PYTHON) -m unittest tests.test_csifish

test-meds: build-pprf build-meds
	$(PYTHON) -m unittest tests.test_meds

test-less: build-pprf build-less
	$(PYTHON) -m unittest tests.test_less

test-alteq: build-pprf build-alteq
	$(PYTHON) -m unittest tests.test_alteq

test-interop: build-pprf build-meds build-adaptor-c
	$(PYTHON) -m unittest tests.test_interop

test-all: test test-csidh test-csifish test-meds test-less test-alteq test-adaptor-c
# TODO: add test-interop once it's stable

test-pprf: build-pprf
	cd Puncturable_PRF && $(PYTHON) -c "import pprf_native as p; seed = p.generate_seed(); assert p.eval_full(seed, 4, 0)"

# Golden regression test of the native group actions (tests/golden/).
build-golden:
	$(CMAKE) $(NATIVE_CMAKE_ARGS)
	$(CMAKE) --build $(NATIVE_BUILD_DIR) --target golden_actions

test-golden: build-golden
	$(NATIVE_BUILD_DIR)/golden_actions check tests/golden/golden_actions.txt

# Only to (re)create the reference file, e.g. after an intended behaviour change.
golden-generate: build-golden
	$(NATIVE_BUILD_DIR)/golden_actions generate tests/golden/golden_actions.txt

test-adaptor-c: build-adaptor-c
	$(PYTHON) -m unittest tests.test_adaptor_c

perf-c: build-adaptor-c
	$(PYTHON) benchmark.py performance-meter --impl native --action zpstar

perf: build-pprf
	$(PYTHON) benchmark.py performance-meter --action zpstar

perf-csidh: build-pprf build-csidh
	$(PYTHON) benchmark.py performance-meter --action csidh

perf-csifish: build-pprf build-csidh
	$(PYTHON) benchmark.py performance-meter --action csifish

perf-meds: build-pprf build-meds
	$(PYTHON) benchmark.py performance-meter --action meds

perf-less: build-pprf build-less
	$(PYTHON) benchmark.py performance-meter --action less

perf-alteq: build-pprf build-alteq
	$(PYTHON) benchmark.py performance-meter --action alteq

perf-c-meds: build-adaptor-c build-meds
	$(PYTHON) benchmark.py performance-meter --impl native --action meds

perf-c-less: build-adaptor-c build-less
	$(PYTHON) benchmark.py performance-meter --impl native --action less

perf-c-alteq: build-adaptor-c build-alteq
	$(PYTHON) benchmark.py performance-meter --impl native --action alteq

clean: clean-pprf clean-adaptor-c clean-csidh clean-meds clean-less clean-alteq

clean-pprf:
	rm -rf $(PPRF_DIR)/build $(PPRF_DIR)/pprf_native*.so

clean-adaptor-c:
	$(CMAKE) --build $(ADAPTOR_C_BUILD_DIR) --target clean >/dev/null 2>&1 || true
	rm -rf $(ADAPTOR_C_BUILD_DIR) $(ADAPTOR_C_DIR)/adaptor_signature_c*.so

clean-csidh:
	$(MAKE) -C $(CSIDH_DIR) clean >/dev/null 2>&1 || true
	rm -f $(CSIDH_DIR)/csidh_py*.so $(CSIDH_DIR)/*.o $(CSIDH_DIR)/p$(CSIDH_BITS)/*.o

clean-meds:
	$(MAKE) -C $(MEDS_DIR) clean >/dev/null 2>&1 || true
	rm -f $(MEDS_DIR)/meds_action_py*.so

clean-less:
	rm -f $(LESS_DIR)/less_action_py*.so

clean-alteq:
	rm -f $(ALTEQ_DIR)/alteq_action_py*.so $(ALTEQ_DIR)/api.h
