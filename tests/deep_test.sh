#!/bin/sh
set -eu

WANGC="${1:-./wangc}"
TMPD="$(mktemp -d)"
trap 'rm -rf "$TMPD"' EXIT

# 1. bytes_v2 & jparse regressions (wangc C99 backend)
"$WANGC" build --strip tests/bytes_v2_test.wg -o "$TMPD/bytes_v2"
"$TMPD/bytes_v2" | grep -q "BYTES_V2_TEST_ALL_PASS"

"$WANGC" build --strip tests/jparse_test.wg -o "$TMPD/jparse"
"$TMPD/jparse" | grep -q "JPARSE_TEST_ALL_PASS"

# 2. Static effect inference (wangc check --effects [--json])
cat <<'EOF' > "$TMPD/eff.wg"
fn add1(x: i64) -> i64 { return x + 1 }
fn pure_top(a: i64) -> i64 { return add1(a) }
fn read_leaf(p: str) -> str { return fs_read(p) }
fn impure_top(p: str) -> str { return read_leaf(p) }
fn main() {
    let r = pure_top(1)
    print(i64_to_str(r))
}
EOF
EFF_TXT="$("$WANGC" check --effects "$TMPD/eff.wg")"
echo "$EFF_TXT" | grep -q "pure_top	pure"
echo "$EFF_TXT" | grep -q "impure_top	Fs"
echo "$EFF_TXT" | grep -q "main	Stdio"
EFF_JSON="$("$WANGC" check --effects --json "$TMPD/eff.wg")"
echo "$EFF_JSON" | grep -q '"name":"pure_top","pure":true'
echo "$EFF_JSON" | grep -q '"name":"impure_top","pure":false,"effects":\["Fs"\]'

# 3. Content-addressed build cache (--cache)
"$WANGC" build --cache "$TMPD/eff.wg" -o "$TMPD/c1"
"$WANGC" build --cache "$TMPD/eff.wg" -o "$TMPD/c2"
test "$("$TMPD/c2")" = "2"

# 4. Built-in bench harness & diagnostic explainer
BENCH_JSON="$("$WANGC" bench --warmup=1 --runs=3 --json "$TMPD/eff.wg")"
echo "$BENCH_JSON" | grep -q '"median_ms":'
echo "$BENCH_JSON" | grep -q '"binary_bytes":'
"$WANGC" explain W0303 | grep -q "W0303"

# 5. Compiler correctness regressions (c_fix_hex, fn()[i], json_escape, map_del, len(expr), match arms, enum builtin payloads)
"$WANGC" test examples/v15_test.wg | grep -q "Passed 4/4 tests."
"$WANGC" test examples/v18_test.wg | grep -q "Passed 3/3 tests."
"$WANGC" test examples/v20_test.wg | grep -q "Passed 3/3 tests."
"$WANGC" build --strip examples/wjq.wg -o "$TMPD/wjq"
test "$(echo '{"a":{"b":"ok"}}' | "$TMPD/wjq" a.b)" = "ok"

# 6. json_quote RFC-8259 control-char escaping
cat <<'EOF' > "$TMPD/jq_ctrl.wg"
fn main() {
    let q = json_quote("a\x01b\x1fc")
    assert(q == "\"a\\u0001b\\u001fc\"", "json_quote ctrl escape")
    print("JQ_CTRL_OK")
}
EOF
"$WANGC" run "$TMPD/jq_ctrl.wg" | grep -q "JQ_CTRL_OK"

# 7. Omitted return-type inference (str, [str], bool)
cat <<'EOF' > "$TMPD/ret_inf.wg"
fn greet(n: str) { return "hi " + n }
fn is_ok() { return true }
fn main() {
    assert(greet("Wang") == "hi Wang", "inferred str return")
    assert(is_ok(), "inferred bool return")
    print("RET_INF_OK")
}
EOF
"$WANGC" run "$TMPD/ret_inf.wg" | grep -q "RET_INF_OK"

# 8. Pure-Wang CSPRNG CLI (examples/wrand.wg)
"$WANGC" build --strip examples/wrand.wg -o "$TMPD/wrand"
test "$(echo "$("$TMPD/wrand" uuid 2)" | wc -l | tr -d ' ')" = "2"
test "$(echo "$("$TMPD/wrand" hex 16)" | wc -c | tr -d ' ')" = "33"
test "$(echo "$("$TMPD/wrand" token 24)" | wc -c | tr -d ' ')" = "33"
RV="$("$TMPD/wrand" int -50 -10)"
test "$RV" -ge -50 && test "$RV" -lt -10

