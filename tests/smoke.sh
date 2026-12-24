#!/bin/sh
set -eu

echo "[1/100] wangc --version..."
./wangc --version | grep -q "wangc 2.6.0"

echo "[2/100] wangc doctor..."
./wangc doctor | grep -q "cc"

echo "[3/100] wangc check entry examples..."
for f in examples/hello.wg examples/ansi_cli.wg examples/wgrep.wg examples/wcount.wg examples/wfind.wg examples/fib.wg examples/typed_demo.wg examples/v08_demo.wg examples/v09_demo.wg examples/v10_demo.wg examples/wcsv.wg; do
    ./wangc check "$f" | grep -q "OK:"
done

echo "[4/100] wangc run examples/hello.wg..."
./wangc run examples/hello.wg | grep -q "Answer verified."

echo "[5/100] wangc run examples/ansi_cli.wg (\\x1b ANSI escape)..."
./wangc run examples/ansi_cli.wg | grep -q "OK"

echo "[6/100] wangc build & run examples/wgrep.wg (file & recursive dir)..."
./wangc build examples/wgrep.wg -o wgrep
./wgrep "Answer" examples/hello.wg | grep -q "Answer verified."
./wgrep "ANSI" examples | grep -q "ansi_cli.wg"
rm -f wgrep

echo "[7/100] wangc build & run examples/wcount.wg..."
./wangc build examples/wcount.wg -o wcount
./wcount examples/hello.wg | grep -q "^12 "
rm -f wcount

echo "[8/100] wangc build & run examples/wfind.wg..."
./wangc build examples/wfind.wg -o wfind
./wfind examples | grep -q "examples/hello.wg"
rm -f wfind

echo "[9/100] wangc build examples/fib.wg..."
./wangc build examples/fib.wg -o fib
test -x fib
rm -f fib

echo "[10/100] wangc run examples/typed_demo.wg..."
OUT=$(./wangc run examples/typed_demo.wg)
echo "$OUT" | grep -q "Hello, Wang!"
echo "$OUT" | grep -q "17.5"
echo "$OUT" | grep -q "^30$"
echo "$OUT" | grep -q "^true$"

echo "[11/100] wangc run examples/v08_demo.wg..."
OUT8=$(./wangc run examples/v08_demo.wg)
echo "$OUT8" | grep -q "^10$"
echo "$OUT8" | grep -q "^95$"
echo "$OUT8" | grep -q "^4$"
echo "$OUT8" | grep -q "^15$"
echo "$OUT8" | grep -q "^halo$"
echo "$OUT8" | grep -q "^wang-v0.8$"
echo "$OUT8" | grep -q "^true$"

echo "[12/100] wangc run examples/v09_demo.wg (enum, match, str_split, str+)..."
OUT9=$(./wangc run examples/v09_demo.wg)
echo "$OUT9" | grep -q "^status=OK$"
echo "$OUT9" | grep -q "^3$"
echo "$OUT9" | grep -q "^item: beta$"

echo "[13/100] wangc test examples/v09_test.wg..."
./wangc test examples/v09_test.wg | grep -q "3/3 tests passed!"

echo "[14/100] wangc run examples/v10_demo.wg (fs_read, str_sub, i64_to_str, f64_to_str)..."
OUT10=$(./wangc run examples/v10_demo.wg)
echo "$OUT10" | grep -q "^parts=3$"
echo "$OUT10" | grep -q "^pi=3.14$"
echo "$OUT10" | grep -q "^Wang$"

echo "[15/100] wangc init + wang.toml zero-arg check/run/test..."
rm -rf /tmp/wang_proj_test
./wangc init /tmp/wang_proj_test | grep -q "Initialized"
WANGC="$(pwd)/wangc"
(cd /tmp/wang_proj_test && "$WANGC" check | grep -q "OK: src/main.wg")
(cd /tmp/wang_proj_test && "$WANGC" run | grep -q "Hello, Wang!")
(cd /tmp/wang_proj_test && "$WANGC" test tests/main_test.wg | grep -q "1/1 tests passed!")
rm -rf /tmp/wang_proj_test

echo "[16/100] wangc fmt (--check & in-place)..."
printf 'fn main() {\nprint("hi")\n}\n' > /tmp/wang_unfmt.wg
if ./wangc fmt --check /tmp/wang_unfmt.wg 2>/dev/null; then
    echo "expected fmt --check to fail on unformatted file"
    exit 1
fi
./wangc fmt /tmp/wang_unfmt.wg | grep -q "Formatted:"
./wangc fmt --check /tmp/wang_unfmt.wg
rm -f /tmp/wang_unfmt.wg

echo "[17/100] Testing W0102 & W0201 diagnostics..."
printf 'fn main() {\n    print("\\xZZ")\n}\n' > /tmp/wang_bad_esc.wg
./wangc check /tmp/wang_bad_esc.wg 2>&1 | grep -q "W0102"
printf 'fn main() {\n    print("oops")\n' > /tmp/wang_bad_brace.wg
./wangc check /tmp/wang_bad_brace.wg 2>&1 | grep -q "W0201"
rm -f /tmp/wang_bad_esc.wg /tmp/wang_bad_brace.wg

echo "[18/100] Testing W0301-W0304 diagnostics..."
printf 'fn main() {\n    let x: i64 = "nope"\n}\n' > /tmp/wang_t1.wg
./wangc check /tmp/wang_t1.wg 2>&1 | grep -q "W0301"
printf 'fn main() {\n    print(missing_var)\n}\n' > /tmp/wang_t2.wg
./wangc check /tmp/wang_t2.wg 2>&1 | grep -q "W0302"
printf 'fn add(a: i64, b: i64) -> i64 { return a + b }\nfn main() { print(add(1)) }\n' > /tmp/wang_t3.wg
./wangc check /tmp/wang_t3.wg 2>&1 | grep -q "W0303"
printf 'fn main() {\n    let x = 1\n    x = 2\n}\n' > /tmp/wang_t4.wg
./wangc check /tmp/wang_t4.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    break\n}\n' > /tmp/wang_t5.wg
./wangc check /tmp/wang_t5.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    let xs = [1, 2]\n    push(xs, 3)\n}\n' > /tmp/wang_t6.wg
./wangc check /tmp/wang_t6.wg 2>&1 | grep -q "W0304"
rm -f /tmp/wang_t1.wg /tmp/wang_t2.wg /tmp/wang_t3.wg /tmp/wang_t4.wg /tmp/wang_t5.wg /tmp/wang_t6.wg

echo "[19/100] Testing W0305 non-exhaustive match diagnostic..."
printf 'enum E { A, B }\nfn main() {\n    let x = E::A\n    match x { E::A => print("a") }\n}\n' > /tmp/wang_t7.wg
./wangc check /tmp/wang_t7.wg 2>&1 | grep -q "W0305"
rm -f /tmp/wang_t7.wg

echo "[20/100] Testing W0202 missing import diagnostic..."
printf 'import "./no_such_module.wg"\nfn main() {}\n' > /tmp/wang_bad_imp.wg
./wangc check /tmp/wang_bad_imp.wg 2>&1 | grep -q "W0202"
rm -f /tmp/wang_bad_imp.wg

