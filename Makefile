# Plain-make build for systems without CMake (Linux, macOS, MSYS2/Git Bash).
#   make            build the editor
#   make test       build and run the unit tests
#   make bench      build and run the benchmarks
#   make demo       run the scripted demonstration
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++14 -O2 -Wall -Wextra -Wpedantic -Wshadow
CPPFLAGS += -Iinclude
BUILD    := build

CORE_SRC  := src/Editor.cpp src/History.cpp src/Kmp.cpp src/LineList.cpp \
             src/SyntaxHighlighter.cpp src/Trie.cpp
CORE_HDR  := $(wildcard include/medit/*.hpp)
TEST_SRC  := $(wildcard tests/*.cpp)

.PHONY: all test bench demo clean

all: $(BUILD)/medit

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/medit: src/main.cpp $(CORE_SRC) $(CORE_HDR) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp $(CORE_SRC) -o $@

$(BUILD)/medit_tests: $(TEST_SRC) tests/test_framework.hpp $(CORE_SRC) $(CORE_HDR) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(TEST_SRC) $(CORE_SRC) -o $@

$(BUILD)/medit_bench: bench/benchmark.cpp $(CORE_SRC) $(CORE_HDR) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) bench/benchmark.cpp $(CORE_SRC) -o $@

test: $(BUILD)/medit_tests
	cd $(BUILD) && ./medit_tests

bench: $(BUILD)/medit_bench
	./$(BUILD)/medit_bench

demo: $(BUILD)/medit
	./$(BUILD)/medit --demo

clean:
	rm -rf $(BUILD)
