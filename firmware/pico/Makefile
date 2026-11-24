CC = gcc
BUILD = build
CFLAGS = -std=c17 -Wall -Wextra -Werror -Wconversion -Wshadow -Wpedantic -fsanitize=address,undefined -fno-sanitize-recover=all -g
CORE_SRC = $(wildcard core/*.c)

$(BUILD)/selftest_%: tests/selftest/%.c tests/harness.h
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD)/test_%: tests/unit/test_%.c $(CORE_SRC) tests/harness.h
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< $(CORE_SRC) -o $@

$(BUILD)/replay: tools/replay.c $(CORE_SRC)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tools/replay.c $(CORE_SRC) -o $@


all: $(BUILD)/selftest_pass $(BUILD)/selftest_fail $(BUILD)/selftest_empty $(BUILD)/test_detect_skeleton $(BUILD)/replay

test: all
	tools/run_all_tests.sh

clean:
	rm -rf $(BUILD)

.PHONY: all test clean