CC      ?= cc
PREFIX  ?= $(HOME)/.local/bin

.PHONY: all selfhost bootstrap verify-selfhost install clean

# Build 100% Wang-authored compiler from reproducible self-hosted bootstrap/seed.c
all: wangc

wangc: bootstrap/seed.c
	$(CC) -O3 bootstrap/seed.c -o wangc
	@echo "Built 100% Wang-authored compiler: ./wangc (from bootstrap/seed.c)"

selfhost: wangc

# Re-bootstrap bootstrap/seed.c purely from bootstrap/wangc_mini.wg (zero legacy C!)
bootstrap: wangc
	./wangc emit-c bootstrap/wangc_mini.wg -o bootstrap/seed_new.c
	$(CC) -O3 bootstrap/seed_new.c -o wangc.new
	./wangc.new emit-c bootstrap/wangc_mini.wg -o bootstrap/seed_check.c
	diff -u bootstrap/seed_new.c bootstrap/seed_check.c
	mv bootstrap/seed_new.c bootstrap/seed.c
	mv wangc.new wangc
	rm -f bootstrap/seed_check.c
	@echo "Re-bootstrapped bootstrap/seed.c and verified fixed point (s1 == s2)."

verify-selfhost: wangc
	sh bootstrap/verify.sh

install: wangc
	mkdir -p $(PREFIX)
	cp wangc $(PREFIX)/wangc
	@echo "Installed 100% Wang-authored wangc to $(PREFIX)"

clean:
	rm -f wangc wangc.new bootstrap/seed_new.c bootstrap/seed_check.c a.out