# 9. str_is_i64/f64 whitespace, pop(), len(arr[i]), and args_pos() -- end-of-flags
cat <<'EOF' > "$TMPD/v165.wg"
fn main() {
    assert(str_is_i64(" -42 "), "str_is_i64 trim")
    assert(!str_is_i64("12abc"), "str_is_i64 bad")
    assert(str_is_f64("3.14"), "str_is_f64 ok")
    assert(str_is_f64(" -1.5e-2 "), "str_is_f64 sci")
    assert(!str_is_f64("3.14x"), "str_is_f64 bad")
    var xs = [10, 20, 30]
    let last = pop(xs)
    assert(last == 30 && len(xs) == 2, "pop i64")
    var ss = ["alpha", "beta"]
    assert(len(ss[0]) == 5, "len(ss[0])")
    assert(pop(ss) == "beta" && len(ss) == 1, "pop str")
    let pos = args_pos()
    assert(len(pos) == 2 && pos[0] == "-50" && pos[1] == "-10", "args_pos --")
    print("V165_ALL_PASS")
}
EOF
"$WANGC" build --strip "$TMPD/v165.wg" -o "$TMPD/v165"
"$TMPD/v165" -- -50 -10 | grep -q "V165_ALL_PASS"

# 10. v09/v11/v14/v16/v17 regression tests (all 8/8 examples/*test*.wg pass!)
"$WANGC" test examples/v09_test.wg | grep -q "Passed 3/3"
"$WANGC" test examples/v11_test.wg | grep -q "Passed 4/4"
"$WANGC" test examples/v14_test.wg | grep -q "Passed 5/5"
"$WANGC" test examples/v16_test.wg | grep -q "Passed 4/4"
"$WANGC" test examples/v17_test.wg | grep -q "Passed 3/3"

# 11. Polymorphic print(i64|f64|bool|str) showcase demos
"$WANGC" build --strip examples/typed_demo.wg -o "$TMPD/typed_demo"
"$TMPD/typed_demo" | grep -q "17.5"
"$TMPD/typed_demo" | grep -q "^true$"
"$WANGC" build --strip examples/v08_demo.wg -o "$TMPD/v08_demo"
"$TMPD/v08_demo" | grep -q "^95$"
"$WANGC" build --strip examples/v09_demo.wg -o "$TMPD/v09_demo"
"$TMPD/v09_demo" | grep -q "^status=OK$"

# 12. Mixed i64/f64 arithmetic & let inference (10 - 2.5 -> f64)
cat <<'EOF' > "$TMPD/mix_f64.wg"
fn main() {
    let n = 8
    let a = n * 1.0
    let b = 2.5 + 1
    let c = 10 - 2.5
    let d = 9 / 2.0
    assert(a == 8.0 && b == 3.5 && c == 7.5 && d == 4.5, "mix arith")
    assert(3 < 3.5 && 4.0 == 4 && 5 != 4.5, "mix cmp")
    print("MIXED_F64_ALL_PASS")
}
EOF
"$WANGC" build --strip "$TMPD/mix_f64.wg" -o "$TMPD/mix_f64"
"$TMPD/mix_f64" | grep -q "^MIXED_F64_ALL_PASS$"

# 13. wcsv pure-Wang CLI (std/csv + std/table + std/str + std/stats)
printf 'name,score\nWang,100\nKara,90\nNusa,80\nSilo,90\n' > "$TMPD/s.csv"
"$WANGC" build --strip examples/wcsv.wg -o "$TMPD/wcsv"
"$TMPD/wcsv" table "$TMPD/s.csv" | grep -q '^+------+-------+$'
"$TMPD/wcsv" table "$TMPD/s.csv" --md | grep -q '^|------|--'
"$TMPD/wcsv" stats "$TMPD/s.csv" 1 | grep -q '^mean=90$'
"$TMPD/wcsv" stats "$TMPD/s.csv" 1 | grep -q '^p50=90$'

echo "DEEP_SUITE_ALL_PASS"
