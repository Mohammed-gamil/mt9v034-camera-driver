CC := gcc
CFLAGS := -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude
TEST_CFLAGS := $(CFLAGS) -Itests

BUILD_DIR := build
LIB_OBJ := $(BUILD_DIR)/mt9v034.o
TEST_BIN := $(BUILD_DIR)/test_mt9v034.exe

.PHONY: all test clean

all: $(LIB_OBJ)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(LIB_OBJ): src/mt9v034.c include/mt9v034.h include/mt9v034_regs.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c src/mt9v034.c -o $(LIB_OBJ)

$(TEST_BIN): $(LIB_OBJ) tests/mock_mt9v034_hal.c tests/test_mt9v034.c | $(BUILD_DIR)
	$(CC) $(TEST_CFLAGS) $(LIB_OBJ) tests/mock_mt9v034_hal.c tests/test_mt9v034.c -o $(TEST_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -rf $(BUILD_DIR)