echo "[21/100] Checking wangc fmt --check on all examples/*.wg..."
for f in examples/*.wg; do
    ./wangc fmt --check "$f"
done

echo "[22/100] wangc test examples/v11_test.wg (map, parse, json, time, proc_run)..."
./wangc test examples/v11_test.wg | grep -q "4/4 tests passed!"

echo "[23/100] wangc run examples/wcsv.wg (pure-Wang CSV aggregator)..."
OUTCSV=$(./wangc run examples/wcsv.wg)
echo "$OUTCSV" | grep -q "^items=3$"
echo "$OUTCSV" | grep -q '"kopi":35000'
echo "$OUTCSV" | grep -q '"teh":18000'

echo "[24/100] Testing W0306 missing return diagnostic..."
printf 'fn maybe(x: i64) -> i64 {\n    if x > 0 {\n        return 1\n    }\n}\nfn main() {}\n' > /tmp/wang_ret.wg
./wangc check /tmp/wang_ret.wg 2>&1 | grep -q "W0306"
rm -f /tmp/wang_ret.wg

echo "[25/100] Testing exhaustive if/else & match return passes..."
printf 'enum E { A, B }\nfn f(e: E) -> i64 {\n    match e {\n        E::A => return 1,\n        E::B => return 2,\n    }\n}\nfn main() { print(f(E::B)) }\n' > /tmp/wang_ret_ok.wg
./wangc run /tmp/wang_ret_ok.wg | grep -q "^2$"
rm -f /tmp/wang_ret_ok.wg

echo "[26/100] Testing wangc fmt ignores braces inside /* ... */ block comments..."
printf 'fn main() {\n    /* {\n    fake brace\n    */\n    print("ok")\n}\n' > /tmp/wang_bc.wg
./wangc fmt --check /tmp/wang_bc.wg
rm -f /tmp/wang_bc.wg

echo "[27/100] wangc test examples/v14_test.wg (inference, pure fs_count_lines, JSON, parse, proc_exec)..."
./wangc test examples/v14_test.wg | grep -q "5/5 tests passed!"

echo "[28/100] Verifying pure fs_count_lines has no stdout side effect..."
printf 'fn main() {\n    let n = fs_count_lines("examples/hello.wg")\n    assert(n == 12, "bad count")\n}\n' > /tmp/wang_pure.wg
test -z "$(./wangc run /tmp/wang_pure.wg)"
rm -f /tmp/wang_pure.wg

echo "[29/100] wangc test examples/v15_test.wg (compound assign, fs_find_files, json_escape, bounds)..."
./wangc test examples/v15_test.wg | grep -q "4/4 tests passed!"

echo "[30/100] Verifying pure fs_find_files has no stdout side effect..."
printf 'fn main() {\n    let fs = fs_find_files("examples")\n    assert(len(fs) >= 5, "too few")\n}\n' > /tmp/wang_ff_pure.wg
test -z "$(./wangc run /tmp/wang_ff_pure.wg)"
rm -f /tmp/wang_ff_pure.wg

echo "[31/100] Testing compound assign W0304 immutability check..."
printf 'fn main() {\n    let x = 1\n    x += 2\n}\n' > /tmp/wang_imp_mut.wg
./wangc check /tmp/wang_imp_mut.wg 2>&1 | grep -q "W0304"
rm -f /tmp/wang_imp_mut.wg

echo "[32/100] Testing wangc check --json (valid & error JSON)..."
./wangc check --json examples/hello.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["diagnostics"]==[]'
printf 'fn main() {\n    let x: i64 = "bad"\n}\n' > /tmp/wang_jerr.wg
set +e
JOUT=$(./wangc check --json /tmp/wang_jerr.wg)
JRC=$?
set -e
test "$JRC" -ne 0
echo "$JOUT" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and len(d["diagnostics"])==1 and d["diagnostics"][0]["code"]=="W0301" and d["diagnostics"][0]["line"]==2'
rm -f /tmp/wang_jerr.wg

echo "[33/100] Testing array bounds checking (out-of-range & negative index)..."
printf 'fn main() {\n    let xs = [1, 2]\n    print(xs[5])\n}\n' > /tmp/wang_oob1.wg
if ./wangc run /tmp/wang_oob1.wg 2>/tmp/wang_oob1.err; then
    echo "expected out-of-bounds read to fail"
    exit 1
fi
grep -q "out of bounds" /tmp/wang_oob1.err
printf 'fn main() {\n    let xs = [1, 2]\n    print(xs[-1])\n}\n' > /tmp/wang_oob2.wg
if ./wangc run /tmp/wang_oob2.wg 2>/tmp/wang_oob2.err; then
    echo "expected negative index read to fail"
    exit 1
fi
grep -q "out of bounds" /tmp/wang_oob2.err
rm -f /tmp/wang_oob1.wg /tmp/wang_oob1.err /tmp/wang_oob2.wg /tmp/wang_oob2.err

echo "[34/100] Testing llms.txt & SKILL.md exist and remain compact..."
test -f llms.txt && test -f SKILL.md
test "$(wc -l < llms.txt)" -le 120
test "$(wc -l < SKILL.md)" -le 120

echo "[35/100] wangc test examples/v16_test.wg (f-strings, str_join, fs_read_lines, %=)..."
./wangc test examples/v16_test.wg | grep -q "4/4 tests passed!"

echo "[36/100] Verifying pure fs_read_lines has no stdout side effect..."
printf 'fn main() {\n    let ls = fs_read_lines("examples/hello.wg")\n    assert(len(ls) == 12, "bad count")\n}\n' > /tmp/wang_rl_pure.wg
test -z "$(./wangc run /tmp/wang_rl_pure.wg)"
rm -f /tmp/wang_rl_pure.wg

echo "[37/100] Testing f-string type check & empty interpolation diagnostics..."
printf 'struct P { x: i64 }\nfn main() {\n    let p = P { x: 1 }\n    print(f"{p}")\n}\n' > /tmp/wang_fbad1.wg
./wangc check /tmp/wang_fbad1.wg 2>&1 | grep -q "W0301"
printf 'fn main() {\n    print(f"{}")\n}\n' > /tmp/wang_fbad2.wg
./wangc check /tmp/wang_fbad2.wg 2>&1 | grep -q "W0201"
rm -f /tmp/wang_fbad1.wg /tmp/wang_fbad2.wg

echo "[38/100] Testing f-string with nested string literal..."
printf 'fn main() {\n    print(f"n={len("hello")}")\n}\n' > /tmp/wang_fnest.wg
./wangc run /tmp/wang_fnest.wg | grep -q "^n=5$"
rm -f /tmp/wang_fnest.wg

echo "[39/100] Testing %= immutability check (W0304)..."
printf 'fn main() {\n    let x = 9\n    x %%= 4\n}\n' > /tmp/wang_mimm.wg
./wangc check /tmp/wang_mimm.wg 2>&1 | grep -q "W0304"
rm -f /tmp/wang_mimm.wg

echo "[40/100] wangc test examples/v17_test.wg (map_keys, pop, fs_write_lines)..."
./wangc test examples/v17_test.wg | grep -q "3/3 tests passed!"
rm -f /tmp/wang_v17_lines.txt

echo "[41/100] wangc test --json examples/v17_test.wg (all pass JSON)..."
./wangc test --json examples/v17_test.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["passed"]==3 and d["failed"]==0 and len(d["tests"])==3'
rm -f /tmp/wang_v17_lines.txt

