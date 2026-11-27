CC = gcc
BUILD = build
CFLAGS = -std=c17 -Wall -Wextra -Werror -Wconversion -Wshadow -Wpedantic -fsanitize=address,undefined -fno-sanitize-recover=all -g
CORE_SRC = $(wildcard core/*.c)
UNIT_BIN = $(patsubst tests/unit/%.c,$(BUILD)/%,$(wildcard tests/unit/test_*.c))
SCENARIO_BIN = $(patsubst tests/scenarios/%.c,$(BUILD)/%,$(wildcard tests/scenarios/scenario_*.c))
HEADERS = $(wildcard core/*.h tests/*.h)

$(BUILD)/selftest_%: tests/selftest/%.c tests/harness.h
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD)/test_%: tests/unit/test_%.c $(CORE_SRC) tests/harness.h $(HEADERS)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< $(CORE_SRC) -lm -o $@

$(BUILD)/replay: tools/replay.c $(CORE_SRC) $(HEADERS)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tools/replay.c $(CORE_SRC) -o $@

$(BUILD)/scenario_%: tests/scenarios/scenario_%.c $(CORE_SRC) tests/harness.h $(HEADERS)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $< $(CORE_SRC) -lm -o $@


all: $(BUILD)/selftest_pass $(BUILD)/selftest_fail $(BUILD)/selftest_empty $(UNIT_BIN) $(SCENARIO_BIN) $(BUILD)/replay

test: all
	tools/run_all_tests.sh

coverage:
	tools/coverage.sh

fuzz:
	tools/fuzz/run.sh

mutate:
	tools/mutate.py

clean:
	rm -rf $(BUILD)

.PHONY: all test coverage fuzz mutate clean