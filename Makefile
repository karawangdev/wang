CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.local/bin

SRCS    := src/util.c src/lexer.c src/parser.c src/checker.c src/codegen.c src/lsp.c src/main.c
OBJS    := $(SRCS:.c=.o)

.PHONY: all test bench install clean

all: wangc

wangc: $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o wangc

src/%.o: src/%.c src/wangc.h
	$(CC) $(CFLAGS) -c $< -o $@

test: all
	sh tests/smoke.sh

bench: all
	python3 scripts/bench.py

install: all
	mkdir -p $(PREFIX)
	cp wangc $(PREFIX)/wangc
	@echo "Installed wangc to $(PREFIX)"

clean:
	rm -f wangc $(OBJS) a.out