echo "[42/100] Testing wangc test --json continues after failure..."
printf 'fn test_first_fails() {\n    assert(false, "boom")\n}\nfn test_second_passes() {\n    assert(true, "ok")\n}\n' > /tmp/wang_tjfail.wg
set +e
TJOUT=$(./wangc test --json /tmp/wang_tjfail.wg)
TJRC=$?
set -e
test "$TJRC" -ne 0
echo "$TJOUT" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["passed"]==1 and d["failed"]==1 and d["tests"][0]["ok"] is False and d["tests"][0]["message"]=="boom" and d["tests"][1]["ok"] is True'
rm -f /tmp/wang_tjfail.wg

echo "[43/100] Testing pop() W0304 immutability & empty array safety..."
printf 'fn main() {\n    let xs = [1, 2]\n    print(pop(xs))\n}\n' > /tmp/wang_pop_imm.wg
./wangc check /tmp/wang_pop_imm.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    var xs: [i64] = []\n    print(pop(xs))\n}\n' > /tmp/wang_pop_emp.wg
if ./wangc run /tmp/wang_pop_emp.wg 2>/tmp/wang_pop_emp.err; then
    echo "expected pop() on empty array to fail"
    exit 1
fi
grep -q "empty array" /tmp/wang_pop_emp.err
rm -f /tmp/wang_pop_imm.wg /tmp/wang_pop_emp.wg /tmp/wang_pop_emp.err

echo "[44/100] Testing map_keys & fs_write_lines type checks (W0301)..."
printf 'fn main() {\n    let _k = map_keys("bad")\n}\n' > /tmp/wang_mk_bad.wg
./wangc check /tmp/wang_mk_bad.wg 2>&1 | grep -q "W0301"
printf 'fn main() {\n    let _ok = fs_write_lines("/tmp/x.txt", [1, 2])\n}\n' > /tmp/wang_fwl_bad.wg
./wangc check /tmp/wang_fwl_bad.wg 2>&1 | grep -q "W0301"
rm -f /tmp/wang_mk_bad.wg /tmp/wang_fwl_bad.wg

echo "[45/100] wangc test examples/v18_test.wg (str_upper/lower/index_of, fs_mkdir/remove, map_del)..."
./wangc test examples/v18_test.wg | grep -q "3/3 tests passed!"

echo "[46/100] wangc outline (text & --json compact signatures)..."
./wangc outline examples/v09_demo.wg | grep -q "enum "
./wangc outline examples/v09_demo.wg | grep -q "fn main() -> i64"
./wangc outline --json examples/typed_demo.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert "structs" in d and "enums" in d and any(f["name"]=="main" for f in d["fns"])'

echo "[47/100] Testing wangc outline --json on invalid file reports diagnostics JSON..."
printf 'fn bad(x: i64) -> i64 {\n    return "oops"\n}\n' > /tmp/wang_out_bad.wg
set +e
OLOUT=$(./wangc outline --json /tmp/wang_out_bad.wg)
OLRC=$?
set -e
test "$OLRC" -ne 0
echo "$OLOUT" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="W0301"'
rm -f /tmp/wang_out_bad.wg

echo "[48/100] Testing map_del/str_index_of/fs_remove type checks (W0301)..."
printf 'fn main() {\n    let _b = map_del("x", "k")\n}\n' > /tmp/wang_md_bad.wg
./wangc check /tmp/wang_md_bad.wg 2>&1 | grep -q "W0301"
printf 'fn main() {\n    let _i = str_index_of("abc", 123)\n}\n' > /tmp/wang_si_bad.wg
./wangc check /tmp/wang_si_bad.wg 2>&1 | grep -q "W0301"
printf 'fn main() {\n    let _r = fs_remove(123)\n}\n' > /tmp/wang_fr_bad.wg
./wangc check /tmp/wang_fr_bad.wg 2>&1 | grep -q "W0301"
rm -f /tmp/wang_md_bad.wg /tmp/wang_si_bad.wg /tmp/wang_fr_bad.wg

echo "[49/100] Testing arena allocator across heavy string loop..."
printf 'fn main() {\n    var acc = ""\n    for i in 0..5000 {\n        acc = str_upper(f"item-{i}")\n    }\n    assert(acc == "ITEM-4999", "arena loop failed")\n}\n' > /tmp/wang_arena.wg
./wangc run /tmp/wang_arena.wg
rm -f /tmp/wang_arena.wg

echo "[50/100] Testing safe i64 division/modulo by zero..."
printf 'fn main() {\n    let z = 0\n    print(10 / z)\n}\n' > /tmp/wang_div0.wg
if ./wangc run /tmp/wang_div0.wg 2>/tmp/wang_div0.err; then
    echo "expected division by zero to fail"
    exit 1
fi
grep -q "division by zero" /tmp/wang_div0.err
printf 'fn main() {\n    let z = 0\n    print(10 %% z)\n}\n' > /tmp/wang_mod0.wg
if ./wangc run /tmp/wang_mod0.wg 2>/tmp/wang_mod0.err; then
    echo "expected modulo by zero to fail"
    exit 1
fi
grep -q "modulo by zero" /tmp/wang_mod0.err
rm -f /tmp/wang_div0.wg /tmp/wang_div0.err /tmp/wang_mod0.wg /tmp/wang_mod0.err

echo "[51/100] Testing multi-error parser recovery in wangc check --json..."
printf 'fn main() {\n    let a = \n    let b = \n}\nfn bad2(\n' > /tmp/wang_multi.wg
set +e
MOUT=$(./wangc check --json /tmp/wang_multi.wg)
MRC=$?
set -e
test "$MRC" -ne 0
echo "$MOUT" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and len(d["diagnostics"])>=2 and all(x["code"]=="W0201" for x in d["diagnostics"])'
rm -f /tmp/wang_multi.wg

echo "[52/100] Testing wangc fmt --check <dir> & recursive format..."
./wangc fmt --check examples
rm -rf /tmp/wang_fmtdir && mkdir -p /tmp/wang_fmtdir/sub
printf 'fn main() {\nprint("a")\n}\n' > /tmp/wang_fmtdir/sub/a.wg
if ./wangc fmt --check /tmp/wang_fmtdir 2>/dev/null; then
    echo "expected fmt --check on unformatted dir to fail"
    exit 1
fi
./wangc fmt /tmp/wang_fmtdir | grep -q "Formatted:"
./wangc fmt --check /tmp/wang_fmtdir
rm -rf /tmp/wang_fmtdir

echo "[53/100] Testing tagged enums (Result/Option, struct payload, match binding, outline)..."
cat << 'EOF' > /tmp/wang_tagged.wg
struct User { name: str, age: i64 }
enum Res { Ok(User), Err(str) }
enum Opt { Some(i64), None }

fn parse_user(ok: bool) -> Res {
    if ok {
        return Res::Ok(User { name: "Ada", age: 36 })
    }
    return Res::Err("not found")
}

fn maybe_num(has: bool) -> Opt {
    if has { return Opt::Some(42) }
    return Opt::None
}

