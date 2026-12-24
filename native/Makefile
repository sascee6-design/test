# Чистое C-ядро: собирается gcc, без Python.h и без SDL.
CC      ?= cc
CFLAGS  ?= -O3 -std=c11 -Wall -Wextra -fPIC -funroll-loops -ftree-vectorize -fvisibility=hidden -fstrict-aliasing
LDFLAGS ?= -shared
BUILD   := ../build/native
LIB     := $(BUILD)/libblackrender.so

all: $(LIB)

$(LIB): render.c render.h | $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ render.c

$(BUILD):
	mkdir -p $(BUILD)

# Самопроверка ядра без Python: печатает хеш кадра и пишет сырой дамп для parity-теста.
selftest: render.c render.h selftest.c | $(BUILD)
	$(CC) $(CFLAGS) -o $(BUILD)/selftest selftest.c render.c
	$(BUILD)/selftest

clean:
	rm -rf $(BUILD)

.PHONY: all clean selftest
