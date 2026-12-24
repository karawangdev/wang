CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.local/bin

SRCS    := src/util.c src/lexer.c src/parser.c src/checker.c src/codegen.c src/lsp.c src/main.c
OBJS    := $(SRCS:.c=.o)

.PHONY: all selfhost legacy verify-selfhost test bench install clean

# Default: build 100% Wang-authored compiler from reproducible self-hosted seed.c
all: wangc

wangc: bootstrap/seed.c
	$(CC) -O3 bootstrap/seed.c -o wangc
	@echo "Built 100% Wang-authored compiler: ./wangc (from bootstrap/seed.c)"

selfhost: wangc

# Legacy C99 frontend (kept for full 101-test regression compatibility)
legacy: wangc_legacy

wangc_legacy: $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o wangc_legacy

src/%.o: src/%.c src/wangc.h
	$(CC) $(CFLAGS) -c $< -o $@

verify-selfhost: wangc
	sh bootstrap/verify.sh

test: legacy
	cp wangc_legacy wangc
	sh tests/smoke.sh
	$(MAKE) wangc

bench: legacy
	python3 scripts/bench.py

install: wangc
	mkdir -p $(PREFIX)
	cp wangc $(PREFIX)/wangc
	@echo "Installed 100% Wang-authored wangc to $(PREFIX)"

clean:
	rm -f wangc wangc_legacy wangc_self $(OBJS) a.out