fn main() {
    match parse_user(true) {
        Res::Ok(u) => print(f"user={u.name}:{u.age}"),
        Res::Err(e) => print(f"err={e}"),
    }
    match parse_user(false) {
        Res::Ok(_) => print("unexpected"),
        Res::Err(e) => print(f"err={e}"),
    }
    match maybe_num(true) {
        Opt::Some(n) => print(f"num={n}"),
        Opt::None => print("none"),
    }
    match maybe_num(false) {
        Opt::Some(_) => print("unexpected"),
        Opt::None => print("none"),
    }
}
EOF
TOUT=$(./wangc run /tmp/wang_tagged.wg)
echo "$TOUT" | grep -q "^user=Ada:36$"
echo "$TOUT" | grep -q "^err=not found$"
echo "$TOUT" | grep -q "^num=42$"
echo "$TOUT" | grep -q "^none$"
./wangc outline --json /tmp/wang_tagged.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); e=[x for x in d["enums"] if x["name"]=="Res"][0]; assert "Ok(User)" in e["variants"] and "Err(str)" in e["variants"]'
rm -f /tmp/wang_tagged.wg

echo "[54/100] Testing tagged enum diagnostics (W0301/W0303)..."
printf 'enum R { Ok(i64), Err(str) }\nfn main() { let _x = R::Ok }\n' > /tmp/wang_te1.wg
./wangc check /tmp/wang_te1.wg 2>&1 | grep -q "W0303"
printf 'enum R { Ok(i64), None }\nfn main() { let _x = R::None(1) }\n' > /tmp/wang_te2.wg
./wangc check /tmp/wang_te2.wg 2>&1 | grep -q "W0303"
printf 'enum R { Ok(i64), Err(str) }\nfn main() { let _x = R::Ok("bad") }\n' > /tmp/wang_te3.wg
./wangc check /tmp/wang_te3.wg 2>&1 | grep -q "W0301"
printf 'enum R { Ok(i64), Err(str) }\nfn main() {\n    let r = R::Ok(1)\n    match r { R::Ok => print("a"), R::Err(e) => print(e) }\n}\n' > /tmp/wang_te4.wg
./wangc check /tmp/wang_te4.wg 2>&1 | grep -q "W0303"
printf 'enum R { Ok(i64), Err(str) }\nfn main() {\n    let a = R::Ok(1)\n    let b = R::Ok(2)\n    if a == b { print("eq") }\n}\n' > /tmp/wang_te5.wg
./wangc check /tmp/wang_te5.wg 2>&1 | grep -q "W0301"
rm -f /tmp/wang_te1.wg /tmp/wang_te2.wg /tmp/wang_te3.wg /tmp/wang_te4.wg /tmp/wang_te5.wg

echo "[55/100] Testing array of tagged enums..."
cat << 'EOF' > /tmp/wang_te_arr.wg
enum Opt { Some(str), None }
fn main() {
    var xs: [Opt] = [Opt::Some("alpha"), Opt::None]
    push(xs, Opt::Some("beta"))
    assert(len(xs) == 3, "len")
    match xs[2] {
        Opt::Some(v) => assert(v == "beta", "val"),
        Opt::None => assert(false, "none"),
    }
}
EOF
./wangc run /tmp/wang_te_arr.wg
rm -f /tmp/wang_te_arr.wg

echo "[56/100] Testing match expressions (let/return, diagnostics W0301/W0305)..."
cat << 'EOF' > /tmp/wang_mexpr.wg
enum Opt { Some(i64), None }

fn unwrap_or(o: Opt, fallback: i64) -> i64 {
    return match o {
        Opt::Some(v) => v,
        Opt::None => fallback,
    }
}

fn main() {
    let a = match Opt::Some(21) {
        Opt::Some(x) => x * 2,
        Opt::None => 0,
    }
    assert(a == 42, "match expr a")
    assert(unwrap_or(Opt::None, 99) == 99, "match expr return")
}
EOF
./wangc run /tmp/wang_mexpr.wg
printf 'enum Opt { Some(i64), None }\nfn main() { let _x = match Opt::Some(1) { Opt::Some(v) => v, Opt::None => "bad" } }\n' > /tmp/wang_mexpr_bad1.wg
./wangc check /tmp/wang_mexpr_bad1.wg 2>&1 | grep -q "W0301"
printf 'enum Opt { Some(i64), None }\nfn main() { let _x = match Opt::Some(1) { Opt::Some(v) => v } }\n' > /tmp/wang_mexpr_bad2.wg
./wangc check /tmp/wang_mexpr_bad2.wg 2>&1 | grep -q "W0305"
rm -f /tmp/wang_mexpr.wg /tmp/wang_mexpr_bad1.wg /tmp/wang_mexpr_bad2.wg

echo "[57/100] Testing '?' error propagation operator (Result & Option)..."
cat << 'EOF' > /tmp/wang_try.wg
enum ResI { Ok(i64), Err(str) }
enum ResS { Ok(str), Err(str) }
enum Opt { Some(i64), None }

fn div_i(a: i64, b: i64) -> ResI {
    if b == 0 { return ResI::Err("div0") }
    return ResI::Ok(a / b)
}

fn compute(a: i64, b: i64, c: i64) -> ResS {
    let x = div_i(a, b)?
    let y = div_i(x, c)?
    return ResS::Ok(f"res={y}")
}

fn opt_double(o: Opt) -> Opt {
    let v = o?
    return Opt::Some(v * 2)
}

fn main() {
    let r1 = match compute(100, 5, 2) {
        ResS::Ok(s) => s,
        ResS::Err(e) => e,
    }
    assert(r1 == "res=10", "try ok")
    let r2 = match compute(100, 0, 2) {
        ResS::Ok(s) => s,
        ResS::Err(e) => e,
    }
    assert(r2 == "div0", "try err")
    let o1 = match opt_double(Opt::Some(7)) {
        Opt::Some(v) => v,
        Opt::None => -1,
    }
    assert(o1 == 14, "opt try some")
    let o2 = match opt_double(Opt::None) {
        Opt::Some(v) => v,
        Opt::None => -1,
    }
    assert(o2 == -1, "opt try none")
}
EOF
./wangc run /tmp/wang_try.wg
printf 'enum R { Ok(i64), Err(str) }\nfn main() { let _x = R::Ok(1)? }\n' > /tmp/wang_try_bad.wg
./wangc check /tmp/wang_try_bad.wg 2>&1 | grep -q "W0301"
rm -f /tmp/wang_try.wg /tmp/wang_try_bad.wg

echo "[58/100] Testing defer (LIFO, block exit, return value, '?' early return)..."
cat << 'EOF' > /tmp/wang_defer.wg
enum Res { Ok(i64), Err(str) }

fn fail_now() -> Res {
    return Res::Err("boom")
}

fn run_with_defer(do_fail: bool) -> Res {
    defer print("d1")
    defer {
        print("d2")
    }
    if do_fail {
        let _x = fail_now()?
    }
    print("body")
    return Res::Ok(7)
}

fn main() {
    let r1 = run_with_defer(false)
    match r1 {
        Res::Ok(v) => assert(v == 7, "ok val"),
        Res::Err(_) => assert(false, "unexpected"),
    }
    print("---")
    let r2 = run_with_defer(true)
    match r2 {
        Res::Ok(_) => assert(false, "expected err"),
        Res::Err(e) => assert(e == "boom", "err val"),
    }
}
EOF
DOUT=$(./wangc run /tmp/wang_defer.wg | tr '\n' '|')
test "$DOUT" = "body|d2|d1|---|d2|d1|"
rm -f /tmp/wang_defer.wg

echo "[59/100] Testing if let pattern matching (with else & else if)..."
cat << 'EOF' > /tmp/wang_iflet.wg
enum Opt { Some(str), None }

fn check_opt(o: Opt) -> str {
    if let Opt::Some(v) = o {
        return f"got:{v}"
    } else {
        return "empty"
    }
}

