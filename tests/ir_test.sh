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

# 12. SCEV closed-form loop collapse + --stats
cat << 'EOF' > "$TMPD/scev.wg"
fn main() -> i64 {
    var s: i64 = 0
    var i: i64 = 0
    while i < 100000000 {
        s = s + (i * 3 + 1)
        i = i + 1
    }
    print_num(s)
    var s2: i64 = 0
    for j in 5..10 {
        s2 = s2 + j
    }
    print_num(s2)
    var s3: i64 = 0
    for k in 1..=100 {
        s3 = s3 + k
    }
    print_num(s3)
    return 0
}
EOF
WANT_SC="14999999950000000,35,5050,"
check_parity scev "$TMPD/scev.wg" "$WANT_SC"
"$WANG_IR" "$TMPD/scev.wg" --dump-ir | grep -q "14999999950000000" || fail "SCEV did not collapse loop_sum(100M)"
"$WANG_IR" "$TMPD/scev.wg" --stats | grep -q "stats:" || fail "--stats failed"
ok

# 13. String runtime (x28 bump arena: str_len, +, ==, !=, str_eq, str_contains, str param/return)
cat << 'EOF' > "$TMPD/str_rt.wg"
fn greet(who: str) -> str {
    return "Hello, " + who + "!"
}
fn main() -> i64 {
    let a = "Karawang"
    let b = "Wang"
    let g = greet(a)
    print(g)
    print_num(str_len(g))
    print_num(g == "Hello, Karawang!")
    print_num(g != "Other")
    print_num(str_eq(b, "Wang"))
    print_num(str_eq(b, "Kara"))
    print_num(str_contains(g, "raw"))
    print_num(str_contains(g, "xyz"))
    print_num(str_contains(g, ""))
    let c = a + "-" + b
    print(c)
    print_num(str_len(c))
    return 0
}
EOF
WANT_SR="Hello, Karawang!,16,1,1,1,0,1,0,1,Karawang-Wang,13,"
"$WANG_IR" "$TMPD/str_rt.wg" --target=macos-arm64 -o "$TMPD/str_rt.arm64" >/dev/null
OUT_SR_A=$("$TMPD/str_rt.arm64" | tr '\n' ',')
OUT_SR_J=$("$WANG_IR" "$TMPD/str_rt.wg" --jit | tr '\n' ',')
"$WANG_IR" "$TMPD/str_rt.wg" --target=c -o "$TMPD/str_rt.c" >/dev/null
cc -O3 "$TMPD/str_rt.c" -o "$TMPD/str_rt_c"
OUT_SR_C=$("$TMPD/str_rt_c" | tr '\n' ',')
test "$OUT_SR_A" = "$WANT_SR" || fail "str_rt ARM64 got: [$OUT_SR_A]"
test "$OUT_SR_J" = "$WANT_SR" || fail "str_rt JIT got: [$OUT_SR_J]"
test "$OUT_SR_C" = "$WANT_SR" || fail "str_rt C99 got: [$OUT_SR_C]"
ok

# 14. Linux ARM64 ELF64 target + for-in array iteration
cat << 'EOF' > "$TMPD/for_in_arr.wg"
fn main() -> i64 {
    let nums: [i64] = [10, 20, 30]
    var s: i64 = 0
    for x in nums { s += x }
    print_num(s)
    let words: [str] = ["kara", "wang"]
    for w in words { print(w) }
    return 0
}
EOF
"$WANG_IR" "$TMPD/for_in_arr.wg" --target=macos-arm64 -o "$TMPD/fia" >/dev/null
test "$("$TMPD/fia" | tr '\n' ',')" = "60,kara,wang," || fail "for_in_arr"
"$WANG_IR" examples/hello.wg --target=linux-arm64 -o "$TMPD/hello.arm64.elf" >/dev/null
file "$TMPD/hello.arm64.elf" | grep -q "ELF 64-bit LSB executable, ARM aarch64" || fail "linux-arm64 ELF64 header"
ok

# 15. WASM linear-memory string + dynamic array runtime parity vs ARM64
cat << 'EOF' > "$TMPD/wasm_rt.wg"
fn greet(who: str) -> str {
    return "Hello, " + who + "!"
}
fn main() -> i64 {
    let g = greet("Karawang")
    print(g)
    print_num(str_len(g))
    print_num(g == "Hello, Karawang!")
    print_num(g != "Other")
    print_num(str_contains(g, "raw"))
    print_num(str_contains(g, "xyz"))
    var a: [i64] = []
    for i in 1..=30 { push(a, i) }
    var s: i64 = 0
    for x in a { s += x }
    print_num(len(a))
    print_num(s)
    a[0] = 100
    print_num(a[0])
    print_num(a[999])
    var w: [str] = ["kara", "wang"]
    push(w, "wasm")
    print(w[0] + "-" + w[1] + "-" + w[2])
    return 0
}
EOF
check_parity wasm_rt "$TMPD/wasm_rt.wg" "Hello, Karawang!,16,1,1,1,0,30,465,100,0,kara-wang-wasm,"

