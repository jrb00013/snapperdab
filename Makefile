CXX ?= g++
CC ?= gcc
AS ?= as
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Iinclude
CFLAGS ?= -O2 -Wall -Wextra -Iinclude
LDFLAGS ?= -lz -lstdc++fs

BUILD := build
BIN := $(BUILD)/stillvault

ASM_SRC := src/asm/frame_crc32.S
ASM_OBJ := $(BUILD)/frame_crc32.o
CORE_C := src/core/png_write.c
CORE_CXX := src/core/vault.cpp src/core/ingest.cpp src/capture/bgra_file.cpp src/util/time_util.cpp
CLI := src/cli/main.cpp

# Prefer asm CRC; do not compile crc32_c.c when asm is present.
OBJS := $(ASM_OBJ) \
	$(BUILD)/png_write.o \
	$(BUILD)/vault.o \
	$(BUILD)/ingest.o \
	$(BUILD)/bgra_file.o \
	$(BUILD)/time_util.o \
	$(BUILD)/main.o

.PHONY: all clean test mua1-smoke

all: $(BIN)

$(BUILD):
	mkdir -p $(BUILD)

$(ASM_OBJ): $(ASM_SRC) | $(BUILD)
	$(AS) --64 -o $@ $<

$(BUILD)/png_write.o: src/core/png_write.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/vault.o: src/core/vault.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD)/ingest.o: src/core/ingest.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD)/bgra_file.o: src/capture/bgra_file.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD)/time_util.o: src/util/time_util.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD)/main.o: src/cli/main.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BIN): $(OBJS)
	$(CXX) -o $@ $(OBJS) $(LDFLAGS)

clean:
	rm -rf $(BUILD)

test: $(BIN)
	bash tests/run_unit.sh

mua1-smoke: $(BIN)
	bash scripts/mua1_smoke.sh
