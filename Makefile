# Makefile

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -D_POSIX_C_SOURCE=200809L

SRC = main.c commands.c helper.c

# Build the database program
kvstore: $(SRC) helper.h commands.h
	$(CC) $(CFLAGS) -o kvstore $(SRC)

#not implementing test presets, sorry

clean:
	rm -rf kvstore test_helper data.db tests/tmp

.PHONY: test clean