# 16. WASM i64_to_str + str_slice + str_trim + fused trim_slice_len + bin-accum edge cases
cat << 'EOF' > "$TMPD/wasm_str_ext.wg"
fn f2(n: i64) -> i64 {
    if n <= 2 { return n }
    return f2(n - 1) + f2(n - 3)
}
fn main() -> i64 {
    print(i64_to_str(0))
    print(i64_to_str(-42))
    print(i64_to_str(9223372036854775807))
    print(i64_to_str(-9223372036854775807 - 1))
    print("[" + str_slice("karawangdev", 4, 8) + "]")
    print("[" + str_slice("short", -5, 99) + "]")
    print("[" + str_trim("  \t hello wasm \r\n ") + "]")
    print("[" + str_trim("   ") + "]")
    let src = "    karawang_zero_cc_benchmark_string    "
    print_num(str_len(str_trim(str_slice(src, 2, 39))))
    print_num(f2(-5))
    print_num(f2(8))
    return 0
}
EOF
check_parity wasm_str_ext "$TMPD/wasm_str_ext.wg" "0,-42,9223372036854775807,-9223372036854775808,[wang],[short],[hello wasm],[],33,-5,15,"

# 17. WASM FNV-1a map (rehash, overwrite, str vals, keys), str_split, sort_i64, sort_str, wcount parity
cat << 'EOF' > "$TMPD/wasm_wcount.wg"
fn main() -> i64 {
    let p1 = str_split("a,b,,c,", ",")
    print_num(len(p1))
    print(p1[0] + "|" + p1[1] + "|" + p1[2] + "|" + p1[3] + "|" + p1[4])
    let p2 = str_split("foo::bar::::baz", "::")
    print_num(len(p2))
    print(p2[0] + "|" + p2[1] + "|" + p2[2] + "|" + p2[3])
    let p3 = str_split("abc", "")
    print_num(len(p3))
    print(p3[0])

    let m = map_new()
    print_num(len(map_keys(m)))
    for i in 0..80 {
        let k = "k" + i64_to_str(i)
        map_set_i64(m, k, i * 10)
    }
    map_set_i64(m, "k0", 777)
    print_num(map_len(m))
    print_num(map_get_i64(m, "k0"))
    print_num(map_get_i64(m, "k79"))
    print_num(map_has(m, "k25"))
    print_num(map_has(m, "nope"))
    print_num(map_get_or(m, "nope", -99))
    print_num(map_get_or(m, "k12", -99))
    map_inc(m, "k12")
    map_inc(m, "fresh")
    map_inc(m, "fresh")
    print_num(map_get_i64(m, "k12"))
    print_num(map_get_i64(m, "fresh"))
    print_num(map_len(m))

    let sm = map_new()
    map_set_str(sm, "lang", "wang")
    map_set_str(sm, "sis", "kara")
    map_set_str(sm, "sis", "karawang")
    print(map_get_str(sm, "lang") + "-" + map_get_str(sm, "sis") + "-[" + map_get_str(sm, "miss") + "]")

    let words = str_split("wang kara wang wasm ir wang kara arm64 ir wang", " ")
    let wc = map_new()
    for w in words { map_inc(wc, w) }
    let ks = map_keys(wc)
    sort_str(ks)
    print_num(len(ks))
    for k in ks { print(k + "=" + i64_to_str(map_get_i64(wc, k))) }

    var empty_n: [i64] = []
    sort_i64(empty_n)
    var single_n: [i64] = [9]
    sort_i64(single_n)
    var empty_s: [str] = []
    sort_str(empty_s)
    print_num(len(empty_n))
    print_num(single_n[0])
    print_num(len(empty_s))

    var nums: [i64] = [42, -7, 0, 9223372036854775807, -9223372036854775807 - 1, -7, 13, 1, -100]
    sort_i64(nums)
    for n in nums { print_num(n) }
    return 0
}
EOF
WANT_WC="5,a|b||c|,4,foo|bar||baz,1,abc,0,80,777,790,1,0,-99,120,121,2,81,wang-karawang-[],5,arm64=1,ir=2,kara=2,wang=4,wasm=1,0,9,0,-9223372036854775808,-100,-7,-7,0,1,13,42,9223372036854775807,"
check_parity wasm_wcount "$TMPD/wasm_wcount.wg" "$WANT_WC"

# 18. Windows ARM64 PE32+ (.exe) stub header & kernel32.dll IAT verification
cat << 'EOF' > "$TMPD/win_hello.wg"
fn main() -> i64 {
    print("hello from wang windows arm64")
    return 7
}
EOF
"$WANG_IR" "$TMPD/win_hello.wg" --target=windows-arm64 -o "$TMPD/win_hello.exe" >/dev/null
python3 - "$TMPD/win_hello.exe" << 'PY' || fail "windows-arm64 PE32+ structure"
import struct, sys
b = open(sys.argv[1], "rb").read()
assert len(b) >= 1536 and len(b) % 512 == 0, f"bad size {len(b)}"
assert b[:2] == b"MZ"
pe = struct.unpack_from("<I", b, 60)[0]
assert b[pe:pe+4] == b"PE\x00\x00"
machine, nsec = struct.unpack_from("<HH", b, pe+4)
assert machine == 0xAA64 and nsec == 2, f"machine={hex(machine)} nsec={nsec}"
opt = pe + 24
assert struct.unpack_from("<H", b, opt)[0] == 0x020B  # PE32+
assert struct.unpack_from("<I", b, opt+16)[0] == 0x1000  # entry RVA
assert struct.unpack_from("<H", b, opt+68)[0] == 3  # CUI console
assert b"kernel32.dll" in b and b"ExitProcess" in b and b"GetStdHandle" in b and b"WriteFile" in b
assert b"hello from wang windows arm64\n" in b
PY
ok

