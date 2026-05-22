SHELL := /bin/bash

PYTHON ?= python3
PARAM ?= MEDS9923
MEDS_BUILD_TYPE ?= Release

OPENSSL_ROOT_DIR ?= $(shell \
	if [ -n "$$OPENSSL_DIR" ]; then \
		echo "$$OPENSSL_DIR"; \
	elif command -v brew >/dev/null 2>&1; then \
		brew --prefix openssl@3 2>/dev/null || echo ""; \
	else \
		echo ""; \
	fi)

LIBS = -lssl -lcrypto
CC ?= clang

ifeq ($(MEDS_BUILD_TYPE),Debug)
CFLAGS := -g -Wall -D$(PARAM) -DDEBUG
OBJDIR := debug/$(PARAM)
else
CFLAGS := -O3 -DNDEBUG -Wall -D$(PARAM)
OBJDIR := build/$(PARAM)
endif

ifdef LOG
CFLAGS += -DDEBUG
endif

ifneq ($(OPENSSL_ROOT_DIR),)
LIBS := -L$(OPENSSL_ROOT_DIR)/lib $(LIBS)
CFLAGS += -I$(OPENSSL_ROOT_DIR)/include
endif

# These objects are linked into the Python extension shared object.
CFLAGS += -fPIC -I$(OBJDIR)

.PHONY: default all clean meds_action_py pybind

default: meds_action_py

OBJECTS = util.o fips202.o matrixmod.o randombytes.o
HEADERS = $(wildcard *.h) $(OBJDIR)/meds_params.h

BUILDOBJ := ${OBJECTS:%=$(OBJDIR)/%}


$(OBJDIR)/meds_params.h: params.py | $(OBJDIR)
	$(PYTHON) $< -p $(PARAM) > $@

params.h: $(OBJDIR)/meds_params.h
	cp $< $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BUILDOBJ) : $(OBJDIR)/%.o: %.c $(HEADERS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

meds_action_py: $(BUILDOBJ)
	MEDS_PARAM=$(PARAM) MEDS_OBJDIR=$(OBJDIR) MEDS_BUILD_TYPE=$(MEDS_BUILD_TYPE) OPENSSL_ROOT_DIR="$(OPENSSL_ROOT_DIR)" $(PYTHON) setup.py build_ext --inplace --force

pybind: meds_action_py

all: meds_action_py
	for p in `./params.py -l`; do \
	$(MAKE) PARAM=$$p meds_action_py; \
	done

clean:
	rm -rf build/ debug/ params.h meds_action_py*.so
