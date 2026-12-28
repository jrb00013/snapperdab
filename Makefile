CXX ?= g++
CC ?= gcc
AS ?= as
PKG_PNG := $(shell pkg-config --cflags --libs libpng 2>/dev/null || echo "-lpng")
X11_LIBS :=
X11_DEFS :=
ifeq ($(shell uname -s),Linux)
  ifneq ($(wildcard /usr/include/X11/Xlib.h),)
    X11_LIBS := -lX11 -lXext
    X11_DEFS := -DSNAPPERDAB_X11
  endif
endif

CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Iinclude $(X11_DEFS)
CFLAGS ?= -O2 -Wall -Wextra -Iinclude
LDFLAGS ?= -lz $(PKG_PNG) $(X11_LIBS)

BUILD := build
BIN := $(BUILD)/snapperdab

ASM_SRC := src/asm/frame_crc32.S
ASM_OBJ := $(BUILD)/frame_crc32.o

CXX_SRCS := \
	src/core/vault.cpp \
	src/core/ingest.cpp \
	src/core/phash.cpp \
	src/core/index.cpp \
	src/core/png_read.cpp \
	src/core/identity.cpp \
	src/core/sheet.cpp \
	src/capture/bgra_file.cpp \
	src/capture/x11_grab.cpp \
	src/capture/wayland_grab.cpp \
	src/capture/grabber.cpp \
	src/input/force_keep.cpp \
	src/util/time_util.cpp \
	src/cli/main.cpp

OBJS := $(ASM_OBJ) $(BUILD)/png_write.o $(patsubst src/%.cpp,$(BUILD)/%.o,$(CXX_SRCS))

.PHONY: all clean test mua1-smoke linux-smoke

all: $(BIN)

$(BUILD):
	mkdir -p $(BUILD) $(BUILD)/core $(BUILD)/capture $(BUILD)/input $(BUILD)/util $(BUILD)/cli

$(ASM_OBJ): $(ASM_SRC) | $(BUILD)
	$(AS) --64 -o $@ $<

$(BUILD)/png_write.o: src/core/png_write.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BIN): $(OBJS)
	$(CXX) -o $@ $(OBJS) $(LDFLAGS)

clean:
	rm -rf $(BUILD)

test: $(BIN)
	bash tests/run_unit.sh
	bash tests/test_identity.sh
	bash tests/test_near_dup.sh
	bash tests/test_sheet.sh

mua1-smoke: $(BIN)
	bash scripts/mua1_smoke.sh

linux-smoke: $(BIN)
	bash scripts/linux_smoke.sh
