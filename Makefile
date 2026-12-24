CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.local/bin

SRCS    := src/util.c src/lexer.c src/parser.c src/checker.c src/codegen.c src/lsp.c src/main.c
OBJS    := $(SRCS:.c=.o)

.PHONY: all selfhost verify-selfhost test bench install clean

all: wangc

selfhost:
	$(CC) -O3 bootstrap/seed.c -o wangc_self
	@echo "Built 100% Wang-authored self-hosted compiler: ./wangc_self"

verify-selfhost: all
	sh bootstrap/verify.sh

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
	rm -f wangc wangc_self $(OBJS) a.out