fn main() {
    assert(check_opt(Opt::Some("wang")) == "got:wang", "if let some")
    assert(check_opt(Opt::None) == "empty", "if let none")
    if let Opt::Some(x) = Opt::Some("ok") {
        assert(x == "ok", "if let no else")
    }
}
EOF
./wangc run /tmp/wang_iflet.wg
rm -f /tmp/wang_iflet.wg

echo "[60/100] Testing defer + break (nested, top-level, fn-level isolation)..."
cat << 'EOF' > /tmp/wang_defer_brk.wg
fn test_nested() {
    defer print("fn-end")
    var i = 0
    while i < 5 {
        defer print("loop-cl")
        i += 1
        if i == 3 {
            break
        }
        print(f"i={i}")
    }
    print("after")
}

fn test_top_break() {
    while true {
        defer print("top-cl")
        break
    }
    print("done")
}

fn main() {
    test_nested()
    print("---")
    test_top_break()
}
EOF
DBOUT=$(./wangc run /tmp/wang_defer_brk.wg | tr '\n' '|')
test "$DBOUT" = "i=1|loop-cl|i=2|loop-cl|loop-cl|after|fn-end|---|top-cl|done|"
rm -f /tmp/wang_defer_brk.wg

echo "[61/100] Testing defer + continue..."
cat << 'EOF' > /tmp/wang_defer_cont.wg
fn main() {
    var i = 0
    while i < 3 {
        defer print("cl")
        i += 1
        if i == 2 {
            continue
        }
        print(f"{i}")
    }
    print("done")
}
EOF
DCOUT=$(./wangc run /tmp/wang_defer_cont.wg | tr '\n' '|')
test "$DCOUT" = "1|cl|cl|3|cl|done|"
rm -f /tmp/wang_defer_cont.wg

echo "[62/100] Verifying zero C99 -Wparentheses-equality warnings on run/build..."
cat << 'EOF' > /tmp/wang_nowarn.wg
fn main() {
    var i = 0
    while i != 3 {
        if i == 1 {
            print("one")
        }
        i += 1
    }
}
EOF
NWERR=$(./wangc run /tmp/wang_nowarn.wg 2>&1 >/dev/null)
if echo "$NWERR" | grep -q "warning:"; then
    echo "unexpected C compiler warning: $NWERR"
    exit 1
fi
rm -f /tmp/wang_nowarn.wg

echo "[63/100] Testing eprint, read_line, and sleep_ms..."
cat << 'EOF' > /tmp/wang_cli_io.wg
fn main() {
    eprint("err-msg")
    let line = read_line()
    sleep_ms(1)
    print(f"echo:{line}")
}
EOF
printf 'hello wang\n' | ./wangc run /tmp/wang_cli_io.wg >/tmp/wang_io.out 2>/tmp/wang_io.err
grep -q "^echo:hello wang$" /tmp/wang_io.out
grep -q "^err-msg$" /tmp/wang_io.err
rm -f /tmp/wang_cli_io.wg /tmp/wang_io.out /tmp/wang_io.err

echo "[64/100] Testing embed_file compile-time embedding & W0202 missing file..."
printf 'hello embedded\nline2' > /tmp/wang_emb.txt
cat << 'EOF' > /tmp/wang_emb.wg
fn main() {
    let txt = embed_file("wang_emb.txt")
    assert(str_contains(txt, "hello embedded"), "emb 1")
    assert(str_contains(txt, "line2"), "emb 2")
}
EOF
./wangc run /tmp/wang_emb.wg
printf 'fn main() { let _x = embed_file("nope_missing_file.txt") }\n' > /tmp/wang_emb_bad.wg
./wangc check /tmp/wang_emb_bad.wg 2>&1 | grep -q "W0202"
rm -f /tmp/wang_emb.txt /tmp/wang_emb.wg /tmp/wang_emb_bad.wg

echo "[65/100] Testing defer forbids escaping return/break/continue/'?' (W0304)..."
printf 'fn f() -> i64 {\n    defer { return 99 }\n    return 1\n}\nfn main() { print(f()) }\n' > /tmp/wang_def_ret.wg
./wangc check /tmp/wang_def_ret.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    while true {\n        defer { break }\n        break\n    }\n}\n' > /tmp/wang_def_brk.wg
./wangc check /tmp/wang_def_brk.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    while true {\n        defer { continue }\n        break\n    }\n}\n' > /tmp/wang_def_cont.wg
./wangc check /tmp/wang_def_cont.wg 2>&1 | grep -q "W0304"
printf 'enum R { Ok(i64), Err(str) }\nfn f() -> R {\n    defer { let _x = R::Ok(1)? }\n    return R::Ok(0)\n}\nfn main() { let _ = f() }\n' > /tmp/wang_def_try.wg
./wangc check /tmp/wang_def_try.wg 2>&1 | grep -q "W0304"
# Inner loop break inside defer is still allowed
printf 'fn main() {\n    defer {\n        var i = 0\n        while i < 3 {\n            i += 1\n            if i == 2 { break }\n        }\n        print(i)\n    }\n}\n' > /tmp/wang_def_ok.wg
./wangc run /tmp/wang_def_ok.wg | grep -q "^2$"
rm -f /tmp/wang_def_ret.wg /tmp/wang_def_brk.wg /tmp/wang_def_cont.wg /tmp/wang_def_try.wg /tmp/wang_def_ok.wg

echo "[66/100] Testing persistent hash build cache for wangc run..."
printf 'fn main() { print("cached-ok") }\n' > /tmp/wang_cache_test.wg
./wangc run /tmp/wang_cache_test.wg | grep -q "^cached-ok$"
# Second run should reuse cached binary and succeed identically
./wangc run /tmp/wang_cache_test.wg | grep -q "^cached-ok$"
rm -f /tmp/wang_cache_test.wg

echo "[67/100] Testing wangc cache stats & clean..."
./wangc cache stats | grep -q "Cache:"
./wangc cache clean | grep -q "Cache cleaned:"

echo "[68/100] Testing check --json includes actionable hint field..."
printf 'fn main() {\n    let x: i64 = "bad"\n}\n' > /tmp/wang_hint.wg
set +e
HOUT=$(./wangc check --json /tmp/wang_hint.wg)
set -e
echo "$HOUT" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and "hint" in d["diagnostics"][0] and len(d["diagnostics"][0]["hint"])>5'
rm -f /tmp/wang_hint.wg

echo "[69/100] Testing wangc outline --json --symbol <name>..."
./wangc outline --json --symbol greet examples/typed_demo.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["fns"])==1 and d["fns"][0]["name"]=="greet" and "line" in d["fns"][0] and len(d["structs"])==0'

echo "[70/100] Testing wangc fmt --stdin..."
printf 'fn main() {\nprint("hi")\n}\n' | ./wangc fmt --stdin | grep -q '^    print("hi")$'

echo "[71/100] Testing wangc test --json includes line and col on assertion failure..."
printf 'fn test_fail() {\n    assert(false, "boom")\n}\n' > /tmp/wang_tloc.wg
set +e
TLOUT=$(./wangc test --json /tmp/wang_tloc.wg)
set -e
echo "$TLOUT" | python3 -c 'import json,sys; d=json.load(sys.stdin); t=d["tests"][0]; assert t["ok"] is False and t["line"]==2 and t["col"]==5 and t["message"]=="boom"'
rm -f /tmp/wang_tloc.wg

