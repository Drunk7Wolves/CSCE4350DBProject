# Makefile - type "make" to build, "make test" to run all tests.

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -D_POSIX_C_SOURCE=200809L

SRC = main.c commands.c helper.c

# Build the database program.
kvstore: $(SRC) helper.h commands.h
	$(CC) $(CFLAGS) -o kvstore $(SRC)

# Build the unit tests (everything except main.c, plus the test file).
test_helper: tests/test_helper.c commands.c helper.c helper.h commands.h
	$(CC) $(CFLAGS) -o test_helper tests/test_helper.c commands.c helper.c

# Run unit tests in a scratch folder, then the black-box tests.
test: kvstore test_helper
	mkdir -p tests/tmp && cd tests/tmp && ../../test_helper
	rm -rf tests/tmp
	bash tests/blackbox_test.sh ./kvstore

clean:
	rm -rf kvstore test_helper data.db tests/tmp

.PHONY: test clean
