CC := gcc
CXX := g++
AR := ar
CFLAGS := -g -O1 -fno-omit-frame-pointer -fsanitize=address -Wall -Wextra -Wno-unused-parameter
CXXFLAGS := -g -O1 -fno-omit-frame-pointer -fsanitize=address -Wall -Wextra -Wno-unused-parameter
LDFLAGS := -fsanitize=address

SRC_DIR := src
BUILD_DIR := build
LIB_DIR := lib

SRCS := $(wildcard $(SRC_DIR)/fp_*.cpp)
OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(BUILD_DIR)/%.o,$(SRCS))
LIB := $(LIB_DIR)/libfp.a

FUZZ_DIR := fuzz
PARSER_FUZZER := $(BUILD_DIR)/parser_fuzzer
DECODER_FUZZER := $(BUILD_DIR)/decoder_fuzzer
PARSER_SRC := $(FUZZ_DIR)/parser_fuzzer.cc
DECODER_SRC := $(FUZZ_DIR)/decoder_fuzzer.cc

.PHONY: all clean lib fuzzers

all: lib fuzzers

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(LIB_DIR):
	mkdir -p $(LIB_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -I$(SRC_DIR) -c $< -o $@

$(LIB): $(OBJS) | $(LIB_DIR)
	$(AR) rcs $@ $(OBJS)

lib: $(LIB)

$(PARSER_FUZZER): $(PARSER_SRC) $(LIB)
	$(CXX) $(CXXFLAGS) -I$(SRC_DIR) $(PARSER_SRC) -L$(LIB_DIR) -lfp $(LDFLAGS) -o $@

$(DECODER_FUZZER): $(DECODER_SRC) $(LIB)
	$(CXX) $(CXXFLAGS) -I$(SRC_DIR) $(DECODER_SRC) -L$(LIB_DIR) -lfp $(LDFLAGS) -o $@

fuzzers: $(PARSER_FUZZER) $(DECODER_FUZZER)

clean:
	rm -rf $(BUILD_DIR) $(LIB_DIR)

test: all
	$(PARSER_FUZZER) $(FUZZ_DIR)/corpus/parser_fuzzer/
	$(DECODER_FUZZER) $(FUZZ_DIR)/corpus/decoder_fuzzer/
