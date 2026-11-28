# Convenience wrapper around CMake.
BUILD_DIR ?= build
CMAKE ?= cmake

.PHONY: all configure build test run-examples check clean

all: build

configure:
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release

build: configure
	$(CMAKE) --build $(BUILD_DIR) -j

test: build
	cd $(BUILD_DIR) && ctest --output-on-failure

run-examples: build
	./$(BUILD_DIR)/ucc examples/vec_add.ucu --backend cuda -o $(BUILD_DIR)/vec_add.cu
	./$(BUILD_DIR)/ucc examples/vec_add.ucu --backend hip  -o $(BUILD_DIR)/vec_add.hip.cpp
	./$(BUILD_DIR)/ucc examples/vec_add.ucu --backend cpu  -o $(BUILD_DIR)/vec_add.cpp

check: build
	./scripts/check_generated.sh

clean:
	rm -rf $(BUILD_DIR)