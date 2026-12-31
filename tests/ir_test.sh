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
"$WANG_IR" "$TMPD/tco_magic.wg" --no-ctfe --dump-ir | grep -q "jmp L" || fail "TCO did not rewrite gcd to jmp"
"$WANG_IR" "$TMPD/tco_magic.wg" --stats | grep -q "stats: 1 fn," || fail "CTFE+DFE did not fold gcd completely"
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
assert machine == 0xAA64 and nsec == 3, f"machine={hex(machine)} nsec={nsec}"
opt = pe + 24
assert struct.unpack_from("<H", b, opt)[0] == 0x020B  # PE32+
assert struct.unpack_from("<I", b, opt+16)[0] == 0x1000  # entry RVA
assert struct.unpack_from("<HH", b, opt+40) == (6, 2)  # OS 6.2
assert struct.unpack_from("<HH", b, opt+48) == (6, 2)  # Subsystem 6.2
assert struct.unpack_from("<H", b, opt+68)[0] == 3  # CUI console
assert struct.unpack_from("<H", b, opt+70)[0] == 0x8140  # DYNAMIC_BASE | NX_COMPAT | TSA
assert b".reloc" in b and b"kernel32.dll" in b and b"ExitProcess" in b and b"GetStdHandle" in b and b"WriteFile" in b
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

# 22. Multi-level branching inlining + Dead Function Elimination (DFE)
cat << 'EOF' > "$TMPD/ml_dfe.wg"
fn leaf_sq(x: i64) -> i64 { return x * x }
fn mid_pick(x: i64) -> i64 {
    if x < 0 { return -leaf_sq(x) }
    return leaf_sq(x) + 1
}
fn dead_fn(x: i64) -> i64 { return x * 999 }
fn main() -> i64 {
    print_num(mid_pick(-4))
    print_num(mid_pick(5))
    return 0
}
EOF
check_parity ml_dfe "$TMPD/ml_dfe.wg" "-16,26,"
"$WANG_IR" "$TMPD/ml_dfe.wg" --stats | grep -q "stats: 1 fn," || fail "DFE/multi-level inline did not collapse to 1 fn"
ok

# 23. LICM + 4x loop unroll (split accumulators) + ARM64 MADD & CSEL fusion
cat << 'EOF' > "$TMPD/nekat_opt.wg"
fn run_licm(n: i64, p: i64, q: i64) -> i64 {
    var s: i64 = 0
    for i in 0..n {
        let k = p * q + 13
        s = s + i + k
    }
    return s
}
fn run_madd(n: i64, p: i64, q: i64) -> i64 {
    var s: i64 = 0
    var x: i64 = 1
    for i in 0..n {
        s = s + x * p
        x = x + q
    }
    return s
}
fn run_csel(n: i64) -> i64 {
    var s: i64 = 0
    for i in 0..n {
        var v: i64 = 0
        if i % 3 == 0 { v = 11 } else { v = 5 }
        s = s + v
    }
    return s
}
fn main() -> i64 {
    print_num(run_licm(500, 17, 19))
    print_num(run_madd(500, 31, 7))
    print_num(run_csel(500))
    return 0
}
EOF
check_parity nekat_opt "$TMPD/nekat_opt.wg" "292750,27086250,3502,"
"$WANG_IR" "$TMPD/nekat_opt.wg" --no-ctfe --target=macos-arm64 -o "$TMPD/nekat_opt_nc.arm64" >/dev/null
objdump -d "$TMPD/nekat_opt_nc.arm64" | grep -q "madd" || fail "ARM64 MADD fusion did not trigger"
objdump -d "$TMPD/nekat_opt_nc.arm64" | grep -q "csel" || fail "ARM64 CSEL fusion did not trigger"
ok

# 24. Windows x86_64 PE32+ (.exe) with MS x64 ABI & kernel32.dll IAT
cat << 'EOF' > "$TMPD/win64.wg"
fn add(a: i64, b: i64) -> i64 { return a + b }
fn main() -> i64 {
    print("hello windows x86_64")
    print_num(add(20, 22))
    return 0
}
EOF
"$WANG_IR" "$TMPD/win64.wg" --target=windows-x86_64 -o "$TMPD/win64.exe" >/dev/null
python3 - "$TMPD/win64.exe" << 'PY' || fail "windows-x86_64 PE32+ structure"
import struct, sys
b = open(sys.argv[1], "rb").read()
assert b[:2] == b"MZ"
pe = struct.unpack_from("<I", b, 60)[0]
assert b[pe:pe+4] == b"PE\x00\x00"
machine, nsec = struct.unpack_from("<HH", b, pe+4)
assert machine == 0x8664 and nsec == 2
opt = pe + 24
assert struct.unpack_from("<H", b, opt)[0] == 0x020B
assert struct.unpack_from("<Q", b, opt+24)[0] == 0x140000000
assert struct.unpack_from("<I", b, opt+16)[0] == 0x1000
assert b"kernel32.dll" in b and b"ExitProcess" in b and b"GetStdHandle" in b and b"WriteFile" in b
assert b"hello windows x86_64\n" in b
PY
ok

# 25. Linux x86_64 ELF64 with string heap runtime (2-PHDR W^X)
cat << 'EOF' > "$TMPD/lx64_str.wg"
fn main() -> i64 {
    let a = "Karawang"
    let b = "Wang"
    let c = a + " " + b
    print(c)
    print_num(str_len(c))
    print_num(str_eq(a, "Karawang"))
    print_num(str_contains(c, "Wang"))
    return 0
}
EOF
"$WANG_IR" "$TMPD/lx64_str.wg" --target=linux-x86_64 -o "$TMPD/lx64_str.elf" >/dev/null
python3 - "$TMPD/lx64_str.elf" << 'PY' || fail "linux-x86_64 string heap ELF64"
import struct, sys
b = open(sys.argv[1], "rb").read()
assert b[:4] == b"\x7fELF" and b[4] == 2
assert struct.unpack_from("<H", b, 18)[0] == 62
assert struct.unpack_from("<Q", b, 24)[0] == 0x4000b0
assert struct.unpack_from("<H", b, 56)[0] == 2
assert struct.unpack_from("<I", b, 64 + 56 + 4)[0] == 6
assert struct.unpack_from("<Q", b, 64 + 56 + 16)[0] == 0x420000
assert b"Karawang\x00" in b and b"Wang\x00" in b
PY
ok

