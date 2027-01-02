CC      ?= cc
PREFIX  ?= $(HOME)/.local/bin

.PHONY: all selfhost bootstrap verify-selfhost verify-native-selfhost test-stdlib test-std-all test-deep test-lsp test-tools test-apps test-ast test-arm64 test-ir install install-cli install-ir install-arm64 install-pkg install-lsp install-fmt install-test clean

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

# True native zero-C/zero-LLVM self-hosting fixed point (wang_ir -> s1 -> s2, 0 differing bytes before LC_CODE_SIGNATURE)
verify-native-selfhost: wangc
	./wangc build --strip tools/wang_ir.wg -o /tmp/wang_ir_s0
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - /tmp/wang_ir_s0 >/dev/null 2>&1 || true
	/tmp/wang_ir_s0 tools/wang_ir.wg -o /tmp/wang_ir_ns1
	/tmp/wang_ir_ns1 tools/wang_ir.wg -o /tmp/wang_ir_ns2
	/tmp/wang_ir_ns2 examples/fib.wg -o /tmp/wang_ir_ns_fib
	test "$$(/tmp/wang_ir_ns_fib)" = "102334155"
	python3 -c 'import struct; b1=open("/tmp/wang_ir_ns1","rb").read(); b2=open("/tmp/wang_ir_ns2","rb").read(); assert len(b1)==len(b2); n=struct.unpack_from("<I",b1,16)[0]; o=32; s=len(b1); exec("for _ in range(n):\n c,cs=struct.unpack_from(\"<II\",b1,o)\n if c==0x1D: s=struct.unpack_from(\"<I\",b1,o+8)[0]; break\n o+=cs"); d=[i for i in range(s) if b1[i]!=b2[i]]; assert not d, f"diff at {d[:8]}"; print(f"TRUE NATIVE SELF-HOSTING FIXED POINT PASS ({s} bytes before LC_CODE_SIGNATURE, 0 diffs!)")'
	rm -f /tmp/wang_ir_s0 /tmp/wang_ir_ns1 /tmp/wang_ir_ns2 /tmp/wang_ir_ns_fib

test-stdlib: wangc
	./wangc build tests/stdlib.wg -o /tmp/wg_stdlib --strip
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - /tmp/wg_stdlib >/dev/null 2>&1 || true
	/tmp/wg_stdlib; rc=$$?; rm -f /tmp/wg_stdlib; exit $$rc

test-deep: wangc
	sh tests/deep_test.sh ./wangc

test-std-all: wangc
	sh tests/std_all.sh ./wangc

test-lsp: wangc
	sh tests/lsp_test.sh

test-tools: wangc
	sh tests/tools_test.sh ./wangc

test-apps: wangc
	sh tests/apps_test.sh ./wangc

test-ast: wangc
	./wangc build --strip tools/wang_ir.wg -o /tmp/wang_ir_ast_test
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - /tmp/wang_ir_ast_test >/dev/null 2>&1 || true
	sh tests/ast_test.sh /tmp/wang_ir_ast_test; rc=$$?; rm -f /tmp/wang_ir_ast_test; exit $$rc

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
	mkdir -p $(PREFIX)/../share/wang/std
	cp std/*.wg $(PREFIX)/../share/wang/std/
	@echo "Installed 100% Wang-authored wangc to $(PREFIX) and std/ to $(PREFIX)/../share/wang/std"

install-ir: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang_ir.wg -o $(PREFIX)/wang_ir
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_ir >/dev/null 2>&1 || true
	cp $(PREFIX)/wang_ir $(PREFIX)/wang_arm64
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_arm64 >/dev/null 2>&1 || true
	@echo "Installed Wang Linear IR multi-target zero-cc compiler to $(PREFIX)/wang_ir and $(PREFIX)/wang_arm64"

install-arm64: install-ir

install-pkg: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang_pkg.wg -o $(PREFIX)/wang_pkg
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_pkg >/dev/null 2>&1 || true
	@echo "Installed Wang package manager to $(PREFIX)/wang_pkg"

install-lsp: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang_lsp.wg -o $(PREFIX)/wang_lsp
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_lsp >/dev/null 2>&1 || true
	@echo "Installed Wang LSP server to $(PREFIX)/wang_lsp"

install-fmt: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang_fmt.wg -o $(PREFIX)/wang_fmt
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_fmt >/dev/null 2>&1 || true
	@echo "Installed Wang formatter to $(PREFIX)/wang_fmt"

install-test: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang_test.wg -o $(PREFIX)/wang_test
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang_test >/dev/null 2>&1 || true
	@echo "Installed Wang test runner to $(PREFIX)/wang_test"

install-cli: wangc
	mkdir -p $(PREFIX)
	./wangc build --strip tools/wang.wg -o $(PREFIX)/wang
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/wang >/dev/null 2>&1 || true
	@echo "Installed unified Wang CLI to $(PREFIX)/wang"

clean:
	rm -f wangc wangc.new bootstrap/seed_new.c bootstrap/seed_check.c a.out
