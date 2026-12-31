#!/bin/sh
# Comprehensive zero-cc ARM64 Mach-O backend test suite (macOS arm64 only)
set -eu

if [ "$(uname -s)" != "Darwin" ] || [ "$(uname -m)" != "arm64" ]; then
    echo "Skipping ARM64 Mach-O tests (not macOS arm64)"
    exit 0
fi

WANG_ARM64="${1:-/tmp/wang_arm64_test}"
TMPD=$(mktemp -d /tmp/wang_arm64_suite_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

if [ ! -x "$WANG_ARM64" ]; then
    ./wangc build --strip tools/wang_ir.wg -o "$WANG_ARM64"
    codesign --force --sign - "$WANG_ARM64" >/dev/null 2>&1 || true
fi

PASS=0
fail() { echo "FAIL: $1" >&2; exit 1; }
ok() { PASS=$((PASS + 1)); }

# 1. Unmodified examples/hello.wg
"$WANG_ARM64" examples/hello.wg -o "$TMPD/hello" >/dev/null
"$TMPD/hello" > "$TMPD/hello.out"
test "$(wc -l < "$TMPD/hello.out" | tr -d ' ')" = "4" || fail "hello line count"
grep -q "Answer verified." "$TMPD/hello.out" || fail "hello content"
ok

# 2. Unmodified examples/fib.wg (recursive fn + nested add + print_num)
"$WANG_ARM64" examples/fib.wg -o "$TMPD/fib" >/dev/null
test "$("$TMPD/fib")" = "102334155" || fail "fib(40)"
ok

# 3. Control flow: if / else if / else, while, for .., for ..=, break, continue, compound ops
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
    print_num(s) // 0+1+2+4+5+6+7 = 25

    var p: i64 = 1
    for j in 1..=5 {
        p *= j
    }
    print_num(p) // 120

    var w: i64 = 0
    var acc: i64 = 100
    while w < 10 {
        w += 1
        if w % 2 == 0 { continue }
        if w > 5 { break }
        acc -= w
    }
    print_num(acc) // 100 - 1 - 3 - 5 = 91
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/ctrl.wg" -o "$TMPD/ctrl" >/dev/null
OUT=$("$TMPD/ctrl" | tr '\n' ',')
test "$OUT" = "-1,0,1,25,120,91," || fail "ctrl got: $OUT"
ok

# 4. Precedence, unary, short-circuit, hex, underscores, compound /= %=
cat << 'EOF' > "$TMPD/expr.wg"
fn main() -> i64 {
    print_num(2 + 3 * 4)            // 14
    print_num((2 + 3) * 4)          // 20
    print_num(10 - 3 - 2)           // 5
    print_num(20 / 4 / 2)           // 2
    print_num(17 % 5)               // 2
    print_num(-(-7))                // 7
    print_num(!0)                   // 1
    print_num(!42)                  // 0
    var d: i64 = 0
    if d != 0 && 10 / d > 1 {
        print_num(999)
    } else {
        print_num(111)              // 111 (short-circuit prevented trap)
    }
    if true || 10 / d > 1 {
        print_num(222)              // 222
    }
    var n: i64 = 0x100
    n += 1_000
    n /= 10
    n %= 100
    print_num(n)                    // (256+1000)/10 % 100 = 125 % 100 = 25
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/expr.wg" -o "$TMPD/expr" >/dev/null
OUT=$("$TMPD/expr" | tr '\n' ',')
test "$OUT" = "14,20,5,2,2,7,1,0,111,222,25," || fail "expr got: $OUT"
ok

# 5. 8-arg function call, forward call (main before helpers), mutual recursion, >12 locals
cat << 'EOF' > "$TMPD/fns.wg"
fn main() -> i64 {
    let r = sum8(1, 2, 3, 4, 5, 6, 7, 8)
    print_num(r) // 36
    print_num(is_even(10))
    print_num(is_even(11))
    print_num(many_locals())
    return r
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

fn many_locals() -> i64 {
    let v1 = 1
    let v2 = 2
    let v3 = 3
    let v4 = 4
    let v5 = 5
    let v6 = 6
    let v7 = 7
    let v8 = 8
    let v9 = 9
    let v10 = 10
    let v11 = 11
    let v12 = 12
    let v13 = 13
    let v14 = 14
    return v1 + v2 + v3 + v4 + v5 + v6 + v7 + v8 + v9 + v10 + v11 + v12 + v13 + v14
}
EOF
"$WANG_ARM64" "$TMPD/fns.wg" -o "$TMPD/fns" >/dev/null
RC=0
"$TMPD/fns" > "$TMPD/fns.out" || RC=$?
OUT=$(tr '\n' ',' < "$TMPD/fns.out")
test "$OUT" = "36,1,0,105," || fail "fns got: $OUT"
test "$RC" -eq 36 || fail "fns exit code: $RC"
ok

# 6. 64-bit integer limits, negatives, escapes, eprint
cat << 'EOF' > "$TMPD/limits.wg"
fn main() -> i64 {
    print_num(0)
    print_num(-42)
    print_num(9223372036854775807)
    print_num(-9223372036854775807 - 1)
    print("tab\there \"ok\" \\done")
    eprint("stderr_ok")
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/limits.wg" -o "$TMPD/limits" >/dev/null
"$TMPD/limits" > "$TMPD/limits.out" 2> "$TMPD/limits.err"
OUT=$(tr '\n' '|' < "$TMPD/limits.out")
EXPECTED='0|-42|9223372036854775807|-9223372036854775808|tab	here "ok" \done|'
test "$OUT" = "$EXPECTED" || fail "limits got: $OUT"
test "$(cat "$TMPD/limits.err")" = "stderr_ok" || fail "eprint got: $(cat "$TMPD/limits.err")"
ok

# 7. Dynamic Mach-O > 16 KB image (exceeds old fixed 16384B page!)
{
    echo "fn main() {"
    i=0
    while [ "$i" -lt 1000 ]; do
        echo "    print(\"line_padding_payload_0123456789\")"
        i=$((i + 1))
    done
    echo "    print(\"dynamic_page_ok\")"
    echo "}"
} > "$TMPD/big.wg"
"$WANG_ARM64" "$TMPD/big.wg" -o "$TMPD/big" >/dev/null
BIG_SZ=$(stat -f%z "$TMPD/big")
test "$BIG_SZ" -gt 16384 || fail "expected > 16KB image, got $BIG_SZ"
"$TMPD/big" | tail -n 1 | grep -q "dynamic_page_ok" || fail "big output"
ok

# 8. Zero-libc syscall runtime: mmap arena, argv, str_*, i64_to_str, fs_*
cat << 'EOF' > "$TMPD/rt.wg"
fn greet(name: str) -> str {
    return "hi, " + name + "!"
}

fn main() -> i64 {
    print_num(args_count())
    let a1 = arg(1)
    print(greet(a1))
    print_num(str_len(a1))
    print_num(str_byte(a1, 0))
    print_num(str_byte(a1, 99))
    print(str_slice(a1, 1, 4))
    print_num(str_contains("karawangdev", "wang"))
    print_num(str_contains("karawangdev", "rust"))
    print_num(str_starts_with("wang_arm64", "wang"))
    print_num(str_ends_with("wang_arm64", "arm64"))
    print_num(a1 == "wang")
    print_num(a1 != "kara")
    print("num=" + i64_to_str(-42) + ":" + i64_to_str(0))
    let path = "/tmp/wg_arm64_suite_rt.txt"
    let wok = fs_write(path, "hello_zero_libc")
    print_num(wok)
    print_num(fs_exists(path))
    print_num(fs_size(path))
    print(fs_read(path))
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/rt.wg" -o "$TMPD/rt" >/dev/null
rm -f /tmp/wg_arm64_suite_rt.txt
OUT=$("$TMPD/rt" wang | tr '\n' '|')
rm -f /tmp/wg_arm64_suite_rt.txt
EXPECTED='2|hi, wang!|4|119|0|ang|1|0|1|1|1|1|num=-42:0|1|1|15|hello_zero_libc|'
test "$OUT" = "$EXPECTED" || fail "rt got: $OUT"
ok

# 9. String literal ==/!= without explicit str_* calls (auto-enables rt)
cat << 'EOF' > "$TMPD/streq_only.wg"
fn main() -> i64 {
    if "a" == "a" && "a" != "b" {
        print("streq_auto_ok")
    }
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/streq_only.wg" -o "$TMPD/streq_only" >/dev/null
"$TMPD/streq_only" | grep -q "streq_auto_ok" || fail "streq_only"
ok

# 10. Self tail-call optimization (2M-deep recursion without stack overflow)
cat << 'EOF' > "$TMPD/tco.wg"
fn sum_tail(n: i64, acc: i64) -> i64 {
    if n <= 0 {
        return acc
    }
    return sum_tail(n - 1, acc + n)
}
fn main() -> i64 {
    print_num(sum_tail(2000000, 0))
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/tco.wg" -o "$TMPD/tco" >/dev/null
test "$("$TMPD/tco")" = "2000001000000" || fail "tco"
ok

# 11. Shrink-wrapped binary-accumulator edge cases (negative, 0, 1, 2, 3, custom K/A/B) + frameless leaf
cat << 'EOF' > "$TMPD/binacc.wg"
fn f(n: i64) -> i64 {
    if n <= 1 { return n }
    return f(n - 1) + f(n - 2)
}
fn g(n: i64) -> i64 {
    if n <= 2 { return n }
    return g(n - 2) + g(n - 3)
}
fn add2(a: i64, b: i64) -> i64 {
    return a + b
}
fn main() -> i64 {
    print_num(f(-5))
    print_num(f(0))
    print_num(f(1))
    print_num(f(2))
    print_num(f(3))
    print_num(f(10))
    print_num(g(6))     // g(4)+g(3) = (g(2)+g(1))+(g(1)+g(0)) = 3+1 = 4
    print_num(add2(19, 23))
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/binacc.wg" -o "$TMPD/binacc" >/dev/null
OUT=$("$TMPD/binacc" | tr '\n' ',')
test "$OUT" = "-5,0,1,1,2,55,4,42," || fail "binacc got: $OUT"
ok

# 12. Signed-exact strength reduction (*2, *3, *4/8/16, /2, %2, %2==0) on negative & positive i64
cat << 'EOF' > "$TMPD/sred.wg"
fn main() -> i64 {
    var a: i64 = -5
    print_num(a / 2)   // -2
    print_num(a % 2)   // -1
    print_num(a * 2)   // -10
    print_num(a * 3)   // -15
    print_num(a * 4)   // -20
    print_num(a * 8)   // -40
    var b: i64 = -4
    print_num(b / 2)   // -2
    print_num(b % 2)   // 0
    if a % 2 == 0 { print_num(99) } else { print_num(11) }  // 11
    if b % 2 == 0 { print_num(22) } else { print_num(99) }  // 22
    if a % 2 != 0 { print_num(33) } else { print_num(99) }  // 33
    a += 10
    print_num(a)       // 5
    a -= 3
    print_num(a)       // 2
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/sred.wg" -o "$TMPD/sred" >/dev/null
OUT=$("$TMPD/sred" | tr '\n' ',')
test "$OUT" = "-2,-1,-10,-15,-20,-40,-2,0,11,22,33,5,2," || fail "sred got: $OUT"
ok

# 13. Branchless CSEL/CSINC + loop rotation + pos_var invalidation safety
cat << 'EOF' > "$TMPD/csel.wg"
fn steps(n: i64) -> i64 {
    var x: i64 = n
    var c: i64 = 0
    while x > 1 {
        if x % 2 == 0 {
            x = x / 2
        } else {
            x = x * 3 + 1
        }
        c += 1
    }
    return c
}
fn neg_guard(n: i64) -> i64 {
    var x: i64 = n
    var r: i64 = 0
    while x > 1 {
        x = -5
        if x % 2 == 0 {
            r = x / 2
        } else {
            r = x / 2
        }
    }
    return r
}
fn main() -> i64 {
    print_num(steps(1))       // 0
    print_num(steps(27))      // 111
    print_num(neg_guard(10))  // -2 (pos_var invalidated before CSEL!)
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/csel.wg" -o "$TMPD/csel" >/dev/null
OUT=$("$TMPD/csel" | tr '\n' ',')
test "$OUT" = "0,111,-2," || fail "csel got: $OUT"
ok

# 14. Euclid tail-call loop, SMULH signed-exact magic div/mod (pos/neg/limits), pinned main() >8 locals
cat << 'EOF' > "$TMPD/magic_gcd.wg"
fn gcd(a: i64, b: i64) -> i64 {
    if b == 0 { return a }
    return gcd(b, a % b)
}
fn main() -> i64 {
    print_num(gcd(0, 5))
    print_num(gcd(48, 18))
    print_num(gcd(1071, 462))
    print_num(-123456789 / 10)
    print_num(-123456789 % 10)
    print_num(-123456789 / 100)
    print_num(-123456789 % 100)
    print_num(123456789 / 1000)
    print_num(123456789 % 1000)
    print_num(-9223372036854775807 % 1000000007)
    print_num(-9223372036854775807 % 2147483647)
    print_num(9223372036854775807 % 998244353)
    var a1 = 1
    var a2 = 2
    var a3 = 3
    var a4 = 4
    var a5 = 5
    var a6 = 6
    var a7 = 7
    var a8 = 8
    var a9 = 9
    var a10 = 10
    print_num(a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10)
    var x: i64 = 123456789
    var sum: i64 = 0
    for i in 0..1000 {
        x = (x * 1103515245 + 12345) % 2147483647
        sum = (sum + x) % 1000000007
    }
    print_num(sum)
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/magic_gcd.wg" -o "$TMPD/magic_gcd" >/dev/null
OUT=$("$TMPD/magic_gcd" | tr '\n' ',')
EXP_LCG=$(python3 -c 'x=123456789; s=0
for _ in range(1000):
    x=(x*1103515245+12345)%2147483647
    s=(s+x)%1000000007
print(s)')
EXP_M1=$(python3 -c 'n=-9223372036854775807; d=1000000007; print(-((-n)%d))')
EXP_M2=$(python3 -c 'n=-9223372036854775807; d=2147483647; print(-((-n)%d))')
EXP_M3=$(python3 -c 'print(9223372036854775807%998244353)')
EXPECTED="5,6,21,-12345678,-9,-1234567,-89,123456,789,$EXP_M1,$EXP_M2,$EXP_M3,55,$EXP_LCG,"
test "$OUT" = "$EXPECTED" || fail "magic_gcd got: $OUT want: $EXPECTED"
ok

# 15. Dynamic arrays [i64] / [str] (mmap arena, cap doubling, OOB guard) + in-memory --jit
cat << 'EOF' > "$TMPD/vecs.wg"
fn sum_vec(v: [i64]) -> i64 {
    var s: i64 = 0
    for i in 0..len(v) { s += v[i] }
    return s
}
fn main() -> i64 {
    var a: [i64] = []
    for i in 1..=30 { push(a, i) }
    print_num(len(a))
    print_num(sum_vec(a))
    a[0] = 100
    print_num(a[0])
    print_num(a[999])
    var w: [str] = []
    push(w, "NEKAT")
    push(w, "JIT")
    print(w[0] + "_" + w[1])
    w[1] = "ARRAY"
    print(w[1])
    return 42
}
EOF
"$WANG_ARM64" "$TMPD/vecs.wg" -o "$TMPD/vecs" >/dev/null
RC=0; "$TMPD/vecs" > "$TMPD/vecs.out" || RC=$?
test "$RC" -eq 42 || fail "vecs exit: $RC"
OUT=$(tr '\n' '|' < "$TMPD/vecs.out")
test "$OUT" = "30|465|100|0|NEKAT_JIT|ARRAY|" || fail "vecs got: $OUT"
JRC=0; "$WANG_ARM64" "$TMPD/vecs.wg" --jit > "$TMPD/vecs_j.out" || JRC=$?
test "$JRC" -eq 42 || fail "vecs --jit exit: $JRC"
JOUT=$(tr '\n' '|' < "$TMPD/vecs_j.out")
test "$JOUT" = "30|465|100|0|NEKAT_JIT|ARRAY|" || fail "vecs --jit got: $JOUT"
ok

# 16. Zero-cc FNV-1a Hash Map (rehash >100 keys, map_inc, get_or, has, len, str values) + --jit
cat << 'EOF' > "$TMPD/map.wg"
fn main() -> i64 {
    let m = map_new()
    for i in 0..100 {
        let k = "k_" + i64_to_str(i)
        map_set_i64(m, k, i * 3)
    }
    print_num(map_len(m))
    print_num(map_get_i64(m, "k_0"))
    print_num(map_get_i64(m, "k_42"))
    print_num(map_get_i64(m, "k_99"))
    print_num(map_has(m, "k_42"))
    print_num(map_has(m, "nope"))
    print_num(map_get_or(m, "nope", 777))
    print_num(map_inc(m, "hits"))
    print_num(map_inc(m, "hits"))
    print_num(map_get_i64(m, "hits"))
    print_num(map_len(m))
    map_set_str(m, "lang", "wang_jit")
    print(map_get_str(m, "lang"))
    print("miss=[" + map_get_str(m, "missing") + "]")
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/map.wg" -o "$TMPD/map" >/dev/null
OUT=$("$TMPD/map" | tr '\n' '|')
EXP_MAP="100|0|126|297|1|0|777|1|2|2|101|wang_jit|miss=[]|"
test "$OUT" = "$EXP_MAP" || fail "map got: $OUT want: $EXP_MAP"
JOUT=$("$WANG_ARM64" "$TMPD/map.wg" --jit | tr '\n' '|')
test "$JOUT" = "$EXP_MAP" || fail "map --jit got: $JOUT want: $EXP_MAP"
ok

# 17. One-shot --eval and live interactive MAP_JIT --repl
test "$("$WANG_ARM64" --eval "6 * 7 + 100")" = "142" || fail "eval math"
test "$("$WANG_ARM64" --eval 'print("eval_ok")')" = "eval_ok" || fail "eval print"
ROUT=$(printf 'fn sq(x: i64) -> i64 {\nreturn x * x\n}\nsq(12)\nsq(9) + 19\n:q\n' | "$WANG_ARM64" --repl)
echo "$ROUT" | grep -q "144" || fail "repl sq(12): $ROUT"
echo "$ROUT" | grep -q "100" || fail "repl sq(9)+19: $ROUT"
ok

# 18. Zero-cc map_keys + str_split + read_all_stdin (real wcount tool running via --jit!)
cat << 'EOF' > "$TMPD/wcount_jit.wg"
fn main() -> i64 {
    let raw = read_all_stdin()
    let lines = str_split(raw, "\n")
    let counts = map_new()
    for i in 0..len(lines) {
        let line = lines[i]
        if str_len(line) > 0 {
            let _c = map_inc(counts, line)
        }
    }
    let keys = map_keys(counts)
    print_num(len(keys))
    for i in 0..len(keys) {
        let k = keys[i]
        print(k + "=" + i64_to_str(map_get_i64(counts, k)))
    }
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/wcount_jit.wg" -o "$TMPD/wcount_jit" >/dev/null
WCOUT=$(printf 'wang\nkara\nwang\nwang\nnumbawang\nkara\n' | "$TMPD/wcount_jit" | sort | tr '\n' '|')
test "$WCOUT" = "3|kara=2|numbawang=1|wang=3|" || fail "wcount_jit got: $WCOUT"
WCJOUT=$(printf 'wang\nkara\nwang\nwang\nnumbawang\nkara\n' | "$WANG_ARM64" "$TMPD/wcount_jit.wg" --jit | sort | tr '\n' '|')
test "$WCJOUT" = "3|kara=2|numbawang=1|wang=3|" || fail "wcount_jit --jit got: $WCJOUT"
ok

# 19. SWAR str_contains edge cases + loop arena reset + escaping safety + i64_to_str UMULH
cat << 'EOF' > "$TMPD/swar_arena.wg"
fn main() -> i64 {
    let hay = "01234567abcdef999xyz_karawang_end"
    print_num(str_contains(hay, ""))
    print_num(str_contains(hay, "012"))
    print_num(str_contains(hay, "7ab"))
    print_num(str_contains(hay, "999"))
    print_num(str_contains(hay, "end"))
    print_num(str_contains(hay, "zzz"))
    print_num(str_contains(str_slice(hay, 1, 20), "999"))
    print_num(str_contains(str_slice(hay, 1, 20), "karawang"))
    print(i64_to_str(0))
    print(i64_to_str(-42))
    print(i64_to_str(9223372036854775807))
    var acc: i64 = 0
    for i in 0..350000 {
        let s = str_cat("prefix_", i64_to_str(i))
        acc += str_len(s)
        if str_contains(s, "777") { acc += 1 }
    }
    print_num(acc)
    var last = ""
    for i in 0..5 {
        let t = str_cat("keep_", i64_to_str(i))
        last = t
    }
    print(last)
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/swar_arena.wg" -o "$TMPD/swar_arena" >/dev/null
SAOUT=$("$TMPD/swar_arena" | tr '\n' '|')
EXP_ACC=$(python3 -c 'a=0
for i in range(350000):
    s=f"prefix_{i}"
    a+=len(s)
    if "777" in s: a+=1
print(a)')
EXP_SA="1|1|1|1|1|0|1|0|0|-42|9223372036854775807|$EXP_ACC|keep_4|"
test "$SAOUT" = "$EXP_SA" || fail "swar_arena got: $SAOUT want: $EXP_SA"
ok

# 20. Zero-cc str_trim, str_upper/lower, str_index_of, sort_i64, sort_str + sorted wcount --jit
cat << 'EOF' > "$TMPD/sort_str_ops.wg"
fn main() -> i64 {
    print("[" + str_trim("  \t hello wang \r\n ") + "]")
    print("[" + str_trim("   ") + "]")
    print(str_upper("KaRaWaNg!123"))
    print(str_lower("KaRaWaNg!123"))
    print_num(str_index_of("karawang_jit", ""))
    print_num(str_index_of("karawang_jit", "wang"))
    print_num(str_index_of("karawang_jit", "nope"))
    var nums: [i64] = []
    push(nums, 42); push(nums, -7); push(nums, 100); push(nums, 0); push(nums, -99); push(nums, 13)
    let _sn = sort_i64(nums)
    for i in 0..len(nums) { print_num(nums[i]) }
    var words: [str] = []
    push(words, "wang"); push(words, "kara"); push(words, "alpha"); push(words, "numbawang"); push(words, "beta")
    let sorted = sort_str(words)
    for i in 0..len(sorted) { print(sorted[i]) }
    var tot: i64 = 0
    for i in 0..60000 {
        let p = str_split("a,b,c,d,e,f,g,h", ",")
        tot += len(p)
    }
    print_num(tot)
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/sort_str_ops.wg" -o "$TMPD/sort_str_ops" >/dev/null
SSOUT=$("$TMPD/sort_str_ops" | tr '\n' '|')
EXP_SS="[hello wang]|[]|KARAWANG!123|karawang!123|0|4|-1|-99|-7|0|13|42|100|alpha|beta|kara|numbawang|wang|480000|"
test "$SSOUT" = "$EXP_SS" || fail "sort_str_ops got: $SSOUT want: $EXP_SS"
SSJOUT=$("$WANG_ARM64" "$TMPD/sort_str_ops.wg" --jit | tr '\n' '|')
test "$SSJOUT" = "$EXP_SS" || fail "sort_str_ops --jit got: $SSJOUT want: $EXP_SS"
ok

# 21. Zero-cc LSD Radix Sort (pos/neg/INT64_MIN/INT64_MAX, >64 elems) + v[0] + v[n-1] parser fix
cat << 'EOF' > "$TMPD/radix_test.wg"
fn main() -> i64 {
    var v: [i64] = []
    var x: i64 = 123456789
    for i in 0..500 {
        x = (x * 1103515245 + 12345) % 2147483647
        if i % 2 == 0 {
            push(v, x)
        } else {
            push(v, 0 - x)
        }
    }
    push(v, -9223372036854775807)
    push(v, 9223372036854775807)
    let _s = sort_i64(v)
    var sorted_ok: i64 = 1
    for i in 1..len(v) {
        if v[i] < v[i - 1] { sorted_ok = 0 }
    }
    print_num(sorted_ok)
    print_num(v[0] + v[len(v) - 1])
    print_num(v[0])
    print_num(v[501])
    print("[" + str_trim("  zero_copy_tail") + "]")
    print("[" + str_slice("0123456789", 4, 99) + "]")
    return 0
}
EOF
"$WANG_ARM64" "$TMPD/radix_test.wg" -o "$TMPD/radix_test" >/dev/null
RTOUT=$("$TMPD/radix_test" | tr '\n' '|')
EXP_RT="1|0|-9223372036854775807|9223372036854775807|[zero_copy_tail]|[456789]|"
test "$RTOUT" = "$EXP_RT" || fail "radix_test got: $RTOUT want: $EXP_RT"
ok

# v0.1.148: 3-backend parity lock on zero-cc ARM64 (bytes_v2/v3, jparse*/jpath, OS CSPRNG rand_bytes + uuid_v4, std/math.wg)
for suite in "bytes_v2_test:BYTES_V2_TEST_ALL_PASS" "color_test:COLOR_TEST_ALL_PASS" "duration_test:DURATION_TEST_ALL_PASS" "flags_test:FLAGS_TEST_ALL_PASS" "glob_test:GLOB_TEST_ALL_PASS" "jparse_test:JPARSE_TEST_ALL_PASS" "rand_test:RAND_TEST_ALL_PASS" "retry_test:RETRY_TEST_ALL_PASS" "size_test:SIZE_TEST_ALL_PASS" "math_test:MATH_TEST_ALL_PASS" "str_test:STR_TEST_ALL_PASS" "table_test:TABLE_TEST_ALL_PASS" "stats_test:STATS_TEST_ALL_PASS" "set_test:SET_TEST_ALL_PASS" "hex_test:HEX_TEST_ALL_PASS" "heap_test:HEAP_TEST_ALL_PASS" "ini_test:INI_TEST_ALL_PASS" "bit_test:BIT_TEST_ALL_PASS" "sort_test:SORT_TEST_ALL_PASS" "queue_test:QUEUE_TEST_ALL_PASS"; do
    sname="${suite%%:*}"
    sexp="${suite##*:}"
    "$WANG_ARM64" "tests/${sname}.wg" -o "$TMPD/${sname}" >/dev/null
    codesign --force --sign - "$TMPD/${sname}" >/dev/null 2>&1 || true
    "$TMPD/${sname}" | grep -q "^${sexp}$" || fail "${sname} ARM64 failed"
    ok
done

echo "ARM64 zero-cc backend tests: $PASS/$PASS PASS"
