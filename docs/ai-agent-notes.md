# AI Agent Notes — Wang self-hosted compiler

Verified on: **wangc 0.1.1 (pure-Wang self-hosted, `bootstrap/seed.c`)** · Date: 2026-12-24
Scope: blockers, gaps and workarounds an AI agent / contributor hits when writing Wang CLI tools in `examples/`. Reproduced while adding `wcat`, `wwhich`, `wtail`, `wcp` and running `scripts/bench.py`.

Status: all items reproduced or source-verified on the date above. Line numbers drift between releases; refer to the symbol/runtime names, not exact lines.

---

## 1. `[HIGH]` `print()` of raw int / float / bool generates invalid C

`llms.txt` documents `print(i64|f64|bool|str)`, and the runtime emits both `wg_print_i64` and `wg_print_str`. But the self-hosted codegen maps **every** `print(...)` to the string printer (`print` -> `wg_print_str`), regardless of the argument type.

Repro:
```wang
fn main() { print(42) }
```
`wangc build` -> C compiler error:
```
error: incompatible integer to pointer conversion passing 'long long' to parameter of type 'const char *'
    wg_print_str(42LL);
```

Workarounds (all verified working on 0.1.1):
- `print_num(x)` for integers,
- `print(i64_to_str(x))`,
- or build an f-string: `print(f"n={x}")` (interpolation produces a `str`).

Shipped examples use these, so they pass; naive AI/user code following the documented polymorphic signature does not. Fix direction: dispatch `print` by argument type in `bootstrap/wangc_mini.wg` (i64 -> `wg_print_i64`/`%lld`, f64 -> `%g`, bool -> `true`/`false`, str -> `puts`), matching the legacy C compiler.

## 2. `[HIGH]` Missing C runtime mapping for some documented builtins

The checker knows the signatures and `llms.txt` documents them, but the self-hosted C codegen has no runtime implementation / builtin mapping for a few streaming/byte builtins. The call falls through to the user-function path and emits an undeclared `wg_fn_<name>`.

Verified missing on 0.1.1 (build matrix over the benchmark tools):

| Builtin | Symptom | Used by |
| --- | --- | --- |
| `fs_count_lines` | `wg_fn_fs_count_lines` undeclared | `examples/wcount.wg` (build FAIL) |
| `fs_find_dir` | `wg_fn_fs_find_dir` undeclared | `examples/wfind.wg` (build FAIL) |
| `fs_read_bytes` | `wg_fn_fs_read_bytes` undeclared; return treated as `long long`, so `.len`/`[i64]` params also fail | binary/NUL-safe read; blocked a true byte-copy `wcp` |

Present and working: `wgrep_auto`/`wgrep_file`/`wgrep_dir` (`wgrep.wg` builds and runs), `fs_read`, `fs_read_lines`, `fs_write`, `fs_write_bytes`, `fs_find_files`, `proc_exec`/`proc_status`, `proc_run`, `map_*`, `str_*`, `json_*`, `args_*`.

Workaround: use the pure text/array APIs — `fs_read` + `fs_write`, `fs_read_lines`, `fs_find_files` — instead of the mmap/dirent/byte streaming builtins. `wcp` ships as a text copy for this reason. Fix direction: port the legacy C runtime (`mmap`+`memchr` line count, recursive `dirent` find, byte read/write) into the bootstrap codegen + builtin name mapping, or reimplement them in Wang over `fs_read_lines`/`fs_find_files`; then regenerate the seed with `make bootstrap`.

## 3. `[MED]` `defer`: only single-statement form parses; block form and W0304 not ported

The self-hosted parser implements `defer <stmt>` (the form documented in `llms.txt`, and it runs on block exit / `break` / `continue` / `return` / `?`).

- Braced blocks from the legacy v2.x syntax/examples — `defer { ... }` — do **not** parse: `error[W0204]: expected fn at top level, got ...`.
- The legacy checker rule **W0304** ("cannot `return`/`break`/`continue` out of a deferred body") is not present in the Wang checker (no defer-depth / jump-out validation).
- Parser code **W0204** is emitted (`unexpected top-level token`, `expected fn at top level`) but is **not** listed in the `llms.txt` Diagnostics table (which jumps W0102–W0306 with no W0203/W0204).

Workaround: use single-statement `defer cleanup()`; do not jump out of a deferred body. Fix direction: either parse braced defer blocks or document the single-statement-only restriction; port W0304; document W0204.

## 4. `[MED]` `wangc run` / test forwards program args through shell `system()` string concatenation

