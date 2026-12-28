CC      ?= cc
PREFIX  ?= $(HOME)/.local/bin

.PHONY: all selfhost bootstrap verify-selfhost test-stdlib test-arm64 test-ir install install-ir install-arm64 clean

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

test-stdlib: wangc
	./wangc build tests/stdlib.wg -o /tmp/wg_stdlib --strip
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - /tmp/wg_stdlib >/dev/null 2>&1 || true
	/tmp/wg_stdlib; rc=$$?; rm -f /tmp/wg_stdlib; exit $$rc

test-arm64: wangc
	./wangc build --strip tools/wang_ir.wg -o /tmp/wang_ir_test
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - /tmp/wang_ir_test >/dev/null 2>&1 || true
	sh tests/arm64_test.sh /tmp/wang_ir_test; rc=$$?; rm -f /tmp/wang_ir_test; exit $$rc

test-ir: wangc
	./wangc build --strip tools/wang_ir.wg -o /tmp/wang_ir_test
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - /tmp/wang_ir_test >/dev/null 2>&1 || true
	sh tests/ir_test.sh /tmp/wang_ir_test; rc=$$?; rm -f /tmp/wang_ir_test; exit $$rc

install: wangc
	mkdir -p $(PREFIX)
	cp wangc $(PREFIX)/wangc
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wangc >/dev/null 2>&1 || true
	@echo "Installed 100% Wang-authored wangc to $(PREFIX)"

install-ir: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang_ir.wg -o $(PREFIX)/wang_ir
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_ir >/dev/null 2>&1 || true
	cp $(PREFIX)/wang_ir $(PREFIX)/wang_arm64
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_arm64 >/dev/null 2>&1 || true
	@echo "Installed Wang Linear IR multi-target zero-cc compiler to $(PREFIX)/wang_ir and $(PREFIX)/wang_arm64"

install-arm64: install-ir

clean:
	rm -f wangc wangc.new bootstrap/seed_new.c bootstrap/seed_check.c a.out