echo "[72/100] Testing embed_bytes binary asset with NUL bytes..."
python3 -c 'open("/tmp/wang_bin.dat", "wb").write(bytes([65, 0, 66, 255]))'
cat << 'EOF' > /tmp/wang_eb.wg
fn main() {
    let b = embed_bytes("wang_bin.dat")
    assert(len(b) == 4, "len 4")
    assert(b[0] == 65, "b0")
    assert(b[1] == 0, "b1 nul")
    assert(b[2] == 66, "b2")
    assert(b[3] == 255, "b3")
}
EOF
./wangc run /tmp/wang_eb.wg
rm -f /tmp/wang_bin.dat /tmp/wang_eb.wg

echo "[73/100] Testing proc_status & fs_temp_path..."
cat << 'EOF' > /tmp/wang_ps.wg
fn main() {
    let rc_ok = proc_status(["true"])
    assert(rc_ok == 0, "true == 0")
    let rc_bad = proc_status(["false"])
    assert(rc_bad == 1, "false == 1")
    let tmp = fs_temp_path("wang_t")
    defer fs_remove(tmp)
    assert(fs_exists(tmp), "tmp exists")
    assert(fs_write(tmp, "ok"), "tmp write")
}
EOF
./wangc run /tmp/wang_ps.wg
rm -f /tmp/wang_ps.wg

echo "[74/100] Testing string slice s[a..b] & pipe operator |>..."
cat << 'EOF' > /tmp/wang_pipe.wg
fn exclaim(s: str) -> str {
    return f"{s}!"
}
fn main() {
    let sub = "Wang Language"[0..4]
    assert(sub == "Wang", "slice")
    let res = "  hello  " |> str_trim |> str_upper |> exclaim
    assert(res == "HELLO!", "pipe chain")
    let parts = "a,b,c" |> str_split(",")
    assert(len(parts) == 3, "pipe arg")
}
EOF
./wangc run /tmp/wang_pipe.wg
rm -f /tmp/wang_pipe.wg

echo "[75/100] Testing impl blocks (associated fn, instance method, enum method)..."
cat << 'EOF' > /tmp/wang_impl.wg
struct User {
    name: str,
    age: i64,
}

impl User {
    fn create(name: str, age: i64) -> User {
        return User { name: name, age: age }
    }
    fn label(self) -> str {
        return f"{self.name}:{self.age}"
    }
    fn older(self, delta: i64) -> i64 {
        return self.age + delta
    }
}

enum Status {
    Ok,
    Err(str),
}

impl Status {
    fn is_ok(self) -> bool {
        return match self {
            Status::Ok => true,
            Status::Err(_) => false,
        }
    }
}

fn main() {
    let u = User::create("Ada", 36)
    assert(u.label() == "Ada:36", "method label")
    assert(u.older(4) == 40, "method arg")
    let s1 = Status::Ok
    let s2 = Status::Err("bad")
    assert(s1.is_ok(), "enum ok")
    assert(!s2.is_ok(), "enum err")
}
EOF
./wangc run /tmp/wang_impl.wg
./wangc outline --json --symbol User__label /tmp/wang_impl.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["fns"])==1 and d["fns"][0]["name"]=="User__label"'
rm -f /tmp/wang_impl.wg

echo "[76/100] Testing impl method diagnostics (W0301/W0302)..."
printf 'struct User { name: str }\nfn main() {\n    let u = User { name: "a" }\n    u.missing()\n}\n' > /tmp/wang_impl_bad1.wg
./wangc check /tmp/wang_impl_bad1.wg 2>&1 | grep -q "W0302"
printf 'fn main() {\n    let x = 42\n    x.foo()\n}\n' > /tmp/wang_impl_bad2.wg
./wangc check /tmp/wang_impl_bad2.wg 2>&1 | grep -q "W0301"
rm -f /tmp/wang_impl_bad1.wg /tmp/wang_impl_bad2.wg

echo "[77/100] Testing examples/wtodo.wg (--json & --tag)..."
rm -rf /tmp/wang_wtodo_dir && mkdir -p /tmp/wang_wtodo_dir
printf '// TODO: alpha\n// FIXME: beta\nfn ok() {}\n' > /tmp/wang_wtodo_dir/a.wg
./wangc run examples/wtodo.wg /tmp/wang_wtodo_dir --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["total"]==2 and d["counts"]["TODO"]==1 and d["counts"]["FIXME"]==1'
./wangc run examples/wtodo.wg /tmp/wang_wtodo_dir --tag FIXME | grep -q "FIXME=1"
rm -rf /tmp/wang_wtodo_dir

echo "[78/100] Testing examples/wlog.wg (CLF, JSONL, --json)..."
printf '127.0.0.1 - - [24/Dec/2026:05:00:00 +0700] "GET /api/a HTTP/1.1" 200 10\n127.0.0.1 - - [24/Dec/2026:05:00:01 +0700] "GET /api/a HTTP/1.1" 500 5\n{"status":301,"path":"/old"}\n' > /tmp/wang_wlog.log
./wangc run examples/wlog.wg /tmp/wang_wlog.log --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["total"]==3 and d["status"]["2xx"]==1 and d["status"]["3xx"]==1 and d["status"]["5xx"]==1 and d["top"][0]["path"]=="/api/a" and d["top"][0]["count"]==2'
rm -f /tmp/wang_wlog.log

echo "[79/100] Testing token-saving syntax (open slice, struct shorthand, .Variant, implicit return, map_inc)..."
cat << 'EOF' > /tmp/wang_tokopt.wg
struct Pt {
    x: i64,
    y: i64,
}

enum Color {
    Red,
    Green,
    Blue,
}

fn make_pt(x: i64, y: i64) -> Pt {
    Pt { x, y }
}

fn color_name(c: Color) -> str {
    match c {
        .Red => "red",
        .Green => "green",
        .Blue => "blue",
    }
}

fn main() {
    let s = "Wang Lang"
    assert(s[..4] == "Wang", "open start slice")
    assert(s[5..] == "Lang", "open end slice")
    assert(str_contains(s, "Lang"), "str_contains")
    let p = make_pt(3, 4)
    assert(p.x == 3 && p.y == 4, "struct shorthand")
    assert(color_name(Color::Green) == "green", ".Variant + implicit match return")
    let m = map_new()
    assert(map_get_or(m, "hits", 7) == 7, "map_get_or default")
    assert(map_inc(m, "hits") == 1, "map_inc 1")
    assert(map_inc(m, "hits") == 2, "map_inc 2")
    assert(map_get_or(m, "hits", 0) == 2, "map_get_or existing")
}
EOF
./wangc run /tmp/wang_tokopt.wg
rm -f /tmp/wang_tokopt.wg

echo "[80/100] Testing is_tty_stdout, is_tty_stdin & read_all_stdin..."
cat << 'EOF' > /tmp/wang_tty.wg
fn main() {
    let s = read_all_stdin() |> str_trim
    assert(s == "piped data", "stdin read")
    assert(!is_tty_stdin(), "stdin is piped")
    let _o = is_tty_stdout()
}
EOF
printf 'piped data\n' | ./wangc run /tmp/wang_tty.wg
rm -f /tmp/wang_tty.wg