In the bootstrap run path, the command line is built by concatenating the cached binary path with the positional run arguments (`run_cmd = use_bin + " " + ... rpos ...`) and executed via `proc_run`, whose C runtime is `wg_proc_run(c) { wg_last_rc = system(c); }`. There is no argv array / quoting on this path (the safe no-shell `proc_exec([str])` exists for Wang programs, but the compiler's own `run`/test driver uses the shell path).

Effect: arguments containing spaces are split; shell metacharacters are interpreted. This is dev/test-only (not emitted into user binaries), but it skews AI testing of CLIs that take quoted/spaced arguments and is a local command-injection surface. Fix direction: forward run/test arguments via `execvp` argv (like `proc_exec`) instead of `system()`, or shell-quote each argument.

## 5. `[MED]` Build / bench / test harness drift after the self-hosted reset; benchmark not reproducible

- The self-hosted `Makefile` only defines `all`, `wangc`, `bootstrap`, `install`, `clean`. There is **no `bench` or `test` target**: `make bench` -> `make: *** No rule to make target 'bench'. Stop.`
- `scripts/bench.py` still has the old C-era assumptions: header says "make bench", default corpus `BENCH_DIR=src`, but `src/` (legacy C frontend) was removed in the reset (layout is now `bootstrap/`, `examples/`, `tools/`).
- Running `python3 scripts/bench.py`: builds `wgrep` OK, then aborts building `wcount` (see #2, `fs_count_lines`) before `wfind`/`fib`/timings. (`fib.wg` itself builds and runs; `wgrep.wg` builds and prints usage.)
- `docs/` contains only `benchmark.svg`.

Net: the benchmark figures in `README.md` / `llms.txt` (e.g. `wgrep 5.09 ms`, `wcount`/`wfind` numbers) are inherited from the legacy C toolchain and are **not currently reproducible** with self-hosted wangc 0.1.1 for the count/find targets until #2 and the harness paths/targets are fixed. Supported self-hosted flows: build `cc -O3 bootstrap/seed.c -o wangc`, re-bootstrap `make bootstrap`, verify `sh bootstrap/verify.sh`.

---

## Happy path for example CLIs on 0.1.1 (verified building & running)

- Args: `args_count()`, `arg(i)`, `args_pos()`, `arg_has(f)`, `arg_val(f, def)`; manual flag loops (see `wlog.wg`, `wtail.wg`).
- Text IO: `fs_read`, `fs_read_lines`, `fs_write`, `fs_append`, `fs_exists`, `fs_size`, `fs_find_files`, `read_all_stdin`; output via `print`/`eprint` of `str`, `print_num`, `i64_to_str`, or f-strings.
- Structured/OS: `map_new/get/set/keys/inc/get_or`, `sort_str`, `str_split/join/sub/contains/starts_with/ends_with/trim/replace/repeat/pad_left/right`, `json_get/escape/quote`, `env_get`, `path_join/dir/base/ext`, `proc_exec([str])`, `proc_status([str])`, `time_ms`.
- Copy patterns from tools that build & pass: `wenv.wg`, `wuniq.wg`, `wdu.wg`, `wjq.wg`, `wtail.wg`, `wcat.wg`, `wwhich.wg`, `wcp.wg`, plus the pure-Wang `wcount.wg` (`fs_read` + `str_split`) and `wfind.wg` (`fs_find_files` + loop). `whex.wg` remains blocked on `fs_read_bytes` (binary hex dump; no text-IO equivalent) until #2 is ported.

### Addendum (runtime gating bug found while fixing examples)

`fs_read_lines` / `fs_append` / `fs_write_lines` enable the `u_fs` runtime block, and that block unconditionally emits `wg_fs_write_bytes`, whose signature uses `WgVecI64`. But the `WgVecI64` typedef + push helper are gated separately by `u_vec_i64`, and those str-only fs calls set `u_fs` + `u_fs_lines` + `u_vec_str` — **not** `u_vec_i64`. A str-only fs program (e.g. `wcount` on `fs_read_lines`) therefore fails at C compile time with `unknown type name 'WgVecI64'`.

Workaround used in `wcount.wg`: read with `fs_read` (which sets `u_vec_i64`) and count via `str_split` instead of `fs_read_lines`. Proper compiler fix (in `bootstrap/wangc_mini.wg`, then regenerate the seed): gate `wg_fs_write_bytes` on the bytes/vec flag, make `u_fs` imply `u_vec_i64`, or add `u_vec_i64` to the `fs_read_lines` / `fs_append` / `fs_write_lines` runtime-needs flag sets.
