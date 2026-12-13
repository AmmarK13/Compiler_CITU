# Compiler_CITU — 7-Stage Citu v2.0 Compiler Makefile
# Author: Ammar Khan (BSCS23059)

CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -Isrc

SRC_DIR  := src
BUILD    := build
OUT      := output
COMMON   := $(SRC_DIR)/citu_common.h

STAGES   := lexer parser semantic intermediate optimizer target_codegen linker
BINS     := $(addprefix $(BUILD)/,$(STAGES))

FILE     ?= test/test1.citu

.PHONY: all compile run cfg verbose clean clean-output help

all: $(BINS)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%: $(SRC_DIR)/%.cpp $(COMMON) | $(BUILD)
	$(CXX) $(CXXFLAGS) $< -o $@

# Run all 7 stages on FILE (default: test/test1.citu)
compile: all
	./$(BUILD)/lexer $(FILE)
	./$(BUILD)/parser
	./$(BUILD)/semantic
	./$(BUILD)/intermediate
	./$(BUILD)/optimizer
	./$(BUILD)/target_codegen
	./$(BUILD)/linker

# Compile FILE through all 7 stages and run the resulting native executable
run: compile
	./$(OUT)/program

# Compile through Stage 5 and print Basic Blocks & Control Flow Graph
cfg: all
	./$(BUILD)/lexer $(FILE)
	./$(BUILD)/parser
	./$(BUILD)/semantic
	./$(BUILD)/intermediate
	./$(BUILD)/optimizer --cfg

# Run lexer + verbose LL(1) parser (FIRST/FOLLOW, parsing table, trace)
verbose: all
	./$(BUILD)/lexer $(FILE)
	./$(BUILD)/parser --verbose

clean-output:
	rm -rf $(OUT)

clean:
	rm -rf $(BUILD) $(OUT)

help:
	@echo "Usage:"
	@echo "  make                          Build all 7 compiler stages into $(BUILD)/"
	@echo "  make compile FILE=test/x.citu Run all 7 stages on a .citu file"
	@echo "  make run FILE=test/x.citu     Compile and execute ./$(OUT)/program"
	@echo "  make cfg FILE=test/x.citu     Run through optimizer and print Basic Blocks + CFG"
	@echo "  make verbose FILE=test/x.citu Run lexer + LL(1) parser in --verbose mode"
	@echo "  make clean-output             Remove $(OUT)/ only"
	@echo "  make clean                    Remove $(BUILD)/ and $(OUT)/"
