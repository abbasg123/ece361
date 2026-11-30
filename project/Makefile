CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic
LDLIBS = -lm

SOURCES = main.c sensor.c fsm.c store.c aux.c report.c bits.c iom361_r4.c
OBJECTS = $(SOURCES:.c=.o)
MODULES = $(filter-out main.o,$(OBJECTS))

.PHONY: all test memcheck clean

all: door

door: $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

tests/test_project: tests/test_project.c $(MODULES)
	$(CC) $(CFLAGS) -MMD -MP -I. $(LDFLAGS) -o $@ tests/test_project.c $(MODULES) $(LDLIBS)

test: door tests/test_project
	./tests/test_project

memcheck:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer" LDFLAGS="$(LDFLAGS) -fsanitize=address,undefined" test

clean:
	rm -f door $(OBJECTS) $(OBJECTS:.o=.d) tests/test_project tests/test_project.d tests/actual.txt tests/invalid.txt

-include $(OBJECTS:.o=.d) tests/test_project.d