# 19. struct, enum (unit + payload), match, defer (LIFO), function inlining, and local CSE
cat << 'EOF' > "$TMPD/lang_ext.wg"
struct Point {
    x: i64,
    y: i64,
}
enum Color { Red, Green, Blue }
enum Res { Ok(i64), Err(str) }

fn make_point(x: i64, y: i64) -> Point {
    return Point { x, y }
}
fn add_sq(a: i64, b: i64) -> i64 {
    let s = a + b
    let t = a + b
    return s * t
}
fn safe_div(a: i64, b: i64) -> Res {
    if b == 0 { return Res::Err("div0") }
    return Res::Ok(a / b)
}
fn test_defer() -> i64 {
    defer print("defer_outer_1")
    defer { print("defer_outer_2") }
    if true {
        defer print("defer_inner")
        print("inside_if")
    }
    print("before_ret")
    return 77
}
fn main() -> i64 {
    var p = make_point(3, 4)
    print_num(p.x + p.y)
    p.x += 10
    p.y = 20
    print_num(p.x * p.y)
    let cname = match Color::Green {
        Color::Red => "red",
        .Green => "green",
        .Blue => "blue",
    }
    print(cname)
    print_num(match safe_div(84, 2) { Res::Ok(v) => v, Res::Err(m) => -1 })
    print(match safe_div(10, 0) { .Ok(v) => "ok", .Err(msg) => msg })
    print(match 2 { 0 => "zero", 1 => "one", _ => "many" })
    print_num(match "wang" { "kara" => 1, "wang" => 2, _ => 0 })
    print_num(test_defer())
    print_num(add_sq(3, 4))
    return 0
}
EOF
WANT_LE="7,260,green,42,div0,many,2,inside_if,defer_inner,before_ret,defer_outer_2,defer_outer_1,77,49,"
check_parity lang_ext "$TMPD/lang_ext.wg" "$WANT_LE"
"$WANG_IR" "$TMPD/lang_ext.wg" --dump-ir | grep -q "call @add_sq" && fail "add_sq was not inlined"
"$WANG_IR" "$TMPD/lang_ext.wg" --dump-ir | grep -q "mul %t[0-9]*, %t[0-9]*" || fail "CSE check failed"
ok

# 20. OS/CLI builtins: fs_append, time_ms, env_get
cat << 'EOF' > "$TMPD/os_ext.wg"
fn main() -> i64 {
    let p = "/tmp/wang_ir_test_append.txt"
    let _w = fs_write(p, "alpha\n")
    let _a = fs_append(p, "beta\n")
    print(str_trim(fs_read(p)))
    print_num(fs_exists(p))
    print_num(time_ms() > 1700000000000)
    print("env=" + env_get("WANG_IR_ENV"))
    print("miss=[" + env_get("WANG_IR_MISSING_XYZ") + "]")
    return 0
}
EOF
"$WANG_IR" "$TMPD/os_ext.wg" --target=macos-arm64 -o "$TMPD/os_ext.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/os_ext.arm64" >/dev/null 2>&1 || true
OUT_OE=$(WANG_IR_ENV="karawang_ok" "$TMPD/os_ext.arm64" | tr '\n' ',')
rm -f /tmp/wang_ir_test_append.txt
test "$OUT_OE" = "alpha,beta,1,1,env=karawang_ok,miss=[]," || fail "os_ext got: [$OUT_OE]"
ok

# 21. Semi-GVN CSE with repeated constant-bearing expressions
cat << 'EOF' > "$TMPD/gvn_cse.wg"
fn main() -> i64 {
    var s: i64 = 0
    for i in 0..100 {
        let a = i * 3 + 7
        let b = i * 3 + 7
        let c = i * 3 + 7
        s = s + a + b + c
    }
    print_num(s)
    return 0
}
EOF
check_parity gvn_cse "$TMPD/gvn_cse.wg" "46650,"
MUL_CNT=$("$WANG_IR" "$TMPD/gvn_cse.wg" --dump-ir | grep -c "mul %t" || true)
test "$MUL_CNT" -eq 1 || fail "semi-GVN CSE expected 1 mul, got $MUL_CNT"
ok

echo "PASS: $PASS/$PASS Wang Linear IR parity tests passed (struct/enum/match/defer + inline/GVN-CSE + fs_append/time_ms/env_get + ARM64/Linux/WinPE/JIT/WASM/x86_64/C99)."
