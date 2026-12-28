#!/bin/sh
# Multi-backend parity test suite for tools/wang_ir.wg (Linear IR -> ARM64 Mach-O & WASM)
set -eu

WANG_IR="${1:-/tmp/wang_ir_test}"
TMPD=$(mktemp -d /tmp/wang_ir_suite_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

if [ ! -x "$WANG_IR" ]; then
    WANGC="${WANGC:-./wangc}"
    if [ ! -x "$WANGC" ]; then WANGC="$HOME/.local/bin/wangc"; fi
    "$WANGC" build --strip tools/wang_ir.wg -o "$WANG_IR"
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$WANG_IR" >/dev/null 2>&1 || true
fi

run_wasm() {
    node -e '
const fs = require("fs");
const bytes = fs.readFileSync(process.argv[1]);
let mem;
WebAssembly.instantiate(bytes, { env: {
  print_i64: v => console.log(v.toString()),
  print_str: (p, l) => console.log(new TextDecoder().decode(new Uint8Array(mem.buffer, p, l))),
  exit: c => process.exit(Number(c)),
}}).then(({ instance }) => {
  mem = instance.exports.memory;
  const rc = instance.exports.main();
  if (rc !== 0n) process.exit(Number(rc));
});
' "$1"
}

PASS=0
fail() { echo "FAIL: $1" >&2; exit 1; }
ok() { PASS=$((PASS + 1)); }

check_parity() {
    NAME="$1"
    SRC="$2"
    EXPECTED="$3"
    "$WANG_IR" "$SRC" --target=macos-arm64 -o "$TMPD/$NAME.arm64" >/dev/null
    "$WANG_IR" "$SRC" --target=wasm -o "$TMPD/$NAME.wasm" >/dev/null
    OUT_A=$("$TMPD/$NAME.arm64" | tr '\n' ',')
    OUT_W=$(run_wasm "$TMPD/$NAME.wasm" | tr '\n' ',')
    test "$OUT_A" = "$EXPECTED" || fail "$NAME ARM64 got: [$OUT_A] want: [$EXPECTED]"
    test "$OUT_W" = "$EXPECTED" || fail "$NAME WASM got: [$OUT_W] want: [$EXPECTED]"
    ok
}

# 1. examples/hello.wg
check_parity hello examples/hello.wg "Hello from Wang (.wg)!,Hello from Wang (.wg)!,Hello from Wang (.wg)!,Answer verified.,"

# 2. examples/fib.wg
check_parity fib examples/fib.wg "102334155,"

# 3. Control flow: if/else if/else, while, for .., for ..=, break, continue, nested loops
cat << 'EOF' > "$TMPD/ctrl.wg"
fn classify(x: i64) -> i64 {
    if x < 0 {
        return -1
    } else if x == 0 {
        return 0
    } else {
        return 1
    }
}

fn main() -> i64 {
    print_num(classify(-5))
    print_num(classify(0))
    print_num(classify(9))

    var s: i64 = 0
    for i in 0..10 {
        if i == 3 { continue }
        if i == 8 { break }
        s += i
    }
    print_num(s)

    var p: i64 = 1
    for j in 1..=5 {
        p *= j
    }
    print_num(p)

    var w: i64 = 0
    var acc: i64 = 100
    while w < 10 {
        w += 1
        if w % 2 == 0 { continue }
        if w > 5 { break }
        acc -= w
    }
    print_num(acc)

    var grid: i64 = 0
    for r in 0..4 {
        for c in 0..4 {
            if c == 2 { break }
            grid += 1
        }
    }
    print_num(grid)
    return 0
}
EOF
check_parity ctrl "$TMPD/ctrl.wg" "-1,0,1,25,120,91,8,"

# 4. Arithmetic, precedence, unary, short-circuit, hex, underscores, compound ops, comparisons, INT64 extremes
cat << 'EOF' > "$TMPD/expr.wg"
fn main() -> i64 {
    print_num(2 + 3 * 4)
    print_num((2 + 3) * 4)
    print_num(10 - 3 - 2)
    print_num(20 / 4 / 2)
    print_num(17 % 5)
    print_num(-17 % 5)
    print_num(-(-7))
    print_num(!0)
    print_num(!42)

    var d: i64 = 0
    if d != 0 && 10 / d > 1 {
        print_num(999)
    } else {
        print_num(111)
    }
    if true || 10 / d > 1 {
        print_num(222)
    }

    var n: i64 = 0x100
    n += 1_000
    n /= 10
    n %= 100
    print_num(n)

    print_num(-5 < -2)
    print_num(-2 <= -2)
    print_num(-2 > -5)
    print_num(-2 >= -1)
    print_num(5 == 5)
    print_num(5 != 5)
    print_num(9223372036854775807)
    print_num(-9223372036854775807 - 1)
    return 0
}
EOF
check_parity expr "$TMPD/expr.wg" "14,20,5,2,2,-2,7,1,0,111,222,25,1,1,1,0,1,0,9223372036854775807,-9223372036854775808,"

# 5. 8-arg call, forward calls, mutual recursion, strings across variables/params/returns
cat << 'EOF' > "$TMPD/fns.wg"
fn main() -> i64 {
    print_num(sum8(1, 2, 3, 4, 5, 6, 7, 8))
    print_num(is_even(10))
    print_num(is_odd(10))
    print_num(is_odd(9))
    let msg = pick_msg(1)
    print(msg)
    say(pick_msg(0))
    return 0
}

fn sum8(a: i64, b: i64, c: i64, d: i64, e: i64, f: i64, g: i64, h: i64) -> i64 {
    return a + b + c + d + e + f + g + h
}

fn is_even(n: i64) -> i64 {
    if n == 0 { return 1 }
    return is_odd(n - 1)
}

fn is_odd(n: i64) -> i64 {
    if n == 0 { return 0 }
    return is_even(n - 1)
}

fn pick_msg(flag: i64) -> str {
    if flag != 0 {
        return "branch-yes"
    }
    return "branch-no"
}

fn say(s: str) {
    print(s)
}
EOF
check_parity fns "$TMPD/fns.wg" "36,1,0,1,branch-yes,branch-no,"

# 6. Optimizer check: constant folding in --dump-ir vs --no-opt
cat << 'EOF' > "$TMPD/fold.wg"
fn main() -> i64 {
    let x = (2 + 3) * 10 - 8
    print_num(x)
    return 0
}
EOF
IR_OPT=$("$WANG_IR" "$TMPD/fold.wg" --dump-ir)
IR_RAW=$("$WANG_IR" "$TMPD/fold.wg" --dump-ir --no-opt)
echo "$IR_OPT" | grep -q "const.i64 42" || fail "optimizer did not fold 42: $IR_OPT"
echo "$IR_RAW" | grep -q "mul " || fail "--no-opt did not preserve mul: $IR_RAW"
check_parity fold "$TMPD/fold.wg" "42,"

# 7. Exit code parity
cat << 'EOF' > "$TMPD/exit7.wg"
fn main() -> i64 {
    os_exit(7)
    return 0
}
EOF
"$WANG_IR" "$TMPD/exit7.wg" --target=macos-arm64 -o "$TMPD/exit7.arm64" >/dev/null
"$WANG_IR" "$TMPD/exit7.wg" --target=wasm -o "$TMPD/exit7.wasm" >/dev/null
set +e
"$TMPD/exit7.arm64"; RCA=$?
run_wasm "$TMPD/exit7.wasm"; RCW=$?
set -e
test "$RCA" = "7" || fail "exit7 ARM64 got $RCA"
test "$RCW" = "7" || fail "exit7 WASM got $RCW"
ok

# 8. Linux x86_64 ELF64 target header check (same Linear IR -> 3rd real binary format)
"$WANG_IR" examples/fib.wg --target=linux-x86_64 -o "$TMPD/fib.elf" >/dev/null
"$WANG_IR" examples/hello.wg --target=linux-x86_64 -o "$TMPD/hello.elf" >/dev/null
file "$TMPD/fib.elf" | grep -q "ELF 64-bit LSB executable, x86-64" || fail "fib.elf not valid x86_64 ELF64"
file "$TMPD/hello.elf" | grep -q "ELF 64-bit LSB executable, x86-64" || fail "hello.elf not valid x86_64 ELF64"
ok

# 9. In-memory ARM64 MAP_JIT (--jit and --eval)
test "$("$WANG_IR" --eval "6 * 7 + 100")" = "142" || fail "--eval 6*7+100"
test "$("$WANG_IR" examples/fib.wg --jit)" = "102334155" || fail "--jit fib(40)"
"$WANG_IR" examples/hello.wg --jit | grep -q "Answer verified." || fail "--jit hello"
ok

# 10. Backend #4: --target=c (C99) parity check
"$WANG_IR" examples/fib.wg --target=c -o "$TMPD/fib.c" >/dev/null
cc -O3 "$TMPD/fib.c" -o "$TMPD/fib_c"
test "$("$TMPD/fib_c")" = "102334155" || fail "--target=c fib(40)"
ok

# 11. TCO arg-swap (gcd) + magic divmod & strength-reduction edge cases (incl. negatives & INT64_MIN)
cat << 'EOF' > "$TMPD/tco_magic.wg"
fn gcd(a: i64, b: i64) -> i64 {
    if b == 0 { return a }
    return gcd(b, a % b)
}
fn main() -> i64 {
    print_num(gcd(1071, 462))
    print_num(gcd(123456, 7890))
    print_num(-100 / 7)
    print_num(-100 % 7)
    print_num(-999 / 97)
    print_num(-999 % 97)
    print_num((-9223372036854775807 - 1) / 13)
    print_num((-9223372036854775807 - 1) % 13)
    print_num((-9223372036854775807 - 1) / 2)
    print_num((-9223372036854775807 - 1) % 2)
    print_num(-17 / 3)
    print_num(-17 % 3)
    print_num(100 * 3)
    print_num(-100 * 16)
    return 0
}
EOF
WANT_TM="21,6,-14,-2,-10,-29,-709490156681136600,-8,-4611686018427387904,0,-5,-2,300,-1600,"
check_parity tco_magic "$TMPD/tco_magic.wg" "$WANT_TM"
OUT_TM_JIT=$("$WANG_IR" "$TMPD/tco_magic.wg" --jit | tr '\n' ',')
test "$OUT_TM_JIT" = "$WANT_TM" || fail "tco_magic JIT got: [$OUT_TM_JIT]"
"$WANG_IR" "$TMPD/tco_magic.wg" --target=c -o "$TMPD/tm.c" >/dev/null
cc -O3 "$TMPD/tm.c" -o "$TMPD/tm_c"
OUT_TM_C=$("$TMPD/tm_c" | tr '\n' ',')
test "$OUT_TM_C" = "$WANT_TM" || fail "tco_magic C99 got: [$OUT_TM_C]"
"$WANG_IR" "$TMPD/tco_magic.wg" --dump-ir | grep -q "jmp L" || fail "TCO did not rewrite gcd to jmp"
ok

echo "PASS: $PASS/$PASS Wang Linear IR parity tests passed (ARM64 Mach-O + MAP_JIT + WASM + x86_64 ELF64 + C99 + TCO/magic-divmod)."
