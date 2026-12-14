CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11
CFLAGS  += -Iinclude

TARGET = echo_server
BENCH  = bench

.PHONY: all clean

all: $(TARGET) $(BENCH)

$(TARGET): src/server.c include/server.h
	$(CC) $(CFLAGS) $< -o $@

$(BENCH): tools/bench.c
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f $(TARGET) $(BENCH)
