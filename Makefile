CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.local/bin

.PHONY: all test install clean

all: wangc

wangc: src/wangc.c
	$(CC) $(CFLAGS) src/wangc.c -o wangc

test: all
	sh tests/smoke.sh

install: all
	mkdir -p $(PREFIX)
	cp wangc $(PREFIX)/wangc
	@echo "Installed wangc to $(PREFIX)"

clean:
	rm -f wangc a.out
