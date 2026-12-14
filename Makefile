CC ?= cc
AR ?= ar

BUILD_DIR := build
INCLUDE_DIR := include
SRC_DIR := src
TEST_DIR := tests

CPPFLAGS += -I$(INCLUDE_DIR)
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -g
LDFLAGS ?=

LIB_OBJECT := $(BUILD_DIR)/my_alloc.o
LIBRARY := $(BUILD_DIR)/libmyalloc.a
TEST_BINARY := $(BUILD_DIR)/test_allocator

.PHONY: all library test clean

all: library

library: $(LIBRARY)

$(BUILD_DIR):
	mkdir -p $@

$(LIB_OBJECT): $(SRC_DIR)/my_alloc.c $(INCLUDE_DIR)/my_alloc.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(LIBRARY): $(LIB_OBJECT)
	$(AR) rcs $@ $^

$(TEST_BINARY): $(TEST_DIR)/test_allocator.c $(LIBRARY) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIBRARY) $(LDFLAGS) -o $@

test: $(TEST_BINARY)
	./$(TEST_BINARY)

clean:
	rm -f $(BUILD_DIR)/*.o $(BUILD_DIR)/*.a $(BUILD_DIR)/test_allocator