# 26. WASM OS builtins (fs_append, time_ms, env_get) + pure 3-import check
cat << 'EOF' > "$TMPD/wasm_os.wg"
fn main() -> i64 {
    let ok = fs_append("/tmp/wang_ir_wasm_append.txt", "wasm_ok\n")
    print_num(ok)
    print_num(time_ms() > 1700000000000)
    print("env=" + env_get("WANG_IR_WENV"))
    return 0
}
EOF
"$WANG_IR" "$TMPD/wasm_os.wg" --target=wasm -o "$TMPD/wasm_os.wasm" >/dev/null
"$WANG_IR" examples/fib.wg --target=wasm -o "$TMPD/fib_pure.wasm" >/dev/null
rm -f /tmp/wang_ir_wasm_append.txt
OUT_WO=$(WANG_IR_WENV="nekat_ok" node -e '
const fs = require("fs");
const fibMod = new WebAssembly.Module(fs.readFileSync(process.argv[2]));
if (WebAssembly.Module.imports(fibMod).length !== 3) process.exit(2);
const osMod = new WebAssembly.Module(fs.readFileSync(process.argv[1]));
if (WebAssembly.Module.imports(osMod).length !== 6) process.exit(3);
let mem, alloc;
const readC = p => {
  const u8 = new Uint8Array(mem.buffer);
  let i = Number(p), e = i;
  while (u8[e] !== 0) e++;
  return new TextDecoder().decode(u8.subarray(i, e));
};
const writeC = s => {
  const enc = new TextEncoder().encode(s);
  const ptr = Number(alloc(BigInt(enc.length + 1)));
  const u8 = new Uint8Array(mem.buffer);
  u8.set(enc, ptr);
  u8[ptr + enc.length] = 0;
  return BigInt(ptr);
};
WebAssembly.instantiate(osMod, { env: {
  print_i64: v => console.log(v.toString()),
  print_str: (p, l) => console.log(new TextDecoder().decode(new Uint8Array(mem.buffer, p, l))),
  exit: c => process.exit(Number(c)),
  fs_append: (pp, cp) => { fs.appendFileSync(readC(pp), readC(cp)); return 1n; },
  time_ms: () => BigInt(Date.now()),
  env_get: np => writeC(process.env[readC(np)] || ""),
}}).then(inst => {
  mem = inst.exports.memory;
  alloc = inst.exports.__w_alloc;
  if (inst.exports.main() !== 0n) process.exit(4);
});
' "$TMPD/wasm_os.wasm" "$TMPD/fib_pure.wasm" | tr '\n' ',')
test "$OUT_WO" = "1,1,env=nekat_ok," || fail "wasm_os got: [$OUT_WO]"
test "$(cat /tmp/wang_ir_wasm_append.txt)" = "wasm_ok" || fail "wasm_os file mismatch"
rm -f /tmp/wang_ir_wasm_append.txt
ok

# 27. TST pow2-mod-zero fusion + CSEL arm hoisting + dead-write diamond kill
cat << 'EOF' > "$TMPD/tst_csel.wg"
fn run_tst(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 0
    while i < n {
        var v: i64 = 0
        if i % 2 == 0 { v = 11 } else { v = 5 }
        acc = acc + v
        i = i + 1
    }
    var j: i64 = 0
    while j < n {
        var w: i64 = 0
        if j % 8 != 0 { w = 3 } else { w = 0 }
        acc = acc + w
        j = j + 1
    }
    return acc
}
fn main() -> i64 {
    print_num(run_tst(1000))
    return 0
}
EOF
check_parity tst_csel "$TMPD/tst_csel.wg" "10625,"
"$WANG_IR" "$TMPD/tst_csel.wg" --no-ctfe --target=macos-arm64 -o "$TMPD/tst_csel_nc.arm64" >/dev/null
objdump -d "$TMPD/tst_csel_nc.arm64" | grep -q "	tst	x" || fail "ARM64 TST pow2-mod-zero fusion did not trigger"
objdump -d "$TMPD/tst_csel_nc.arm64" | grep -q "	csel	x" || fail "ARM64 CSEL fusion did not trigger"
ok

# 28. Associative SCEV affine sum (acc = acc + i * 7 + 3) + 4x MADD unroll (all 4 madds)
cat << 'EOF' > "$TMPD/scev_madd4.wg"
fn madd_affine(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 0
    while i < n {
        acc = acc + i * 7 + 3
        i = i + 1
    }
    return acc
}
fn madd_u4(n: i64, p: i64, q: i64) -> i64 {
    var s: i64 = 0
    var x: i64 = 1
    for i in 0..n {
        s = s + x * p
        x = x + q
    }
    return s
}
fn main() -> i64 {
    print_num(madd_affine(50000000))
    print_num(madd_u4(1000, 31, 7))
    return 0
}
EOF
check_parity scev_madd4 "$TMPD/scev_madd4.wg" "8749999975000000,108422500,"
"$WANG_IR" "$TMPD/scev_madd4.wg" --no-ctfe --dump-ir | grep -q "8749999975000000" || fail "Associative SCEV did not collapse madd_affine(50M)"
"$WANG_IR" "$TMPD/scev_madd4.wg" --no-ctfe --target=macos-arm64 -o "$TMPD/scev_madd4_nc.arm64" >/dev/null
MADD_CNT=$(objdump -d "$TMPD/scev_madd4_nc.arm64" | grep -c "	madd	" || true)
test "$MADD_CNT" -ge 4 || fail "Expected >=4 madd instructions from 4x unroll, got $MADD_CNT"
ok

# 29. CTFE Mini-VM (compile-time evaluation of pure recursive/loop functions + DFE)
cat << 'EOF' > "$TMPD/ctfe.wg"
fn fact(n: i64) -> i64 {
    if n <= 1 { return 1 }
    return n * fact(n - 1)
}
fn powi(b: i64, e: i64) -> i64 {
    var r: i64 = 1
    var i: i64 = 0
    while i < e {
        r = r * b
        i = i + 1
    }
    return r
}
fn main() -> i64 {
    print_num(fact(12))
    print_num(powi(3, 15))
    return 0
}
EOF
check_parity ctfe "$TMPD/ctfe.wg" "479001600,14348907,"
"$WANG_IR" "$TMPD/ctfe.wg" --stats | grep -q "stats: 1 fn," || fail "CTFE+DFE did not collapse ctfe.wg to 1 fn"
"$WANG_IR" "$TMPD/ctfe.wg" --dump-ir | grep -q "479001600" || fail "CTFE did not fold fact(12)"
ok

# 30. SROA (Scalar Replacement of Aggregates: zero heap alloc for non-escaping struct)
cat << 'EOF' > "$TMPD/sroa.wg"
struct Point {
    x: i64,
    y: i64
}
fn dist2(a: i64, b: i64) -> i64 {
    var p = Point { x: a, y: b }
    p.x = p.x + 3
    p.y = p.y * 2
    return p.x * p.x + p.y * p.y
}
fn main() -> i64 {
    print_num(dist2(4, 5))
    return 0
}
EOF
check_parity sroa "$TMPD/sroa.wg" "149,"
"$WANG_IR" "$TMPD/sroa.wg" --dump-ir | grep -q "__rt_vec_new" && fail "SROA did not eliminate __rt_vec_new" || true
"$WANG_IR" "$TMPD/sroa.wg" --no-ctfe --dump-ir | grep -q "__rt_vec_new" && fail "SROA (no-ctfe) did not eliminate __rt_vec_new" || true
ok

# 31. Auto-Memoization / Sliding-Window O(N) DP transform (dynamic/runtime n!)
cat << 'EOF' > "$TMPD/dp_fib.wg"
fn fib(n: i64) -> i64 {
    if n < 2 { return n }
    return fib(n - 1) + fib(n - 2)
}
fn main() -> i64 {
    var n: i64 = 10
    if env_get("DP_N") == "50" { n = 50 }
    print_num(fib(n))
    return 0
}
EOF
"$WANG_IR" "$TMPD/dp_fib.wg" --target=macos-arm64 -o "$TMPD/dp_fib.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/dp_fib.arm64" >/dev/null 2>&1 || true
OUT_DP=$(DP_N=50 "$TMPD/dp_fib.arm64")
test "$OUT_DP" = "12586269025" || fail "Auto-Memo/DP fib(50) got [$OUT_DP] want [12586269025]"
ok

# 32. ARM64 NEON 128-bit auto-vectorizer (edge lengths + CMP_EQ/CMP_NE + SIMD opcode check)
cat << 'EOF' > "$TMPD/neon_vec.wg"
fn vpar(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 0
    while i < n {
        var v: i64 = 0
        if i % 2 == 0 { v = 11 } else { v = 5 }
        acc = acc + v
        i = i + 1
    }
    return acc
}
fn vmod8(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 0
    while i < n {
        var v: i64 = 0
        if i % 8 != 0 { v = 3 } else { v = 0 }
        acc = acc + v
        i = i + 1
    }
    return acc
}
fn main() -> i64 {
    print_num(vpar(0))
    print_num(vpar(1))
    print_num(vpar(3))
    print_num(vpar(4))
    print_num(vpar(1001))
    print_num(vmod8(1001))
    return 0
}
EOF
"$WANG_IR" "$TMPD/neon_vec.wg" --no-ctfe --target=macos-arm64 -o "$TMPD/neon_vec.arm64" >/dev/null
"$WANG_IR" "$TMPD/neon_vec.wg" --no-ctfe --target=wasm -o "$TMPD/neon_vec.wasm" >/dev/null
OUT_NA=$("$TMPD/neon_vec.arm64" | tr '\n' ',')
OUT_NW=$(run_wasm "$TMPD/neon_vec.wasm" | tr '\n' ',')
test "$OUT_NA" = "0,11,27,32,8011,2625," || fail "NEON ARM64 got [$OUT_NA]"
test "$OUT_NW" = "0,11,27,32,8011,2625," || fail "NEON WASM got [$OUT_NW]"
objdump -d "$TMPD/neon_vec.arm64" | grep -q "and.16b" || fail "NEON and.16b missing"
objdump -d "$TMPD/neon_vec.arm64" | grep -q "cmeq.2d" || fail "NEON cmeq.2d missing"
objdump -d "$TMPD/neon_vec.arm64" | grep -q "bsl.16b" || fail "NEON bsl.16b missing"
objdump -d "$TMPD/neon_vec.arm64" | grep -q "add.2d" || fail "NEON add.2d missing"
objdump -d "$TMPD/neon_vec.arm64" | grep -q "addp.2d" || fail "NEON addp.2d missing"
ok

# 33. x86_64 Linear-Scan RegAlloc verification (ELF64 & PE32+ disasm audit)
cat << 'EOF' > "$TMPD/x64_ra.wg"
fn sum_loop(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 0
    while i < n {
        acc = acc + i
        i = i + 1
    }
    return acc
}
fn main() -> i64 {
    print_num(sum_loop(100))
    return 0
}
EOF
"$WANG_IR" "$TMPD/x64_ra.wg" --no-ctfe --target=linux-x86_64 -o "$TMPD/x64_ra.elf" >/dev/null
"$WANG_IR" "$TMPD/x64_ra.wg" --no-ctfe --target=windows-x86_64 -o "$TMPD/x64_ra.exe" >/dev/null
python3 - "$TMPD/x64_ra.elf" "$TMPD/x64_ra.exe" "$TMPD" << 'PY' || fail "x86_64 regalloc disasm audit"
import os, struct, subprocess, sys
elf, exe, tmpd = sys.argv[1], sys.argv[2], sys.argv[3]
def disasm_raw(blob, name):
    rp = os.path.join(tmpd, name + ".bin")
    sp = os.path.join(tmpd, name + ".s")
    op = os.path.join(tmpd, name + ".o")
    open(rp, "wb").write(blob.rstrip(b"\x00"))
    open(sp, "w").write(f'.text\n.incbin "{rp}"\n')
    subprocess.run(["clang", "-target", "x86_64-unknown-linux-elf", "-c", sp, "-o", op], check=True)
    out = subprocess.check_output(["objdump", "-d", "-M", "intel", op], text=True)
    assert "bad" not in out and "<unknown>" not in out, f"bad insn in {name}:\n{out}"
    assert "r12" in out, f"expected callee-saved r12 regalloc in {name}:\n{out}"
eb = open(elf, "rb").read()
e_phoff = struct.unpack_from("<Q", eb, 32)[0]
_, _, p_off, _, _, p_filesz, _, _ = struct.unpack_from("<IIQQQQQQ", eb, e_phoff)
disasm_raw(eb[0xb0:p_filesz], "lx64_ra")
wb = open(exe, "rb").read()
pe = struct.unpack_from("<I", wb, 60)[0]
s_off = pe + 24 + struct.unpack_from("<H", wb, pe + 20)[0]
vsize, _, raw_sz, raw_ptr = struct.unpack_from("<IIII", wb, s_off + 8)
disasm_raw(wb[raw_ptr:raw_ptr + min(vsize, raw_sz)], "wx64_ra")
PY
ok

# 44. Native bitwise operators (&, |, ^, ~, <<, >>, &=, |=, ^=, <<=, >>=) + C precedence
cat << 'EOF' > "$TMPD/bitwise.wg"
fn rotl32(x: i64, r: i64) -> i64 {
    let m: i64 = 4294967295
    let v = x & m
    return ((v << r) | (v >> (32 - r))) & m
}

fn check_ops(a: i64, b: i64) -> i64 {
    var x: i64 = a & b
    var y: i64 = a | b
    var z: i64 = a ^ b
    var w: i64 = ~a
    var s1: i64 = a << 5
    var s2: i64 = (-16) >> 2
    var c: i64 = a
    c &= 255
    c |= 16
    c ^= 3
    c <<= 2
    c >>= 1
    var p: i64 = 0
    if (2 & 1 == 0) { p = 99 } else { p = 7 }
    var p2: i64 = 0
    if ((2 & 1) == 0) { p2 = 1 } else { p2 = 0 }
    print_num(x)
    print_num(y)
    print_num(z)
    print_num(w)
    print_num(s1)
    print_num(s2)
    print_num(c)
    print_num(rotl32(305419896, 8))
    print_num(p)
    print_num(p2)
    print_num(a << 0)
    print_num(a >> 0)
    print_num(a & 0)
    print_num(a | 0)
    print_num(a ^ 0)
    return 0
}

fn main() -> i64 {
    return check_ops(291, 85)
}
EOF
check_parity bitwise "$TMPD/bitwise.wg" "1,375,374,-292,9312,-4,96,878082066,7,1,291,291,0,291,291,"

# 45. str_starts_with / str_ends_with / str_eq parity (ARM64 + WASM + C99 + wangc)
cat << 'EOF' > "$TMPD/str_pfx_sfx.wg"
fn main() -> i64 {
    let s = "karawang-dev-journal"
    print_num(str_starts_with(s, "karawang"))
    print_num(str_starts_with(s, "kara-x"))
    print_num(str_starts_with(s, "karawang-dev-journal-extra"))
    print_num(str_starts_with(s, ""))
    print_num(str_ends_with(s, "journal"))
    print_num(str_ends_with(s, "journaX"))
    print_num(str_ends_with(s, "karawang-dev-journal-extra"))
    print_num(str_ends_with(s, ""))
    print_num(str_eq("wang", "wang"))
    print_num(str_eq("wang", "rust"))
    return 0
}
EOF
"$WANG_IR" "$TMPD/str_pfx_sfx.wg" --target=macos-arm64 -o "$TMPD/str_pfx_sfx.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/str_pfx_sfx.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/str_pfx_sfx.wg" --target=wasm -o "$TMPD/str_pfx_sfx.wasm" >/dev/null
"$WANG_IR" "$TMPD/str_pfx_sfx.wg" --target=c -o "$TMPD/str_pfx_sfx.c" >/dev/null
cc -O2 "$TMPD/str_pfx_sfx.c" -o "$TMPD/str_pfx_sfx.cbin"
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/str_pfx_sfx.wg" -o "$TMPD/str_pfx_sfx.wc" >/dev/null
WANT_PS="1,0,0,1,1,0,0,1,1,0,"
for tag in arm64 wasm cbin wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_PS=$(run_wasm "$TMPD/str_pfx_sfx.wasm" | tr '\n' ',')
    else
        GOT_PS=$("$TMPD/str_pfx_sfx.$tag" | tr '\n' ',')
    fi
    test "$GOT_PS" = "$WANT_PS" || fail "str_pfx_sfx ($tag) got [$GOT_PS] want [$WANT_PS]"
done
ok

# 46. 12-argument stack-arg ABI + print() polymorphic (i64/bool/str) parity (ARM64 + WASM + C99)
cat << 'EOF' > "$TMPD/args12_print.wg"
fn sum12(a1: i64, a2: i64, a3: i64, a4: i64, a5: i64, a6: i64, a7: i64, a8: i64, a9: i64, a10: i64, a11: i64, a12: i64) -> i64 {
    if a1 > 0 {
        return sum12(a1 - 1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12) + 1
    }
    return a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 * 2 + a10 * 3 + a11 * 4 + a12 * 5
}
fn wrap12(x: i64) -> i64 {
    let a = x + 1
    let b = x + 2
    let c = x + 3
    let d = x + 4
    return sum12(2, 2, 3, 4, 5, 6, 7, 8, a, b, c, d)
}
fn main() -> i64 {
    let r = wrap12(10)
    print(r)
    print(r == 217)
    print("ok12")
    return 0
}
EOF
"$WANG_IR" "$TMPD/args12_print.wg" --target=macos-arm64 -o "$TMPD/args12_print.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/args12_print.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/args12_print.wg" --target=wasm -o "$TMPD/args12_print.wasm" >/dev/null
"$WANG_IR" "$TMPD/args12_print.wg" --target=c -o "$TMPD/args12_print.c" >/dev/null
cc -O2 "$TMPD/args12_print.c" -o "$TMPD/args12_print.cbin"
WANT_A12="217,1,ok12,"
for tag in arm64 wasm cbin; do
    if [ "$tag" = "wasm" ]; then
        GOT_A12=$(run_wasm "$TMPD/args12_print.wasm" | tr '\n' ',')
    else
        GOT_A12=$("$TMPD/args12_print.$tag" | tr '\n' ',')
    fi
    test "$GOT_A12" = "$WANT_A12" || fail "args12_print ($tag) got [$GOT_A12] want [$WANT_A12]"
done
ok

# 47. Cross-compiler syntax parity: const, 0x/0b/0o/_, char literals, ..=, |>, s[a..b]/s[a..]/s[..b]
cat << 'EOF' > "$TMPD/syntax_parity.wg"
const LIMIT: i64 = 5
const TAG: str = "WANG"
const NEG: i64 = -7
const OK_FLAG: bool = true

fn dbl(x: i64) -> i64 { return x * 2 }
fn add_k(x: i64, k: i64) -> i64 { return x + k }

fn main() -> i64 {
    var acc: i64 = 0
    for i in 1..=LIMIT {
        acc += i
    }
    print_num(acc)
    print_num(NEG)
    print_num(OK_FLAG)
    print_num(0x10 + 0b1010 + 0o12 + 1_000)
    print_num('A' + '\n')
    print_num(3 |> dbl |> add_k(4))
    let s = "karawangdev"
    print(s[0..4])
    print(s[8..])
    print(s[..4])
    print(TAG)
    return 0
}
EOF
"$WANG_IR" "$TMPD/syntax_parity.wg" --target=macos-arm64 -o "$TMPD/syntax_parity.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/syntax_parity.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/syntax_parity.wg" --target=wasm -o "$TMPD/syntax_parity.wasm" >/dev/null
"$WANG_IR" "$TMPD/syntax_parity.wg" --target=c -o "$TMPD/syntax_parity.c" >/dev/null
cc -O2 "$TMPD/syntax_parity.c" -o "$TMPD/syntax_parity.cbin"
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/syntax_parity.wg" -o "$TMPD/syntax_parity.wc" >/dev/null
WANT_SP="15,-7,1,1036,75,10,kara,dev,kara,WANG,"
for tag in arm64 wasm cbin wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_SP=$(run_wasm "$TMPD/syntax_parity.wasm" | tr '\n' ',')
    else
        GOT_SP=$("$TMPD/syntax_parity.$tag" | tr '\n' ',')
    fi
    test "$GOT_SP" = "$WANT_SP" || fail "syntax_parity ($tag) got [$GOT_SP] want [$WANT_SP]"
done
ok

# 48. Phase 1 operators & control flow: ** (right-assoc), ternary ? :, loop { break/continue }, sized int `as` casts
cat << 'EOF' > "$TMPD/ops_phase1.wg"
fn main() -> i64 {
    print_num(2 ** 10)
    print_num(2 ** 3 ** 2)
    print_num(-2 ** 2)
    let d: i64 = 0
    print_num(d != 0 ? 10 / d : 42)
    print_num(1 ? 7 : 9)
    print(1 ? "yes" : "no")
    var i: i64 = 0
    var acc: i64 = 0
    loop {
        i += 1
        if i == 3 { continue }
        acc += i
        if i == 5 { break }
    }
    print_num(acc)
    print_num(300 as u8)
    print_num(255 as i8)
    print_num(-1 as u8)
    print_num(70000 as u16)
    print_num(65535 as i16)
    print_num(-1 as u32)
    return 0
}
EOF
"$WANG_IR" "$TMPD/ops_phase1.wg" --target=macos-arm64 -o "$TMPD/ops_phase1.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/ops_phase1.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/ops_phase1.wg" --target=wasm -o "$TMPD/ops_phase1.wasm" >/dev/null
"$WANG_IR" "$TMPD/ops_phase1.wg" --target=c -o "$TMPD/ops_phase1.c" >/dev/null
cc -O2 "$TMPD/ops_phase1.c" -o "$TMPD/ops_phase1.cbin"
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/ops_phase1.wg" -o "$TMPD/ops_phase1.wc" >/dev/null
WANT_P1="1024,512,-4,42,7,yes,12,44,-1,255,4464,-1,4294967295,"
for tag in arm64 wasm cbin wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_P1=$(run_wasm "$TMPD/ops_phase1.wasm" | tr '\n' ',')
    else
        GOT_P1=$("$TMPD/ops_phase1.$tag" | tr '\n' ',')
    fi
    test "$GOT_P1" = "$WANT_P1" || fail "ops_phase1 ($tag) got [$GOT_P1] want [$WANT_P1]"
done
ok

# 49. Phase 2 compound data & control flow: arr[a..b], do..while, tuples & destructuring
cat << 'EOF' > "$TMPD/phase2_compound.wg"
fn pair(n: i64) -> (i64, str) {
    return (n * 10, "ok")
}
fn main() -> i64 {
    var arr: [i64] = [10, 20, 30, 40, 50]
    let mid = arr[1..4]
    let tail = arr[3..]
    let head = arr[..2]
    let inc = arr[1..=2]
    print_num(len(mid))
    print_num(mid[0] + mid[2])
    print_num(tail[0] + tail[1])
    print_num(head[0] + head[1])
    print_num(inc[0] + inc[1])
    var d: i64 = 0
    do {
        d += 1
    } while d > 100
    print_num(d)
    var k: i64 = 0
    var s: i64 = 0
    do {
        k += 1
        if k == 2 { continue }
        s += k
    } while k < 4
    print_num(s)
    let (a, label) = (42, "wang")
    print_num(a)
    print(label)
    let (p, q) = pair(7)
    print_num(p)
    print(q)
    return 0
}
EOF
"$WANG_IR" "$TMPD/phase2_compound.wg" --target=macos-arm64 -o "$TMPD/phase2_compound.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/phase2_compound.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/phase2_compound.wg" --target=wasm -o "$TMPD/phase2_compound.wasm" >/dev/null
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/phase2_compound.wg" -o "$TMPD/phase2_compound.wc" >/dev/null
WANT_P2="3,60,90,30,50,1,8,42,wang,70,ok,"
for tag in arm64 wasm wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_P2=$(run_wasm "$TMPD/phase2_compound.wasm" | tr '\n' ',')
    else
        GOT_P2=$("$TMPD/phase2_compound.$tag" | tr '\n' ',')
    fi
    test "$GOT_P2" = "$WANT_P2" || fail "phase2_compound ($tag) got [$GOT_P2] want [$WANT_P2]"
done
ok

# 50. Phase 3A & 4A: native import modules + tagged enum Result/Option + `?` try propagation
cat << 'EOF' > "$TMPD/math_mod.wg"
const OFFSET: i64 = 10
enum Res { Ok(i64), Err(str) }
fn div_pos(a: i64, b: i64) -> Res {
    if b == 0 { return Res::Err("div0") }
    return Res::Ok(a / b)
}
EOF
cat << 'EOF' > "$TMPD/phase3_try_import.wg"
import "./math_mod.wg"

fn run_calc(a: i64, b: i64) -> Res {
    let q = div_pos(a, b)?
    return Res::Ok(q + OFFSET)
}
fn main() -> i64 {
    match run_calc(40, 4) {
        Res::Ok(v) => print_num(v),
        Res::Err(e) => print(e)
    }
    match run_calc(40, 0) {
        Res::Ok(v) => print_num(v),
        Res::Err(e) => print(e)
    }
    return 0
}
EOF
"$WANG_IR" "$TMPD/phase3_try_import.wg" --target=macos-arm64 -o "$TMPD/phase3_try_import.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/phase3_try_import.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/phase3_try_import.wg" --target=wasm -o "$TMPD/phase3_try_import.wasm" >/dev/null
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/phase3_try_import.wg" -o "$TMPD/phase3_try_import.wc" >/dev/null
WANT_P3="20,div0,"
for tag in arm64 wasm wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_P3=$(run_wasm "$TMPD/phase3_try_import.wasm" | tr '\n' ',')
    else
        GOT_P3=$("$TMPD/phase3_try_import.$tag" | tr '\n' ',')
    fi
    test "$GOT_P3" = "$WANT_P3" || fail "phase3_try_import ($tag) got [$GOT_P3] want [$WANT_P3]"
done
ok

# 51. Session 1 (Phase 3B): first-class function pointers & non-capturing lambdas (|x| expr, |a, b| expr)
cat << 'EOF' > "$TMPD/fn_ptr_lambda.wg"
fn apply(f: fn(i64) -> i64, x: i64) -> i64 {
    return f(x)
}
fn apply2(f: fn(i64, i64) -> i64, a: i64, b: i64) -> i64 {
    return f(a, b)
}
fn dbl(x: i64) -> i64 { return x * 2 }
fn main() -> i64 {
    let fp = dbl
    print_num(apply(dbl, 5))
    print_num(apply(fp, 21))
    print_num(fp(9))
    print_num(apply(|x| x * x + 1, 6))
    let inc = |n| n + 10
    print_num(inc(32))
    print_num(apply2(|a, b| a * 10 + b, 4, 7))
    print_num(6 | 3)
    return 0
}
EOF
"$WANG_IR" "$TMPD/fn_ptr_lambda.wg" --target=macos-arm64 -o "$TMPD/fn_ptr_lambda.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/fn_ptr_lambda.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/fn_ptr_lambda.wg" --target=wasm -o "$TMPD/fn_ptr_lambda.wasm" >/dev/null
"$WANG_IR" "$TMPD/fn_ptr_lambda.wg" --target=c -o "$TMPD/fn_ptr_lambda.c" >/dev/null
cc -O2 "$TMPD/fn_ptr_lambda.c" -o "$TMPD/fn_ptr_lambda.cbin"
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/fn_ptr_lambda.wg" -o "$TMPD/fn_ptr_lambda.wc" >/dev/null
WANT_FP="10,42,18,37,42,47,7,"
for tag in arm64 wasm cbin wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_FP=$(run_wasm "$TMPD/fn_ptr_lambda.wasm" | tr '\n' ',')
    else
        GOT_FP=$("$TMPD/fn_ptr_lambda.$tag" | tr '\n' ',')
    fi
    test "$GOT_FP" = "$WANT_FP" || fail "fn_ptr_lambda ($tag) got [$GOT_FP] want [$WANT_FP]"
done
ok

# 52. Session 2: full monomorphized generics (struct Box[T], enum Option[T], enum Result[T, E] + ?, fn id[T]/max_val[T])
cat << 'EOF' > "$TMPD/generics_mono.wg"
struct Box[T] { val: T }
enum Option[T] { Some(T), None }
enum Result[T, E] { Ok(T), Err(E) }

fn id[T](x: T) -> T {
    return x
}
fn max_val[T](a: T, b: T) -> T {
    if a > b { return a }
    return b
}
fn safe_div(a: i64, b: i64) -> Result[i64, str] {
    if b == 0 { return Result[i64, str]::Err("div0") }
    return Result[i64, str]::Ok(a / b)
}
fn run_div(a: i64, b: i64) -> Result[i64, str] {
    let q = safe_div(a, b)?
    return Result[i64, str]::Ok(q + 1)
}
fn main() -> i64 {
    let bi = Box[i64] { val: 42 }
    let bs = Box[str] { val: "wang" }
    print_num(bi.val)
    print(bs.val)
    print_num(id[i64](99))
    print(id[str]("gen"))
    print_num(max_val[i64](14, 29))
    match Option[i64]::Some(7) {
        Option[i64]::Some(v) => print_num(v),
        Option[i64]::None => print_num(-1)
    }
    match run_div(20, 4) {
        Result[i64, str]::Ok(v) => print_num(v),
        Result[i64, str]::Err(e) => print(e)
    }
    match run_div(20, 0) {
        Result[i64, str]::Ok(v) => print_num(v),
        Result[i64, str]::Err(e) => print(e)
    }
    var arr: [i64] = [3, 5, 8]
    print_num(arr[2])
    return 0
}
EOF
"$WANG_IR" "$TMPD/generics_mono.wg" --target=macos-arm64 -o "$TMPD/generics_mono.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/generics_mono.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/generics_mono.wg" --target=wasm -o "$TMPD/generics_mono.wasm" >/dev/null
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/generics_mono.wg" -o "$TMPD/generics_mono.wc" >/dev/null
WANT_GM="42,wang,99,gen,29,7,6,div0,8,"
for tag in arm64 wasm wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_GM=$(run_wasm "$TMPD/generics_mono.wasm" | tr '\n' ',')
    else
        GOT_GM=$("$TMPD/generics_mono.$tag" | tr '\n' ',')
    fi
    test "$GOT_GM" = "$WANT_GM" || fail "generics_mono ($tag) got [$GOT_GM] want [$WANT_GM]"
done
ok

# 53. Session 3: WinX64 heap/string RT + FN_ADDR/CALL_IND on x86_64 + expanded WinARM64 PE32+ (multi-fn, loops, fn_ptr, >4KB .text)
cat << 'EOF' > "$TMPD/s3_fnptr.wg"
fn dbl(x: i64) -> i64 { return x * 2 }
fn apply(f: fn(i64) -> i64, x: i64) -> i64 { return f(x) }
fn fib(n: i64) -> i64 {
    if n < 2 { return n }
    return fib(n - 1) + fib(n - 2)
}
fn main() -> i64 {
    let fp = dbl
    print_num(apply(dbl, 5))
    print_num(fp(21))
    print_num(apply(|x| x + 7, 5))
    print_num(fib(10))
    return 0
}
EOF
cat << 'EOF' > "$TMPD/s3_win_str.wg"
fn main() -> i64 {
    let a = "Karawang"
    let b = "Wang"
    let c = a + " " + b
    print(c)
    print_num(str_len(c))
    print_num(str_eq(a, "Karawang"))
    print_num(str_contains(c, "Wang"))
    return 0
}
EOF
cat << 'EOF' > "$TMPD/s3_wa64_big.wg"
fn step(x: i64, y: i64) -> i64 { return (x ^ y) + (x & 255) }
fn apply(f: fn(i64) -> i64, x: i64) -> i64 { return f(x) }
fn main() -> i64 {
    var acc: i64 = 0
    for i in 0..10 { acc = acc + step(i, i + 3) }
    print_num(acc)
    print_num(apply(|x| x * 3 + 1, 7))
    print("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef")
    return 0
}
EOF
"$WANG_IR" "$TMPD/s3_fnptr.wg" --target=linux-x86_64 -o "$TMPD/s3_lx64.elf" >/dev/null
"$WANG_IR" "$TMPD/s3_fnptr.wg" --target=windows-x86_64 -o "$TMPD/s3_wx64_fp.exe" >/dev/null
"$WANG_IR" "$TMPD/s3_win_str.wg" --target=windows-x86_64 -o "$TMPD/s3_wx64_str.exe" >/dev/null
"$WANG_IR" "$TMPD/s3_fnptr.wg" --target=windows-arm64 -o "$TMPD/s3_wa64_fp.exe" >/dev/null
"$WANG_IR" "$TMPD/s3_wa64_big.wg" --target=windows-arm64 -o "$TMPD/s3_wa64_big.exe" >/dev/null
python3 - "$TMPD/s3_lx64.elf" "$TMPD/s3_wx64_fp.exe" "$TMPD/s3_wx64_str.exe" "$TMPD/s3_wa64_fp.exe" "$TMPD/s3_wa64_big.exe" << 'PY' || fail "Session 3 backend PE32+/ELF64 checks"
import struct, sys
elf = open(sys.argv[1], "rb").read()
assert elf[:4] == b"\x7fELF" and struct.unpack_from("<H", elf, 18)[0] == 62
def chk_pe(path, machine, req):
    b = open(path, "rb").read()
    assert b[:2] == b"MZ" and len(b) % 512 == 0, path
    pe = struct.unpack_from("<I", b, 60)[0]
    assert b[pe:pe+4] == b"PE\x00\x00", path
    m, nsec = struct.unpack_from("<HH", b, pe+4)
    want_nsec = 3 if machine == 0xAA64 else 2
    assert m == machine and nsec == want_nsec, (path, hex(m), nsec)
    opt = pe + 24
    assert struct.unpack_from("<H", b, opt)[0] == 0x020B, path
    size_img = struct.unpack_from("<I", b, opt+56)[0]
    idata_rva = struct.unpack_from("<I", b, opt+112+8)[0]
    iat_rva = struct.unpack_from("<I", b, opt+112+12*8)[0]
    idata_sec_rva = idata_rva & ~0xFFF
    want_img = idata_sec_rva + (8192 if machine == 0xAA64 else 4096)
    assert idata_rva >= 0x2000 and iat_rva >= idata_sec_rva and size_img == want_img, (path, hex(idata_rva), hex(iat_rva), hex(size_img))
    for s in req:
        assert s in b, (path, s)
chk_pe(sys.argv[2], 0x8664, [b"kernel32.dll", b"ExitProcess", b"GetProcessHeap", b"HeapAlloc"])
chk_pe(sys.argv[3], 0x8664, [b"kernel32.dll", b"GetProcessHeap", b"HeapAlloc", b"Karawang\x00", b"Wang\x00"])
chk_pe(sys.argv[4], 0xAA64, [b"kernel32.dll", b"ExitProcess", b"GetStdHandle", b"WriteFile"])
chk_pe(sys.argv[5], 0xAA64, [b"kernel32.dll", b"0123456789abcdef"])
PY
ok

# 54. Session 5: f-strings, match-arm return, array/struct compound assign, impl blocks
cat << 'EOF' > "$TMPD/s5_ergo.wg"
struct Counter { val: i64 }
enum Status { Ok, Warn, Err }
impl Status {
    fn code(x: i64) -> i64 {
        return x + 200
    }
}
fn describe(s: Status) -> str {
    match s {
        Status::Ok => return "OK",
        Status::Warn => return "WARN",
        Status::Err => return "ERR",
    }
    return "UNK"
}
fn main() -> i64 {
    let name = "wang"
    let n: i64 = 7
    print(f"hi {name} #{n} sum={n * 3} {{ok}}")
    print(describe(Status::Ok))
    print(describe(Status::Warn))
    print_num(Status::code(4))
    var c = Counter { val: 20 }
    c.val += 7
    print_num(c.val)
    var xs: [i64] = [1, 2, 3]
    xs[1] += 10
    print_num(xs[1])
    return 0
}
EOF
"$WANG_IR" "$TMPD/s5_ergo.wg" --target=macos-arm64 -o "$TMPD/s5_ergo.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/s5_ergo.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/s5_ergo.wg" --target=wasm -o "$TMPD/s5_ergo.wasm" >/dev/null
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/s5_ergo.wg" -o "$TMPD/s5_ergo.wc" >/dev/null
WANT_S5="hi wang #7 sum=21 {ok},OK,WARN,204,27,12,"
for tag in arm64 wasm wc; do
    if [ "$tag" = "wasm" ]; then
        GOT_S5=$(run_wasm "$TMPD/s5_ergo.wasm" | tr '\n' ',')
    else
        GOT_S5=$("$TMPD/s5_ergo.$tag" | tr '\n' ',')
    fi
    test "$GOT_S5" = "$WANT_S5" || fail "s5_ergo ($tag) got [$GOT_S5] want [$WANT_S5]"
done
ok

# 55. Session 6: pure-Wang stdlib shims (assert, str_is_i64, str_to_i64, str_repeat, fs_read_lines/write_lines/copy, path_*)
cat << 'EOF' > "$TMPD/s6_shims.wg"
fn main() -> i64 {
    assert(str_is_i64("42"), "pos int")
    assert(str_is_i64("-19"), "neg int")
    assert(!str_is_i64("12a"), "bad int")
    assert(!str_is_i64(""), "empty int")
    print_num(str_to_i64("12345") + str_to_i64("-45"))
    print(str_repeat("wg", 3))
    print(path_join("examples", "fib.wg"))
    print(path_join("a/", "b.wg"))
    print(path_ext("/tmp/dir/main.wg"))
    print(path_dir("/tmp/dir/main.wg"))
    print(path_base("/tmp/dir/main.wg"))
    let p1 = "/tmp/wg_s6_lines.txt"
    let p2 = "/tmp/wg_s6_copy.txt"
    var ls: [str] = ["alpha", "beta", "gamma"]
    assert(fs_write_lines(p1, ls), "write_lines")
    let cp_n = fs_copy(p1, p2)
    assert(cp_n > 0, "fs_copy")
    let got = fs_read_lines(p2)
    print_num(len(got))
    print(got[1])
    let _r1 = fs_remove(p1)
    let _r2 = fs_remove(p2)
    return 0
}
EOF
"$WANG_IR" "$TMPD/s6_shims.wg" --target=macos-arm64 -o "$TMPD/s6_shims.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/s6_shims.arm64" >/dev/null 2>&1 || true
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/s6_shims.wg" -o "$TMPD/s6_shims.wc" >/dev/null
WANT_S6="12300,wgwgwg,examples/fib.wg,a/b.wg,.wg,/tmp/dir,main.wg,3,beta,"
for tag in arm64 wc; do
    GOT_S6=$("$TMPD/s6_shims.$tag" | tr '\n' ',')
    test "$GOT_S6" = "$WANT_S6" || fail "s6_shims ($tag) got [$GOT_S6] want [$WANT_S6]"
done
ok

# 56. v0.1.6: transitive CLI shims (json_escape, json_get, is_tty_*, term_width, fs_find_files, fs_tail, fs_read_bytes)
cat << 'EOF' > "$TMPD/s7_cli.wg"
fn main() -> i64 {
    print(json_escape("a\"b\\c"))
    let j = "{\"name\":\"wang\",\"num\":42,\"obj\":{\"k\":1}}"
    print(json_get(j, "name"))
    print(json_get(j, "num"))
    print(json_get(j, "obj"))
    assert(term_width() > 0, "term_width")
    let p = "/tmp/wg_s7_t.txt"
    var ls: [str] = ["l1", "l2", "l3", "l4"]
    assert(fs_write_lines(p, ls), "write_lines")
    let bs = fs_read_bytes(p)
    print_num(len(bs))
    assert(fs_tail(p, 2), "fs_tail")
    let _rm = fs_remove(p)
    return 0
}
EOF
"$WANG_IR" "$TMPD/s7_cli.wg" --target=macos-arm64 -o "$TMPD/s7_cli.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/s7_cli.arm64" >/dev/null 2>&1 || true
WANGC_BIN="${WANGC:-./wangc}"
if [ ! -x "$WANGC_BIN" ]; then WANGC_BIN="$HOME/.local/bin/wangc"; fi
"$WANGC_BIN" build "$TMPD/s7_cli.wg" -o "$TMPD/s7_cli.wc" >/dev/null
WANT_S7='a\"b\\c,wang,42,{"k":1},12,l3,l4,'
for tag in arm64 wc; do
    GOT_S7=$("$TMPD/s7_cli.$tag" | tr '\n' ',')
    test "$GOT_S7" = "$WANT_S7" || fail "s7_cli ($tag) got [$GOT_S7] want [$WANT_S7]"
done
ok

# 57. v0.1.7: Wave 2 CLI shims (fs_is_dir, fs_cwd, time_*, strip_ansi, wgrep_*) + non-braced match arm assign
cat << 'EOF' > "$TMPD/s8_wave2.wg"
enum Color { Red, Green, Blue }
fn main() -> i64 {
    let c = Color::Green
    var hit: i64 = 0
    match c {
        Color::Red => hit = 1,
        Color::Green => hit = 2,
        _ => hit = 3,
    }
    print_num(hit)
    assert(fs_is_dir("examples"), "is_dir")
    assert(!fs_is_dir("examples/fib.wg"), "not_dir")
    assert(str_len(fs_cwd()) > 0, "cwd")
    assert(str_len(time_now_ts()) == 19, "now_ts")
    assert(str_len(time_today()) == 10, "today")
    assert(str_len(time_yesterday()) == 10, "yesterday")
    print(strip_ansi("\x1b[32mok\x1b[0m"))
    let fp = "/tmp/wg_s8_grep.txt"
    let _w = fs_write(fp, "alpha\nbeta wang\ngamma\n")
    let nh = wgrep_auto(fp, "wang")
    print_num(nh)
    let _rm = fs_remove(fp)
    return 0
}
EOF
"$WANG_IR" "$TMPD/s8_wave2.wg" --target=macos-arm64 -o "$TMPD/s8_wave2.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/s8_wave2.arm64" >/dev/null 2>&1 || true
GOT_S8=$("$TMPD/s8_wave2.arm64" | tr '\n' ',')
WANT_S8="2,ok,/tmp/wg_s8_grep.txt:2:beta wang,1,"
test "$GOT_S8" = "$WANT_S8" || fail "s8_wave2 (arm64) got [$GOT_S8] want [$WANT_S8]"
ok

# 58. v0.1.8: auto-synthesized fn main() for fn test_*() files (runs examples/v09_test.wg natively on wang_ir!)
"$WANG_IR" examples/v09_test.wg --target=macos-arm64 -o "$TMPD/v09_test.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/v09_test.arm64" >/dev/null 2>&1 || true
GOT_S9=$("$TMPD/v09_test.arm64" | tr '\n' ',')
WANT_S9="[PASS] test_enum_match,[PASS] test_str_split_and_concat,[PASS] test_math,"
test "$GOT_S9" = "$WANT_S9" || fail "v09_test (arm64) got [$GOT_S9] want [$WANT_S9]"
ok

# 59. v0.1.11: WASM pure-Wang string shims (str_join, str_index_of, str_upper, str_lower, str_repeat, json_escape) + str_to_i64 trim/validate
cat << 'EOF' > "$TMPD/wasm_shims.wg"
fn main() -> i64 {
    assert(str_is_i64(" -42 "), "is_i64")
    assert(!str_is_i64("12abc"), "not_is_i64")
    print_num(str_to_i64(" -123 "))
    print_num(str_to_i64("12abc"))
    print(str_repeat("ab", 3))
    print(path_join("a/b", "c.wg"))
    print(path_ext("a/b/c.wg"))
    print(path_dir("a/b/c.wg"))
    print(path_base("a/b/c.wg"))
    print(json_escape("a\"b\\c"))
    print(json_get("{\"k\":\"v1\"}", "k"))
    print(str_join(["x", "y", "z"], ":"))
    print_num(str_index_of("abcdef", "cd"))
    print_num(str_index_of("abcdef", "zz"))
    print(str_upper("wang 1.11!"))
    print(str_lower("HeLLo-WG"))
    return 0
}
EOF
"$WANG_IR" "$TMPD/wasm_shims.wg" --target=macos-arm64 -o "$TMPD/wasm_shims.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/wasm_shims.arm64" >/dev/null 2>&1 || true
WANT_WS='-123,0,ababab,a/b/c.wg,.wg,a/b,c.wg,a\"b\\c,v1,x:y:z,2,-1,WANG 1.11!,hello-wg,'
GOT_WS_A=$("$TMPD/wasm_shims.arm64" | tr '\n' ',')
test "$GOT_WS_A" = "$WANT_WS" || fail "wasm_shims (arm64) got [$GOT_WS_A] want [$WANT_WS]"
"$WANG_IR" "$TMPD/wasm_shims.wg" --target=wasm -o "$TMPD/wasm_shims.wasm" >/dev/null
if command -v node >/dev/null 2>&1; then
    GOT_WS_W=$(run_wasm "$TMPD/wasm_shims.wasm" | tr '\n' ',')
    test "$GOT_WS_W" = "$WANT_WS" || fail "wasm_shims (wasm) got [$GOT_WS_W] want [$WANT_WS]"
fi
ok

# 60. v0.1.14: native ARM64 execution of examples/v14_test.wg, v17_test.wg, v18_test.wg (30/36 examples native!)
for tf in v14_test v17_test v18_test; do
    "$WANG_IR" "examples/${tf}.wg" --target=macos-arm64 -o "$TMPD/${tf}.arm64" >/dev/null
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/${tf}.arm64" >/dev/null 2>&1 || true
    GOT_TF=$("$TMPD/${tf}.arm64")
    echo "$GOT_TF" | grep -q '^\[PASS\]' || fail "${tf} (arm64) got [$GOT_TF]"
    ! echo "$GOT_TF" | grep -q 'ASSERT FAILED' || fail "${tf} (arm64) assertion failed: [$GOT_TF]"
done
ok

# 61. v0.1.15: optimizer peepholes (BNOT fold, NEG(NEG)/BNOT(BNOT), SUB/BXOR/CMP self-identities, JMP_Z const branch fold)
cat << 'EOF' > "$TMPD/opt_peephole.wg"
fn dbl_neg(x: i64) -> i64 { return -(-x) }
fn dbl_bnot(x: i64) -> i64 { return ~~x }
fn self_ops(x: i64) -> i64 {
    return (x - x) + (x ^ x) + (x == x) + (x <= x) + (x >= x) + (x != x) + (x < x) + (x > x)
}
fn fold_branch(x: i64) -> i64 {
    let k = 10
    if k > 5 { return x + 1 }
    return x + 999
}
fn fold_branch_false(x: i64) -> i64 {
    let k = 2
    if k > 5 { return x + 999 }
    return x + 2
}
fn main() -> i64 {
    print_num(dbl_neg(42))
    print_num(dbl_bnot(77))
    print_num(~0)
    print_num(~5)
    print_num(self_ops(123))
    print_num(fold_branch(10))
    print_num(fold_branch_false(10))
    return 0
}
EOF
DUMP_P=$("$WANG_IR" --dump-ir "$TMPD/opt_peephole.wg")
! echo "$DUMP_P" | grep -q 'jmp_z' || fail "opt_peephole did not fold constant JMP_Z"
! echo "$DUMP_P" | grep -q 'bnot' || fail "opt_peephole did not fold BNOT"
"$WANG_IR" "$TMPD/opt_peephole.wg" --target=macos-arm64 -o "$TMPD/opt_peephole.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/opt_peephole.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/opt_peephole.wg" --target=wasm -o "$TMPD/opt_peephole.wasm" >/dev/null
"$WANGC_BIN" build "$TMPD/opt_peephole.wg" -o "$TMPD/opt_peephole.wc" >/dev/null
WANT_P="42,77,-1,-6,3,11,12,"
for tag in arm64 wc; do
    GOT_P=$("$TMPD/opt_peephole.$tag" | tr '\n' ',')
    test "$GOT_P" = "$WANT_P" || fail "opt_peephole ($tag) got [$GOT_P] want [$WANT_P]"
done
if command -v node >/dev/null 2>&1; then
    GOT_PW=$(run_wasm "$TMPD/opt_peephole.wasm" | tr '\n' ',')
    test "$GOT_PW" = "$WANT_P" || fail "opt_peephole (wasm) got [$GOT_PW] want [$WANT_P]"
fi
ok

# 62. v0.1.16: unreachable block elimination after JMP/RET/EXIT (folded dead branches vanish from IR!)
cat << 'EOF' > "$TMPD/opt_unreach.wg"
fn pick_const(x: i64) -> i64 {
    let k = 10
    if k > 5 { return x + 7 }
    return x + 99999
}
fn dead_after_ret(x: i64) -> i64 {
    return x * 2
    print_num(88888)
    return 77777
}
fn loop_ok(n: i64) -> i64 {
    var s: i64 = 0
    var i: i64 = 0
    while i < n {
        s = s + i
        i = i + 1
    }
    return s
}
fn main() -> i64 {
    print_num(pick_const(3))
    print_num(dead_after_ret(6))
    print_num(loop_ok(10))
    return 0
}
EOF
DUMP_U=$("$WANG_IR" --dump-ir "$TMPD/opt_unreach.wg")
! echo "$DUMP_U" | grep -q '99999' || fail "opt_unreach did not prune folded else branch"
! echo "$DUMP_U" | grep -q '88888' || fail "opt_unreach did not prune print after return"
! echo "$DUMP_U" | grep -q '77777' || fail "opt_unreach did not prune return after return"
"$WANG_IR" "$TMPD/opt_unreach.wg" --target=macos-arm64 -o "$TMPD/opt_unreach.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/opt_unreach.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/opt_unreach.wg" --target=wasm -o "$TMPD/opt_unreach.wasm" >/dev/null
"$WANGC_BIN" build "$TMPD/opt_unreach.wg" -o "$TMPD/opt_unreach.wc" >/dev/null
WANT_U="10,12,45,"
for tag in arm64 wc; do
    GOT_U=$("$TMPD/opt_unreach.$tag" | tr '\n' ',')
    test "$GOT_U" = "$WANT_U" || fail "opt_unreach ($tag) got [$GOT_U] want [$WANT_U]"
done
if command -v node >/dev/null 2>&1; then
    GOT_UW=$(run_wasm "$TMPD/opt_unreach.wasm" | tr '\n' ',')
    test "$GOT_UW" = "$WANT_U" || fail "opt_unreach (wasm) got [$GOT_UW] want [$WANT_U]"
fi
ok

# 63. v0.1.17: ARM64 shift-add/sub MUL strength reduction (x * 3, 5, 7, 9, 10, 15)
cat << 'EOF' > "$TMPD/mul_sr.wg"
fn mul_all(x: i64) -> i64 {
    let a = x * 3
    let b = x * 5
    let c = x * 7
    let d = x * 9
    let e = x * 10
    let f = x * 15
    return a + b + c + d + e + f
}
fn main() -> i64 {
    print_num(mul_all(0))
    print_num(mul_all(1))
    print_num(mul_all(-7))
    print_num(mul_all(12345))
    return 0
}
EOF
"$WANG_IR" "$TMPD/mul_sr.wg" --target=macos-arm64 -o "$TMPD/mul_sr.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/mul_sr.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/mul_sr.wg" --target=wasm -o "$TMPD/mul_sr.wasm" >/dev/null
"$WANGC_BIN" build "$TMPD/mul_sr.wg" -o "$TMPD/mul_sr.wc" >/dev/null
WANT_M="0,49,-343,604905,"
for tag in arm64 wc; do
    GOT_M=$("$TMPD/mul_sr.$tag" | tr '\n' ',')
    test "$GOT_M" = "$WANT_M" || fail "mul_sr ($tag) got [$GOT_M] want [$WANT_M]"
done
if command -v node >/dev/null 2>&1; then
    GOT_MW=$(run_wasm "$TMPD/mul_sr.wasm" | tr '\n' ',')
    test "$GOT_MW" = "$WANT_M" || fail "mul_sr (wasm) got [$GOT_MW] want [$WANT_M]"
fi
ok

# 64. v0.1.18: IEEE-754 f64 foundation on wang_ir (typed_demo, v08_demo, v10_demo, v16_test native!)
cat << 'EOF' > "$TMPD/f64_core.wg"
struct Pt { x: f64, y: f64 }
fn avg2(a: f64, b: f64) -> f64 { return (a + b) / 2.0 }
fn main() -> i64 {
    let m: f64 = avg2(10.0, 25.0)
    print(m)
    print(f64_to_str(3.14))
    let f = str_to_f64("3.5") * 2.0
    print(f == 7.0)
    print(f > 6.5)
    print(f < 6.5)
    var p = Pt { x: 3.0, y: -4.0 }
    p.x = 6.0
    print(p.x + (-p.y))
    print(f"pi={3.5}")
    return 0
}
EOF
"$WANG_IR" "$TMPD/f64_core.wg" --target=macos-arm64 -o "$TMPD/f64_core.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/f64_core.arm64" >/dev/null 2>&1 || true
GOT_F64=$("$TMPD/f64_core.arm64" | tr '\n' ',')
WANT_F64="17.5,3.14,1,1,0,10,pi=3.5,"
test "$GOT_F64" = "$WANT_F64" || fail "f64_core (arm64) got [$GOT_F64] want [$WANT_F64]"
"$WANG_IR" examples/typed_demo.wg --target=macos-arm64 -o "$TMPD/typed_demo.arm64" >/dev/null
"$WANG_IR" examples/v08_demo.wg --target=macos-arm64 -o "$TMPD/v08_demo.arm64" >/dev/null
"$WANG_IR" examples/v10_demo.wg --target=macos-arm64 -o "$TMPD/v10_demo.arm64" >/dev/null
"$WANG_IR" examples/v16_test.wg --target=macos-arm64 -o "$TMPD/v16_test.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/typed_demo.arm64" "$TMPD/v08_demo.arm64" "$TMPD/v10_demo.arm64" >/dev/null 2>&1 || true
GOT_TD=$("$TMPD/typed_demo.arm64" | tr '\n' ',')
echo "$GOT_TD" | grep -q '17.5,30,1,' || fail "typed_demo (arm64) got [$GOT_TD]"
GOT_V08=$("$TMPD/v08_demo.arm64" | tr '\n' ',')
test "$GOT_V08" = "10,95,4,15,halo,wang-v0.8,1,1," || fail "v08_demo (arm64) got [$GOT_V08]"
GOT_V10=$("$TMPD/v10_demo.arm64" | tr '\n' ',')
echo "$GOT_V10" | grep -q 'parts=3,pi=3.14,Wang,' || fail "v10_demo (arm64) got [$GOT_V10]"
ok

# 65. v0.1.19: bool f-string formatting ("true"/"false") + examples/v16_test.wg 100% native
cat << 'EOF' > "$TMPD/bool_fstr.wg"
fn fmt_b(b: bool) -> str { return f"b={b}" }
fn main() -> i64 {
    let ok = true
    let bad = false
    print(f"ok={ok} bad={bad} cmp={1 < 2} not={!ok}")
    print(fmt_b(3 > 5))
    return 0
}
EOF
"$WANG_IR" "$TMPD/bool_fstr.wg" --target=macos-arm64 -o "$TMPD/bool_fstr.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/bool_fstr.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/bool_fstr.wg" --target=wasm -o "$TMPD/bool_fstr.wasm" >/dev/null
WANT_BF="ok=true bad=false cmp=true not=false,b=false,"
GOT_BF=$("$TMPD/bool_fstr.arm64" | tr '\n' ',')
test "$GOT_BF" = "$WANT_BF" || fail "bool_fstr (arm64) got [$GOT_BF] want [$WANT_BF]"
if command -v node >/dev/null 2>&1; then
    GOT_BFW=$(run_wasm "$TMPD/bool_fstr.wasm" | tr '\n' ',')
    test "$GOT_BFW" = "$WANT_BF" || fail "bool_fstr (wasm) got [$GOT_BFW] want [$WANT_BF]"
fi
"$WANG_IR" examples/v16_test.wg --target=macos-arm64 -o "$TMPD/v16_test.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/v16_test.arm64" >/dev/null 2>&1 || true
GOT_V16=$("$TMPD/v16_test.arm64")
! echo "$GOT_V16" | grep -q 'ASSERT FAILED' || fail "v16_test (arm64) failed: [$GOT_V16]"
echo "$GOT_V16" | grep -q '^\[PASS\] test_mod_assign$' || fail "v16_test incomplete: [$GOT_V16]"
ok

# 66. v0.1.20: match guards (x if x > 0 =>, Enum::Variant(v) if v > 10 =>, _ if flag =>) & scrutinee bindings
cat << 'EOF' > "$TMPD/match_guards.wg"
enum Maybe { Some(i64), None }
fn classify(n: i64) -> str {
    return match n {
        x if x < 0 => "neg",
        x if x == 0 => "zero",
        x if x > 100 => "big",
        _ => "pos",
    }
}
fn score(m: Maybe) -> i64 {
    return match m {
        Maybe::Some(v) if v > 10 => v * 2,
        Maybe::Some(v) => v,
        Maybe::None => 0,
    }
}
fn main() -> i64 {
    print(classify(-5))
    print(classify(0))
    print(classify(7))
    print(classify(200))
    print_num(score(Maybe::Some(15)))
    print_num(score(Maybe::Some(4)))
    print_num(score(Maybe::None))
    let flag = 1
    let g = match 9 {
        _ if flag == 0 => 100,
        _ if flag == 1 => 200,
        _ => 300,
    }
    print_num(g)
    return 0
}
EOF
"$WANG_IR" "$TMPD/match_guards.wg" --target=macos-arm64 -o "$TMPD/match_guards.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/match_guards.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/match_guards.wg" --target=wasm -o "$TMPD/match_guards.wasm" >/dev/null
WANT_MG="neg,zero,pos,big,30,4,0,200,"
GOT_MG=$("$TMPD/match_guards.arm64" | tr '\n' ',')
test "$GOT_MG" = "$WANT_MG" || fail "match_guards (arm64) got [$GOT_MG] want [$WANT_MG]"
if command -v node >/dev/null 2>&1; then
    GOT_MGW=$(run_wasm "$TMPD/match_guards.wasm" | tr '\n' ',')
    test "$GOT_MGW" = "$WANT_MG" || fail "match_guards (wasm) got [$GOT_MGW] want [$WANT_MG]"
fi
ok

# 67. v0.1.21: cross-backend IEEE-754 f64 parity (ARM64 + WASM Node + C99)
cat << 'EOF' > "$TMPD/f64_mb.wg"
fn mix(a: f64, b: f64) -> f64 {
    let s = a + b
    let d = a - b
    let p = a * b
    return (s + p - d) / 2.0
}
fn main() -> i64 {
    let r: f64 = mix(10.0, 2.5)
    print_num(r == 15.0)
    print_num(r > 14.5)
    print_num(r >= 15.0)
    print_num(r < 15.0)
    print_num(r <= 15.0)
    print_num(r != 15.0)
    let neg: f64 = -r
    print_num(neg + r == 0.0)
    print_num(10.0 / 4.0 == 2.5)
    return 0
}
EOF
"$WANG_IR" "$TMPD/f64_mb.wg" --target=macos-arm64 -o "$TMPD/f64_mb.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/f64_mb.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/f64_mb.wg" --target=wasm -o "$TMPD/f64_mb.wasm" >/dev/null
"$WANG_IR" "$TMPD/f64_mb.wg" --target=c -o "$TMPD/f64_mb.c" >/dev/null
cc -O2 "$TMPD/f64_mb.c" -o "$TMPD/f64_mb.cbin"
WANT_F64MB="1,1,1,0,1,0,1,1,"
for tag in arm64 cbin; do
    GOT_F64MB=$("$TMPD/f64_mb.$tag" | tr '\n' ',')
    test "$GOT_F64MB" = "$WANT_F64MB" || fail "f64_mb ($tag) got [$GOT_F64MB] want [$WANT_F64MB]"
done
if command -v node >/dev/null 2>&1; then
    GOT_F64MBW=$(run_wasm "$TMPD/f64_mb.wasm" | tr '\n' ',')
    test "$GOT_F64MBW" = "$WANT_F64MB" || fail "f64_mb (wasm) got [$GOT_F64MBW] want [$WANT_F64MB]"
fi
ok

# 68) C99 backend vector/map/string/i64_to_str runtime parity
cat <<'EOF' > "$TMPD/c99_data_rt.wg"
fn main() -> i64 {
    var xs: [i64] = [10, 20, 30]
    push(xs, 40)
    print_num(len(xs))
    print_num(xs[2])
    print_num(pop(xs))
    print_num(len(xs))
    xs[0] = 99
    print_num(xs[0])
    let m = map_new()
    map_set_i64(m, "alpha", 7)
    map_set_i64(m, "beta", 42)
    print_num(map_inc(m, "alpha"))
    print_num(map_get_or(m, "missing", -5))
    print_num(map_has(m, "beta"))
    print_num(map_len(m))
    map_del(m, "beta")
    print_num(map_has(m, "beta"))
    print_num(map_len(m))
    map_set_str(m, "k", "karawang")
    print(map_get_str(m, "k"))
    print_num(len(map_keys(m)))
    print(i64_to_str(-9223372036854775807 - 1))
    print_num(str_index_of("karawangdev", "wang"))
    print_num(str_byte("ABC", 1))
    return 0
}
EOF
"$WANG_IR" "$TMPD/c99_data_rt.wg" --target=macos-arm64 -o "$TMPD/c99_data_rt.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/c99_data_rt.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/c99_data_rt.wg" --target=c -o "$TMPD/c99_data_rt.c" >/dev/null
cc -O2 "$TMPD/c99_data_rt.c" -o "$TMPD/c99_data_rt.cbin"
WANT_C99DRT="4,30,40,3,99,8,-5,1,2,0,1,karawang,2,-9223372036854775808,4,66,"
for tag in arm64 cbin; do
    GOT_C99DRT=$("$TMPD/c99_data_rt.$tag" | tr '\n' ',')
    test "$GOT_C99DRT" = "$WANT_C99DRT" || fail "c99_data_rt ($tag) got [$GOT_C99DRT] want [$WANT_C99DRT]"
done
ok

# 69) fs_count_lines & fs_read_lines edge-case parity (ARM64 SWAR + WgVecI64 regression)
printf "alpha\nbeta\ngamma\n" > "$TMPD/fl_nl.txt"
printf "one\r\ntwo\nthree" > "$TMPD/fl_nonl.txt"
: > "$TMPD/fl_emp.txt"
cat <<EOF > "$TMPD/fs_lines_rt.wg"
fn main() -> i64 {
    print_num(fs_count_lines("$TMPD/fl_nl.txt"))
    print_num(fs_count_lines("$TMPD/fl_nonl.txt"))
    print_num(fs_count_lines("$TMPD/fl_emp.txt"))
    print_num(fs_count_lines("$TMPD/fl_missing_nope.txt"))
    let ls = fs_read_lines("$TMPD/fl_nl.txt")
    print_num(len(ls))
    print(ls[0])
    print(ls[2])
    return 0
}
EOF
"$WANG_IR" "$TMPD/fs_lines_rt.wg" --target=macos-arm64 -o "$TMPD/fs_lines_rt.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/fs_lines_rt.arm64" >/dev/null 2>&1 || true
GOT_FL=$("$TMPD/fs_lines_rt.arm64" | tr '\n' ',')
WANT_FL="3,3,0,-1,3,alpha,gamma,"
test "$GOT_FL" = "$WANT_FL" || fail "fs_lines_rt got [$GOT_FL] want [$WANT_FL]"
ok

# 70) windows-arm64 PE32+ dynamic heap & string runtime structural verification (x18 untouched)
cat <<'EOF' > "$TMPD/wa64_str_rt.wg"
fn main() -> i64 {
    let g = "Hello, " + "Karawang!"
    print(g)
    print_num(str_len(g))
    print_num(g == "Hello, Karawang!")
    print_num(str_contains(g, "raw"))
    return 0
}
EOF
"$WANG_IR" "$TMPD/wa64_str_rt.wg" --target=windows-arm64 -o "$TMPD/wa64_str_rt.exe" >/dev/null
python3 - "$TMPD/wa64_str_rt.exe" <<'PY' || fail "wa64_str_rt structural check failed"
import struct, sys
b = open(sys.argv[1], "rb").read()
assert b[:2] == b"MZ"
pe = struct.unpack_from("<I", b, 60)[0]
assert b[pe:pe+4] == b"PE\0\0"
mach, nsec = struct.unpack_from("<HH", b, pe+4)
assert mach == 0xAA64 and nsec == 3, (hex(mach), nsec)
for sym in [b"ExitProcess", b"GetStdHandle", b"WriteFile", b"GetProcessHeap", b"HeapAlloc"]:
    assert sym in b, f"missing import {sym}"
assert b"Hello, " in b and b"Karawang!" in b
print("wa64_str_rt PE32+ structural check PASS:", len(b), "bytes")
PY
ok

# 71) ARM64 CMP_EQ/NE x, 0; JMP_Z -> CBZ/CBNZ fusion parity
cat <<'EOF' > "$TMPD/cbz_fuse.wg"
fn classify_zero(x: i64) -> i64 {
    if x == 0 { return 100 }
    if x != 0 {
        if 0 == x { return -999 }
        return x + 1
    }
    return -1
}
fn sum_until_zero(n: i64) -> i64 {
    var s: i64 = 0
    var i: i64 = n
    while i != 0 {
        s = s + i
        i = i - 1
    }
    return s
}
fn main() -> i64 {
    print_num(classify_zero(0))
    print_num(classify_zero(7))
    print_num(classify_zero(-4))
    print_num(sum_until_zero(10))
    return 0
}
EOF
"$WANG_IR" "$TMPD/cbz_fuse.wg" --target=macos-arm64 -o "$TMPD/cbz_fuse.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/cbz_fuse.arm64" >/dev/null 2>&1 || true
GOT_CBZ=$("$TMPD/cbz_fuse.arm64" | tr '\n' ',')
WANT_CBZ="100,8,-3,55,"
test "$GOT_CBZ" = "$WANT_CBZ" || fail "cbz_fuse got [$GOT_CBZ] want [$WANT_CBZ]"
ok

# 72) impl struct methods (self typing + dot dispatch) + chained generics + guarded generic match
cat <<'EOF' > "$TMPD/impl_gen_match.wg"
struct Pair { a: i64, b: i64 }
impl Pair {
    fn sum(self) -> i64 { return self.a + self.b }
    fn scale_add(self, k: i64, off: i64) -> i64 { return (self.a + self.b) * k + off }
}
enum Opt[T] { Some(T), None }
fn id[T](x: T) -> T { return x }
fn pick_max[T](a: T, b: T) -> T {
    if a > b { return a }
    return b
}
fn main() -> i64 {
    let p = Pair { a: 10, b: 32 }
    print_num(p.sum())
    print_num(p.scale_add(2, 5))
    print_num(id[i64](pick_max[i64](7, 19)))
    let o1 = Opt[i64]::Some(15)
    match o1 {
        Opt[i64]::Some(v) if v > 10 => print_num(v * 2),
        Opt[i64]::Some(v) => print_num(v),
        Opt[i64]::None => print_num(-1)
    }
    let o2 = Opt[i64]::Some(4)
    match o2 {
        Opt[i64]::Some(v) if v > 10 => print_num(v * 2),
        Opt[i64]::Some(v) => print_num(v),
        Opt[i64]::None => print_num(-1)
    }
    let o3 = Opt[i64]::None
    match o3 {
        Opt[i64]::Some(v) => print_num(v),
        Opt[i64]::None => print_num(-1)
    }
    return 0
}
EOF
"$WANG_IR" "$TMPD/impl_gen_match.wg" --target=macos-arm64 -o "$TMPD/impl_gen_match.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/impl_gen_match.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/impl_gen_match.wg" --target=wasm -o "$TMPD/impl_gen_match.wasm" >/dev/null
WANT_IGM="42,89,19,30,4,-1,"
GOT_IGM=$("$TMPD/impl_gen_match.arm64" | tr '\n' ',')
test "$GOT_IGM" = "$WANT_IGM" || fail "impl_gen_match (arm64) got [$GOT_IGM] want [$WANT_IGM]"
if command -v node >/dev/null 2>&1; then
    GOT_IGMW=$(run_wasm "$TMPD/impl_gen_match.wasm" | tr '\n' ',')
    test "$GOT_IGMW" = "$WANT_IGM" || fail "impl_gen_match (wasm) got [$GOT_IGMW] want [$WANT_IGM]"
fi
ok

# 73) WASM __rt_vec_pop + string slice parity across ARM64 & Node WASM
cat <<'EOF' > "$TMPD/wasm_vec_pop.wg"
fn main() -> i64 {
    var xs: [i64] = [10, 20, 30]
    push(xs, 40)
    print_num(pop(xs))
    print_num(pop(xs))
    print_num(len(xs))
    let s = "karawangdev"
    print(s[4..8])
    return 0
}
EOF
"$WANG_IR" "$TMPD/wasm_vec_pop.wg" --target=macos-arm64 -o "$TMPD/wasm_vec_pop.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/wasm_vec_pop.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/wasm_vec_pop.wg" --target=wasm -o "$TMPD/wasm_vec_pop.wasm" >/dev/null
WANT_WVP="40,30,2,wang,"
GOT_WVP=$("$TMPD/wasm_vec_pop.arm64" | tr '\n' ',')
test "$GOT_WVP" = "$WANT_WVP" || fail "wasm_vec_pop (arm64) got [$GOT_WVP] want [$WANT_WVP]"
if command -v node >/dev/null 2>&1; then
    GOT_WVPW=$(run_wasm "$TMPD/wasm_vec_pop.wasm" | tr '\n' ',')
    test "$GOT_WVPW" = "$WANT_WVP" || fail "wasm_vec_pop (wasm) got [$GOT_WVPW] want [$WANT_WVP]"
fi
ok

# 74) Generic struct impl methods (impl Box[T] { fn get(self) -> T }) across ARM64, WASM & C99
cat <<'EOF' > "$TMPD/gen_impl_box.wg"
struct Box[T] { val: T }
impl Box[T] {
    fn get(self) -> T { return self.val }
    fn make(v: T) -> Box[T] { return Box[T] { val: v } }
}
struct Pair[A, B] { first: A, second: B }
impl Pair[A, B] {
    fn fst(self) -> A { return self.first }
    fn snd(self) -> B { return self.second }
}
fn main() -> i64 {
    let bi = Box[i64]::make(42)
    let bs = Box[str] { val: "karawang" }
    print_num(bi.get())
    print(bs.get())
    let p = Pair[i64, str] { first: 7, second: "wang" }
    print_num(p.fst())
    print(p.snd())
    return 0
}
EOF
"$WANG_IR" "$TMPD/gen_impl_box.wg" --target=macos-arm64 -o "$TMPD/gen_impl_box.arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/gen_impl_box.arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$TMPD/gen_impl_box.wg" --target=wasm -o "$TMPD/gen_impl_box.wasm" >/dev/null
"$WANG_IR" "$TMPD/gen_impl_box.wg" --target=c -o "$TMPD/gen_impl_box.c" >/dev/null
cc -O2 "$TMPD/gen_impl_box.c" -o "$TMPD/gen_impl_box.cbin"
WANT_GIB="42,karawang,7,wang,"
for tag in arm64 cbin; do
    GOT_GIB=$("$TMPD/gen_impl_box.$tag" | tr '\n' ',')
    test "$GOT_GIB" = "$WANT_GIB" || fail "gen_impl_box ($tag) got [$GOT_GIB] want [$WANT_GIB]"
done
if command -v node >/dev/null 2>&1; then
    GOT_GIBW=$(run_wasm "$TMPD/gen_impl_box.wasm" | tr '\n' ',')
    test "$GOT_GIBW" = "$WANT_GIB" || fail "gen_impl_box (wasm) got [$GOT_GIBW] want [$WANT_GIB]"
fi
ok

# v0.1.64: ARM64 NEON 4x2d + USRA.2D shift-reduce parity (on == off == no-opt)
cat << 'EOF' > "$TMPD/neon_sr.wg"
fn xor_add(n: i64, start: i64) -> i64 {
    var acc: i64 = 1234567
    var i: i64 = start
    while i < n { acc = acc ^ (i + (i / 8)); i = i + 1 }
    return acc
}
fn add_xor(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 0
    while i < n { acc = acc + (i ^ (i / 4)); i = i + 1 }
    return acc
}
fn main() -> i64 {
    print_num(xor_add(0, 0))
    print_num(xor_add(7, 0))
    print_num(xor_add(8, 0))
    print_num(xor_add(17, -5))
    print_num(xor_add(1000, 0))
    print_num(add_xor(1000))
    return 0
}
EOF
"$WANG_IR" "$TMPD/neon_sr.wg" --target=macos-arm64 -o "$TMPD/neon_sr.on" >/dev/null
"$WANG_IR" "$TMPD/neon_sr.wg" --target=macos-arm64 --no-neon -o "$TMPD/neon_sr.off" >/dev/null
"$WANG_IR" "$TMPD/neon_sr.wg" --target=macos-arm64 --no-opt -o "$TMPD/neon_sr.noopt" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/neon_sr.on" "$TMPD/neon_sr.off" "$TMPD/neon_sr.noopt" >/dev/null 2>&1 || true
GOT_NSR_ON=$("$TMPD/neon_sr.on" | tr '\n' ',')
GOT_NSR_OFF=$("$TMPD/neon_sr.off" | tr '\n' ',')
GOT_NSR_NOOPT=$("$TMPD/neon_sr.noopt" | tr '\n' ',')
test "$GOT_NSR_ON" = "$GOT_NSR_OFF" || fail "neon_sr on [$GOT_NSR_ON] != off [$GOT_NSR_OFF]"
test "$GOT_NSR_ON" = "$GOT_NSR_NOOPT" || fail "neon_sr on [$GOT_NSR_ON] != noopt [$GOT_NSR_NOOPT]"
ok

# v0.1.65: WASM 12-import FS & stdin host imports + fs_cat/fs_count_lines shims
cat << 'EOF' > "$TMPD/wasm_fs.wg"
fn main() -> i64 {
    let p = "/tmp/wang_ir_wasm_fs_test.txt"
    let _w = fs_write(p, "alpha\nbeta\ngamma\n")
    print_num(fs_exists(p))
    print_num(fs_size(p))
    print_num(fs_count_lines(p))
    let _c = fs_cat(p)
    let _rm = fs_remove(p)
    print_num(fs_exists(p))
    print("stdin=" + str_trim(read_all_stdin()))
    return 0
}
EOF
"$WANG_IR" "$TMPD/wasm_fs.wg" --target=wasm -o "$TMPD/wasm_fs.wasm" >/dev/null
if command -v node >/dev/null 2>&1; then
    GOT_WFS=$(printf "karawang_wasm\n" | node -e '
const fs = require("fs");
const mod = new WebAssembly.Module(fs.readFileSync(process.argv[1]));
if (WebAssembly.Module.imports(mod).length !== 12) process.exit(3);
let mem, alloc;
const readC = p => { const u8 = new Uint8Array(mem.buffer); let i = Number(p), e = i; while (u8[e] !== 0) e++; return new TextDecoder().decode(u8.subarray(i, e)); };
const writeC = s => { const enc = new TextEncoder().encode(s); const ptr = Number(alloc(BigInt(enc.length + 1))); const u8 = new Uint8Array(mem.buffer); u8.set(enc, ptr); u8[ptr + enc.length] = 0; return BigInt(ptr); };
WebAssembly.instantiate(mod, { env: {
  print_i64: v => console.log(v.toString()),
  print_str: (p, l) => console.log(new TextDecoder().decode(new Uint8Array(mem.buffer, p, l))),
  exit: c => process.exit(Number(c)),
  fs_append: (pp, cp) => { fs.appendFileSync(readC(pp), readC(cp)); return 1n; },
  time_ms: () => BigInt(Date.now()),
  env_get: np => writeC(process.env[readC(np)] || ""),
  fs_exists: pp => fs.existsSync(readC(pp)) ? 1n : 0n,
  fs_read: pp => { try { return writeC(fs.readFileSync(readC(pp), "utf8")); } catch { return writeC(""); } },
  fs_write: (pp, cp) => { try { fs.writeFileSync(readC(pp), readC(cp)); return 1n; } catch { return 0n; } },
  fs_remove: pp => { try { fs.unlinkSync(readC(pp)); return 1n; } catch { return 0n; } },
  fs_size: pp => { try { return BigInt(fs.statSync(readC(pp)).size); } catch { return -1n; } },
  read_all_stdin: () => { try { return writeC(fs.readFileSync(0, "utf8")); } catch { return writeC(""); } },
}}).then(inst => { mem = inst.exports.memory; alloc = inst.exports.__w_alloc; if (inst.exports.main() !== 0n) process.exit(4); });
' "$TMPD/wasm_fs.wasm" | tr '\n' ',')
    test "$GOT_WFS" = "1,17,3,alpha,beta,gamma,0,stdin=karawang_wasm," || fail "wasm_fs got [$GOT_WFS]"
fi
ok

# v0.1.66: Real WASI Preview 1 (--target=wasi) runnable directly via node:wasi
cat << 'EOF' > "$TMPD/wasi_full.wg"
fn main() -> i64 {
    let p = "/tmp/wang_ir_wasi_test.txt"
    let _w = fs_write(p, "alpha\nbeta\n")
    let _a = fs_append(p, "gamma\n")
    print_num(fs_exists(p))
    print_num(fs_size(p))
    print_num(fs_count_lines(p))
    let _c = fs_cat(p)
    let _rm = fs_remove(p)
    print_num(fs_exists(p))
    print_num(time_ms() > 1700000000000)
    print("env=" + env_get("KW_WASI"))
    print("stdin=" + str_trim(read_all_stdin()))
    print_num(args_count())
    print("arg1=" + arg(1))
    print("oob=" + arg(99) + "|" + arg(-1))
    return 0
}
EOF
"$WANG_IR" "$TMPD/wasi_full.wg" --target=wasi -o "$TMPD/wasi_full.wasm" >/dev/null
if command -v node >/dev/null 2>&1 && node --input-type=module -e 'import("node:wasi").then(()=>process.exit(0)).catch(()=>process.exit(1))' >/dev/null 2>&1; then
    GOT_WASI=$(printf "karawang_wasi\n" | node --input-type=module -e '
import { WASI } from "node:wasi"; import fs from "node:fs";
const wasi = new WASI({ version: "preview1", args: ["wang_cli", "ok42"], env: { KW_WASI: "mantap" }, preopens: { "/tmp": "/tmp" } });
const mod = new WebAssembly.Module(fs.readFileSync(process.argv[1]));
const inst = await WebAssembly.instantiate(mod, wasi.getImportObject());
wasi.start(inst);
' "$TMPD/wasi_full.wasm" 2>/dev/null | tr '\n' ',')
    test "$GOT_WASI" = "1,17,3,alpha,beta,gamma,0,1,env=mantap,stdin=karawang_wasi,2,arg1=ok42,oob=|," || fail "wasi_full got [$GOT_WASI]"
fi
ok

# v0.1.70: WASM/WASI tombstone map_del parity (delete, miss, re-insert, rehash across tombstones)
cat << 'EOF' > "$TMPD/wmap_del.wg"
fn main() -> i64 {
    let m = map_new()
    map_set_i64(m, "a", 10); map_set_i64(m, "b", 20); map_set_i64(m, "c", 30)
    print_num(map_len(m)); print_num(map_del(m, "b")); print_num(map_del(m, "missing"))
    print_num(map_len(m)); print_num(map_has(m, "b")); print_num(len(map_keys(m)))
    map_set_i64(m, "b", 99); print_num(map_get_i64(m, "b")); print_num(map_len(m))
    var i: i64 = 0
    while i < 40 {
        let k = "k" + i64_to_str(i)
        map_set_i64(m, k, i)
        if i % 2 == 0 { let _d = map_del(m, k) }
        i = i + 1
    }
    print_num(map_len(m)); print_num(map_has(m, "k0")); print_num(map_get_i64(m, "k39"))
    return 0
}
EOF
"$WANG_IR" "$TMPD/wmap_del.wg" --target=wasm -o "$TMPD/wmap_del.wasm" >/dev/null
"$WANG_IR" "$TMPD/wmap_del.wg" --target=wasi -o "$TMPD/wmap_del_wasi.wasm" >/dev/null
if command -v node >/dev/null 2>&1; then
    GOT_WMD=$(run_wasm "$TMPD/wmap_del.wasm" | tr '\n' ',')
    test "$GOT_WMD" = "3,1,0,2,0,2,99,3,23,0,39," || fail "wmap_del wasm got [$GOT_WMD]"
fi
if command -v node >/dev/null 2>&1 && node --input-type=module -e 'import("node:wasi").then(()=>process.exit(0)).catch(()=>process.exit(1))' >/dev/null 2>&1; then
    GOT_WMDW=$(node --input-type=module -e '
import { WASI } from "node:wasi"; import fs from "node:fs";
const wasi = new WASI({ version: "preview1" });
const inst = await WebAssembly.instantiate(new WebAssembly.Module(fs.readFileSync(process.argv[1])), wasi.getImportObject());
wasi.start(inst);
' "$TMPD/wmap_del_wasi.wasm" 2>/dev/null | tr '\n' ',')
    test "$GOT_WMDW" = "3,1,0,2,0,2,99,3,23,0,39," || fail "wmap_del wasi got [$GOT_WMDW]"
fi
ok

# v0.1.75: Pure-Wang RFC 8259 JSON parser/builder/serializer (std/json.wg) across ARM64, C99, WASM, WASI
REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"$WANG_IR" "$REPO_ROOT/tests/json_test.wg" -o "$TMPD/jtest_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/jtest_arm64" >/dev/null 2>&1 || true
test "$("$TMPD/jtest_arm64")" = "JSON_TEST_ALL_PASS" || fail "std_json arm64 failed"
"$WANG_IR" "$REPO_ROOT/tests/json_test.wg" --target=c -o "$TMPD/jtest_c.c" >/dev/null
cc -O2 "$TMPD/jtest_c.c" -o "$TMPD/jtest_c"
test "$("$TMPD/jtest_c")" = "JSON_TEST_ALL_PASS" || fail "std_json c99 failed"
"$WANG_IR" "$REPO_ROOT/tests/json_test.wg" --target=wasm -o "$TMPD/jtest.wasm" >/dev/null
"$WANG_IR" "$REPO_ROOT/tests/json_test.wg" --target=wasi -o "$TMPD/jtest_wasi.wasm" >/dev/null
if command -v node >/dev/null 2>&1; then
    test "$(run_wasm "$TMPD/jtest.wasm")" = "JSON_TEST_ALL_PASS" || fail "std_json wasm failed"
fi
if command -v node >/dev/null 2>&1 && node --input-type=module -e 'import("node:wasi").then(()=>process.exit(0)).catch(()=>process.exit(1))' >/dev/null 2>&1; then
    GOT_JW=$(node --input-type=module -e '
import { WASI } from "node:wasi"; import fs from "node:fs";
const wasi = new WASI({ version: "preview1" });
const inst = await WebAssembly.instantiate(new WebAssembly.Module(fs.readFileSync(process.argv[1])), wasi.getImportObject());
wasi.start(inst);
' "$TMPD/jtest_wasi.wasm" 2>/dev/null)
    test "$GOT_JW" = "JSON_TEST_ALL_PASS" || fail "std_json wasi got [$GOT_JW]"
fi
ok

# v0.1.76: Pure-Wang linear-time Thompson NFA regex (std/regex.wg) across ARM64, C99, WASM, WASI
"$WANG_IR" "$REPO_ROOT/tests/regex_test.wg" -o "$TMPD/rxtest_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/rxtest_arm64" >/dev/null 2>&1 || true
test "$("$TMPD/rxtest_arm64")" = "REGEX_TEST_ALL_PASS" || fail "std_regex arm64 failed"
"$WANG_IR" "$REPO_ROOT/tests/regex_test.wg" --target=c -o "$TMPD/rxtest_c.c" >/dev/null
cc -O2 "$TMPD/rxtest_c.c" -o "$TMPD/rxtest_c"
test "$("$TMPD/rxtest_c")" = "REGEX_TEST_ALL_PASS" || fail "std_regex c99 failed"
"$WANG_IR" "$REPO_ROOT/tests/regex_test.wg" --target=wasm -o "$TMPD/rxtest.wasm" >/dev/null
"$WANG_IR" "$REPO_ROOT/tests/regex_test.wg" --target=wasi -o "$TMPD/rxtest_wasi.wasm" >/dev/null
if command -v node >/dev/null 2>&1; then
    test "$(run_wasm "$TMPD/rxtest.wasm")" = "REGEX_TEST_ALL_PASS" || fail "std_regex wasm failed"
fi
if command -v node >/dev/null 2>&1 && node --input-type=module -e 'import("node:wasi").then(()=>process.exit(0)).catch(()=>process.exit(1))' >/dev/null 2>&1; then
    GOT_RXW=$(node --input-type=module -e '
import { WASI } from "node:wasi"; import fs from "node:fs";
const wasi = new WASI({ version: "preview1" });
const inst = await WebAssembly.instantiate(new WebAssembly.Module(fs.readFileSync(process.argv[1])), wasi.getImportObject());
wasi.start(inst);
' "$TMPD/rxtest_wasi.wasm" 2>/dev/null)
    test "$GOT_RXW" = "REGEX_TEST_ALL_PASS" || fail "std_regex wasi got [$GOT_RXW]"
fi
ok

# v0.1.77: Native TCP sockets + pure-Wang HTTP/1.1 client (std/http.wg) against live loopback server
"$WANG_IR" "$REPO_ROOT/tests/http_test.wg" -o "$TMPD/htest_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/htest_arm64" >/dev/null 2>&1 || true
"$WANG_IR" "$REPO_ROOT/tests/http_test.wg" --target=c -o "$TMPD/htest_c.c" >/dev/null
cc -O2 "$TMPD/htest_c.c" -o "$TMPD/htest_c"
python3 - "$TMPD/htest_arm64" "$TMPD/htest_c" << 'PYEOF'
import http.server, subprocess, sys, threading
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path == "/ping":
            b = b"pong-wang"
            self.send_response(200); self.send_header("X-Wang", "wave11")
            self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
        elif self.path == "/chunked":
            self.send_response(200); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
            for ch in (b"hello-", b"chunked-", b"world"):
                self.wfile.write(f"{len(ch):x}\r\n".encode() + ch + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
        else:
            b = b"nope"
            self.send_response(404); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        body = b"ECHO:" + self.rfile.read(n)
        self.send_response(201); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
srv = http.server.HTTPServer(("127.0.0.1", 0), H)
port = str(srv.server_address[1])
t = threading.Thread(target=srv.serve_forever, daemon=True); t.start()
try:
    for binp in sys.argv[1:]:
        out = subprocess.check_output([binp, port], text=True).strip()
        assert out == "HTTP_TEST_ALL_PASS", f"{binp} got {out!r}"
finally:
    srv.shutdown()
PYEOF
ok

# v0.1.81: Scoped arena memory (arena_mark / arena_reset / arena_used) — 100K iterations O(1) flat
"$WANG_IR" "$REPO_ROOT/tests/arena_test.wg" -o "$TMPD/atest_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/atest_arm64" >/dev/null 2>&1 || true
GOT_AR=$("$TMPD/atest_arm64")
echo "$GOT_AR" | grep -q "^ARENA_SCOPE_100K_FLAT_PASS" || fail "arena_test arm64 got [$GOT_AR]"
ok

# v0.1.170: opt_arena_reset_fn def_alloc soundness lock (string-accumulating loops via std/str.wg & std/table.wg)
"$WANG_IR" "$REPO_ROOT/tests/table_test.wg" -o "$TMPD/tbl_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/tbl_arm64" >/dev/null 2>&1 || true
GOT_TB=$("$TMPD/tbl_arm64")
echo "$GOT_TB" | grep -q "^TABLE_TEST_ALL_PASS" || fail "table_test arm64 got [$GOT_TB]"
ok

# v0.1.177: opt_arena_reset_fn multi-backedge (continue) soundness lock via std/ini.wg
"$WANG_IR" "$REPO_ROOT/tests/ini_test.wg" -o "$TMPD/ini_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/ini_arm64" >/dev/null 2>&1 || true
GOT_IN=$("$TMPD/ini_arm64")
echo "$GOT_IN" | grep -q "^INI_TEST_ALL_PASS" || fail "ini_test arm64 got [$GOT_IN]"
ok

# v0.1.178: Automatic mixed i64/f64 promotion across ARM64 & WASM
cat <<'EOF' > "$TMPD/mix_f64.wg"
fn main() -> i64 {
    let n = 8
    let a = n * 1.0
    let b = 2.5 + 1
    let c = 10 - 2.5
    let d = 9 / 2.0
    assert(a == 8.0 && b == 3.5 && c == 7.5 && d == 4.5, "arith")
    assert(3 < 3.5 && 4.0 == 4 && 5 != 4.5, "cmp")
    print("MIXED_F64_ALL_PASS")
    return 0
}
EOF
"$WANG_IR" "$TMPD/mix_f64.wg" -o "$TMPD/mix_arm64" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/mix_arm64" >/dev/null 2>&1 || true
"$TMPD/mix_arm64" | grep -q "^MIXED_F64_ALL_PASS" || fail "mix_f64 arm64"
"$WANG_IR" "$TMPD/mix_f64.wg" --target=wasm -o "$TMPD/mix.wasm" >/dev/null
run_wasm "$TMPD/mix.wasm" | grep -q "^MIXED_F64_ALL_PASS" || fail "mix_f64 wasm"
ok

echo "PASS: $PASS/$PASS Wang Linear IR parity tests passed (CTFE/SROA/Auto-Memo/NEON-128/x64-RA + multi-inline/DFE/LICM/unroll/MADD/CSEL/TST/coalesce + struct/enum/match/defer + GVN-CSE + bitwise + str_starts/ends/eq + args12/print + syntax_parity + ops_phase1 + phase2_compound + phase3_try_import + fn_ptr_lambda + generics_mono + win_arm64_x64_rt + s5_ergo + s6_shims + s7_cli + s8_wave2 + v09_auto_test + wasm_shims + v14_v17_v18_tests + opt_peephole + opt_unreach + mul_sr + f64_core + bool_fstr_v16 + match_guards + f64_multi_backend + c99_data_rt + fs_lines_rt + wa64_str_rt + cbz_fuse + impl_gen_match + wasm_vec_pop + gen_impl_box + neon_sr + wasm_fs + wasi_preview1 + wmap_del + std_json_rfc8259 + std_regex_nfa + net_tcp_http + arena_scope + fs_append/time_ms/env_get + ARM64/Linux/WinARM64/WinX64/JIT/WASM/WASI/x86_64/C99)."
