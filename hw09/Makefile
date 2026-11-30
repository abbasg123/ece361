CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -g

.PHONY: all test memcheck clean

all: tests/test_ht

tests/test_ht: tests/test_ht.c ht.c ht.h
	$(CC) $(CFLAGS) -I. tests/test_ht.c ht.c -o $@

test: tests/test_ht
	./tests/test_ht

memcheck: tests/test_ht
	valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=1 ./tests/test_ht

clean:
	rm -f tests/test_ht