echo "[81/100] Testing arg_has, arg_val & args_pos..."
cat << 'EOF' > /tmp/wang_flags.wg
fn main() {
    assert(arg_has("--json"), "has --json")
    assert(arg_has("--tag"), "has --tag")
    assert(!arg_has("--missing"), "missing flag")
    assert(arg_val("--tag", "NONE") == "FIXME", "arg_val --tag=")
    assert(arg_val("--out", "def.txt") == "def.txt", "arg_val default")
    let pos = args_pos()
    assert(len(pos) == 2 && pos[0] == "src" && pos[1] == "-literal", "args_pos")
}
EOF
./wangc run /tmp/wang_flags.wg --json --tag=FIXME src -- -literal
rm -f /tmp/wang_flags.wg

echo "[82/100] Testing sort_str & sort_i64..."
cat << 'EOF' > /tmp/wang_sort.wg
fn main() {
    let ss = ["pear", "apple", "orange"] |> sort_str
    assert(ss[0] == "apple" && ss[1] == "orange" && ss[2] == "pear", "sort_str")
    let ns = [42, -5, 100, 0] |> sort_i64
    assert(ns[0] == -5 && ns[1] == 0 && ns[2] == 42 && ns[3] == 100, "sort_i64")
}
EOF
./wangc run /tmp/wang_sort.wg
rm -f /tmp/wang_sort.wg

echo "[83/100] Testing path_join/dir/base/ext, fs_cwd & fs_size..."
cat << 'EOF' > /tmp/wang_path.wg
fn main() {
    let p = path_join("src", "main.wg")
    assert(p == "src/main.wg", "path_join")
    assert(path_join("/a", "/b") == "/b", "path_join abs")
    assert(path_dir("a/b/c.wg") == "a/b", "path_dir")
    assert(path_dir("c.wg") == ".", "path_dir dot")
    assert(path_base("a/b/c.wg") == "c.wg", "path_base")
    assert(path_ext("a/b/c.wg") == ".wg", "path_ext")
    assert(path_ext(".gitignore") == "", "path_ext dotfile")
    assert(len(fs_cwd()) > 0, "fs_cwd")
    assert(fs_size("Makefile") > 0, "fs_size ok")
    assert(fs_size("no_such_file_xyz") == -1, "fs_size missing")
}
EOF
./wangc run /tmp/wang_path.wg
rm -f /tmp/wang_path.wg

echo "[84/100] Testing glob_match..."
cat << 'EOF' > /tmp/wang_glob.wg
fn main() {
    assert(glob_match("*.wg", "main.wg"), "star ext")
    assert(!glob_match("*.wg", "main.rs"), "star mismatch")
    assert(glob_match("src/??.wg", "src/ab.wg"), "question mark")
    assert(glob_match("test_[0-9].sh", "test_5.sh"), "char class range")
    assert(!glob_match("test_[0-9].sh", "test_a.sh"), "char class miss")
    assert(glob_match("a/*/z", "a/foo/bar/z"), "star slash")
}
EOF
./wangc run /tmp/wang_glob.wg
rm -f /tmp/wang_glob.wg

echo "[85/100] Testing wangc lsp (initialize, didOpen diagnostics, hover, shutdown)..."
python3 - << 'PY'
import json, subprocess

def frame(obj):
    b = json.dumps(obj).encode()
    return f"Content-Length: {len(b)}\r\n\r\n".encode() + b

def read_msgs(raw):
    out = []
    i = 0
    while i < len(raw):
        hdr_end = raw.find(b"\r\n\r\n", i)
        if hdr_end < 0:
            break
        hdr = raw[i:hdr_end].decode()
        cl = 0
        for line in hdr.split("\r\n"):
            if line.lower().startswith("content-length:"):
                cl = int(line.split(":", 1)[1].strip())
        body = raw[hdr_end + 4 : hdr_end + 4 + cl]
        out.append(json.loads(body.decode()))
        i = hdr_end + 4 + cl
    return out

inp = b"".join([
    frame({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}),
    frame({"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
        "textDocument": {
            "uri": "file:///tmp/t_lsp.wg",
            "languageId": "wang",
            "version": 1,
            "text": "fn add(a: i64, b: i64) -> i64 { a + b }\nfn main() {\n    let x: i64 = \"oops\"\n    print(add(1, 2))\n}\n"
        }
    }}),
    frame({"jsonrpc": "2.0", "id": 2, "method": "textDocument/hover", "params": {
        "textDocument": {"uri": "file:///tmp/t_lsp.wg"},
        "position": {"line": 3, "character": 11}
    }}),
    frame({"jsonrpc": "2.0", "id": 3, "method": "shutdown"}),
    frame({"jsonrpc": "2.0", "method": "exit"}),
])

proc = subprocess.run(["./wangc", "lsp"], input=inp, stdout=subprocess.PIPE, check=True)
msgs = read_msgs(proc.stdout)
assert msgs[0]["id"] == 1 and msgs[0]["result"]["capabilities"]["hoverProvider"] is True, msgs[0]
assert msgs[1]["method"] == "textDocument/publishDiagnostics", msgs[1]
diags = msgs[1]["params"]["diagnostics"]
assert len(diags) >= 1 and diags[0]["code"] == "W0301" and "hint" in diags[0]["message"], diags
assert msgs[2]["id"] == 2 and "fn add(a: i64, b: i64) -> i64" in msgs[2]["result"]["contents"]["value"], msgs[2]
assert msgs[3]["id"] == 3 and msgs[3]["result"] is None, msgs[3]
PY

echo "[86/100] Testing fs_read_bytes & fs_write_bytes (NUL-safe)..."
cat << 'EOF' > /tmp/wang_fbytes.wg
fn main() {
    let p = fs_temp_path("wang_fb")
    defer fs_remove(p)
    let data = [65, 0, 66, 255, 10]
    assert(fs_write_bytes(p, data), "write bytes")
    let got = fs_read_bytes(p)
    assert(len(got) == 5, "len 5")
    assert(got[0] == 65 && got[1] == 0 && got[2] == 66 && got[3] == 255 && got[4] == 10, "byte roundtrip")
}
EOF
./wangc run /tmp/wang_fbytes.wg
rm -f /tmp/wang_fbytes.wg

echo "[87/100] Testing env_set, fs_home & term_width..."
cat << 'EOF' > /tmp/wang_envt.wg
fn main() {
    assert(env_set("WANG_TEST_VAR", "hello_env"), "env_set")
    assert(env_get("WANG_TEST_VAR") == "hello_env", "env_get after set")
    let _h = fs_home()
    assert(term_width() > 0, "term_width > 0")
}
EOF
./wangc run /tmp/wang_envt.wg
rm -f /tmp/wang_envt.wg

echo "[88/100] Testing wangc build --strip..."
./wangc build --strip examples/hello.wg -o /tmp/wang_stripped_hello
test -x /tmp/wang_stripped_hello
/tmp/wang_stripped_hello | grep -q "Hello"
rm -f /tmp/wang_stripped_hello

echo "[89/100] Testing wangc lsp (documentSymbol & completion)..."
python3 - << 'PY'
import json, subprocess

def frame(obj):
    b = json.dumps(obj).encode()
    return f"Content-Length: {len(b)}\r\n\r\n".encode() + b

