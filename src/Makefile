CC = gcc
CFLAGS = -O3
WARN = -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wdouble-promotion -Wformat=2
.PHONY: all check
all: a008781
a008781: a008781.c Makefile
	$(CC) -std=c17 $(WARN) $(CFLAGS) $< $(LDFLAGS) -o $@
check: a008781
	./a008781 check
	@out=$$(./a008781 probe 16) && set -- $$out && test "$$1 $$2 $$4 $$5 $$6 $$7" = "PROBE A008781 16 4305 13965 9604"