def read_msgs(raw):
    out, i = [], 0
    while i < len(raw):
        hdr_end = raw.find(b"\r\n\r\n", i)
        if hdr_end < 0: break
        hdr = raw[i:hdr_end].decode()
        cl = 0
        for line in hdr.split("\r\n"):
            if line.lower().startswith("content-length:"):
                cl = int(line.split(":", 1)[1].strip())
        out.append(json.loads(raw[hdr_end + 4 : hdr_end + 4 + cl].decode()))
        i = hdr_end + 4 + cl
    return out

inp = b"".join([
    frame({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}),
    frame({"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
        "textDocument": {
            "uri": "file:///tmp/t_lsp2.wg",
            "languageId": "wang",
            "version": 1,
            "text": "struct Item { id: i64 }\nenum Kind { A, B }\nfn main() { print(\"ok\") }\n"
        }
    }}),
    frame({"jsonrpc": "2.0", "id": 2, "method": "textDocument/documentSymbol", "params": {
        "textDocument": {"uri": "file:///tmp/t_lsp2.wg"}
    }}),
    frame({"jsonrpc": "2.0", "id": 3, "method": "textDocument/completion", "params": {
        "textDocument": {"uri": "file:///tmp/t_lsp2.wg"},
        "position": {"line": 2, "character": 12}
    }}),
    frame({"jsonrpc": "2.0", "id": 4, "method": "shutdown"}),
    frame({"jsonrpc": "2.0", "method": "exit"}),
])

proc = subprocess.run(["./wangc", "lsp"], input=inp, stdout=subprocess.PIPE, check=True)
msgs = read_msgs(proc.stdout)
assert msgs[0]["result"]["capabilities"]["documentSymbolProvider"] is True, msgs[0]
syms = {s["name"] for s in msgs[2]["result"]}
assert {"Item", "Kind", "main"}.issubset(syms), syms
labels = {c["label"] for c in msgs[3]["result"]}
assert {"fn", "glob_match", "Item", "Kind", "main"}.issubset(labels), labels
PY

echo "[90/100] Testing examples/wtree.wg & examples/wenv.wg..."
rm -rf /tmp/wang_wt && mkdir -p /tmp/wang_wt/sub
printf 'x' > /tmp/wang_wt/a.wg
printf 'y' > /tmp/wang_wt/sub/b.wg
./wangc run examples/wtree.wg /tmp/wang_wt | grep -q "1 directories, 2 files"
printf 'A=1\nB=2\n' > /tmp/wang_wt/.env.example
printf 'A=1\nB=2\n' > /tmp/wang_wt/.env
./wangc run examples/wenv.wg /tmp/wang_wt/.env --example /tmp/wang_wt/.env.example | grep -q "OK:"
printf 'A=1\nA=2\n' > /tmp/wang_wt/.env_bad
set +e
./wangc run examples/wenv.wg /tmp/wang_wt/.env_bad --example /tmp/wang_wt/.env.example --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and "B" in d["missing"] and "A" in d["duplicates"]'
ERC=$?
set -e
test "$ERC" -eq 0
rm -rf /tmp/wang_wt

echo "[91/100] Testing examples/wjq.wg (stdin & nested key)..."
printf '{"user":{"name":"Ada"}}\n' | ./wangc run examples/wjq.wg user.name | grep -q '^Ada$'

echo "[92/100] Testing examples/wstat.wg..."
printf 'wang rust wang\nwang cli\n' | ./wangc run examples/wstat.wg --top=2 | grep -q "lines=2  words=5"

echo "[93/100] Testing examples/wuniq.wg..."
printf 'a\nb\na\nc\na\n' | ./wangc run examples/wuniq.wg --only-dupes --count | grep -q '^3	a$'

echo "[94/100] Testing examples/whex.wg (NUL-safe binary)..."
python3 -c 'open("/tmp/wang_hx.bin", "wb").write(bytes([65, 0, 66, 255]))'
./wangc run examples/whex.wg /tmp/wang_hx.bin | grep -q "41 00 42 ff"
rm -f /tmp/wang_hx.bin

echo "[95/100] Testing examples/wtask.wg..."
printf 'greet: echo hello_task\n' > /tmp/wang_tasks.txt
./wangc run examples/wtask.wg greet --file=/tmp/wang_tasks.txt | grep -q "OK: greet"
rm -f /tmp/wang_tasks.txt

echo "[96/100] Testing examples/wdu.wg..."
./wangc run examples/wdu.wg src --top=3 | grep -q "\.c"

echo "[97/100] Testing examples/wdiff.wg..."
printf 'a\nb\n' > /tmp/wang_da.txt
printf 'a\nc\n' > /tmp/wang_db.txt
set +e
DO=$(./wangc run examples/wdiff.wg /tmp/wang_da.txt /tmp/wang_db.txt)
DRC=$?
set -e
test "$DRC" -eq 1
echo "$DO" | grep -q -- "- 2: b"
echo "$DO" | grep -q -- "+ 2: c"
rm -f /tmp/wang_da.txt /tmp/wang_db.txt

echo "[98/100] Testing if expression & map type alias..."
cat << 'EOF' > /tmp/wang_v25.wg
fn seed_map(m: map, k: str) -> i64 {
    map_inc(m, k)
}

fn grade(n: i64) -> str {
    if n >= 90 { "A" } else if n >= 75 { "B" } else { "C" }
}

fn main() {
    let m: map = map_new()
    assert(seed_map(m, "x") == 1, "map alias")
    let label = if true { "yes" } else { "no" }
    assert(label == "yes", "if expr")
    assert(grade(95) == "A" && grade(80) == "B" && grade(50) == "C", "else if expr")
}
EOF
./wangc run /tmp/wang_v25.wg
printf 'fn main() { let x = if true { 1 } else { "bad" } }\n' > /tmp/wang_v25_bad.wg
./wangc check /tmp/wang_v25_bad.wg 2>&1 | grep -q "W0301"
rm -f /tmp/wang_v25.wg /tmp/wang_v25_bad.wg

echo "[99/100] Testing str_repeat, str_pad_left/right, json_quote & proc_last_code..."
cat << 'EOF' > /tmp/wang_v26.wg
fn main() {
    assert(str_repeat("#", 5) == "#####", "str_repeat")
    assert(str_repeat("ab", 0) == "", "str_repeat 0")
    assert(str_pad_left("42", 5) == "   42", "pad_left")
    assert(str_pad_right(".wg", 6) == ".wg   ", "pad_right")
    assert(json_quote("a\"b\n") == "\"a\\\"b\\n\"", "json_quote")
    let _o = proc_exec(["true"])
    assert(proc_last_code() == 0, "proc_last_code 0")
    let _f = proc_exec(["false"])
    assert(proc_last_code() == 1, "proc_last_code 1")
}
EOF
./wangc run /tmp/wang_v26.wg
rm -f /tmp/wang_v26.wg

echo "[100/101] Testing examples/wrepo.wg (summary & todos --json)..."
./wangc run examples/wrepo.wg summary src --json --top=3 | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["files"]>=1 and len(d["extensions"])>=1'
./wangc run examples/wrepo.wg todos examples --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert "total" in d and "items" in d'

echo "[101/101] Testing str_byte zero-alloc byte indexing..."
printf 'fn main() { assert(str_byte("AZ0", 0) == 65 && str_byte("AZ0", 2) == 48 && str_byte("AZ0", -1) == -1, "str_byte") }\n' > /tmp/wang_str_byte.wg
./wangc run /tmp/wang_str_byte.wg
rm -f /tmp/wang_str_byte.wg

echo "All 101 Wang smoke tests passed!"
