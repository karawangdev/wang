# Changelog

All notable changes to **Wang (`.wg`)** are documented in this file.

> Versioning follows slow pre-1.0 SemVer (`0.1.PATCH` on `main` only; bump patch by `+1` whenever meaningful changes are promoted to `main`, e.g. `v0.1.2 → v0.1.3 → v0.1.4 → v0.1.5 → v0.1.6 → v0.1.7 → v0.1.8 → v0.1.9 → v0.1.10 → v0.1.11 → v0.1.12 → v0.1.13 → v0.1.14 → v0.1.15 → v0.1.16 → v0.1.17 → v0.1.18 → v0.1.19 → v0.1.20 → v0.1.21 → v0.1.22 → v0.1.23 → v0.1.24 → v0.1.25 → v0.1.26 → v0.1.27 → v0.1.28 → v0.1.29 → v0.1.30 → v0.1.31 → v0.1.32 → v0.1.33 → v0.1.34 → v0.1.35 → v0.1.36 → v0.1.37 → v0.1.38 → v0.1.39 → v0.1.40 → v0.1.41 → v0.1.42 → v0.1.43 → v0.1.44 → v0.1.45 → v0.1.46 → v0.1.47 → v0.1.48 → v0.1.49 → v0.1.50 → v0.1.51 → v0.1.52 → v0.1.53 → v0.1.54 → v0.1.55 → v0.1.56 → v0.1.57 → v0.1.58 → v0.1.59 → v0.1.60 → v0.1.61 → v0.1.62 → v0.1.63 → v0.1.64 → v0.1.65 → v0.1.66 → v0.1.67 → v0.1.68 → v0.1.69 → v0.1.70 → v0.1.71 → v0.1.72 → v0.1.73 → v0.1.74 → v0.1.75 → v0.1.76 → v0.1.77 → v0.1.78 → v0.1.79 → v0.1.80 → v0.1.81 → v0.1.82 → v0.1.83 → v0.1.84 → v0.1.85 → v0.1.86 → v0.1.87 → v0.1.88 → v0.1.89 → v0.1.90 → v0.1.91 → v0.1.92 → v0.1.93 → v0.1.94 → v0.1.95 → v0.1.96 → v0.1.97 → v0.1.98 → v0.1.99 → v0.1.100 → v0.1.101 → v0.1.102 → v0.1.103 → v0.1.104 → v0.1.105 → v0.1.106 → v0.1.107 → v0.1.108 → v0.1.109 → v0.1.110 → v0.1.111 → v0.1.112 → v0.1.113 → v0.1.114 → v0.1.115 → v0.1.116 → v0.1.117 → v0.1.118 → v0.1.119 → v0.1.120 → v0.1.121 → v0.1.122 → v0.1.123 → v0.1.124 → v0.1.125 → v0.1.126 → v0.1.127 → v0.1.128 → v0.1.129 → v0.1.130`).

## [Unreleased] — Path to `v0.2.0`
- Only remaining gate before `v0.2.0` freeze: **7-day real-world dogfooding** using `wang` unified CLI, daily `w*` CLIs, and existing projects (`krwg-tap`, `karawang-mcp`, `social-scheduler`).

## [0.1.218] - 2027-01-02
### Safe `return [...]` Array Literals & macOS CI Headroom
- **Heap-backed array literals (`bootstrap/wangc_mini.wg`)**: added `wg_vec_{i64,f64,str}_lit()` helpers using `wg_alloc` so `return [a, b]`, `return [1.0, 2.0]`, and inline `[f64]`/`[str]`/`[i64]` call args never return dangling stack-local compound literals. Empty `return []` now emits typed `(WgVec{I64,F64,Str}){0}` based on function return type.
- **CI timeout headroom (`.github/workflows/ci.yml`)**: raised `test` matrix `timeout-minutes` from `15` → `25` after `macos-latest` cancelled right at `15m3s` on `v0.1.217` (both Ubuntu jobs already passed).

## [0.1.217] - 2027-01-02
### LSP `.wang/deps/` Resolution, 75-File `wang_fmt` Gate & Docs Sync
- **`tools/wang_lsp.wg`**: `_lsp_collect_imports()` now resolves `.wang/deps/<rel>` so go-to-definition, hover, and references work across installed Silo packages (`silo-ml`, `silo-cv`, etc.).
- **`tests/tools_test.sh`**: expanded `wang_fmt` idempotency gate from 43 `std/*.wg` files to **75 files** across `std/`, `compiler/`, `tools/`, and `apps/`.
- **Docs & version lock**: refreshed `docs/architecture.md` (25 `compiler/` files, `117` C99 runtime helpers, `check_c99_parity.sh`) and locked `docs/architecture.md` in `scripts/check_version_sync.sh`.

## [0.1.216] - 2027-01-02
### AST `match` Arms, Zero-Shell `wang_pkg`, Smart `wang` CLI & `backend_c99.wg` Parity
- **AST `match` statement arms (`compiler/ast.wg`)**: arm bodies without braces now route through `ast_parse_stmt()` (and bare `return,` stops before `,`), enabling `=> return ...`, `=> var = ...`, `=> break/continue` — unblocking `examples/v09_demo.wg` & `examples/v09_test.wg` (`37/37` portable examples pass `--ast-ir`). Locked in `tests/ast_test.sh`.
- **New runtime primitives (`bootstrap/wangc_mini.wg`, `compiler/backend_c99.wg`)**: added `fs_mtime(path) -> i64`, `fs_remove_all(path) -> bool`, and `fs_list_dir(path) -> [str]` (bringing `wangc` to parity with `wang_ir` & `backend_c99.wg`).
- **Smart unified `wang` CLI (`tools/wang.wg`)**: eliminated `stat` shell spawns in `_w_mtime_sig()` via `fs_mtime()`, and upgraded `_w_needs_c_backend()` into a recursive import-graph scanner resolving relative + global `std/` paths.
- **Zero-shell `wang_pkg` (`tools/wang_pkg.wg`)**: replaced `rm -rf` and `cp -R` shell invocations with recursive pure-Wang `fs_remove_all` + `fs_list_dir` + `fs_copy` (uses APFS `clonefile()` on macOS), plus added `wang_pkg outdated [dir]`.
- **`backend_c99.wg` parity (`compiler/backend_c99.wg`, `scripts/check_c99_parity.sh`)**: added missing `__rt_fs_mkdir_one`, `__rt_fs_write_bytes`, `__rt_input`, `__rt_fs_mtime`, and real mark/reset/used tracking; verified **0 missing portable `__rt_*` helpers**.

## [0.1.215] - 2027-01-02
### Pipe Operator (`|>`) Desugaring in `compiler/ast.wg`
- Added **`|>` pipe operator desugaring** directly inside `ast_parse_expr()` in **`compiler/ast.wg`** (`x |> f` → `f(x)`, `x |> f(a, b)` → `f(x, a, b)`), so `typeck.wg`, `lower.wg`, `--dump-ast`, and `backend_c99.wg` all inherit full pipe support.
- Unblocks the remaining `examples/w*.wg` CLIs (`wenv`, `wrepo`, `wstat`, `wtask`, `wtodo`, `wtree`) under `wang_ir --ast-ir`.

## [0.1.214] - 2027-01-02
### Dogfood Friction Fixes: Global `std/` Imports, Dynamic `stdin_read_line`, Clean C Errors & HTTPS Headers
- Added global **`import "std/..."`** resolution in **`bootstrap/wangc_mini.wg`**, **`compiler/desugar.wg`**, and **`tools/wang_lsp.wg`** (`WANG_STD_DIR` → `<bin_dir>/../share/wang/std/` → `<bin_dir>/std/` → `~/.local/share/wang/std/`), and updated `Makefile` `install` to install `std/*.wg` to `$(PREFIX)/../share/wang/std`.
- Replaced fixed 4 KB buffer in **`wg_stdin_read_line()`** with dynamically growing heap buffer (up to 16 MiB) for large JSON-RPC/MCP payloads on stdin.
- Cleaned up **`report_cc_failure()`** in `bootstrap/wangc_mini.wg` so generated C line numbers are labeled `(generated C line N)` instead of masquerading as `.wg` line numbers.
- Added **`https_request_headers()`** / **`https_post_auth()`** in `std/http_tls.wg` and **`http_request_headers()`** in `std/http.wg` (100% backwards compatible with existing helpers).

## [0.1.213] - 2027-01-02
### Refreshed Architecture & Benchmarks + 50-Program Multi-Backend Fuzz
- Refreshed **`docs/architecture.md`** (`23` modules, `lower.wg` `--ast-ir` + `desugar.wg` + `ir_map_rt()`, `40/40` offline stdlib tests PASS, `104`-file AST gate).
- Refreshed **`docs/benchmarks.md`** (`Darwin arm64`, `wang_ir` `583.0 ms` vs `cc -O3` `628.0 ms` vs `wangc` `633.8 ms` vs `node` `1079.0 ms`; `16,688 B` stripped `hello`).
- Verified **50-program `scripts/diff_fuzz.sh`** across `[wangc, arm64_opt, arm64_noopt, ast_ir, wasm]` (`0` mismatches).

## [0.1.212] - 2027-01-02
### LSP `codeAction` Quick-Fixes & `tools_test.sh` Idempotency Gate
- Added **`textDocument/codeAction`** quick-fixes to `tools/wang_lsp.wg` (`codeActionProvider: true`): **`A0504`** (`let` → `var`), **`exit(` → `os_exit(`**, and **`A0403`** (prefix unused variable with `_`).
- Locked all 3 quick-fixes inside `tests/lsp_test.sh`.
- Locked **`wang_fmt` idempotency** across all 43 `std/*.wg` files, **`wang_test --list`**, and **`wang_pkg audit`** inside `tests/tools_test.sh`.

## [0.1.211] - 2027-01-02
### Recursive `fs_mkdir` Parity, Zero-Shell `wang_pkg audit`, `wang_test --backend=ast-ir` & `wang_fmt` Idempotency
- Fixed **`fs_mkdir`** to be recursive (`mkdir -p` semantics) in both **`bootstrap/wangc_mini.wg`** and **`compiler/backend_c99.wg`**, matching `compiler/desugar.wg` (ARM64/x86_64 native).
- Migrated `tools/wang_pkg.wg` directory creation (`init`, git cache, Silo index parent) to zero-shell **`fs_mkdir`**, and added **`wang_pkg audit [dir]`** (unpinned git deps + `wang.lock` verification).
- Upgraded `tools/wang_test.wg`: added **`--list`**, **`--backend=<wangc|ir|ast-ir>`**, sibling-first binary resolution (`path_dir(arg(0))` before `./`), and normalized exit codes (`code / 256`).
- Upgraded `tools/wang.wg`: added **`--zero-cc`** / **`--c`** build flags and `wang doctor` version + local `./wang_ir` shadow warning.
- Added struct-returning function propagation in `compiler/lower.wg` `_low_struct_of()` (unblocks `examples/wlog.wg` under `--ast-ir`).

## [0.1.210] - 2027-01-02
### `--ast-ir` Frontend Unification (`1/43` → `40/40` Offline Stdlib Tests PASS)
- Wired **`compiler/desugar.wg`** (`ir_synthesize_test_main` → `ir_monomorphize_generics` → `ir_desugar_impl` → `ir_desugar_lambdas` → `ir_append_needed_shims`) into `tools/wang_ir.wg --ast-ir` while keeping `tck_check_ast` on raw source before desugaring (accurate user line numbers & zero false positive `A0502` on raw-bit `i64_to_f64` shim).
- Reused **`ir_map_rt()`** & **`ir_builtin_ret_str()`** from `compiler/parser.wg` inside `compiler/lower.wg` (plus `eprint`, `os_exit`/`exit`, `str_eq`, `str_cat`, `str_contains`, and automatic `needs_rt`/`needs_str_rt`).
- Added **`FCMP_EQ`/`FCMP_NE`/`FCMP_LT`/`FCMP_LE`/`FCMP_GT`/`FCMP_GE`**, **`f64` unary `-x`** (`FSUB 0.0, x`), **`f64` call-return propagation**, and **`[str]` / `[f64]` array-element type tracking** (`str_arr_vars`/`f64_arr_vars`) in `compiler/lower.wg`.
- Locked **7 real stdlib tests** (`http_server_test`, `math_test`, `stats_test`, `ini_test`, `jparse_test`, `regex_test`, `table_test`) end-to-end inside `tests/ast_test.sh`. All **`40/40`** offline ARM64 stdlib tests now compile & pass via `--ast-ir`.

## [0.1.209] - 2027-01-01
### Pre-`v0.2.0` Gate Expansion & Changelog Backfill
- Expanded `tests/ast_test.sh` `--check-ast` gate to cover **`tools/*.wg`**, **`apps/*.wg`**, and **`examples/api_starter.wg`** (**`104` files** total on Linux & macOS CI).
- Backfilled `CHANGELOG.md` entries for **`v0.1.191 → v0.1.208`** directly from git history.
- Synced `karawangdev/silo/README.md` with all **13 official zero-dep packs** (`silo-webhook`, `silo-cron`, `silo-svg`, `silo-tui`, `silo-s3` added).

## [0.1.208] - 2027-01-01
- Added native **source-line call stack traces** on `--bounds-check` panics (`__rt_trace_push`/`pop`/`dump` in `compiler/arm64_rt.wg` via `[x28+88]`, `compiler/backend_c99.wg`, and `compiler/lower.wg`): prints `wang panic: index out of bounds at line N` + full `at <fn> (line M)` trace on ARM64 & C99.
- Added **9 runtime helpers** to `compiler/backend_c99.wg` (`is_tty_stdout`, `is_tty_stdin`, `fs_is_dir`, `fs_mkdir`, `fs_cwd`, `term_width`, `fs_list_dir`, `os_install_stop_handler`, `os_should_stop`) — `C99_PARITY_PASS`.

## [0.1.207] - 2027-01-01
- Added zero-shell native **`fs_list_dir`** (`SYS_getdirentries64` Darwin ARM64, `SYS_getdents64` Linux ARM64/x86_64) and pure-Wang BFS/DFS **`fs_find_files`** (eliminates `/bin/sh`, `find`, and temp files; space-safe).
- Fixed `jns` opcode (`136`/`js` → `137`/`jns`) in `compiler/x64_rt.wg`.
- Locked end-to-end **`ast.wg` → `typeck.wg` → `lower.wg` v4 → `opt_*.wg` → `backend_c99.wg` → `cc -O2`** gate inside `tests/ast_test.sh`.

## [0.1.206] - 2027-01-01
- Added zero-shell native **`fs_cwd`** (`open(".")` + `fcntl(F_GETPATH)` Darwin ARM64, `SYS_getcwd` Linux) and **`term_width`** (`TIOCGWINSZ`), plus pure-Wang UTC **`time_now_ts`/`time_today`/`time_yesterday`** from `time_ms()`.
- Added `fs_cwd`, `time_now_ts`, `time_today`, `time_yesterday` to string-returning builtin inference in `compiler/parser.wg`.
- Removed redundant `.github/workflows/verify-windows.yml` (covered 4/4 by `verify-x86_64.yml`).

## [0.1.205] - 2027-01-01
- Upgraded **`compiler/lower.wg` v4** (`const`, `enum` unit & payload, `match` w/ bindings & wildcard, `f-string` interpolation incl. nested calls & `const` refs via `root_ast`), added real `MatchArm` (`kind=36`) parsing in `compiler/ast.wg` + `typeck.wg`.
- Added zero-shell native **`is_tty_stdout`**, **`is_tty_stdin`**, **`fs_is_dir`**, and **`fs_mkdir`** (Darwin/Linux ARM64 & Linux x86_64).
- Added native **`--bounds-check`** flag (`wang panic: index out of bounds at line N`).
- Split `compiler/x64_emit.wg` into **`compiler/x64_elf.wg`** (`583L`) + **`compiler/x64_pe.wg`** (`2,502L`) (**23 focused modules** in `compiler/`).
- Added `wang_fmt --stdin`, `wang_test --bail`, rebuilt `editors/vscode/wang-lang-1.3.0.vsix`, migrated `examples/v17_test.wg`/`v18_test.wg` off hardcoded `/tmp/`.

## [0.1.204] - 2027-01-01
- Added production micro-API template **`examples/api_starter.wg`** (`/health`, `/ready`, `/v1/ping` + `X-Request-Id`, Prometheus `/metrics`, JSON access log, `arena_reset`, graceful `SIGTERM`) + **`deploy/`** kit (`Dockerfile`, `Caddyfile`, `wang-api.service`, `README.md`).

## [0.1.203] - 2027-01-01
- Upgraded **`compiler/lower.wg` v3** (`f64` literals + `FADD/FSUB/FMUL/FDIV`, `struct` decl/literal/field R/W, LIFO `defer`), VS Code grammar **`v1.3.0`**, and replaced hardcoded `/tmp` default in `examples/wapi_fullstack.wg`.

## [0.1.202] - 2027-01-01
- Fixed Linux `tests/ast_test.sh` target flag (`--target=x64` → `--target=linux-x86_64`) and synced `llms.txt`.

## [0.1.201] - 2027-01-01
- Split `compiler/arm64_ra.wg` (`5,062L`) into **`compiler/arm64_ra.wg`** (`570L`) + **`compiler/arm64_rt.wg`** (`4,493L`) (**22 focused modules**, byte-exact self-host).

## [0.1.200] - 2027-01-01
- Upgraded **`compiler/lower.wg` v2** (`for ..`/`..=`/`arr`, array literals, `a[i]`/`a[i]=v`, `len`/`push`/`pop`, `STR_EQ`) + cross-OS `ast_test.sh` target detection.

## [0.1.199] - 2027-01-01
- Upgraded **`compiler/typeck.wg`** with **`A0503`** (arg type mismatch), **`A0504`** (immutable `let` reassignment), alias normalization, and expression/call-return type propagation.
- Upgraded **`scripts/diff_fuzz.sh` v2** (recursion + `--ast-ir` parity).

## [0.1.198] - 2027-01-01
- Added single-source-of-truth **`VERSION`** + **`scripts/check_version_sync.sh`** CI gate.
- Fixed unquoted `chmod +x` shell quoting bug (`shell_quote(out_path)`) in `compiler/arm64_emit.wg`.
- Added unified **`wang`** CLI (`tools/wang.wg`) to `install.sh`, `release.yml`, `homebrew-tap`, and `ci.yml`; enabled `ast_test.sh` on Linux and `diff_fuzz.sh` in CI.

## [0.1.197] - 2027-01-01
- Added `scripts/diff_fuzz.sh` (`60×4=240`, `0` mismatches), unified `wang` CLI (`watch` hot-reload), and initial `compiler/lower.wg` AST → Linear IR pass.

## [0.1.196] - 2027-01-01
- Added `typeck.wg` **`A0502`** (return type mismatch), `--strict` flag, `wang-lsp 0.1.196`, and refreshed docs.

## [0.1.195] - 2027-01-01
- Added live LSP AST diagnostics (`wang_ast`), `silo-spec` v1, and reproducible benchmark notes.

## [0.1.194] - 2027-01-01
- Reached 20-module `compiler/`, added `typeck.wg` **`A0305`/`A0306`/`A0402`/`A0501`** (91 files), fixed LSP temp race, and added `wang_pkg` lockfile drift check.

## [0.1.193] - 2027-01-01
- Added **`compiler/ast.wg`** + **`compiler/typeck.wg`** (84-file AST gate) and fixed 61 desugar checks via `ir_has_fn_def`.

## [0.1.192] - 2027-01-01
- Split `tools/wang_ir.wg` monolith (`26,391L`) into 11 focused `compiler/*.wg` modules and fixed `fs_temp_path` self-host check.

## [0.1.191] - 2027-01-01
- Added implicit tail return, `-Werror=return-type`, fixed `wtree`/`wlog` and `wang_ir` temp paths, and locked 19/19 CLI gate.

## [0.1.190] - 2027-01-01
### Pure-Wang Zero-Syscall `std/size.wg` (**43** `std/` Modules!), `wdu`/`wrepo`/`wtree` Upgrades & 8-CLI Gate
- Added [std/size.wg](std/size.wg) (`size_fmt_iec`, `size_fmt_si`, `size_parse_bytes`; `16,160 B` ARM64, `7.4 KB` WASM) + [tests/size_test.wg](tests/size_test.wg), wired into `tests/std_all.sh` (`41/41`), `tests/arm64_test.sh` (`41/41`), `.github/workflows/ci.yml` WASM smoke (`30/30`), and `tools/wang_lsp.wg` (`299` completions).
- Upgraded [examples/wdu.wg](examples/wdu.wg) (`std/size` + `std/color`), [examples/wrepo.wg](examples/wrepo.wg) (`std/size` + `std/table` + `std/color`), and [examples/wtree.wg](examples/wtree.wg) (`NO_COLOR`-aware `std/color` + `--glob` via `std/glob`).
- Expanded [tests/apps_test.sh](tests/apps_test.sh) CLI gate to cover all 8 daily CLIs (`wfind`, `wtask`, `wtodo`, `wenv`, `wstat`, `wdu`, `wrepo`, `wtree`).

## [0.1.189] - 2027-01-01
### Upgrade `wenv`/`wstat` (`std/str` + `std/color`) & Lock Daily CLIs in `make test-apps`
- Upgraded [examples/wenv.wg](examples/wenv.wg) with `std/color.wg` (`NO_COLOR`/TTY-aware `OK:`/`missing:`/`duplicate:`).
- Upgraded [examples/wstat.wg](examples/wstat.wg) to reuse `std/str.wg` (`str_words`, fixing tab/multi-space tokenization and removing unused `is_sep`) + `std/color.wg` colored bars.
- Added permanent CLI regression gate for `wfind --glob`, `wtask`, `wtodo --glob --json`, `wenv --json`, and `wstat` inside [tests/apps_test.sh](tests/apps_test.sh).

## [0.1.188] - 2027-01-01
### Dogfooding `std/flags.wg`, `std/glob.wg`, `std/duration.wg` & `std/color.wg` in Real `w*` CLIs
- Upgraded [examples/wfind.wg](examples/wfind.wg) with `std/flags.wg` + `std/glob.wg` (`--glob <pat>`, `--sort`, zero-syscall & portable across `wangc` + `wang_ir`).
- Upgraded [examples/wtask.wg](examples/wtask.wg) with `std/duration.wg` (`dur_human_ms`) and `std/color.wg` (`NO_COLOR`/TTY-aware `OK:`/`FAIL:`/`==>`).
- Upgraded [examples/wtodo.wg](examples/wtodo.wg) with `std/glob.wg` (`--glob <pat>`) and `std/color.wg` (color-coded `[TODO]`/`[FIXME]`/`[HACK]`/`[XXX]`).

## [0.1.187] - 2027-01-01
### Crash-Safe Atomic Writes Across Toolchain, Colored `wang_test` & `GET /metrics`
- Migrated in-place file writes in `bootstrap/wangc_mini.wg` (`wangc fmt`), [tools/wang_fmt.wg](tools/wang_fmt.wg), [tools/wang_pkg.wg](tools/wang_pkg.wg) (`wang.toml`/`wang.lock`), and [apps/wang_site.wg](apps/wang_site.wg) (`*.html`/`sitemap.xml`) to **`fs_atomic_write`** (`fsync` + `rename`).
- Upgraded [tools/wang_test.wg](tools/wang_test.wg) to use `std/color.wg` (`NO_COLOR`/TTY-aware colored `PASS`/`FAIL`).
- Added **`GET /metrics`** observability endpoint to [apps/notes_api.wg](apps/notes_api.wg) (`uptime_ms`, `uptime_human` via `std/duration.wg`, `requests_total`, `errors_4xx`, `errors_5xx`, `arena_used_bytes`), verified in `tests/apps_test.sh`.

## [0.1.186] - 2027-01-01
### Mixed SQLite WAL Integrity Soak, Native Self-Host Check & Full Ecosystem Sync
- Expanded `tests/apps_test.sh` with **200 mixed `POST → GET → DELETE` SQLite WAL cycles** followed by post-`SIGTERM` `PRAGMA integrity_check == "ok"` (`5k` soak `0.22s`, `22,452 req/s`, `delta=128KB`).
- Verified `make verify-native-selfhost` (zero-`cc` `wang_ir` fixed point, `0` differing bytes before `LC_CODE_SIGNATURE`).
- Synced `README.md`, `docs/stability.md`, `docs/support-matrix.md`, `homebrew-tap`, and `krwg/web` to **42** `std/` modules, **40/40** offline/ARM64 suites, **29/29** WASM suites, and **296** LSP completions.

## [0.1.185] - 2027-01-01
### Pure-Wang Zero-Syscall `std/flags.wg` & `std/retry.wg` (**42** `std/` Modules, `40/40` Suites!)
- Added [std/flags.wg](std/flags.wg) (`flags_parse`, `flags_parse_spec`, `flags_has`, `flags_get`, `flags_get_i64`, `flags_pos`, `flags_pos_count` — short clusters `-vn`, `-o val`, `--key=val`, `--key val` via `value_flags`, `--` separator; `18,352 B` ARM64, `10 KB` WASM) + [tests/flags_test.wg](tests/flags_test.wg).
- Added [std/retry.wg](std/retry.wg) (`retry_should`, `retry_fixed_ms`, `retry_linear_ms`, `retry_exp_ms` overflow-safe, `retry_jitter_ms`; `13,672 B` ARM64, `4.5 KB` WASM) + [tests/retry_test.wg](tests/retry_test.wg).
- Wired both into `tests/std_all.sh` (`40/40`), `tests/arm64_test.sh` (`40/40`), `.github/workflows/ci.yml` WASM smoke (`29/29`), and `tools/wang_lsp.wg` (`296` completions).

## [0.1.184] - 2027-01-01
### Pure-Wang Zero-Syscall `std/glob.wg` & `std/duration.wg` (**40** `std/` Modules!)
- Added [std/glob.wg](std/glob.wg) (`glob_match`, `glob_filter` — supports `*`, `**`, `?`, `[abc]`, `[a-z]`, `[!a-z]`; `16,336 B` ARM64, `7.5 KB` WASM) + [tests/glob_test.wg](tests/glob_test.wg).
- Added [std/duration.wg](std/duration.wg) (`dur_parse_ms`, `dur_format_ms`, `dur_human_ms` — compound `d`/`h`/`m`/`s`/`ms`; `16,416 B` ARM64, `8.2 KB` WASM) + [tests/duration_test.wg](tests/duration_test.wg).
- Wired both into `tests/std_all.sh` (`38/38`), `tests/arm64_test.sh` (`38/38`), `.github/workflows/ci.yml` WASM smoke (`27/27`), and `tools/wang_lsp.wg` (`284` completions).

## [0.1.183] - 2027-01-01
### Security Fix (`/tmp` HTTP Helpers), `fs_atomic_write`, Zero-`cc` `install.sh` & Colored `tap_lint`
- Replaced hardcoded `/tmp/wg_http_post.json`, `/tmp/wg_http_resp.json`, and `/tmp/wg_http.pid` in `wg_http_post` and `wg_http_post_spin` (`bootstrap/wangc_mini.wg`) with `mkstemp` + `unlink` cleanup (closes symlink race, concurrent collision, and bearer body residue in `/tmp/`).
- Added crash-safe **`fs_atomic_write(path, data) -> bool`** (`open` → `write` → `fsync` → `close` → `rename`) in `bootstrap/wangc_mini.wg` and `tools/wang_lsp.wg` (`279` completions).
- Removed dead duplicate `push(out, ...)` SQLite/TLS/JIT/PTY blocks inside `build`/`run` in `bootstrap/wangc_mini.wg`.
- Upgraded `apps/tap_lint.wg` to use `std/color.wg` (`NO_COLOR`/TTY-aware colored `OK`/`FAIL` labels).
- Upgraded `install.sh` to download & verify prebuilt GitHub Release tarballs (`SHA256SUMS`) first, falling back automatically to building from source.
- Fixed `.github/workflows/release.yml` publish step to pass `--repo "${GITHUB_REPOSITORY}"` when invoking `gh release` outside `.git`.

## [0.1.182] - 2027-01-01
### Phase 4 — `std/color.wg` (38th Module), Release Workflow, Concurrent Build Fix & DX Polish
- Added pure-Wang zero-syscall [std/color.wg](std/color.wg) (`color_enabled`, `color_wrap`, `color_opt`, `color_bold`, `color_dim`, `color_red`, `color_green`, `color_yellow`, `color_blue`, `color_magenta`, `color_cyan`, `color_gray`, `color_strip`, all 8 targets incl. WASM/WASI) + [tests/color_test.wg](tests/color_test.wg), wired into `tests/std_all.sh` (`36/36`), `tests/arm64_test.sh` (`36/36`), `ci.yml` WASM smoke, and `tools/wang_lsp.wg`.
- Fixed **concurrent `wangc build`/`run`/`test`/`fuzz` temp-file race** in `bootstrap/wangc_mini.wg` by replacing fixed `/tmp/wang_mini_*.c` / `/tmp/wang_cc_err.log` paths with unique `fs_temp_path(...)` handles.
- Added `W0302` explanation (`wangc explain W0302`), automatic `hint: Wang uses os_exit(code) instead of exit(code)` on C compiler failure, and `wangc ir` / sibling `path_dir(arg(0))` delegation for `pkg`/`lsp`/`ir` (works seamlessly with Homebrew Cellar installs).
- Added [.github/workflows/release.yml](.github/workflows/release.yml) publishing `darwin-arm64` & `linux-x86_64` tarballs (`wangc`, `wang_ir`, `wang_lsp`, `wang_fmt`, `wang_pkg`, `wang_test`, `std/`) + `SHA256SUMS` on tag `v*`.

## [0.1.181] - 2027-01-01
### Phase 3 — End-to-End `apps/` Test Gate & GitHub Actions Modernization
- Added [tests/apps_test.sh](tests/apps_test.sh) (`make test-apps`, wired into `.github/workflows/ci.yml` on Linux & macOS with `libsqlite3-dev` on Ubuntu): verifies `apps/tap_lint.wg` (valid/invalid/`--json`/`--bump`), `apps/wang_site.wg` (HTML XSS escaping + `sitemap.xml`), `tests/sqlite_test.wg` (parameterized SQLi tests), and `apps/notes_api.wg` (fail-closed secret, `--dev`, JWT `exp`, CRUD, tenant isolation, SQLi, `>16 KiB` header drop, `429` rate limit, 5,000-request RSS soak, graceful `SIGTERM`).
- Modernized GitHub Actions in `.github/workflows/ci.yml` and `.github/workflows/verify-x86_64.yml` from `@v4` (Node.js 20 deprecation) to `actions/checkout@v7`, `actions/setup-node@v7` (`node-version: "22"`), `actions/upload-artifact@v7`, and `actions/download-artifact@v8`.

## [0.1.180] - 2027-01-01
### Production Hardening Phase 1 & 2 — Arena-Safe Maps, SQLite Params, Graceful Signals, JWT `exp` & HTTP Caps
- **Arena-safe `WgMap` (`bootstrap/wangc_mini.wg`)**: `wg_map_slot` and `wg_map_set_str` now heap-duplicate keys and string values (`wg_map_dup`) so long-running servers can call `arena_mark()`/`arena_reset()` per request without dangling pointers.
- **SQLite leak fix & parameterized queries (`bootstrap/wangc_mini.wg`)**: `wg_sq_stmt_json` copies results into the arena and frees heap buffers (fixing per-query `malloc` leak). Added `sqlite_exec_params(db, sql, params)` and `sqlite_query_params_json(db, sql, params)` via `sqlite3_prepare_v2` + `sqlite3_bind_text` (`SQLITE_TRANSIENT`).
- **Graceful shutdown signals (`bootstrap/wangc_mini.wg`)**: Added `os_install_stop_handler()` and `os_should_stop() -> bool` (`volatile sig_atomic_t`, `SIGINT`/`SIGTERM`, effect `Proc`).
- **JWT expiration & HTTP header cap (`std/jwt.wg`, `std/http_server.wg`)**: Added `jwt_verify_hs256_at(tok, secret, now_sec)` enforcing numeric `"exp"` claim with constant-time `hmac_const_eq`; enforced `16 KiB` header cap in `http_read_request` and raised chunk cap to `260` for full `1 MiB` payloads.
- **Hardened `apps/notes_api.wg` & `examples/wapi_{ev,batch}_server.wg`**: Per-request `arena_mark()`/`arena_reset()`, graceful `SIGINT`/`SIGTERM` shutdown, 100% parameterized SQLite (`PRAGMA journal_mode=WAL; busy_timeout=5000`), fail-closed `NOTES_JWT_SECRET >= 32` chars (ephemeral CSPRNG via `--dev`), and `1h` JWT `exp`.
- **Full `arena_reset()` reclamation & `wg_str_replace` leak fix (`bootstrap/wangc_mini.wg`)**: `wg_user_arena_mark`/`wg_user_arena_reset` now use a chunk-aware mark stack reclaiming overflow `WgChunk`s, `wg_bufs`/`wg_sbufs` slots, and scoped `wg_maps` (with `len > 0` guards before `free`). `wg_str_replace` copies into the arena and frees its temporary heap buffer. Verified via **10,000-request live HTTP + JWT + parameterized SQLite soak test (`0.44s`, `22,473 req/s`, RSS `2,224 KB → 2,224 KB`, `0 KB` delta!)**.
- **Tests & LSP**: Expanded `tests/sqlite_test.wg` (parameterized SQLi tests) and `tests/auth_test.wg` (`jwt_verify_hs256_at` `exp` boundary checks); added all 5 new signatures/completions + `_lsp_eff_bit` to `tools/wang_lsp.wg` (`267` completions).

## [0.1.179] - 2027-01-01
### Pure-Wang `std/bit.wg`, `std/sort.wg`, `std/queue.wg` (37 Modules!) & `if`/`while` `[bool]`/`[f64]` Indexing Fix
- Fixed `if`/`while` condition array indexing in `bootstrap/wangc_mini.wg` to emit `.data[` for `[bool]` and `[f64]` arrays (not only `[i64]`/`[str]`).
- Fixed `fn_ret_arr_` in `tools/wang_ir.wg` to preserve `[f64]` (`rk == 7`) array return kinds across calls (caught by `tests/sort_test.wg` on WASM).
- Added 3 pure-Wang zero-syscall stdlib modules (all 8 targets incl. WASM/WASI):
  - `std/bit.wg` (`bit_get`, `bit_set`, `bit_clear`, `bit_toggle`, `bit_popcount`, `bit_ctz`, `bit_clz`, `bit_is_pow2`, `bit_next_pow2`, `bit_rotl32`, `bit_rotr32`).
  - `std/sort.wg` (`sort_is_sorted_i64`, `sort_i64_copy`, `sort_f64_copy`, `sort_str_copy`, `sort_bsearch_i64`, `sort_dedup_i64`, `sort_dedup_str`).
  - `std/queue.wg` (`q_new`/`q_len`/`q_is_empty`/`q_push`/`q_peek`/`q_pop`, `sq_new`/`sq_len`/`sq_is_empty`/`sq_push`/`sq_peek`/`sq_pop`).
- Wired `bit_test`, `sort_test`, and `queue_test` into `tests/std_all.sh` (`35/35`), `tests/arm64_test.sh` (`35/35`), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`), added all 30 signatures & completions to `tools/wang_lsp.wg` (`262` completions), and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **37** `std/` modules.

## [0.1.178] - 2027-01-01
### Automatic Mixed `i64`/`f64` Promotion (All 8 Targets), `[f64]` Indexing Fix & `ir_test 85/85`
- Added automatic mixed `i64`/`f64` operand promotion (`ps_as_f64` via pure-Wang `i64_to_f64` + `_ir_has_f64_lit` detection) in `tools/wang_ir.wg` `parse_eq`/`parse_rel`/`parse_add`/`parse_mul` across all 8 targets (zero raw hex, zero new opcodes). Locked in `tests/ir_test.sh` (**`85/85 PASS`**).
- Fixed `[f64]` `.data[i]` indexing (incl. f-string & array-literal copy) and `let c = 10 - 2.5` `f64` inference (`nk == 16` scan) in `bootstrap/wangc_mini.wg`. Locked mixed `i64`/`f64` check in `tests/deep_test.sh`.

## [0.1.177] - 2027-01-01
### Pure-Wang `std/ini.wg` (34th Module) & `wang_ir` Multi-Backedge Arena-Reset Soundness Fix
- Fixed a critical soundness bug in `tools/wang_ir.wg` `opt_arena_reset_fn`: previously stopped scanning at the first `JMP l_hdr` (`continue` branch), causing premature `arena_reset` on blank lines that wiped earlier loop-allocated `map_set_str` entries. Now skips loops with `back_cnt != 1` (locked by `ini_test` in `tests/ir_test.sh`, **`84/84 PASS`**).
- Added pure-Wang zero-syscall `std/ini.wg` (`ini_parse`, `ini_get`, `ini_has`, `ini_get_i64`, `ini_get_bool`, reusing `std/str.wg`) + `tests/ini_test.wg`.
- Wired `ini_test` into `tests/std_all.sh` (`32/32`), `tests/arm64_test.sh` (`32/32`), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`), added `std/ini.wg` signatures & completions to `tools/wang_lsp.wg` (`232` completions), and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **34** `std/` modules.

## [0.1.176] - 2027-01-01
### First Commit 2027 — Pure-Wang `std/heap.wg` (33rd Module) & `8/8` `examples/*test*.wg`
- Added pure-Wang zero-syscall binary min-heap `std/heap.wg` (`heap_new`, `heap_len`, `heap_is_empty`, `heap_peek`, `heap_push`, `heap_pop`, backed by `buf_new()` with slot-0 count & O(1) slot reuse) + `tests/heap_test.wg` (`50,328 B` `wangc` / `33,104 B` ARM64 / `5,871 B` WASM).
- Fixed `examples/v11_test.wg` to use `str_trim(proc_capture("echo wang_ok"))` and locked both `v09_test.wg` and `v11_test.wg` in `tests/deep_test.sh` — **`8/8` `examples/*test*.wg` PASS**.
- Wired `heap_test` into `tests/std_all.sh` (`31/31`), `tests/arm64_test.sh` (`31/31`), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`), added `std/heap.wg` signatures & completions to `tools/wang_lsp.wg` (`227` completions), and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **33** `std/` modules.

## [0.1.175] - 2026-12-31
### Pure-Wang `std/hex.wg` (32nd Stdlib Module) — `30/30` Offline & ARM64 Suites!
- Added pure-Wang zero-syscall `std/hex.wg` (`hex_is_valid`, `hex_encode`, `hex_decode`, `hex_bytes_encode`, `hex_bytes_decode`) + `tests/hex_test.wg` (`50,328 B` `wangc` / `33,104 B` ARM64 / `7,384 B` WASM).
- Wired `hex_test` into `tests/std_all.sh` (`30/30`), `tests/arm64_test.sh` (`30/30`), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`), added `std/hex.wg` signatures & completions to `tools/wang_lsp.wg` (`221` completions), and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **32** `std/` modules.

## [0.1.174] - 2026-12-31
### Pure-Wang `std/set.wg` (31st Stdlib Module) & `wang_ir` C99 `map_del` Return Fix
- Added pure-Wang zero-syscall `std/set.wg` (`set_new`, `set_add`, `set_has`, `set_del`, `set_len`, `set_items`, `set_union`, `set_inter`, `set_diff`, `set_is_subset`) + `tests/set_test.wg` (`50,472 B` `wangc` / `33,104 B` ARM64 / `6,345 B` WASM).
- Fixed `wg_fn___rt_map_del` in `tools/wang_ir.wg` C99 emitter to return `1LL` (instead of always `0LL`) when deleting an existing key.
- Wired `set_test` into `tests/std_all.sh` (`29/29`), `tests/arm64_test.sh` (`29/29`), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`), added `std/set.wg` signatures & completions to `tools/wang_lsp.wg` (`216` completions), and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **31** `std/` modules.

## [0.1.173] - 2026-12-31
### 8-Target `i64_to_f64` / `f64_to_i64` Builtins & `let` `f64` Inference Fix
- Added `i64_to_f64(n: i64) -> f64` and `f64_to_i64(x: f64) -> i64` across `bootstrap/wangc_mini.wg` (`wg_i64_to_f64`/`wg_f64_to_i64`), `tools/wang_ir.wg` (pure-Wang IEEE-754 bit conversion shim across all 8 targets incl. zero-`cc` ARM64/Linux/Windows/WASM), and `tools/wang_lsp.wg` (`206` completions).
- Fixed `let x = str_to_f64(...)` / `let x = i64_to_f64(...)` type inference to `f64` in `bootstrap/wangc_mini.wg`.
- Simplified `std/stats.wg` `_stats_i64_to_f64` to delegate directly to `i64_to_f64`, extended `tests/stats_test.wg`, and corrected `README.md` `w*` CLI count (`28`, since `examples/wcsv.wg` upgraded an existing demo).

## [0.1.172] - 2026-12-31
### Pure-Wang `examples/wcsv.wg` CLI (29th `w*` Utility)
- Added pure-Wang `examples/wcsv.wg` (`table <file.csv> [--md] | stats <file.csv> <col_index>`) dogfooding `std/csv.wg`, `std/table.wg`, `std/str.wg`, and `std/stats.wg` together (`67,560 B` `wangc` stripped / `33,104 B` zero-`cc` ARM64 Mach-O).
- Locked `wcsv` ASCII table, Markdown table, and column stats checks in `tests/deep_test.sh`, and synced `README.md` (`29` `w*` CLIs).

## [0.1.171] - 2026-12-31
### Dynamic `[f64]` Arrays (`WgVecF64`) & Pure-Wang `std/stats.wg` (30th Stdlib Module!)
- Added opt-in `WgVecF64` (`[f64]`) dynamic arrays (`push`, `pop`, `slice`, `len`, indexing, parameter/struct/return typing) in `bootstrap/wangc_mini.wg`.
- Added pure-Wang zero-syscall `std/stats.wg` (`stats_sum_i64`, `stats_min_i64`, `stats_max_i64`, `stats_sum_f64`, `stats_mean_f64`, `stats_variance_f64`, `stats_stddev_f64`, `stats_percentile_i64`, reusing `std/math.wg` + binary `_stats_i64_to_f64`) + `tests/stats_test.wg`.
- Wired `stats_test` into `tests/std_all.sh` (`28/28`), `tests/arm64_test.sh` (`28/28`), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`), added `std/stats.wg` signatures & completions to `tools/wang_lsp.wg` (`204` completions), and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **30** `std/` modules.

## [0.1.170] - 2026-12-31
### Pure-Wang `std/table.wg` (29th Stdlib Module) & `ir_test.sh` `83/83` Soundness Lock
- Added pure-Wang zero-syscall `std/table.wg` (`table_ascii`, `table_markdown`, reusing `std/str.wg`) + `tests/table_test.wg` (`50,520 B` `wangc` / `33,104 B` ARM64 / `6,724 B` WASM).
- Wired `table_test` into `tests/std_all.sh` (`27/27`), `tests/arm64_test.sh` (`27/27`), `tests/ir_test.sh` (`83/83`, locking `opt_arena_reset_fn` loop-allocation soundness), and `Fast WASM Parity Smoke` (`.github/workflows/ci.yml`).
- Added `table_ascii`/`table_markdown` to `tools/wang_lsp.wg` (`196` completions) and synced `README.md`, `llms.txt`, and `docs/support-matrix.md` to **29** `std/` modules.

## [0.1.169] - 2026-12-31
### Pure-Wang `std/str.wg` (28th Stdlib Module) & `wang_ir` Loop Arena-Reset Soundness Fix
- Fixed a real use-after-reset bug in `tools/wang_ir.wg` `opt_arena_reset_fn`: now tracks `def_alloc` across `STR_CAT`, `CONST_STR`, allocating `CALL`s, and `COPY` so loops accumulating strings (`p = p + pad`) are never prematurely arena-reset.
- Added pure-Wang zero-syscall `std/str.wg` (`str_is_blank`, `str_is_digit`, `str_is_alpha`, `str_is_hex`, `str_strip_prefix`, `str_strip_suffix`, `str_pad_left`, `str_pad_right`, `str_truncate`, `str_count`, `str_reverse`, `str_lines`, `str_words`) + `tests/str_test.wg` (`26/26` `std_all.sh`, `26/26` `arm64_test.sh`, `10,213 B` WASM verified & locked in CI).
- Added `std/str.wg` signatures & completions to `tools/wang_lsp.wg` (`194` completions), indexed in `llms.txt`, and refreshed `docs/support-matrix.md` to `v0.1.169`.

## [0.1.168] - 2026-12-31
### Polymorphic `print(i64|f64|bool|str)` in `wangc` (100% Buildable `examples/*.wg`!)
- Added compile-time polymorphic `print(...)` dispatch (`wg_print_i64`, `wg_print_f64`, `wg_print_bool`, `wg_print_str`) for variables, literals, and full-argument calls in `bootstrap/wangc_mini.wg`.
- Unlocked `examples/typed_demo.wg`, `examples/v08_demo.wg`, and `examples/v09_demo.wg` — bringing non-test `examples/*.wg` `wangc build` pass rate to 100%, and locked all three in `tests/deep_test.sh`.

## [0.1.167] - 2026-12-31
### Companion Tooling CI Gate (`tests/tools_test.sh`) & `wang_test` Auto-Dispatch
- Added `tests/tools_test.sh` (`make test-tools`), wired into `.github/workflows/ci.yml` on both Linux and macOS, covering `wang_fmt` (`--check`, `--diff`, `--write` idempotency), `wang_test` (`--filter`, `--json`, non-zero exit), and `wang_pkg` (`init`, `add`, `install`, `verify`, fail-closed SHA-256 tamper check, `list`, `tree`, `check`).
- Fixed `tools/wang_test.wg` to auto-dispatch `wangc test` for `fn test_*()` files (vs `wangc build` for `fn main()` files) and replaced hardcoded `/tmp/.wg_test_*` paths with `fs_temp_path(...)`.
- Verified `verify-native-selfhost` (`1,032,192 B` before `LC_CODE_SIGNATURE`, `0 diffs`) and `ir_test.sh` (`82/82 PASS`).

## [0.1.166] - 2026-12-31
### f-string `f64`/`bool`, No-Shell `proc_exec([str])`, Inline Arrays & `json_get`/`str_to_i64` Parity
- Fixed `lower_fstr` in `bootstrap/wangc_mini.wg` to emit `wgs_f64_to_str(...)` for `f64` values and `((...) ? WG_S("true") : WG_S("false"))` for `bool` values instead of truncating via `wg_i64_to_str`.
- Added no-shell POSIX `proc_exec(args: [str]) -> str` (`fork`/`execvp`/`pipe`/`waitpid`, trims trailing `\n`/`\r`, sets `wg_last_rc`, effect `Proc`) in `bootstrap/wangc_mini.wg` + LSP signature/completion in `tools/wang_lsp.wg`.
- Added portable C99 compound-literal inline arrays (`(WgVecStr){ ... }` / `(WgVecI64){ ... }`) in call arguments and `return [...]`.
- Hardened `wg_json_get` (root `depth == 1` + string unescaping) and `wg_str_to_i64` (returns `0` on trailing garbage, trims whitespace). Unlocked `examples/v14_test.wg`, `examples/v16_test.wg`, and `examples/v17_test.wg` in `tests/deep_test.sh`.

## [0.1.165] - 2026-12-31
### `str_is_f64`, `pop(arr)`, `len(arr[i])` & `--` End-of-Flags in `args_pos()`
- Added `str_is_f64(s) -> bool` and trailing-whitespace handling for `str_is_i64(s)` in `bootstrap/wangc_mini.wg` (+ signatures/completions in `tools/wang_lsp.wg`).
- Implemented `pop(arr)` (`wg_vec_i64_pop`, `wg_vec_str_pop`) with `let` return-type inference and `len(arr[i])` for `[str]` arrays in `bootstrap/wangc_mini.wg`.
- Added POSIX `--` end-of-flags handling to `args_pos()` across `bootstrap/wangc_mini.wg` and `tools/wang_ir.wg`.
- Locked all four in `tests/deep_test.sh` (`V165_ALL_PASS`).

## [0.1.164] - 2026-12-31
### Fix `wrand int` Negative Bounds & Sync `README.md` (`28` `w*` CLIs)
- Fixed `examples/wrand.wg` so `wrand int -50 -10` parses negative integer bounds directly via `arg(i)` instead of `args_pos()` skipping `-`-prefixed arguments.
- Updated `README.md` (`28` ready-to-build `w*` CLI/server utilities, adding `wrand`) and locked `wrand int -50 -10` in `tests/deep_test.sh`.

## [0.1.163] - 2026-12-31
### Pure-Wang OS CSPRNG CLI (`examples/wrand.wg`)
- Added `examples/wrand.wg` (`wrand uuid [n] | hex [bytes] | token [bytes] | int <lo> <hi>`) built on `std/rand.wg` and `std/uuid.wg` (`33,104 B` zero-`cc` ARM64 Mach-O / `50,624 B` `wangc`).
- Locked `examples/wrand.wg` smoke checks into `tests/deep_test.sh`.

## [0.1.162] - 2026-12-31
### Return-Type Inference in `wangc` (`v14`/`v16`/`v17`) & `json_quote` Regression Test
- Added return-type inference for omitted `-> T` annotations in `bootstrap/wangc_mini.wg` (consistent across both prototypes and definitions; infers `str`, `[str]`, `[i64]`, `bool`, and `void` from `return` statements).
- Added RFC-8259 control-char regression test for `json_quote("\x01b\x1fc")` to `tests/deep_test.sh`.

## [0.1.161] - 2026-12-31
### RFC-8259 Control-Char Escaping in `wg_json_quote` & Lock `v15`/`v18`/`v20`/`wjq` in CI
- Fixed `wg_json_quote` in `bootstrap/wangc_mini.wg` to escape control bytes `0x00..0x1F` as `\u00XX` with properly sized `l * 6 + 4` allocation (matching `wg_json_escape`).
- Locked `examples/v15_test.wg`, `examples/v18_test.wg`, `examples/v20_test.wg`, and `examples/wjq.wg` permanently into `tests/deep_test.sh` (`make test-deep` CI gate).

## [0.1.160] - 2026-12-31
### Fix RFC-8259 Control-Char Escaping in `wg_json_escape` (`v15_test.wg`)
- Fixed `wg_json_escape` in `bootstrap/wangc_mini.wg` to escape all control bytes `0x00..0x1F` as `\u00XX` with properly sized `l * 6 + 2` allocation (preventing unescaped control chars in JSON outputs).
- Verified `examples/v15_test.wg` passes all `4/4` tests under `wangc test`.

## [0.1.159] - 2026-12-31
### Support Postfix Indexing on Call Results `fn(...)[i]` (`v15_test.wg`)
- Emitted `.data[` when `[` immediately follows `)` in `bootstrap/wangc_mini.wg`, fixing expressions like `str_split("a,b,c", ",")[1]`.
- Verified `examples/v15_test.wg` now compiles cleanly under `wangc` (exposing a real control-char bug in `wg_json_escape`, fixed in `v0.1.160`).

## [0.1.158] - 2026-12-31
### Fix C99 Greedy `\xNN` Hex Escapes in `wangc` (`v15_test.wg`)
- Added `c_fix_hex()` in `bootstrap/wangc_mini.wg` to split C string literals (`""`) whenever a 2-digit `\xNN` escape is immediately followed by a hex digit (`0-9`, `a-f`, `A-F`), eliminating C99 `hex escape sequence out of range` errors on strings like `"\x01b\x1fc"`.
- Verified `examples/v15_test.wg` compiles and passes `wangc test`.

## [0.1.157] - 2026-12-31
### Support `len(expr)` Call Expressions in `wangc` (`v18_test.wg`)
- Extended `len(...)` codegen in `bootstrap/wangc_mini.wg` beyond single variables to handle arbitrary call expressions (e.g. `len(map_keys(m))`, `len(str_split(s, ","))`, `len(str_trim(s))`).
- Enables `examples/v18_test.wg` (`map_del` tombstones + `len(map_keys(m))`) to pass natively under `wangc test`.

## [0.1.156] - 2026-12-31
### Fix `match` Arm Commas Inside Parentheses (`v20_test.wg`)
- Fixed `match` arm scanning in `bootstrap/wangc_mini.wg` to track parenthesis depth (`arm_pd`) so multi-argument calls like `assert(val == "fast", "flag value")` inside match arms are no longer split into separate `case` arms.
- Marked `u_assert = true` when `assert(...)` appears directly inside `match` arms.

## [0.1.155] - 2026-12-31
### Struct Field-Type Inference, `Enum::Variant(builtin)` Fix & `make test-lsp`
- Added `struct_fld_keys`/`struct_fld_tys` lookup in `bootstrap/wangc_mini.wg` so `let`/`var ax = p.x` infers the field's true type (e.g. `f64` instead of `Point`, fixing `examples/math_mod.wg`).
- Fixed `Enum::Variant(...)` payload emission in `bootstrap/wangc_mini.wg` so nested builtin calls like `len(...)` and `str_sub(...)` emit proper runtime calls instead of `wg_v_<fn>`.
- Added permanent `tests/lsp_test.sh` (wired as `make test-lsp`) verifying LSP `initialize`, live hover effects (`rand_bytes` → `Fs`, `calc` → `pure`), and `177` completions.

## [0.1.154] - 2026-12-31
### Fix `for..in` String Literals (`wjq.wg`) & Add Tombstone `map_del` to `wangc`
- Fixed `for x in fn("...")` omitting `WG_S(...)` around string literals in `bootstrap/wangc_mini.wg` (discovered by the 43-example `wangc build` audit; `examples/wjq.wg` now compiles and runs natively under `wangc`).
- Implemented tombstone-backed `map_del(id, key) -> bool` in `bootstrap/wangc_mini.wg`'s `WgMap` runtime (with automatic tombstone compaction on rehash and full parity with `wang_ir`).

## [0.1.153] - 2026-12-31
### LSP Signatures & Completions for `std/rand.wg`, `uuid_v4` & `std/math.wg`
- Added full hover signatures and completion entries for `rand_u64`/`rand_range`/`rand_hex`/`rand_token`, `rng_*`, `uuid_v4`/`uuid_v4_seeded`/`uuid_is_valid`, and all 20 `std/math.wg` functions in `tools/wang_lsp.wg`.
- Verified `wang_lsp` live JSON-RPC hover effects (`rand_bytes` → `Fs`, `sqrt_f64` → `pure`) and completions count.

## [0.1.152] - 2026-12-31
### Lock `bytes_*` v4, `std/math.wg` & `jparse*`/`jpath` in WASM CI
- Verified flat-tape RFC-8259 `jparse*`/`jpath` (`JP_WASM_ALL_PASS`, `20,342 B` WASM module) natively on WebAssembly (`--target=wasm`).
- Added `tests/bytes_v2_test.wg`, `tests/math_test.wg`, and standalone `jparse*`/`jpath` assertions to `Fast WASM Parity Smoke` in `.github/workflows/ci.yml`.

## [0.1.151] - 2026-12-31
### Full 8-Target `bytes_*` v4 Parity (WASM/WASI + x86_64/Windows)
- Added pure-Wang bounds- and overlap-safe `bytes_*` v4 shim (`bytes_new`..`bytes_to_str` incl. `u16`/`u32`/`u64` LE+BE) for `wasm`, `wasi`, `linux-x86_64`, `windows-x86_64`, and `windows-arm64` in `tools/wang_ir.wg`.
- Verified `tests/bytes_v2_test.wg` (`BYTES_V2_TEST_ALL_PASS`) on WebAssembly (`--target=wasm`) and WASI alongside `wangc`, zero-`cc` ARM64, and `--target=c`.

## [0.1.150] - 2026-12-31
### 27-Module Stdlib Audit Milestone (ARM64 25/25 & WASM 14/14 Verified)
- Verified all 16 remaining offline `std/` suites pass 100% natively on zero-`cc` ARM64 (`25/25` total alongside `wangc`) and all `14/14` pure zero-syscall `std/` suites (including `std/math.wg`) pass on WebAssembly (`--target=wasm`).
- Updated `README.md` and `docs/support-matrix.md` to reflect all **27** `std/` modules, `rand_bytes` OS CSPRNG, LE+BE `bytes_*` v4, and 3-backend `jparse*`/`jpath` parity.

## [0.1.149] - 2026-12-31
### Full Network-Byte-Order `bytes_*` v4 (`u16_be`, `u64_be`) Across All 3 Backends
- Added `bytes_u16_be`, `bytes_set_u16_be`, `bytes_u64_be`, and `bytes_set_u64_be` across `bootstrap/wangc_mini.wg`, `tools/wang_ir.wg` (zero-`cc` ARM64 + `--target=c`), and `tools/wang_lsp.wg`. All three widths (`u16`, `u32`, `u64`) now have complete LE & BE parity across all three native backends.
- Extended `tests/bytes_v2_test.wg` to cover `u16_be`, `u64_be`, and bounds checks across `wangc`, `wang_ir` ARM64, and `wang_ir --target=c`.

## [0.1.148] - 2026-12-31
### ARM64 Zero-`cc` Parity Lock in CI (`tests/arm64_test.sh`)
- Wired `tests/bytes_v2_test.wg`, `tests/jparse_test.wg`, `tests/rand_test.wg`, and `tests/math_test.wg` directly into `tests/arm64_test.sh` so macOS CI permanently verifies zero-`cc` ARM64 parity alongside `wangc` (`test-std-all`).

## [0.1.147] - 2026-12-31
### Pure-Wang `std/math.wg` & `wangc` `f64` Type Inference Fix
- Added `std/math.wg` (`math_pi`, `math_tau`, `math_e`, `abs_i64`, `min_i64`, `max_i64`, `clamp_i64`, `gcd_i64`, `lcm_i64`, `isqrt_i64`, `abs_f64`, `min_f64`, `max_f64`, `clamp_f64`, `sqrt_f64`, `pow_f64_i64`, `sin_f64`, `cos_f64`, `exp_f64`, `ln_f64`) with zero OS syscalls and zero `libm` dependency.
- Fixed `let`/`var` type inference in `bootstrap/wangc_mini.wg` where float literals (e.g. `let ng = 0.5 * ...`) and parenthesized/negated `f64` expressions (e.g. `let y = (v - 1.0) / (v + 1.0)`) were previously typed as `i64`.
- Added `tests/math_test.wg` and wired it into `tests/std_all.sh` (`25/25 offline suites`), verified across all 3 native backends (`wangc`, `wang_ir` ARM64, `wang_ir --target=c`).

## [0.1.146] - 2026-12-31
### OS CSPRNG (`rand_bytes`), `std/rand.wg` & Cryptographic `uuid_v4()`
- Implemented `rand_bytes(n: i64) -> i64` backed by OS `/dev/urandom` CSPRNG across all 3 native backends (`bootstrap/wangc_mini.wg`, zero-`cc` ARM64 `macos-arm64`/`linux-arm64` in `tools/wang_ir.wg`, and `tools/wang_ir.wg --target=c`). Marked `rand_*` with effect `Fs` in `wangc_mini.wg` and `tools/wang_lsp.wg`.
- Added `std/rand.wg` (`rand_u64`, unbiased rejection-sampled `rand_range`, `rand_hex`, URL-safe `rand_token`, and deterministic `rng_new`/`rng_next`/`rng_range`).
- Added CSPRNG-backed `uuid_v4()` to `std/uuid.wg` (RFC-4122 version 4 & variant bits).
- Added `tests/rand_test.wg` and wired it into `tests/std_all.sh` (`24/24 offline suites`).

## [0.1.145] - 2026-12-31
### Stdlib CI Gate (`make test-std-all`) & 25-Module `llms.txt` Index
- Added `tests/std_all.sh` (wired as `make test-std-all` and added to `.github/workflows/ci.yml`) running all 23 offline stdlib/runtime suites including loopback `tests/http_test.wg` (`STD_ALL_PASS (23/23 offline suites)`).
- Documented all 25 `std/*.wg` modules and their public API functions in `llms.txt`.

## [0.1.144] - 2026-12-31
### Fix `wangc bench` Self-Invocation & Temp Binary Hygiene
- Fixed `wangc bench` calling bare `"wangc"` on `PATH` (caught by the new `make test-deep` CI gate on clean `ubuntu-latest` runners) by invoking `shell_quote(arg(0))` instead.
- Switched `wangc bench`'s temporary output binary from fixed `"/tmp/wang_bench_bin"` to `fs_temp_path("wang_bench")` with cleanup on both success and failure.

## [0.1.143] - 2026-12-31
### Full 3-Backend RFC-8259 Flat-Tape JSON (`jparse*`/`jpath`) Parity
- Added pure-Wang flat-tape RFC-8259 JSON runtime injection (`jparse`, `jparse_file`, `jok`, `jerr`, `jroot`, `jkind`, `jlen`, `jat`, `jget`, `jkey`, `ji64`, `jbool`, `jstr`, `jpath`) for non-C99 targets in `tools/wang_ir.wg` (zero-`cc` ARM64 Mach-O & Linux ELF, zero hand-assembled hex, zero collisions with `std/json.wg`).
- Completes 100% parity across all three native backends (`wangc`, `wang_ir` ARM64, and `wang_ir --target=c`) for `bytes_*` v3, `fs_temp_path`, and `jparse*`/`jpath`.
- Verified `tests/jparse_test.wg` (`JPARSE_TEST_ALL_PASS`, `30,976 B` ARM64 code / `2,712 B` data) plus standalone edge cases across all 3 backends.

## [0.1.142] - 2026-12-31
### 3-Backend `fs_temp_path` Parity & CI `test-deep` Gate
- Implemented POSIX `mkstemp`-based `fs_temp_path(prefix: str) -> str` in `bootstrap/wangc_mini.wg` (fixing the `llms.txt` & `tests/smoke.sh` gap with prefix sanitization), pure-Wang injected `fs_temp_path` in `tools/wang_ir.wg` (ARM64 + `--target=c` parity), and signature/completion support in `tools/wang_lsp.wg`.
- Wired `make test-deep` into `.github/workflows/ci.yml` on both `ubuntu-latest` and `macos-latest`.
- Switched `tests/jparse_test.wg` to use `fs_temp_path("wg_jparse_test")` and clarified `print(str)` / `print_num(i64)` in `llms.txt`.

## [0.1.141] - 2026-12-31
### Full 3-Backend `bytes_*` v3 Parity (LE/BE + Zero-`cc` ARM64 Strings)
- Added `bytes_u16_le`, `bytes_set_u16_le`, `bytes_u32_be`, and `bytes_set_u32_be` across `bootstrap/wangc_mini.wg`, `tools/wang_ir.wg` (zero-`cc` ARM64 + `--target=c`), and `tools/wang_lsp.wg`.
- Ported `bytes_from_str` and `bytes_to_str` to zero-`cc` ARM64 (`macos-arm64`/`linux-arm64`) in `tools/wang_ir.wg`, achieving 100% `bytes_*` parity across all three native backends.
- Extended `tests/bytes_v2_test.wg` to cover all endian helpers across `wangc`, `wang_ir` ARM64, and `wang_ir --target=c`.

## [0.1.140] - 2026-12-31
### Permanent Regression Suite & AI Reference Sync
- Added `tests/bytes_v2_test.wg` (`bytes_*` v2 bounds, overlap-safe copy, LE u32/u64, str conversions, equality), `tests/jparse_test.wg` (RFC-8259 escapes, UTF-16 surrogate pairs, invalid JSON errors, `jparse_file`, `jpath`, `std/json.wg` `json_sum_field_i64`), and `tests/deep_test.sh` (wired as `make test-deep`) covering `check --effects [--json]`, `build --cache`, `bench --json`, and `explain`.
- Synced `llms.txt` and `SKILL.md` with `check --effects`, `build --cache`, `bench`, `explain`, `bytes_*` v2, `jparse*`/`jpath`, and upgraded LSP capabilities.

## [0.1.139] - 2026-12-31
### C99 Backend Parity (`bytes_*` v2 & `jparse*` / `jpath`)
- **`tools/wang_ir.wg --target=c`:** Added full C99 runtime parity for `bytes_*` v2 (`bytes_new`..`bytes_to_str`, overlap-safe `memmove`, unaligned-safe LE `u32`/`u64`) and conditionally emitted flat-tape RFC-8259 JSON (`jparse`, `jparse_file`, `jok`, `jerr`, `jroot`, `jkind`, `jlen`, `jat`, `jget`, `jkey`, `ji64`, `jbool`, `jstr`, `jpath`). Non-JSON C99 outputs omit the JSON runtime block. Verified with `C99_BV2_JPARSE_ALL_PASS` under `cc -O2`, `82/82` `tests/ir_test.sh`, `make test-stdlib`, and `bootstrap/verify.sh`.

## [0.1.138] - 2026-12-31
### LSP Transitive Effects Hover & Completions
- **`tools/wang_lsp.wg`:** Added live zero-spawn transitive effect/purity inference directly in `textDocument/hover` (shows ``**effects:** `pure` `` or `Fs`/`Net`/`Tls`/`Proc`/`Env`/`Sqlite`/`Stdio`/`Time` across local call graphs and effectful builtins).
- Added signatures and completions for `bytes_*` v2 (`bytes_new`..`bytes_to_str`), native flat-tape JSON (`jparse`, `jparse_file`, `jok`, `jerr`, `jroot`, `jkind`, `jlen`, `jat`, `jget`, `jkey`, `ji64`, `jbool`, `jstr`, `jpath`), and `json_sum_field_i64`. Verified with `LSP_EFFECTS_COMPLETIONS_ALL_PASS` (`139` completions).

## [0.1.137] - 2026-12-31
### ARM64 Zero-`cc` Backend Parity (`bytes_*` v2)
- **`tools/wang_ir.wg` (`macos-arm64`, `linux-arm64`):** Implemented bounds-safe zero-`cc` ARM64 runtime stubs for `bytes_fill`, `bytes_copy` (overlap-safe forward/backward `memmove`), `bytes_find` (`memchr`), `bytes_eq` (`memcmp`), `bytes_u32_le`, `bytes_set_u32_le`, `bytes_u64_le`, and `bytes_set_u64_le`. Verified with `BYTES_V2_IR_ALL_PASS` and `82/82` `tests/ir_test.sh`.

## [0.1.136] - 2026-12-31
### Build Cache, Benchmark Harness & Diagnostic Explainer
- **`wangc build --cache`:** Content-addressed FNV-1a build cache in `~/.cache/wang/bld_<len>_<hash>.bin` skips redundant `cc -O3` compiles on cache hits (cuts warm rebuilds dramatically).
- **`wangc bench [--warmup N] [--runs N] [--json] <file.wg>`:** Built-in statistical benchmark runner reporting `build_ms`, `binary_bytes`, `min`, `median`, `p95`, `max`, and `mean` ms.
- **`wangc explain <Wxxxx>`:** Built-in diagnostic explainer for `W0001`, `W0101`, `W0102`, `W0103`, `W0201`, and `W0303`.

## [0.1.135] - 2026-12-31
### Binary Buffer Kit (`bytes_*` v2)
- Added bounds-safe `WG_INLINE` binary buffer primitives in `bootstrap/wangc_mini.wg`: `bytes_fill`, `bytes_copy` (`memmove`), `bytes_find` (`memchr`), `bytes_eq` (`memcmp`), `bytes_u32_le`, `bytes_set_u32_le`, `bytes_u64_le`, `bytes_set_u64_le`, `bytes_from_str`, and `bytes_to_str`.

## [0.1.134] - 2026-12-31
### Static Capability / Effect Inference
- **`wangc check --effects [--json] <file.wg>` (`bootstrap/wangc_mini.wg`):** Zero-syntax-breakage transitive call-graph effect analyzer inspired by Blood's `needs { ... }`. Classifies every function as `pure` or reports transitive effects across `Fs`, `Net`, `Tls`, `Proc`, `Env`, `Sqlite`, `Stdio`, and `Time`.

## [0.1.133] - 2026-12-31
### Performance & JSON Depth
- **`jparse_file(path)` & zero-alloc `jpath(doc, "a.0.b")` (`bootstrap/wangc_mini.wg`):** Direct POSIX `open`/`fstat`/`read`/`close` into arena slab (eliminating `fopen`/`fseek`/`ftell` + `strlen`), plus zero-allocation dot/index traversal directly on the flat JSON tape.
- **Fast `fs_read` (`wg_fs_read_str`):** Returns exact `WgStr` length directly from `open`/`fstat`/`read` without redundant `strlen` scan over large files.

## [0.1.132] - 2026-12-31
### Performance & CI Fix
- **Native flat-tape RFC-8259 JSON runtime (`bootstrap/wangc_mini.wg`):** Added `jparse`, `jok`, `jerr`, `jroot`, `jkind`, `jlen`, `jat`, `jget`, `jkey`, `ji64`, `jbool`, `jstr` using a single pre-sized bump-allocated slab (`WgJN` 16 B nodes + `WgJE` entries + zero-copy `src` slices + lazy escape decode buffer + direct-write flat-object fast path). Cuts `items.json` (`10k` objs, `497 KB`) single-shot wall time from **`35.70 ms → 3.31 ms` (`min 3.17 ms`, `11×` faster)** in a `49 KB` binary — matching Blood `v0.0.25` `@derive(std.Json)` (`3.30 ms`, `min 3.20 ms`, `279 KB`) without requiring compile-time schema derives.
- **`bootstrap/verify.sh`:** Synced version assertion (`wangc 0.1.132`) fixing `CI main` failure from `v0.1.131`.

## [0.1.131] - 2026-12-31
### Performance ("Beat Blood" Wave)
- **`std/json.wg`:** Replaced string-keyed giant DOM hash map (`"k:id"`, `"v:id:key"`) with a **packed 2-word flat SoA tape DOM** (`meta`, `vi` = 16 B/node), lazy builder slabs, direct integer parsing, reusable scratch stack (zero per-object heap allocs), `<= 8`-arg register-only recursion, and added zero-DOM streaming helper `json_sum_field_i64(src, key)`. Verified on `tests/json_test.wg`, `tests/json_utf8_test.wg`, `tests/stdlib.wg`, `examples/wjson_lint.wg` (inc. `wasi` `39.9 KB`), and `apps/notes_api.wg`.
- **Compact `u8` byte slabs (`bytes_new`, `bytes_get`, `bytes_set`, `bytes_len`):** Added bounds-safe 1-byte-per-element slabs in `bootstrap/wangc_mini.wg` (`calloc`, `WG_INLINE`) and `tools/wang_ir.wg` (zero-`cc` `mmap` + inline ARM64 `ldrb`/`strb`, non-call leaves in RA). Verified with `BYTES_TEST_ALL_PASS` on both `wangc` and `wang_ir`.
- **Hash map & string split (`bootstrap/wangc_mini.wg`):** Upgraded `wg_hash` to 8-byte word-at-a-time mixing, `4×` early map growth (`cap < 512`), and `wg_vec_str_push` initial capacity `64`.
- **ARM64 range-check-eliminated `bytes_*` loops (`tools/wang_ir.wg`):** Added `arm64_try_bytes_loop_rce` emitting 1 preheader safety guard + 4-instruction `strb` strided fill loop and branchless 7-instruction `ldrb` + `cset` zero-count loop.
- **Verified Apple M1 scoreboard vs Blood `v0.0.25` (`--release --opt 3`) & `clang -O3`:**
  - `hello` startup: `wang_ir` **`2.25 ms`** / `wangc` `2.37 ms` vs Blood `2.61 ms` / `clang` `2.39 ms`
  - `loop_serial 200M`: `wang_ir` **`253.58 ms`** / `wangc` `253.82 ms` vs Blood `254.18 ms` / `clang` `254.24 ms`
  - `loop_tput 200M`: `wang_ir` **`50.50 ms`** / `wangc` `52.99 ms` vs Blood `53.12 ms` / `clang` `53.27 ms`
  - `fib(38)` unmemoized: `wangc` **`119.81 ms`** / `wang_ir --no-opt` `137.07 ms` vs Blood `155.06 ms` / `clang` `119.84 ms`
  - `sieve 5M (u8)`: `wangc` **`8.87 ms`** / `wang_ir RCE` **`9.39 ms`** vs Blood `11.07 ms` / `clang` `6.99 ms`
  - `word_freq 100k`: `wangc` **`4.57 ms`** / `wang_ir` `6.90 ms` (`min 5.67 ms`) vs Blood `5.32 ms`
  - `json_parse 10k DOM (497 KB)`: `35.70–37.29 ms → 7.04 ms` (`wangc`, `min 5.68 ms`) / `8.57 ms` (`wang_ir`, `min 6.20 ms`) vs Blood `3.40 ms` (`json_sum_field_i64` stream: `5.37 ms` / `min 4.52 ms`)
  - Binary size (`hello`): **`16.3 KB`** (`wang_ir`) / `32.8 KB` (`wangc`) vs Blood `165.7 KB` (`10.2×` smaller)
  - Cold compile (`hello`): **`21.4 ms`** (`wang_ir`) vs Blood `532.3 ms` (`24.9×` faster)

## [0.1.130] - 2026-12-31
### Added
- **Silo static Git library registry integration** in `tools/wang_pkg.wg`: added `sync` (clones/pulls `karawangdev/silo`), `search [query]`, `info <name>`, and bare `wang_pkg add <silo_name>` resolution via `WANG_SILO_DIR` / `~/.cache/wang/silo`.

## [0.1.129] - 2026-12-31
### Performance
- **`tools/wang_ir.wg` ARM64 general `2^k ± 1` MUL strength reduction** (`17, 31, 33, 63, 65, ...` → `add lsl` / `lsl + sub`, preserving single-instruction `MADD`/`MSUB` fusion via `can_fuse_ma` guard).
- **`tools/wang_ir.wg` 4-lane scaled-IV + shared-shift kernel (`arm64_try_mul_shift_reduce`)**: eliminates `MUL` via running `iv_c += 4*C`, shares a single `lsr` across 4 aligned lanes (`k >= 2`, `iv % 4 == 0`), and handles `opt_unroll_fn`'s 4-accumulator merge at `L3`.
- **Measured `3.37×` speedup** on `200M` `i*31 ^ (i>>3)` (Apple Silicon, checksum `620004293460898048`): `wang_ir` zero-`cc` (`16 KB`) **`165 ms → 49.00 ms`** (`runs=[49, 48, 48, 49, 49]`), matching `clang -O3` (`49.84 ms` quiet / `62.30 ms` loaded) and `Rust 1.98.1 -O3` (`53.55 ms` quiet / `60.67 ms` loaded, `490 KB`). `82/82` `ir_test.sh` PASS.

## [0.1.128] - 2026-12-31
### Added
- **`std/regex.wg`**: bounded quantifiers `{n}`, `{n,}`, `{n,m}` (capped at `256`, linear-time ReDoS-immune Thompson NFA via fresh atom re-parse, literal fallback on non-numeric `{foo}`) and **`regex_split(pat, text)`**.
- Restored `regex_match("^[0-9a-f]{64}$", s)` in `apps/tap_lint.wg` (verified `4/4 OK` on real `homebrew-tap/Formula/`).
- Verified `tests/regex_test.wg` across `wangc`, `macos-arm64` (`30 KB`), `c`, and `wasi` (`28 KB`).

## [0.1.127] - 2026-12-31
### Changed
- Synced `docs/support-matrix.md`, `wang-web`, and `homebrew-tap` to `v0.1.127` (6/6 zero-`cc` UDP DNS, upgraded DX tooling `wang_lsp` v2 / `wang_pkg` v2 / `wang_fmt` / `wang_test`, 3 dogfooding apps under `apps/`, and fresh median-of-5 benchmark vs `clang -O3` & `Rust 1.98.1 -O3`).

## [0.1.126] - 2026-12-31
### Performance
- **`tools/wang_ir.wg` ARM64 loop codegen**: reuse LICM-hoisted constant registers (`hreg_*`) inside `MUL` (`hc_a`), `MADD`, and `MSUB` emitters, eliminating 5 redundant `mov x11, #imm` loads per 4× unrolled loop + tail (16 vs 20 insns per 4 iters).
- Fresh median-of-5 benchmark vs `clang -O3` & `Rust 1.98.1 -O3`: 200M serial XOR×mul `wang_ir` `251.00 ms` (`16 KB`) = `wangc` `251.00 ms` = `clang` `251.08 ms` = `Rust` `251.46 ms`; 200M throughput `i*31 ^ (i>>3)`: `wangc` `95 ms` vs `Rust` `95.53 ms` vs `clang` `91.60 ms` (`wang_ir` scalar `165 ms`); `fib(38)` recursive: `wangc` `158 ms`, `clang` `156.21 ms`, `Rust` `158.97 ms`, `wang_ir --no-opt` `178 ms`.

## [0.1.125] - 2026-12-31
### Added
- **Dogfooding app 3/3 — `apps/notes_api.wg`** (115 KB pure-Wang micro API service combining SQLite3 + `std/jwt.wg` HS256 + `std/rate_limit.wg` + `kqueue`/`epoll` `net_ev_*` + `std/json.wg` + `std/log.wg`). Verified live end-to-end (`NOTES_API_LIVE_ALL_PASS`: `/health`, `401`, JWT auth, SQL escaping, SQLite CRUD, `429` rate limit).

## [0.1.124] - 2026-12-31
### Added
- **Dogfooding app 2/3 — `apps/wang_site.wg`** (82 KB pure-Wang static docs/blog generator reusing `std/markdown.wg`, `std/template.wg`, `std/path.wg`, `std/log.wg`): parses `---` frontmatter, builds responsive HTML pages with sidebar nav & dark-mode support, `index.html`, and `sitemap.xml` (`--base-url`). Verified XSS-safe in 31 ms.

## [0.1.123] - 2026-12-31
### Added
- **Dogfooding app 1/3 — `apps/tap_lint.wg`** (82 KB pure-Wang CLI reusing `std/regex.wg`, `std/semver.wg`, `std/diff.wg`): validates `homebrew-tap` / `krwg-tap` Ruby formulas (class, https URLs, 64-hex `sha256`, `install`/`test` blocks, version parity), `--json`, and `--bump` unified diff preview. Verified against all 4 live formulas in `karawangdev/homebrew-tap/Formula/` (`4/4 OK`).

## [0.1.122] - 2026-12-31
### Added
- **`tools/wang_test.wg`** (50 KB pure-Wang test runner): auto-discovers `*_test.wg`, times each test in ms, supports `--filter`, `--skip`, `--json`, and non-zero exit on failure. Added `make install-test`.

## [0.1.121] - 2026-12-31
### Added
- **`tools/wang_fmt.wg`** (50 KB pure-Wang canonical formatter reusing `std/diff.wg`): string/comment-safe 4-space brace indentation, `--check`, `--write`, `--diff`. Verified idempotent across all 25 `std/*.wg`. Added `make install-fmt`.

## [0.1.120] - 2026-12-31
### Added
- Upgraded **`tools/wang_pkg.wg` v2** (98 KB pure-Wang binary, reusing `std/sha256.wg`, `std/toml.wg`, `std/semver.wg`): added `remove`, `update`, `tree` (transitive dep tree), `check` (SemVer range check), `--req <range>` SemVer enforcement on `add`/`install`/`update`, and fail-closed SHA-256 `wang.lock` verification.

## [0.1.119] - 2026-12-31
### Added
- Upgraded **`tools/wang_lsp.wg` v2** (130 KB pure-Wang binary, 12 LSP methods verified): live `didChange` diagnostics via temp file in same directory, `signatureHelp`, `references`, `rename`, `formatting`, `workspace/symbol`, and 107 completions/hover signatures covering all 25 `std/` modules & `net_ev_*`/`net_poll_batch`/`net_udp_query_hex`.

## [0.1.118] - 2026-12-31
### Added
- Zero-`cc` `ws2_32.dll` raw UDP (`__rt_net_udp_query_hex`) on **`windows-x86_64` & `windows-arm64` PE32+**, reusing the existing 11 imports (zero new DLL imports) with Windows `DWORD ms` `SO_RCVTIMEO`.
- **`std/dns.wg` (`net_udp_query_hex`) now reaches 6/6 native/C targets** (`macos-arm64`, `linux-arm64`, `linux-x86_64`, `windows-arm64`, `windows-x86_64`, `c`).
- Added live loopback UDP DNS tests on `windows-latest` & `windows-11-arm` in `.github/workflows/verify-x86_64.yml`.

## [0.1.117] - 2026-12-31
### Added
- Zero-`cc` raw UDP syscall `__rt_net_udp_query_hex` on `linux-x86_64` ELF64 (`socket(SOCK_DGRAM)` + `setsockopt(SO_RCVTIMEO)` + `connect` + `write` + `read` + `close` + inline hex codec; 15 KB standalone binary).
- Added live loopback UDP DNS verification test to `.github/workflows/verify-x86_64.yml` (`46/46` parity suite).

## [0.1.116] - 2026-12-31
### Docs & Ecosystem
- Full Wave 29–32 wrap-up: **25 pure-Wang `std/` modules**, **6/6 native/C targets at `40/40`** (incl. `wapi_fullstack.wg` 9-module app at `42–48 KB` ARM64), native `kqueue`/`epoll` (`10,551 RPS` vs C `clang -O3` `10,790 RPS`), `listen(512)` + `TCP_NODELAY` across zero-`cc` backends.
- Synced `README.md`, `docs/support-matrix.md`, `wang-web`, and `homebrew-tap` to `v0.1.116`.

## [0.1.115] - 2026-12-31
### Changed
- Zero-`cc` socket parity: `listen` backlog bumped `64 → 512` across ALL 5 native backends (`macos-arm64`, `linux-arm64`, `linux-x86_64`, `windows-arm64`, `windows-x86_64`), and `TCP_NODELAY=1` enabled in `net_tcp_accept` on `macos-arm64`, `linux-arm64`, and `linux-x86_64`.

## [0.1.114] - 2026-12-31
### Added
- `examples/wapi_fullstack.wg`: portable pure-Wang full-stack web app combining **9 `std/` modules** (`http_server`, `template`, `markdown`, `cookie`, `jwt`, `rate_limit`, `kv`, `uuid`, `log`), verified live over HTTP (SSR HTML, HS256 JWT + `Set-Cookie`, authenticated WAL persistence, 301 redirect, 401 guard, 404).

## [0.1.113] - 2026-12-31
### Added
- Pure-Wang `std/diff.wg` (LCS line diff & unified diff formatter) + `tests/diff_test.wg`. Zero OS syscalls — works on ALL 8 targets (`16 KB` macOS ARM64, `8.6 KB` WASI). Brings pure-Wang `std/` to **25 modules**!

## [0.1.112] - 2026-12-31
### Added
- Pure-Wang `std/cookie.wg` (RFC 6265 `Cookie` parser & sanitized `Set-Cookie` builder with `HttpOnly`/`Secure`/`SameSite`) and `std/rate_limit.wg` (fixed-window per-key limiter) + `tests/web_sec_test.wg`. Zero OS syscalls — works on ALL 8 targets (`16 KB` macOS ARM64, `9.3 KB` WASI).

## [0.1.111] - 2026-12-31
### Added
- Native O(ready) **`kqueue` (macOS/BSD) / `epoll` (Linux)** event-loop builtins in `wangc` (`net_ev_create`, `net_ev_add`, `net_ev_del`, `net_ev_wait`) + `examples/wapi_ev_server.wg` (`66 KB` stripped).
- 20-client keep-alive apples-to-apples (Apple Silicon): Wang `kqueue` **`10,551 RPS`** (med `1.160 ms`) vs hand-written `clang -O3` `kqueue` `10,790 RPS` (med `1.190 ms`) vs Node.js `v26` `16,118 RPS` (med `0.879 ms`).
### Fixed
- `.github/workflows/verify-x86_64.yml`: skip `wangc`-only `wapi_batch_server.wg` and `wapi_ev_server.wg` in `wang_ir` `linux-arm64` compile loop.

## [0.1.110] - 2026-12-31
### Docs & Ecosystem
- Wave 25–28 wrap-up: **22 pure-Wang `std/` modules**, **6/6 native/C targets at `39/39`** (incl. live Windows `WSAPoll` CI), zero-`cc` raw UDP DNS on ARM64 (`16 KB` Mach-O / `15 KB` ELF64), `net_poll_batch` (`10,815 RPS` vs `clang -O3` `poll` batch `11,061 RPS`).
- Updated `README.md`, `docs/support-matrix.md`, `wang-web`, and `homebrew-tap` to `v0.1.110`.

## [0.1.109] - 2026-12-31
### Added
- Zero-`cc` raw UDP syscall `__rt_net_udp_query_hex` on **`macos-arm64` & `linux-arm64`** (`socket(SOCK_DGRAM)` + `setsockopt(SO_RCVTIMEO)` + `connect` + `write` + `read` + `close` + inline hex codec). Pure-Wang `std/dns.wg` now resolves domain names natively **without `cc`/`getaddrinfo`**.

## [0.1.108] - 2026-12-31
### Added
- `std/http_server.wg` extras: `http_query_get` (`+` & `%XX` decoding), `http_resp_html`, `http_resp_redirect_raw`/`http_resp_redirect`, `http_resp_no_content_raw`/`http_resp_no_content`, and `http_mime_type` + `tests/http_server_extras_test.wg`.

## [0.1.107] - 2026-12-31
### Changed / Added
- Single-syscall batch `net_poll_batch(fds, n, out_ready, ms)` in `wangc` (replaces `O(N)` per-client `poll(1)` syscalls with a single `poll(pfds, n, ms)` per tick).
- `TCP_NODELAY` enabled on `net_tcp_accept` and `listen` backlog bumped `64 → 512` in `wangc`.
- Added `examples/wapi_batch_server.wg` concurrent keep-alive server using `net_poll_batch`.

## [0.1.106] - 2026-12-31
### Added
- Pure-Wang `std/markdown.wg` (zero-dep XSS-safe Markdown → HTML converter: ATX headings, fenced code blocks, blockquotes, unordered lists, bold/italic/inline code, safe links) + `tests/markdown_test.wg`. Zero OS syscalls — works on ALL 8 targets including Windows & WASI (`12 KB` WASI, `32 KB` macOS ARM64).

## [0.1.105] - 2026-12-31
### Added
- Pure-Wang `std/template.wg` (Mustache-subset `{{var}}` HTML-escaped / `{{{var}}}` raw templating) and `std/log.wg` (structured JSON & ANSI CLI level logger) + `tests/template_log_test.wg`. Zero OS syscalls — works on ALL 8 targets including Windows & WASI (`12 KB` WASI, `32 KB` macOS ARM64).

## [0.1.104] - 2026-12-31
### Added
- Pure-Wang `std/uuid.wg` (RFC 4122 UUID v4 formatter, validator & seedable xorshift64* generator) and `std/semver.wg` (parse, compare, `^`/`~`/`>=` range matching) + `tests/uuid_semver_test.wg`. Zero OS syscalls — works on ALL 8 targets including Windows & WASI.
- Includes `bootstrap/seed.c` synced to `0.1.104` (covering `0.1.103` `WSAPoll` bump as well).

## [0.1.103] - 2026-12-31
### Added
- Windows **`WSAPoll`** (11th `ws2_32.dll` import, IAT `+1480`, ILT `+1560`) on **both `windows-x86_64` and `windows-arm64` PE32+**, lifting all **6/6 native/C targets to `39/39` runnable examples** (incl. `examples/wapi_poll_server.wg`).
- Added live `poll_test.exe` checks to both `windows-latest` & `windows-11-arm` in `.github/workflows/verify-x86_64.yml`.

## [0.1.102] - 2026-12-31
### Docs & Ecosystem Sync
- Locked in **17 pure-Wang `std/` modules**, **39 runnable examples**, verified apples-to-apples benchmarks (vs `clang -O3`, `Node.js v26`, `Python 3.15`), and synced `karawangdev/wang-web` & `karawangdev/homebrew-tap` to `v0.1.102`.

## [0.1.101] - 2026-12-31
### Added
- Pure-Wang RFC 1035 DNS A-record query builder & response parser (**`std/dns.wg`**: `dns_build_query_hex`, `dns_parse_a_hex`) + `tests/dns_test.wg`. Zero syscalls — works on all 8 targets incl. `wasm`/`wasi`.
- **`net_udp_query_hex(server_ip, port, req_hex, timeout_ms)`** in `wangc` & `--target=c` (verified live against a loopback UDP mock DNS responder).

## [0.1.100] - 2026-12-31
### Added
- Pure-Wang zero-syscall **`std/datetime.wg`** (Howard Hinnant exact UTC ISO-8601, leap years, RFC 7231 HTTP Date) & **`std/path.wg`** (POSIX `path_clean`, `path_join2`, `path_dirname`, `path_basename`, `path_extname`, zero `pop()` dependency) + `tests/util_test.wg`. Verified `UTIL_TEST_ALL_PASS` on `wangc`, `macos-arm64` (`15.6 KB`), `c`, and `wasi` (`12.2 KB`).

## [0.1.99] - 2026-12-31
### Added
- Verified HTTPS/1.1 client helper **`std/http_tls.wg`** (`https_get_raw`, `https_post_raw`, `https_request_raw`, URL parser) built on `wangc`'s strict OpenSSL TLS 1.2/1.3 + `std/http.wg` parser/dechunker.
- Added `tests/http_tls_test.wg` (verified live `GET https://example.com/` returning HTTP 200 & refused-port fail-closed).

## [0.1.98] - 2026-12-31
### Added
- Pure-Wang HTTP/1.1 **keep-alive** helpers (`http_req_wants_close`, `http_resp_keepalive_raw`, `http_resp_keepalive_send`) in `std/http_server.wg`.
- Concurrent multi-client `poll()` event-loop server **`examples/wapi_poll_server.wg`** verified with 20 simultaneous keep-alive clients vs `node:http` & `Python`.

## [0.1.97] - 2026-12-31
### Added
- **`net_poll_fd(fd, timeout_ms)`** POSIX `poll(2)` / Linux ARM64 `ppoll(2)` readiness syscall across `wangc`, `--target=c`, `macos-arm64`, `linux-x86_64`, and `linux-arm64` (Windows PE32+ fails closed until `WSAPoll`).
- Added `tests/poll_test.wg` verifying bad-fd error, timeout (`0`), ready listener (`1`), and ready accepted client socket (`1`).

## [0.1.96] - 2026-12-31
### Added
- Pure-Wang zero-syscall config parsers: **`std/toml.wg`** (tables, inline comments, quoted strings, ints, bools) & **`std/dotenv.wg`** (`export` prefix, quotes, comments) + `tests/config_test.wg`. Verified `CONFIG_TEST_ALL_PASS` on `wangc`, `macos-arm64` (`14.6 KB`), `c`, and `wasi` (`12.5 KB`).

## [0.1.95] - 2026-12-31
### Added
- **`chr(byte)`** builtin across **`wangc` and all 8 `wang_ir` targets** (`macos-arm64`, `linux-arm64`, `linux-x86_64`, `windows-x86_64`, `windows-arm64`, `c`, `wasm`, `wasi`).
- **Full RFC 8259 UTF-8 `\uXXXX` + surrogate pair encoder** in `std/json.wg` (`U+0000..U+10FFFF` → valid 1/2/3/4-byte UTF-8, removing the old `?` placeholder).

## [0.1.94] - 2026-12-31
### Docs & Ecosystem Sync
- Locked in **6/6 native/C targets at `38/38`**, **11 pure-Wang `std/` modules**, selective opt-in **SQLite3** & verified **OpenSSL TLS 1.2/1.3** (`wangc`), CI [`52846160275`](https://github.com/karawangdev/wang/actions/runs/52846160275) (**4/4 hardware runners GREEN** incl. live `http_server` on Linux x64/ARM64 & Windows x64/ARM64) and [`52846160285`](https://github.com/karawangdev/wang/actions/runs/52846160285) (`CI` **GREEN**).
- Refreshed `README.md` (removed stale `74/74` / `35/35` / duplicate `linux-arm64` matrix rows) & `docs/support-matrix.md`.
- Synced `karawangdev/wang-web` (`wang-web.pages.dev`) and `karawangdev/homebrew-tap` (`Formula/wang.rb`) to `v0.1.94`.

## [0.1.93] - 2026-12-31
### Added
- Selective opt-in **SQLite3** (`sqlite_open`, `sqlite_exec`, `sqlite_query_json`, `sqlite_close`) in `wangc` — auto-links `-lsqlite3` only when used (`tests/sqlite_test.wg`). Zero overhead for non-DB binaries.
- Selective opt-in **verified OpenSSL TLS 1.2/1.3** (`net_tls_connect`, `net_tls_send`, `net_tls_recv`, `net_tls_close`) in `wangc` — enforces `SSL_VERIFY_PEER`, system CA trust paths, SNI, and strict `X509_VERIFY_PARAM_set1_host` hostname verification (`tests/tls_test.wg`, fail-closed on bad/expired certs).

## [0.1.92] - 2026-12-31
### Added
- Pure-Wang append-only persistent KV store (`std/kv.wg`: `kv_open`, `kv_get`, `kv_set`, `kv_del`, `kv_has`, `kv_len`, `kv_compact` with escaped tab-delimited WAL & zero `map_del` dependency) + `tests/kv_test.wg`.
- HTTP server middleware helpers in `std/http_server.wg`: `http_bearer_token`, `http_resp_cors_raw`, `http_resp_cors_send`, and `http_log_json`.
- Fixed missing `wg_fn___rt_fs_append` in `tools/wang_ir.wg` `--target=c` emitter.

## [0.1.91] - 2026-12-31
### Added
- Pure-Wang RFC 2104 HMAC-SHA256 + constant-time comparison (`std/hmac.wg`) and HS256 JWT sign/verify (`std/jwt.wg`, rejects `alg=none` & tampered signatures). Zero OS syscalls — works on all 8 targets incl. `wasm`/`wasi` (`17 KB` WASI `.wasm`).
- Added `tests/auth_test.wg` verifying RFC 4231 Test Case 1 & Test Case 6 (131-byte `0xaa` key) + JWT round-trip & tamper fail-closed checks.

## [0.1.90] - 2026-12-31
### Added
- Windows `ws2_32.dll` server sockets (`bind`, `listen`, `accept`, `setsockopt` — `DWORD` ms timeout) on **both `windows-x86_64` and `windows-arm64` PE32+**, lifting all **6/6 native/C targets to `38/38` runnable examples** (incl. `examples/wapi_server.wg`).
- Expanded `ws2_32.dll` ILT/IAT to 10 entries (`+1312` / `+1400`, Hint/Name `+1500..+1542`, preserving `kernel32.dll` and `wg_wsa_inited @ +1280`).
- Added live `http_server_test.exe` loopback CI checks to both `windows-latest` and `windows-11-arm` in `.github/workflows/verify-x86_64.yml`.

## [0.1.89] - 2026-12-31
### Added
- Native TCP server primitives: `net_tcp_listen(host, port)`, `net_tcp_accept(sfd)`, and `net_tcp_set_timeout(fd, timeout_ms)` in `wangc`, `--target=c`, `macos-arm64`, `linux-x86_64`, and `linux-arm64` (Windows PE32+ fails closed with a named error until `v0.1.90` `ws2_32.dll` server port).
- Pure-Wang HTTP/1.1 server & router module (`std/http_server.wg`): request line/header/body parsing, `Content-Length`-aware reader (1 MiB cap), `:param` path routing, and JSON/text/error responders.
- Added `tests/http_server_test.wg` (unit + live loopback server mode) and `examples/wapi_server.wg` (standalone JSON API server example).

## [0.1.88] - 2026-12-31
### Docs & Ecosystem Sync
- Locked in verified **6/6 native/C targets at `37/37`** across `docs/support-matrix.md` & `README.md` with CI run `52826556071` (**4/4 GREEN**: `linux-x86_64` `44/44`, `linux-arm64` `9/9 + 37/37`, `windows-x86_64` `44/44`, `windows-arm64` `25/25`, both Windows runners verified live `ws2_32.dll` HTTP/1.1).
- Synced `karawangdev/wang-web` (`wang-web.pages.dev`) and `karawangdev/homebrew-tap` (`Formula/wang.rb`) to `v0.1.88`.

## [0.1.87] - 2026-12-31
### CI & Verification
- Added live loopback `ws2_32.dll` `http_test.exe`, `codec_test.exe`, `csv_test.exe`, and `sha256_test.exe` to real `windows-11-arm` CI (joining `windows-latest` **`44/44 PASS`** from run `52825934248`).
- Fixed `linux-arm64` CI compile counter label (`37/37` instead of `37/35`).

## [0.1.86] - 2026-12-31
### Added
- **Windows `ws2_32.dll` TCP sockets & `arena` compatibility on `windows-x86_64` & `windows-arm64` PE32+** (`WSAStartup`, `socket`, `connect`, `send`, `recv`, `closesocket` in expanded 2048 B `.idata` descriptor table at `+1024..+1280`, preserving all existing `kernel32.dll` offsets). Lifts BOTH Windows targets to **`37/37` runnable examples** (`6/6` native/C targets at 100%).
- Added `http_test.exe`, `codec_test.exe`, `csv_test.exe`, and `sha256_test.exe` checks to `windows-latest` CI.

## [0.1.85] - 2026-12-31
### Added
- **Pure-Wang FIPS 180-4 SHA-256 (`std/sha256.wg`)** — zero OS syscalls, zero shell calls; verified against all 4 official NIST vectors across `wangc`, `macos-arm64` (`14.4 KB`), `c`, and `wasi` (`10.8 KB`).
- Added `tests/sha256_test.wg`.
### Changed
- **`tools/wang_pkg.wg`**: switched `_pkg_sha256_dir` from shell `sha256sum`/`shasum` to pure-Wang `std/sha256.wg` (zero external hash binaries, deterministic sorted hashing).

## [0.1.84] - 2026-12-31
### Added
- **Pure-Wang RFC 4180 CSV parser & writer (`std/csv.wg`)** — zero OS syscalls (works on ALL 8 targets incl. `wasm`/`wasi`). Handles quoted fields, escaped `""`, embedded commas/newlines, CRLF/LF, trailing empty fields.
- Added `tests/csv_test.wg` verifying round-trip & edge cases across `wangc`, `macos-arm64`, `c`, and `wasi`.

## [0.1.83] - 2026-12-31
### Added
- **Pure-Wang `std/base64.wg` & `std/url.wg`** — zero OS syscalls (works on ALL 8 targets incl. `wasm`/`wasi`):
  - RFC 4648 Base64 (`base64_encode`, `base64_decode`, `base64_url_encode`, `base64_url_decode`).
  - URL percent-encoding/decoding & query parser (`url_encode`, `url_decode`, `url_query_parse`).
- Added `tests/codec_test.wg` verifying RFC 4648 §10 & URL query vectors across `wangc`, `macos-arm64`, `c`, `wasm`, and `wasi`.

## [0.1.82] - 2026-12-31
### Added
- **Two flagship pure-Wang dogfood apps**:
  - `examples/wjson_lint.wg` — WASI Preview 1 JSON validator & regex key filter (`args` + `fs_read` + `std/json.wg` + `std/regex.wg`), compiles to `33 KB` raw `.wasm` running directly in `node:wasi`.
  - `examples/wapi_client.wg` — native HTTP/1.1 + JSON + regex + scoped-arena API client (`std/http.wg` + `std/json.wg` + `std/regex.wg` + `arena_mark`/`arena_reset`), compiles to `35 KB` zero-libc ARM64 Mach-O.
### Docs
- Refreshed `docs/support-matrix.md` and `README.md` with full 8-target audit & real-hardware CI run IDs (`52820752117`, `52818207488`, `52720498904`).

## [0.1.81] - 2026-12-31
### Added
- **Explicit scoped arena memory (`arena_mark()`, `arena_reset(mark)`, `arena_used()`)** across `wangc`, `macos-arm64`, `linux-arm64`, and `linux-x86_64` (fail-safe bounds check inside active arena chunk).
- Added `tests/arena_test.wg` proving O(1) flat memory across 100,000 allocation iterations (no chunk growth).

## [0.1.80] - 2026-12-31
### Added
- **Pure-Wang stdio JSON-RPC 2.0 LSP server (`tools/wang_lsp.wg` + `wangc lsp` + `make install-lsp`)**, dogfooding `std/json.wg`:
  - `initialize`, `didOpen`, `didChange`, `didSave` (live `publishDiagnostics` via `wangc check --json`), `hover` (builtins incl. Wave 11 + local/imported declarations), `definition` (same-file + cross-`import`), `completion`, `documentSymbol`, `shutdown`, `exit`.
- Added byte-exact stdio framing builtins (`stdin_read_line`, `stdin_read_n`, `stdout_write_raw`) to `bootstrap/wangc_mini.wg`.

## [0.1.79] - 2026-12-31
### Added
- **Offline-first package manager (`tools/wang_pkg.wg` + `wangc pkg` + `make install-pkg`)**:
  - `init`, `add <name> <path|git_url#tag>`, `install`, `verify`, `list`.
  - Reads/writes `wang.toml` `[dependencies]` and deterministic SHA-256 `wang.lock` lockfile; **fails closed** on missing deps or hash mismatch (compatible with `krwg-tap`).

## [0.1.78] - 2026-12-31
### Fixed
- **`linux-x86_64` `__rt_net_tcp_recv` REX byte (`0x43` → `0x41`)**: fixed NUL-terminator store from `mov byte [r14+r8], 0` to `mov byte [r14+rax], 0` (caught by real `ubuntu-latest` CI run `52817313003`, where `ubuntu-24.04-arm` already passed `8/8 + 35/35`).

## [0.1.77] - 2026-12-31
### Added
- **Native zero-dependency TCP sockets (`net_tcp_connect`, `net_tcp_send`, `net_tcp_recv`, `net_tcp_close`)** across `wangc`, `macos-arm64`, `linux-arm64`, `linux-x86_64`, and `--target=c`:
  - Raw kernel syscalls (zero libc/libSystem) on `macos-arm64` (`SYS_socket=97`, `SYS_connect=98`), `linux-arm64` (`198`/`203`), and `linux-x86_64` (`41`/`42`) with IPv4 dotted-quad parser.
  - POSIX sockets + `getaddrinfo` DNS resolution on `--target=c` and `wangc`.
- **Pure-Wang HTTP/1.1 client (`std/http.wg`)**: `http_get_raw`, `http_post_raw`, `http_client_get`, `http_client_post`, `http_request_raw`, `http_status`, `http_headers`, `http_header` (case-insensitive), `http_body` (with automatic `Transfer-Encoding: chunked` decoding), URL parsing helpers.
- Added `tests/http_test.wg` + live Python loopback HTTP/1.1 server test in `tests/ir_test.sh` (GET, POST JSON, chunked transfer encoding, 404, connection-refused fail-closed) across `wangc`, `macos-arm64`, and `c`.

## [0.1.76] - 2026-12-31
### Added
- **Pure-Wang linear-time Thompson NFA regex engine (`std/regex.wg`)** — ReDoS-immune, zero OS syscalls, works across all targets (`macos-arm64`, `c`, `linux-x86_64`, `linux-arm64`, `windows-x86_64`, `windows-arm64`, `wasm`, `wasi`):
  - Syntax: literals, escapes (`\. \* \+ \? \( \) \| \[ \] \\ \^ \$ \n \t \r`), `.`, `[abc]`, `[a-z]`, `[^abc]`, `\d \D \w \W \s \S`, quantifiers `* + ?`, grouping `( ... )`, alternation `|`, anchors `^ $`.
  - API: `regex_compile`, `regex_ok`, `regex_error`, `regex_match`, `regex_full_match`, `regex_find`, `regex_find_start`, `regex_find_end`, `regex_replace`, plus compiled-handle helpers.
- Added `tests/regex_test.wg` verifying edge cases, ReDoS immunity (`a?^25 a^25`), and malformed patterns across `wangc`, `macos-arm64`, `c`, `wasm`, and `wasi`.

## [0.1.75] - 2026-12-31
### Added
- **Pure-Wang RFC 8259 JSON parser, DOM inspector, builder & serializer (`std/json.wg`)** — zero OS syscalls, works across all targets (`macos-arm64`, `c`, `linux-x86_64`, `linux-arm64`, `windows-x86_64`, `windows-arm64`, `wasm`, `wasi`):
  - Full validation: rejects trailing data, leading zeros, invalid fractions/exponents, trailing commas, unescaped control chars `< 0x20`, invalid escapes, lone surrogates, malformed `\uXXXX`, unclosed containers/strings.
  - DOM & path queries: `json_parse`, `json_ok`, `json_error`, `json_root`, `json_kind`, `json_kind_name`, `json_is_null`, `json_as_bool`, `json_as_str`, `json_as_i64`, `json_len`, `json_at`, `json_has_key`, `json_get_node`, `json_key_at`, `json_path`.
  - Builder & serializer: `json_new_doc`, `json_new_null/bool/i64/num/str/arr/obj`, `json_arr_push`, `json_obj_set`, `json_set_root`, `json_stringify`, `json_roundtrip`.
- Added `tests/json_test.wg` verifying primitives, escapes, nested round-trip, builder API, and 19 malformed inputs across `wangc`, `macos-arm64`, `c`, and `wasi`.
### Fixed
- **`bootstrap/wangc_mini.wg`**: emit `WgVecI64` (`u_vec_i64 = true`) whenever `map_*`/`buf_*`/`sbuf_*` builtins are used, fixing `unknown type name 'WgVecI64'` in programs that use maps without filesystem/sys builtins.

## [0.1.74] - 2026-12-30
- **Fix Stage-0 C bootstrap compatibility in `x64_try_sse2_shift_reduce`:**
  - Replaced `map_del(cmap, dk)` with `defs[dk] == 1` check so `wangc` (C99 Stage-0 bootstrap) compiles `tools/wang_ir.wg` cleanly without implicit declaration warnings/errors.

## [0.1.73] - 2026-12-30
- **Fix `x86_64` SSE2 auto-vectorizer constant map (`x64_regalloc` leaves `v_has_c` empty):**
  - Added single-def `CONST_I64` scan (`cmap`) and `x64_sse2_match_iter` inside `x64_try_sse2_shift_reduce` so the SSE2 2× `2d` (`4 i64/iter`) pre-loop actually fires on both `linux-x86_64` (`+332 B`) and `windows-x86_64` (`+332 B`).

## [0.1.72] - 2026-12-30
- **Wave 10 cross-arch SIMD (`x86_64` SSE2 `2× i64` + `linux-arm64` NEON+`USRA.2D` CI proof):**
  - Added `x64_try_sse2_shift_reduce` (2× `2d` = `4 i64/iter` using volatile `rax/rcx/rdx/r8` and `xmm0-xmm5`, ABI-safe on both SysV Linux x86_64 and MS Windows x86_64; guards `iv >= 0` and `lim > k_sub`; handles `ADD`, `SUB`, `BXOR`, `BOR`, `BAND` with `ADD`/`BXOR` acc).
  - Added real-hardware SIMD parity & 50M A/B timing checks to `.github/workflows/verify-x86_64.yml` on `ubuntu-latest` (SSE2), `windows-latest` (SSE2), and `ubuntu-24.04-arm` (NEON+`USRA.2D`).
  - Documented honest non-memo `fib_nm(38)` finding: Wang `v0.1.71` shrink-wrap (`132.49 ms`) vs `clang -O2` (`121.29 ms`, `1.09×`); reverted a multi-arg TRCE experiment after interleaved A/B measured slower (`138.54 ms` / `154.90 ms`).

## [0.1.71] - 2026-12-30
- **Fix real `linux-arm64` ELF64 bugs caught by `ubuntu-24.04-arm` CI:**
  - Read `argc`/`argv` from `[sp]` and `sp + 8` on Linux ARM64 `_start` (fixes `args_count()`, `arg(i)`, and `env_get()`).
  - Implemented Linux ARM64 `__rt_proc_run` via raw syscalls (`pipe2`/`clone`/`dup3`/`execve` with inherited `envp`/`read`/`wait4`/`exit_group`, stripping trailing CR/LF).

## [0.1.70] - 2026-12-30
- **WASM/WASI tombstone `map_del` (`__w_map_del`) + Wave 9 support matrix refresh:**
  - Upgraded `__w_map_slot` (tombstone `key == 1` reuse, safe probe bound, rehash skip) and `__w_map_keys` (skip tombstones), and added `__w_map_del` (`43 + imp_shift`).
  - All `map_*` operations (`new/len/has/get/set/inc/del/keys`) now pass across **every backend** including `wasm` and `wasi`; verified delete, miss, `map_keys`, re-insert, and 40-key tombstone rehash in Node.js (`3,1,0,2,0,2,99,3,23,0,39`).
  - Refreshed `docs/support-matrix.md` and `README.md` with Wave 9 evidence.

## [0.1.69] - 2026-12-30
- **Real `linux-arm64` runtime CI (`ubuntu-24.04-arm`) + `ci.yml` hygiene:**
  - Added `linux-arm64` job to `.github/workflows/verify-x86_64.yml` executing real `linux-arm64` ELF64 binaries (`hello`, `fib`, `fs_*`/`time_ms`/`env_get`/`proc_run`/`map_*`/`str_*`/`args`) and compile-checking `35/35` examples on `ubuntu-24.04-arm`.
  - Updated `.github/workflows/ci.yml` with `concurrency` (`cancel-in-progress: true`), `paths-ignore` for docs-only commits (`**.md`, `docs/**`, `assets/**`, `llms.txt`), and removed duplicate `tags: ["v*"]` push trigger to prevent macOS runner queue cancellations.
  - Removed stale local `a.out` artifact from repo root.

## [0.1.68] - 2026-12-30
- **WASI Preview 1 CLI arguments (`args_count()` & `arg(i)` on `--target=wasi`):**
  - Added `wasi_snapshot_preview1.args_sizes_get` (`13`) and `args_get` (`14`) imports (15 imports total, `imp_shift = 25`, `prt_base = 15`).
  - Wired real `__w_args_count` and bounds-checked `__w_arg` (returns `""` on `i < 0` or `i >= argc`) when targeting WASI.
  - Verified live in Node.js `node:wasi`: `args: ["wang_cli", "karawang", "42"]` (`3, a0=wang_cli, a1=karawang, a2=42, oob=|`) and real `examples/wcount.wg` (`6,425 B` → `4 /tmp/wc_in.txt`).

## [0.1.67] - 2026-12-30
- **Wave 8 docs, support matrix & `README.md` refresh:**
  - Updated `docs/support-matrix.md` and `README.md` to reflect **`v0.1.64`–`v0.1.66`**: ARM64 NEON 4× `2d` + `USRA.2D` (`200M 70.64 ms` vs `clang -O2 70.86 ms`), `--target=wasm` **`21/35`**, and new `--target=wasi` **`21/35`** (`wasi_snapshot_preview1`, `node:wasi`-verified).
  - Updated test/self-host evidence (`77/77` IR parity, native fixed-point `786,432 B / 0 diffs`).

## [0.1.66] - 2026-12-30
- **Real WASI Preview 1 backend (`--target=wasi`: `21/35` examples, zero custom host shims!):**
  - Added `--target=wasi` (`emit_wasi` / `emit_wasm_mode` / `wasm_emit_wasi_wrappers`) emitting standard `wasi_snapshot_preview1` imports (13 imports: `fd_write`, `proc_exit`, `fd_read`, `fd_close`, `fd_seek`, `path_open`, `path_filestat_get`, `path_unlink_file`, `clock_time_get`, `environ_sizes_get`, `environ_get`, `fd_prestat_get`, `fd_prestat_dir_name`) and exporting `_start` + `memory`.
  - Automatically scans preopened directories (`fd=3..15`) to strip matching path prefixes cleanly across `node:wasi`, `wasmtime`, and `wasmer`.
  - Verified live via Node.js `node:wasi`: `fib.wg` (`5,736 B` → `102334155`), `hello.wg` (`5,879 B`), and full `fs_write`/`fs_append`/`fs_exists`/`fs_size`/`fs_count_lines`/`fs_cat`/`fs_remove`/`time_ms`/`env_get`/`read_all_stdin` (`6,474 B` → `1, 17, 3, alpha, beta, gamma, 0, 1, env=mantap, stdin=karawang_wasi`).

## [0.1.65] - 2026-12-30
- **WASM backend FS & stdin host imports (`--target=wasm`: `9/35 → 21/35`!):**
  - Extended `emit_wasm` with `imp_shift = 9` (12 imports) adding `env.fs_exists`, `env.fs_read`, `env.fs_write`, `env.fs_remove`, `env.fs_size`, and `env.read_all_stdin` while preserving pure 3-import (`fib.wg`) and 6-import (`fs_append`/`time_ms`/`env_get`) modules.
  - Added `is_wasm_t` pure-Wang `fs_cat` shim alongside `fs_count_lines`.
  - Unlocks all **21/21 non-`proc_run`** examples on `--target=wasm` (`v10_demo`, `v16_test`, `v17_test`, `wcat`, `wcount`, `wcp`, `wenv`, `wjq`, `wlog`, `wtail`, `wuniq`, `wwhich`); verified live in Node.js (`1, 17, 3, alpha, beta, gamma, 0, stdin=karawang_wasm`).

## [0.1.64] - 2026-12-30
- **ARM64 NEON 4x `2d` (`8 i64/iter`) SIMD + `USRA.2D` fusion for shift-combine reduction loops (ties `clang -O2`!):**
  - Added `neon_eor_16b`, `neon_sub_2d`, `neon_orr_16b`, `neon_ushr_2d`, `neon_usra_2d`, `neon_umov_d1`, `arm_tbnz_63`, and `neon_try_shift_reduce` in `tools/wang_ir.wg` (AAPCS64 caller-saved vectors `v0-v7`, `v16-v23` only; guards `iv >= 0` and `lim > k_sub`).
  - Matches both 1x and 4x unrolled `while iv < lim { acc <^|+>= iv <+|-|^|&||> (iv / 2^k | iv >> k); iv += 1 }`, fusing `(v + (v >> k))` into `USRA.2D`.
  - Interleaved A/B benchmark (`acc ^= i + (i / 8)`, exact output `98368`): 50M **`21.74 ms`** vs scalar `82.11 ms` (**`3.78x` faster**) vs `clang -O2` `21.33 ms`; 200M **`70.64 ms`** vs scalar `304.19 ms` (**`4.31x` faster**) vs `clang -O2` **`70.86 ms`**.

## [0.1.63] - 2026-12-30
- **Wave 7 full audit, support matrix & `README.md` refresh (`5/5` native/C backends at `35/35`!):**
  - Updated `docs/support-matrix.md` and `README.md`: **`macos-arm64` `35/35`**, **`c` `35/35`**, **`linux-x86_64` `35/35`** (`39/39` CI), **`windows-x86_64` `35/35`** (`40/40` CI), **`windows-arm64` `35/35`** (`21/21` real `windows-11-arm` CI), **`wasm` `9/35`**.
  - Verified native self-hosting fixed point (`753,664 B`, `0 diffs`).
  - Documented Wave 7 Apple Silicon loop benchmark (`46.53 ms` scalar 4-way unroll vs Clang `-O2` NEON `19.68 ms`); reverted a shifted-register `eor ..., asr #3` fusion experiment after interleaved 200M-iter A/B measured `+6.5%` slower (`379.03 ms` vs `356.02 ms`).

## [0.1.62] - 2026-12-30
- **`windows-arm64` Win32 `__rt_proc_run` & `__rt_proc_last_code` (`35/35` — 5/5 native/C backends at 100%!):**
  - Added AAPCS64 Win32 `__rt_proc_run` (`CreatePipe`/`SetHandleInformation`/`CreateProcessA "cmd.exe /c"`/`ReadFile`/`WaitForSingleObject`/`GetExitCodeProcess`, trailing CR/LF trim) and `__rt_proc_last_code` via `rc_pc` ADRP patcher pointing to `.idata + 1016`.
  - Lifts **`windows-arm64` from `21/35` → `35/35` (100%!)** — now **`macos-arm64`, `c`, `linux-x86_64`, `windows-x86_64`, AND `windows-arm64` ALL compile 35/35 runnable `examples/*.wg`!**

## [0.1.61] - 2026-12-30
- **`windows-arm64` 21-import `.idata` + Win32 `read_all_stdin`, `env_get`, & `fs_cat`:**
  - Expanded `windows-arm64` `.idata` from 15 → **21 imports (`782 / 1024 B`; `wg_last_rc` reserved at `+1016`)**: added `GetEnvironmentVariableA`, `CreatePipe`, `SetHandleInformation`, `CreateProcessA`, `WaitForSingleObject`, and `GetExitCodeProcess`.
  - Added AAPCS64 Win32 `__rt_read_all_stdin`, `__rt_env_get`, and `__rt_fs_cat` (`x18` untouched).
  - Lifts **`windows-arm64` `examples/*.wg` compilable coverage from `17/35` → `21/35`** (`wcat`, `wjq`, `wuniq`, `wwhich` native!; all 14 remaining await `__rt_proc_run`).

## [0.1.60] - 2026-12-30
- **Wave 6 support matrix & `README.md` refresh (`v0.1.55 → v0.1.60`):**
  - Updated `docs/support-matrix.md` and `README.md` with verified `examples/*.wg` counts: **`macos-arm64` `35/35`**, **`c` `35/35`**, **`linux-x86_64` `35/35`** (`39/39` CI), **`windows-x86_64` `35/35`** (`40/40` CI), **`windows-arm64` `17/35`** (`19/19` real `windows-11-arm` CI), **`wasm` `9/35`**.
  - Verified native self-hosting fixed point (`753,664 B`, `0 diffs`).

## [0.1.59] - 2026-12-30
- **`windows-arm64` 15-import `.idata` + Win32 `fs_*` & `time_ms`:**
  - Expanded `windows-arm64` `.idata` from 6 → **15 imports (`560 / 1024 B`)**: added `GetFileAttributesA`, `CreateFileA`, `ReadFile`, `CloseHandle`, `DeleteFileA`, `RemoveDirectoryA`, `GetFileSizeEx`, `SetFilePointerEx`, and `GetSystemTimeAsFileTime`.
  - Hand-assembled AAPCS64 Win32 `__rt_fs_exists`, `__rt_fs_remove`, `__rt_fs_write`, `__rt_fs_append`, `__rt_fs_size`, `__rt_fs_read`, `__rt_fs_count_lines` (64 KB streaming), and `__rt_time_ms` (`x18` untouched, zero stack args!).
  - Lifts **`windows-arm64` `examples/*.wg` compilable coverage from `8/35` → `17/35`** (`wcount`, `wcp`, `wcsv`, `wenv`, `wlog`, `wtail` native!).

## [0.1.58] - 2026-12-30
- **`windows-arm64` native IEEE-754 scalar `f64` FP & `ARENA_MARK`/`ARENA_RESET`:**
  - Ported `FADD`, `FSUB`, `FMUL`, `FDIV`, and `FCMP_{EQ,NE,LT,LE,GT,GE}` to `emit_windows_arm64_pe` reusing ARM64 scalar FP encoders (`fmov`/`fadd`/`fsub`/`fmul`/`fdiv`/`fcmp`/`cset`), plus no-op `ARENA_MARK`/`ARENA_RESET` for `HeapAlloc`-backed loop scratch.
  - Lifts `windows-arm64` `examples/*.wg` compilable coverage from **`6/35` → `8/35` (`typed_demo`, `v08_demo`)**; added `wa64_f64.exe` to real `windows-11-arm` CI.

## [0.1.57] - 2026-12-30
- **`windows-x86_64` 21-import `.idata` + Win32 `__rt_fs_cat`, `__rt_proc_run`, & `__rt_proc_last_code`:**
  - Expanded `.idata` from 16 → **21 imports (`782 / 1024 B`; `wg_last_rc` slot at `+1016`)**: added `CreatePipe`, `SetHandleInformation`, `CreateProcessA`, `WaitForSingleObject`, and `GetExitCodeProcess`.
  - Added MS x64 `__rt_fs_cat`, `__rt_proc_run` (`cmd.exe /c`, pipe stdout capture, trailing CR/LF trim), and `__rt_proc_last_code`.
  - Lifts **`windows-x86_64` `examples/*.wg` compilable coverage from `20/35` → `35/35` (100% full parity with `macos-arm64`, `linux-x86_64`, & `c`!)**

## [0.1.56] - 2026-12-30
- **`linux-x86_64` raw syscalls `__rt_fs_cat`, `__rt_proc_run`, & `__rt_proc_last_code`:**
  - Added zero-libc ELF64 `__rt_fs_cat` (`openat`/`read`/`write`/`close`), `__rt_proc_run` (`pipe2`/`fork`/`dup2`/`execve "/bin/sh -c"`/`wait4`, strips trailing CR/LF), and `__rt_proc_last_code` (saved at `0x420028`).
  - Lifts **`linux-x86_64` `examples/*.wg` compilable coverage from `20/35` → `35/35` (100% full parity with `macos-arm64` & `c`!)**

## [0.1.55] - 2026-12-30
- **Fix `macos-arm64` native `map_del` tombstone value reset & pipe-form `|> str_*` shim detection:**
  - Cleared `i64` (slot 2) and `str` (slot 3) values to `xzr` in ARM64 `__rt_map_del`, matching pure-Wang shim semantics on `map_del` → `map_inc` re-insert (`1`, not stale `prev + 1`).
  - Detected pipe-form `|> str_trim`, `|> str_split`, `|> str_join`, `|> str_index_of`, `|> str_upper`, and `|> str_lower` in `ir_append_needed_shims` — unlocks **`wenv.wg`** on **`linux-x86_64` & `windows-x86_64` (`19/35 → 20/35`)**!

## [0.1.54] - 2026-12-30
- **Wave 5 support matrix & `README.md` refresh (`v0.1.49 → v0.1.54`):**
  - Updated `docs/support-matrix.md` and `README.md` with verified `examples/*.wg` counts: `macos-arm64` **`35/35`**, `c` **`35/35`**, `linux-x86_64` **`19/35`** (`38/38` CI), `windows-x86_64` **`19/35`** (`39/39` CI), `wasm` **`9/35`**, `windows-arm64` **`6/35`** (`17/17` real `windows-11-arm` CI).
  - Verified native self-hosting fixed point (`704,512 B`, `0 diffs`).

## [0.1.53] - 2026-12-30
- **`windows-x86_64` Win32 `__rt_read_all_stdin` & `__rt_env_get`:**
  - Added 1 MB-capable `__rt_read_all_stdin` (`GetStdHandle(STD_INPUT_HANDLE)` + `ReadFile` loop, NUL-terminated).
  - Added `__rt_env_get` via `GetEnvironmentVariableA` (reusing `.idata +296` added in `v0.1.50`; no PE table layout change).
  - Full parity with `linux-x86_64` at **`19/35` runnable `examples/*.wg`!**

## [0.1.52] - 2026-12-30
- **`linux-x86_64` raw syscalls `__rt_read_all_stdin` & `__rt_env_get`:**
  - Saved `envp` pointer at `0x420020` in `_start` (`lea rax, [rsp+rax*8+16]`) and added zero-alloc leaf `__rt_env_get` scanner.
  - Added 1 MB-capable `__rt_read_all_stdin` (`SYS_read` fd `0` loop, NUL-terminated).

## [0.1.51] - 2026-12-30
- **`windows-arm64` `__rt_strbyte` + portable pure-Wang string, `map_*`, & `sort_*` shims:**
  - Added 12-instruction bounds-safe leaf `__rt_strbyte` (`x18` untouched) in `emit_windows_arm64_pe`.
  - Enabled portable pure-Wang `str_starts_with`, `str_ends_with`, `str_trim`, `str_upper`, `str_lower`, `str_join`, `str_split`, `str_index_of`, `map_*`, and `sort_*` shims on `windows-arm64`.
  - Lifts `windows-arm64` `examples/*.wg` compilable coverage from **`3/35` → `6/35` (`2×`: `ansi_cli`, `fib`, `hello`, `v09_demo`, `v09_test`, `v20_test`)**!

## [0.1.50] - 2026-12-30
- **`windows-x86_64` raw Win32 `fs_size`, `fs_read`, `fs_append`, & `time_ms`:**
  - Expanded `.idata` from 12 imports (`512 B`) to **16 imports (`1024 B`, `628 B` used)**: added `GetFileSizeEx`, `SetFilePointerEx`, `GetSystemTimeAsFileTime`, and `GetEnvironmentVariableA` (ready for `v0.1.53`).
  - Added hand-assembled MS x64 `__rt_fs_size`, `__rt_fs_read` (chunked 16 MB `ReadFile` loop), `__rt_fs_append` (`OPEN_ALWAYS` + `FILE_END`), and `__rt_time_ms` (Unix epoch milliseconds via `FILETIME`).

## [0.1.49] - 2026-12-30
- **Portable pure-Wang `map_*` & `sort_*` shims for `linux-x86_64` & `windows-x86_64`:**
  - Added open-addressing hash map (`map_new`, `map_len`, `map_has`, `map_get_i64`, `map_get_or`, `map_set_i64`, `map_inc`, `map_del`, `map_set_str`, `map_get_str`, `map_keys`) with DJB2 hashing, tombstones, and auto-resize, plus Shell sort `sort_str` & `sort_i64` in `ir_append_needed_shims`.
  - Lifts `linux-x86_64` `examples/*.wg` compilable coverage from **`13/35` → `16/35`** (`v17_test`, `wcsv`, `wlog`).
  - Zero overhead / 0 diffs on `macos-arm64` native runtime & self-host fixed point.

## [0.1.48] - 2026-12-30
- **Wave 4 support matrix, stability policy & `README.md` refresh (`v0.1.43 → v0.1.48`):**
  - Added evidence-backed `docs/support-matrix.md` and `docs/stability.md` (with CI run `52686096274` evidence and explicit unported gaps).
  - Updated `README.md`, `CHANGELOG.md`, `llms.txt`, and `SKILL.md` with verified `v0.1.47` coverage: `macos-arm64` **`35/35`**, `c` **`35/35`**, `linux-x86_64` **`13/35`** (`36/36` CI, `wcount`/`wcp`/`wtail`), `windows-x86_64` **`9/35`** (`35/35` CI, `wcount.exe`), `wasm` **`9/35`**, `windows-arm64` **`3/35`** (`16/16` real `windows-11-arm` CI).

## [0.1.47] - 2026-12-30
- **Portable pure-Wang string shims on `linux-x86_64` & `windows-x86_64` (`str_trim`, `str_upper`, `str_lower`, `str_join`, `str_split`, `str_index_of`):**
  - Routed `str_join`, `str_index_of`, `str_upper`, `str_lower`, `str_trim`, and `str_split` on `linux-x86_64` & `windows-x86_64` through pure-Wang shims in `ir_append_needed_shims` (keeping `macos-arm64`/`linux-arm64` on native assembly).
  - Added `str_shims_x64` to `.github/workflows/verify-x86_64.yml` (**`36/36` Linux ELF64 + `35/35` Windows x86_64 CI**).

## [0.1.46] - 2026-12-30
- **`linux-x86_64` ELF64 raw syscalls `__rt_fs_size`, `__rt_fs_read`, `__rt_fs_append`, & `__rt_time_ms`:**
  - Hand-assembled Linux x86_64 syscalls (`openat` `257`, `lseek` `8`, `read` `0`, `write` `1`, `close` `3`, `clock_gettime` `228`) using syscall-safe callee-saved registers (`r12`–`r15`).
  - Added `fs_read_time_lin` to `.github/workflows/verify-x86_64.yml` (**`35/35` Linux ELF64 CI**).

## [0.1.45] - 2026-12-30
- **`windows-x86_64` PE32+ raw Win32 filesystem APIs (unlocks native `examples/wcount.wg` on Windows!):**
  - Extended `windows-x86_64` `.idata` from 6 to 12 `kernel32.dll` imports (`470 B / 512 B`): added `GetFileAttributesA`, `CreateFileA`, `ReadFile`, `CloseHandle`, `DeleteFileA`, `RemoveDirectoryA`.
  - Hand-assembled Microsoft x64 ABI helpers: `__rt_fs_exists`, `__rt_fs_write`, `__rt_fs_remove` (file + dir fallback), and streaming 64KB `__rt_fs_count_lines` (missing `-1`, empty `0`, handles no trailing `\n`).
  - Added `fs_ops_win.exe` and `repo_wcount.exe` to `.github/workflows/verify-x86_64.yml` (**`34/34` Windows x86_64 CI**).

## [0.1.44] - 2026-12-30
- **`windows-arm64` PE32+ CLI arguments (`GetCommandLineA`, `__rt_args_count`, `__rt_arg`):**
  - Extended `windows-arm64` `.idata` from 5 to 6 `kernel32.dll` imports (`GetCommandLineA`, IAT @ `+96`, Size `56`).
  - Added quote-aware `__win_a64_parse_args`, `__rt_args_count`, and bounds-checked `__rt_arg` (`""` on OOB, `x18` preserved).
  - Added `wa64_cli_args.exe` (`alpha "beta gamma"`) to `.github/workflows/verify-x86_64.yml` (`16/16` real `windows-11-arm`).

## [0.1.43] - 2026-12-30
- **Wave 4 start — `windows-arm64` PE32+ `__rt_vec_*`, `__rt_i64_to_str`, & `__rt_strslice` (`x18` preserved):**
  - Hand-assembled ARM64 Win32 heap helpers in `emit_windows_arm64_pe`: `__rt_vec_{new,clone,len,get,set,push,pop}` (24B `{data, len, cap}` layout, auto-doubling growth), `INT64_MIN`-safe `__rt_i64_to_str`, clamped NUL-terminated `__rt_strslice`, and zero-alloc `__rt_str_slice_len`.
  - Unlocks arrays, structs, enums, `match`, tuples, `i64_to_str`, and string slicing natively on zero-`cc` Windows ARM64 PE32+.
  - Added `wa64_vec_i64_slice` to `.github/workflows/verify-x86_64.yml` (executes on real `windows-11-arm` `10.0.26200.0`).

## [0.1.42] - 2026-12-30
- **Wave 3 documentation, `README.md`, & verified multi-backend coverage matrix (`v0.1.33 → v0.1.42`):**
  - Re-measured compile/link coverage across all 35 runnable `examples/*.wg` (`math_mod.wg` is a library module): `macos-arm64` **`35/35`**, `c` (`cc -O2` link) **`35/35`** (up from `5/35`), `wasm` **`9/35`**, `linux-x86_64` **`6/35`** (up from `3/35`, includes native `wcount`), `windows-x86_64` **`5/35`** (up from `3/35`), `windows-arm64` **`3/35`** (real `windows-11-arm` `14/14` CI).
  - Updated `README.md`, `llms.txt`, `SKILL.md`, and `CHANGELOG.md` with verified Wave 3 numbers (`74/74` IR parity, `34/34` Linux ELF64, `32/32` Windows x86_64, `14/14` Windows 11 ARM64, `v0.1.41` interleaved A/B self-compile speedup).

## [0.1.41] - 2026-12-30
- **Self-compile speed optimization (`arm64_regalloc` `O(V log C)`, `opt_ctfe_program`, `opt_dead_write_fn`, preprocessing):**
  - Replaced `O(V × C)` linear `calls` scan in `arm64_regalloc` with `O(V log C)` binary search over the already-sorted `calls` array (exact equivalence for `v < np && cs == 0` edge case).
  - Deferred `ops: [str]` materialization in `opt_ctfe_program` until `has_pure_call == 1`, and hoisted `v_op`/`v_s`/`v_d`/`v_a`/`v_b` buffers out of inner loops in `opt_ctfe_program` and `opt_dead_write_fn`.
  - Hoisted `is_wasm_t` out of `ir_append_needed_shims` loop and removed per-identifier `str_sub` allocations for non-keyword top-level tokens in `ir_monomorphize_generics`.
  - Verified interleaved A/B self-compile speedup (`tools/wang_ir.wg`, 7 runs): `ns1 --no-opt` `486.61 → 278.44 ms` (**-42.8%**), `s0 --no-opt` `205.29 → 178.97 ms` (**-12.8%**), `s0 --opt` `296.09 → 267.38 ms` (**-9.7%**), `ns1 --opt` `942.40 → 877.09 ms` (**-6.9%**).

## [0.1.40] - 2026-12-30
- **Real Windows 11 ARM64 (`windows-11-arm`) CI execution for PE32+ `0xAA64` binaries (`14/14` PASS!):**
  - Added `Emit win-arm64 PE32+ parity binaries` and `windows-arm64` job (`runs-on: windows-11-arm`, `Microsoft Windows NT 10.0.26200.0`) to `.github/workflows/verify-x86_64.yml`.
  - Fixed strict Windows 11 ARM64 PE32+ loader constraints in `emit_windows_arm64_pe`: `ImageBase = 0x140000000`, `DllCharacteristics = 0x8140` (`DYNAMIC_BASE | NX_COMPAT | TERMINAL_SERVER_AWARE`), OS/Subsystem `6.2` (avoids `0xC000007B` without `LoadConfig`), and 3rd `.reloc` section (empty 12B `IMAGE_REL_BASED_ABSOLUTE` block).
  - Verified on real hardware (CI run `52678225909`): **`windows-arm64 PE32+ parity suite: 14/14 PASS`**, **`windows-x86_64: 32/32 PASS`**, **`linux-x86_64: 34/34 PASS`** (`74/74` local IR parity, `655,360 B / 0 diffs` native self-host).

## [0.1.39] - 2026-12-30
- **Generic struct `impl` methods (`impl Box[T]`, `impl Pair[A, B]`) in `wang_ir` (`74/74` IR parity):**
  - Extended `ir_monomorphize_generics` to extract and instantiate `impl` blocks alongside matching `struct`/`enum`/`fn` declarations (keyed by `kind:mangled` in `inst_seen`).
  - Reordered `parse_program` preprocessing to `ir_desugar_impl(ir_monomorphize_generics(...))` so generic `impl` blocks specialize cleanly before `self: <Type>` annotation and dot-method desugaring.
  - Added test #74 (`gen_impl_box`) verifying `Box[i64]::make(42).get()`, `Box[str].get()`, and `Pair[i64, str]` methods across ARM64 zero-cc, Node WASM, and C99 (`cc -O2`).

## [0.1.38] - 2026-12-30
- **Raw Linux x86_64 filesystem syscalls (`__rt_fs_exists`, `__rt_fs_write`, `__rt_fs_remove`, `__rt_fs_count_lines`) (`34/34` Linux CI):**
  - Hand-assembled Linux x86_64 syscalls (`access` `21`, `openat` `257`, `read` `0`, `write` `1`, `close` `3`, `unlink` `87` + `rmdir` `84` fallback), using callee-saved `r12`–`r15` across `syscall` (since `syscall` clobbers `rcx`/`r11`).
  - Streaming 64KB `__rt_fs_count_lines` handles missing `-1`, empty `0`, and non-empty files without trailing `\n` — unlocking **`examples/wcount.wg` natively on zero-`cc` Linux x86_64**.
  - Added `repo_wcount` and `fs_ops_lin` to `.github/workflows/verify-x86_64.yml` (**34/34 Linux ELF64 + 32/32 Windows PE32+**).

## [0.1.37] - 2026-12-30
- **100% C99 (`--target=c` + `cc -O2`) `examples/*.wg` compile+link parity (`17/35 → 35/35`):**
  - Added final 5 C99 helpers in `emit_c99`: `__rt_proc_run`, `__rt_proc_last_code`, `__rt_sort_str`, `__rt_sort_i64`, and `__rt_read_all_stdin`.
  - Verified **all 35/35 runnable `examples/*.wg`** compile via `--target=c` and link cleanly with `cc -O2` (up from `5/35` in `v0.1.32`!), and verified C99 `wcount` runs (`14 examples/wcount.wg`).

## [0.1.36] - 2026-12-30
- **Expanded C99 (`--target=c`) runtime (`5/35 → 17/35` runnable `examples/*.wg` link with `cc -O2`):**
  - Added POSIX/C99 helpers in `emit_c99`: `__rt_args_count`/`__rt_arg` (`int main(int argc, char **argv)`), `__rt_str_{trim,upper,lower,split,join}`, `__rt_fs_{exists,size,remove,read,write,count_lines,cat}`, `__rt_time_ms`, and `__rt_env_get`.
  - Only 3 symbols remain for 35/35 C99 example linking (`__rt_proc_run`, `__rt_sort_str`, `__rt_read_all_stdin` — queued for `v0.1.37`).

## [0.1.35] - 2026-12-30
- **CLI arguments runtime (`__rt_args_count`, `__rt_arg`) on `linux-x86_64` ELF64 & `windows-x86_64` PE32+ (`32/32` CI):**
  - Linux ELF64 `_start` saves `argc`/`argv` into the RW BSS page (`0x420010`/`0x420018`); `__rt_arg` bounds-checks and returns `""` on OOB.
  - Windows PE32+ extended `.idata` from 5 to 6 `kernel32.dll` imports (`GetCommandLineA`) with a quote-aware command-line tokenizer (`__win_parse_args`) returning NUL-terminated args.
  - Added `cli_args_rt` passing real quoted & unquoted arguments (`alpha "beta gamma"`) on Linux & Windows CI (**32/32 Linux ELF64 + 32/32 Windows PE32+**).

## [0.1.34] - 2026-12-30
- **Hand-assembled `__rt_strslice` on x86_64 (`31/31` CI) & `__rt_vec_pop` on WASM (`73/73` IR parity):**
  - Added clamped, NUL-terminated `__rt_strslice` and zero-alloc `__rt_str_slice_len` to both `linux-x86_64` ELF64 and `windows-x86_64` PE32+ (`s[lo..hi]`, `s[..hi]`, `s[lo..]`, negative/OOB/inverted clamp).
  - Added `__w_vec_pop` (slot `42 + imp_shift`, bumped `fn_base = 43 + imp_shift`, `total_fns = fc + 40`) to the WASM backend.
  - Added `strslice_rt` to `.github/workflows/verify-x86_64.yml` (**31/31 Linux & Windows**) and test #73 (`wasm_vec_pop`) to `tests/ir_test.sh` (ARM64 + Node WASM).

## [0.1.33] - 2026-12-30
- **Hand-assembled dynamic vectors (`__rt_vec_*`) on `linux-x86_64` ELF64 & `windows-x86_64` PE32+ (`30/30` CI):**
  - Added `__rt_vec_{new,clone,len,get,set,push,pop}` (`{data, len, cap}` 24B layout, auto-doubling realloc copy) to both Linux System V ABI and Windows MS x64 ABI (preserving callee-saved `rsi`/`rdi` via volatile `r9` on Windows and 16B stack alignment before every allocator call).
  - Unlocks arrays, `struct` + `impl` dot-methods, tagged `enum`, `match`, and tuples natively on zero-`cc` x86_64 Linux & Windows.
  - Added `vec_struct_enum` parity binary (growth past cap `8→16`, `push`/`pop`/`get`/`set`/`len`, `impl Point`, `enum Res` + `match`) to `.github/workflows/verify-x86_64.yml` (**30/30 Linux ELF64 + 30/30 Windows PE32+**).

## [0.1.32] - 2026-12-30
- **Wave 2 documentation, backend matrix & verified benchmark refresh:**
  - Updated `README.md` with the verified **72/72 IR parity** suite, **29/29** Linux ELF64 & Windows PE32+ CI matrix (SSE2 `f64` + `__rt_i64_to_str`), `windows-arm64` 5-import heap/string runtime, C99 `vec`/`map`/string runtime, `impl` dot-method dispatch, ARM64 `CBZ`/`CBNZ` fusion, and fresh clean-CPU Apple Silicon benchmarks:
    - `wcount` 1M lines / 51.0 MB: `wc -l` `56.56 ms` · `wangc` **`16.27 ms`** (`50,352 B`, **3.48× faster**) · **`wang_ir` zero-`cc` `14.99 ms`** (min **`14.89 ms`**, **`16,688 B`**, **3.77× faster**, ~3.4 GB/s).
    - `wang_ir.wg` self-compile (~18.2k lines): `s0 --opt` `209.64 ms`, `s0 --no-opt` `136.28 ms`, `ns1 --opt` `624.98 ms`, `ns1 --no-opt` `293.34 ms`.
  - Synced `wangc`, `bootstrap/seed.c`, `bootstrap/verify.sh`, `llms.txt`, and `SKILL.md` to `0.1.32` (completing Wave 2 roadmap `v0.1.23 → v0.1.32`).

## [0.1.31] - 2026-12-30
- **`impl` struct methods (`self` typing + dot dispatch) & generic guarded `match` parity (`72/72` IR parity):**
  - Fixed `ir_desugar_impl` in `tools/wang_ir.wg` to annotate untyped `self` parameters as `self: <Type>` (fixing `unknown field '...' on value`).
  - Added postfix method call dispatch (`val.method(args...)` → `Type__method(val, args...)`) with full return-type propagation (`str`, `f64`, array, struct, enum) in `parse_primary`.
  - Added test #72 (`impl_gen_match`) verifying `impl Pair { fn sum(self); fn scale_add(self, k, off) }`, chained generic calls (`id[i64](pick_max[i64](7, 19))`), and `Opt[i64]` guarded `match` across ARM64 zero-cc and Node WASM.

## [0.1.30] - 2026-12-30
- **ARM64 `CMP_EQ/NE x, 0; JMP_Z` → `CBZ`/`CBNZ` branch fusion (`71/71` IR parity):**
  - Added pre-compare `CBZ`/`CBNZ` lowering in `emit_arm64_code` (handles both `x == 0`/`x != 0` and `0 == x`/`0 != x`, flips `JMP`/`LABEL` loop tails, skips diamond `CSEL` patterns) plus `lf_kd >= 2000` `arm_cbnz` patching.
  - Verified via `objdump -d` on Apple Silicon: `cmp x12, #0; b.eq` → `cbz x12` and `cmp x14, #0; b.ne` → `cbnz x14`.
  - Measured on identical source (`tools/wang_ir.wg`): **`553,216 B → 552,352 B` (-864 B / 216 eliminated `cmp #0` instructions)**; `cbz_meas`: `212 B → 204 B`.
  - Added test #71 (`cbz_fuse`) in `tests/ir_test.sh` (`71/71`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `606,208 B / 0 diffs`).

## [0.1.29] - 2026-12-30
- **`windows-arm64` PE32+ dynamic heap & string runtime (`70/70` IR parity):**
  - Extended `emit_windows_arm64_pe` `.idata` from 3 to 5 `kernel32.dll` imports (`ExitProcess`, `GetStdHandle`, `WriteFile`, `GetProcessHeap`, `HeapAlloc`).
  - Added ARM64 zero-`cc` `__win_a64_alloc`, `__rt_strlen`, `__rt_streq`, `__rt_strcat`, `__rt_str_contains`, `__win_a64_get_str`, and `__win_a64_print_cstr` (all preserving `x18` for the Windows TEB) plus NUL-terminated string table support under `use_rt == 1`.
  - Added test #70 (`wa64_str_rt`) verifying PE32+ `0xAA64` headers and all 5 imports. *(Note: structurally verified only on macOS ARM64; not executed on Windows ARM64 hardware.)*

## [0.1.28] - 2026-12-30
- **Regression test coverage for `fs_count_lines` & `fs_read_lines` (`69/69` IR parity + `stdlib.wg`):**
  - Added `fs_count_lines` (trailing `\n`, no trailing `\n`, empty file, missing `-1`) and `fs_read_lines` (CRLF stripping + `WgVecI64` typedef regression) tests to `tests/stdlib.wg`.
  - Added test #69 (`fs_lines_rt`) to `tests/ir_test.sh` verifying ARM64 zero-cc SWAR `__rt_fs_count_lines` and `fs_read_lines` parity.

## [0.1.27] - 2026-12-30
- **C99 backend (`--target=c`) vector, hash-map, and string runtime parity (`68/68` IR parity):**
  - Gated C99 runtime helpers on `use_c_rt = (needs_str_rt == 1 || needs_rt == 1)` so `CONST_STR` and `PRINT_STR` handle `wg_strs[]` cleanly for data-structure programs.
  - Added compact C99 helpers in `emit_c99`: `__rt_strlen`, `__rt_streq`, `__rt_strcat`, `__rt_str_contains`, `__rt_str_index_of`, `__rt_strbyte`, `__rt_i64_to_str`, `__rt_vec_{new,clone,len,get,set,push,pop}`, and FNV-1a tombstone `__rt_map_{new,set_i64,get_i64,get_or,inc,has,len,del,set_str,get_str,keys}`.
  - Added test #68 (`c99_data_rt`) in `tests/ir_test.sh` verifying identical output across ARM64 zero-cc and `cc -O2` compiled C99.

## [0.1.26] - 2026-12-30
- **Hand-assembled `__rt_i64_to_str` on `linux-x86_64` ELF64 & `windows-x86_64` PE32+ (`29/29` CI):**
  - Added `__rt_i64_to_str` to both `x64_emit_rt_helpers` (Linux System V ABI via `__x64_alloc`) and `emit_windows_x86_64_pe` (MS x64 ABI via `__win_alloc`), using unsigned `div r10` so `0`, negatives, `INT64_MAX`, and `INT64_MIN` (`-9223372036854775808`) format accurately with zero libc dependency.
  - Enabled `__rt_i64_to_str` in both x86_64 backend whitelist checks, unlocking `i64_to_str` and interpolated f-strings (`f"n={n}"`, `f"ok={b}"`).
  - Added `i64_str_rt` parity binary to `.github/workflows/verify-x86_64.yml` (**29/29 Linux ELF64 + 29/29 Windows PE32+**).

## [0.1.25] - 2026-12-30
- **SSE2 scalar IEEE-754 `f64` on `linux-x86_64` ELF64 & `windows-x86_64` PE32+ (`28/28` CI):**
  - Added shared `x64_emit_fbinop` (`movq xmm0/xmm1`, `addsd/subsd/mulsd/divsd`, `movq rax, xmm0`) and NaN-correct `x64_emit_fcmp` (`ucomisd` + `sete/setnp/andb`, `setne/setp/orb`, `seta/setae` with operand swap for `<`/`<=`) in `tools/wang_ir.wg`.
  - Wired `FADD`/`FSUB`/`FMUL`/`FDIV`/`FCMP_EQ/NE/LT/LE/GT/GE` into both `emit_linux_x86_64_elf` and `emit_windows_x86_64_pe`.
  - Added `f64_sse2` parity binary (arithmetic, comparisons, NaN semantics, loop accumulation, cross-function `f64` returns) to `.github/workflows/verify-x86_64.yml` (**28/28 Linux ELF64 + 28/28 Windows PE32+**).

## [0.1.24] - 2026-12-30
- **Streaming 64KB zero-alloc `fs_count_lines` + SWAR ARM64 runtime + `WgVecI64` typedef fix:**
  - Added streaming 64KB `wg_fs_count_lines` (`open`/`read`/`close`, handles missing `-1`, empty `0`, and non-empty without trailing `\n`) in `bootstrap/wangc_mini.wg` and fixed missing `u_vec_i64 = true` alongside `u_fs_lines = true` (resolving `unknown type name 'WgVecI64'` for `fs_read_lines`/`fs_count_lines` programs).
  - Added hand-assembled ARM64 zero-`cc` `__rt_fs_count_lines` in `tools/wang_ir.wg` (64KB streaming `read()` + 8-byte SWAR newline skip `0x0a0a0a0a0a0a0a0a`, WASM-guarded to retain the pure-Wang shim).
  - Updated `examples/wcount.wg` to use `fs_count_lines(path)` directly with `< 0` error handling.
  - **1M lines / 51.0 MB benchmark (Apple Silicon, 1 warmup + 7 runs):** `wc -l` `88.15 ms` (min `79.91`), `wangc` **`22.27 ms`** (min `22.01`, `50,352 B`), **`wang_ir` zero-`cc` `22.26 ms`** (min **`21.87`**, **`16,688 B`**) — **3.96× faster than `wc -l`** on both backends!
  - Verified `21/21` ARM64, `67/67` IR parity, `verify-selfhost`, `test-stdlib`, and `verify-native-selfhost` (`589,824 B / 0 diffs`).

## [0.1.23] - 2026-12-30
- **Fast-path `opt_fn` reachability skip & lazy unary arrays (`tools/wang_ir.wg`):**
  - Skipped allocating and running the `reach[]`/`rlbl[]` fixpoint when a function has no early `JMP`/`RET`/`EXIT` before the last instruction, and used a single linear pass when no `LABEL` exists.
  - Lazily allocated `unary_kind[]`/`unary_src[]` only when a function actually contains `NEG` or `BNOT`.
  - A/B interleaved self-compile (`ns1 --opt`): `1,025.6 ms → 983.3 ms` median (**-4.1%**, min `792.7 → 765.2 ms` under loaded CPU).
  - Verified `67/67` IR parity, `21/21` ARM64, `verify-selfhost`, `test-stdlib`, and `verify-native-selfhost` (`589,824 B / 0 diffs`).

## [0.1.22] - 2026-12-30
- **Documentation, 8-target backend matrix & verified benchmark refresh:**
  - Updated `README.md` with the verified **20 `w*` CLI tools** (`35/35` runnable `examples/` native on `wang_ir`), the full **8-target backend matrix** (`macos-arm64`, `linux-arm64`, `windows-arm64`, `linux-x86_64`, `windows-x86_64`, `MAP_JIT`, `wasm`, `c` — `67/67` IR parity & `27/27` Linux/Windows x86_64 CI), and honest `wang_ir.wg` self-compile benchmarks (`v0.1.8` → `v0.1.13` peak `185.2 ms` → `v0.1.21` `211.8 ms`).
  - Synced `wangc`, `bootstrap/seed.c`, `bootstrap/verify.sh`, `llms.txt`, and `SKILL.md` to `0.1.22`.

## [0.1.21] - 2026-12-30
- **Cross-backend IEEE-754 `f64` parity on WASM & C99 (`67/67` IR parity tests):**
  - Added `FADD`/`FSUB`/`FMUL`/`FDIV` and `FCMP_EQ/NE/LT/LE/GT/GE` to `wasm_emit_inst` using zero-overhead `f64.reinterpret_i64` / `i64.reinterpret_f64`.
  - Added strict-aliasing-safe `memcpy` `wg_i2d`/`wg_d2i` helpers and all `F*`/`FCMP_*` opcodes to `emit_c99` (`--target=c`).
  - Added test #67 (`f64_multi_backend`) verifying bit-identical IEEE-754 `f64` execution across ARM64 zero-cc, Node WASM, and compiled C99 (`67/67`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `589,824 B / 0 diffs`).

## [0.1.20] - 2026-12-30
- **`match` guards & scrutinee identifier bindings in `wang_ir` (`66/66` IR parity tests):**
  - Added `if guard` clauses on `match` arms (`x if x < 0 =>`, `Maybe::Some(v) if v > 10 =>`, `_ if flag == 1 =>`) plus identifier bindings (`x => ...`) and `f64`/`bool` payload type propagation in `parse_match_expr`.
  - Added test #66 (`match_guards`) verifying ARM64 and Node-WASM parity (`66/66`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `573,440 B / 0 diffs`).

## [0.1.19] - 2026-12-30
- **`bool` f-string formatting, `len(str)` fix, & `NOP` DCE cleanup (`65/65` IR parity tests):**
  - Added `ps_mark_bool`/`ps_is_bool` tracking across `true`/`false`, comparisons, `!`, `: bool` params, and bindings; f-string interpolation now formats booleans as `"true"`/`"false"` inline across ARM64, WASM, x86_64, WinX64, and C99 (zero new runtime builtins).
  - Fixed `len(s)` on `str` values in `wang_ir` to emit `STR_LEN` instead of `__rt_vec_len`.
  - Fixed `opt_fn` DCE to skip `NOP` instructions left over from constant-branch `JMP_Z` folding.
  - Added test #65 (`bool_fstr_v16`) verifying ARM64/Node-WASM parity and executing all 4 tests in `examples/v16_test.wg` natively (`65/65`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `573,440 B / 0 diffs`).

## [0.1.18] - 2026-12-30
- **IEEE-754 `f64` foundation in `wang_ir` (`35/35` runnable `examples/*.wg` native, `64/64` IR parity tests):**
  - Added lexer token kind `6` for decimal float literals (`3.14`, `10.0`, `0.5`) and a pure-`i64` exact IEEE-754 decimal→bits converter (`ir_f64_str_to_bits`, zero floating-point ops in the compiler itself so `ns1 == ns2` self-hosting stays 100% pure-integer).
  - Added `ps_mark_f64`/`ps_is_f64` type propagation across params, returns, structs, vars, unary `-` (sign-bit flip), binary `+ - * /` (`FADD`/`FSUB`/`FMUL`/`FDIV`), comparisons `== != < <= > >=` (`FCMP_*`), `print()`, and f-strings.
  - Added verified ARM64 scalar FP encodings (`FMOV d,x`, `FMOV x,d`, `FADD`, `FSUB`, `FMUL`, `FDIV`, `FCMP` verified via `clang`/`otool`) plus pure-`i64` `str_to_f64` and `f64_to_str` shims.
  - Excluded `opt_is_fbinop` from integer constant folding while keeping full DCE/regalloc live-range tracking.
  - Added test #64 (`f64_core` + native execution of `examples/typed_demo.wg`, `examples/v08_demo.wg` with `math_mod.wg` import, and `examples/v10_demo.wg`; `64/64`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `573,440 B / 0 diffs`).

## [0.1.17] - 2026-12-29
- **ARM64 shift-add/sub `MUL` strength reduction (`63/63` IR parity tests):**
  - Added `arm_add_lsl_imm` (`ADD Xd, Xn, Xm, LSL #sh`) and lowered `x * 5, 7, 9, 10, 15` into 1–2 cycle shift-add/sub sequences (zero `MUL` latency, zero wasted callee-saved hoist registers).
  - Added test #63 (`mul_sr`) verifying `0, 1, -7, 12345` across ARM64, WASM (Node), and `wangc` (`63/63`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `573,440 B / 0 diffs`).

## [0.1.16] - 2026-12-29
- **Pre-DCE unreachable block elimination in `opt_fn` (`62/62` IR parity tests):**
  - Added an iterative reachability fixpoint (`reach[]`/`rlbl[]`) before DCE inside `opt_fn` so unreachable blocks after `JMP`/`RET`/`EXIT` (and dead branches exposed by `v0.1.15` `JMP_Z` constant folding) are pruned safely while preserving forward and backward loop edges.
  - Added test #62 (`opt_unreach`) verifying complete elimination of dead branches/statements after `return` from `--dump-ir` and runtime parity across ARM64, WASM (Node), and `wangc` (`62/62`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `573,440 B / 0 diffs`).

## [0.1.15] - 2026-12-29
- **Optimizer peepholes & constant-branch folding in `opt_fn` (`61/61` IR parity tests):**
  - Added `BNOT` constant folding (`~x = -x - 1`), single-def double-unary elimination (`NEG(NEG(x))` and `BNOT(BNOT(x))` → `COPY x` via flat `unary_kind`/`unary_src` arrays).
  - Added self-identity binop folding: `SUB/BXOR/CMP_NE/CMP_LT/CMP_GT x, x → 0`, `CMP_EQ/CMP_LE/CMP_GE x, x → 1`, `BAND/BOR x, x → x`.
  - Added `JMP_Z` constant-branch folding (`0 → JMP tgt`, non-zero → `NOP` stripped by DCE).
  - Added test #61 (`opt_peephole`) verifying IR dump elimination and runtime parity across ARM64, WASM (Node), and `wangc` (`61/61`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `573,440 B / 0 diffs`).

## [0.1.14] - 2026-12-29
- **Unlock 100% of non-`f64` examples natively on `wang_ir` (`30/36` examples, `60/60` IR parity tests):**
  - Added ARM64 zero-cc `__rt_vec_pop` (fixes `pop(xs)` for both `[i64]` and `[str]`, with `ps_arr_kind` propagation in `ir_map_rt` caller).
  - Added tombstone `map_del(m, k)` (`__rt_map_del` with `key == 1` sentinel, tombstone reuse on insert, skip in rehash and `map_keys`). Also marked `map_keys` return as `[str]`.
  - Added `rmdir` fallback to `__rt_fs_remove` on both macOS (`137`) and Linux (`unlinkat` `AT_REMOVEDIR=0x200`) so removing empty directories succeeds.
  - Added pure-Wang shims for `fs_count_lines`, `fs_mkdir`, `str_is_f64`, and `proc_exec` (shell-safe single-quoting + stdout capture via temp file).
  - Hardened `json_get` shim to track root brace depth (`depth == 1`) and unescape `\"`, `\\`, `\n`, `\t`, `\r`.
  - Added test #60 (`v14_v17_v18_tests`) executing `examples/v14_test.wg`, `examples/v17_test.wg`, and `examples/v18_test.wg` natively via `wang_ir` (`60/60`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `557,056 B / 0 diffs`).

## [0.1.13] - 2026-12-29
- **Hoisted flat IR handles & flat `in_loop`/`lpos_h` in `emit_arm64_code` & `arm64_regalloc`:**
  - Replaced all 193 `f_op/f_d/f_a/f_b/f_s/f_ac/f_arg` calls inside `emit_arm64_code` and hoisted flat `v_*` handles in `arm64_regalloc` (zero per-instruction `map_get_i64(f, "v_*")` lookups).
  - Converted `lpos_h` and `in_loop` inside `emit_arm64_code` from string-keyed hash maps to flat `[i64]` arrays and pruned 9 remaining dead `let jp/pp/bp/np_p = "i" + i64_to_str(...)` allocations.
  - **Self-compile benchmarks (`tools/wang_ir.wg`, median of 3):** `s0 --opt` `204.7 ms → 188.0 ms` (best **`185.2 ms`**, **1.71× vs v0.1.8**), `s0 --no-opt` `134.1 ms → 125.1 ms` (**2.05× vs v0.1.8**), `ns1 --opt` `515.0 ms → 505.6 ms` (best **`501.0 ms`**), `ns1 --no-opt` `275.1 ms → 265.7 ms`.
  - Verified `21/21` ARM64, `59/59` IR parity, `verify-selfhost`, `test-stdlib`, and `verify-native-selfhost` (`557,056 B / 0 diffs`).

## [0.1.12] - 2026-12-29
- **`linux-x86_64` ELF64 & `windows-x86_64` PE32+ string runtime expansion:**
  - Added `__rt_str_starts`, `__rt_str_ends`, `__rt_str_index_of`, and `__rt_strbyte` (bounds-checked) directly in x86_64 machine code for both Linux SysV ELF64 and Windows x64 PE32+ emitters.
  - Added `str_ops2` parity binary to `.github/workflows/verify-x86_64.yml` (`27/27` real Linux ELF64 + `27/27` real Windows PE32+ executions).
  - Verified `21/21` ARM64, `59/59` IR parity, `verify-selfhost`, `test-stdlib`, and `verify-native-selfhost` (`557,056 B / 0 diffs`).

## [0.1.11] - 2026-12-29
- **WASM pure-Wang string shims & `str_is_i64`/`str_to_i64` validation parity (`59/59` IR parity tests):**
  - Added target-gated pure-Wang shims on `--target=wasm` for `str_join`, `str_index_of`, `str_upper`, and `str_lower` (zero overhead on native ARM64, keeps hand-tuned ASM fast path). Unlocks `str_repeat`, `json_escape`, `str_join`, `str_index_of`, `str_upper`, and `str_lower` in WebAssembly binaries.
  - Fixed `str_is_i64` and `str_to_i64` shims to trim leading/trailing whitespace and reject trailing non-digits (`" -42 "` valid, `"12abc"` invalid/0), matching `wangc`.
  - Added test #59 (`wasm_shims`) in `tests/ir_test.sh`, verified against real Node WASM execution and native macOS ARM64 (`59/59`, `21/21`, `verify-selfhost`, `test-stdlib`, `verify-native-selfhost` `540,672 B / 0 diffs`).

## [0.1.10] - 2026-12-29
- **Flat-array `arm64_regalloc` & `x64_regalloc` + dead `p` string cleanup in `tools/wang_ir.wg`:**
  - Replaced all 151 string-keyed `ra` hash-map accesses (`loc_*`, `spill_*`, `has_c_*`, `cval_*`, `cross_*`, `start_*`, `end_*`) with flat `buf_*` arrays + O(1) `ra_*` getters (`ra_loc`, `ra_spill`, `ra_has_c`, `ra_cval`, `ra_cross`, `ra_start`, `ra_end`, `ra_has_start`).
  - Rewrote `x64_regalloc` to use flat `buf_*` arrays and in-place active interval compaction (eliminating `ra_extend` hash maps and per-vreg array reallocations).
  - Removed 8 dead `let p = "i" + i64_to_str(...)` allocations left inside hot compiler loops.
  - **Self-compile benchmarks (`tools/wang_ir.wg`, median of 3):** `s0 --opt` `210.1 ms → 204.7 ms` (best **`192.3 ms`**), `s0 --no-opt` `151.5 ms → 134.1 ms` (**1.91× vs v0.1.8**), `ns1 --opt` `531.7 ms → 515.0 ms`, `ns1 --no-opt` `292.1 ms → 275.1 ms`, native code size `504,736 B → 500,336 B` (**-4.4 KB**).
  - Verified `21/21` ARM64, `58/58` IR parity, `verify-selfhost`, `test-stdlib`, and `verify-native-selfhost` (`540,672` B / `0` diffs).

## [0.1.9] - 2026-12-29
- **Flat-array `lex_source` & `tk_*` rewrite in `tools/wang_ir.wg`:**
  - Replaced `"kt*"/"st*"/"vt*"/"lt*"` per-token hash-map entries and `"t" + i64_to_str(tcnt)` key allocations with parallel flat `buf_*`/`sbuf_*` arrays (`vk`, `vs`, `vv`, `vl`) across `lex_source`, `tk_seek`, `tk_peek_kind`, and `tk_peek_str`.
  - **Self-compile benchmarks (`tools/wang_ir.wg`, 16.6k lines, median of 3):** `s0 --opt` `321.8 ms → 210.1 ms` (**1.53× faster**, best `203.8 ms`), `s0 --no-opt` `256.7 ms → 151.5 ms` (**1.69× faster**), `ns1 --opt` `643.7 ms → 531.7 ms` (**1.21× faster**), `ns1 --no-opt` `407.1 ms → 292.1 ms` (**1.39× faster**).
  - Verified `21/21` ARM64, `58/58` IR parity, `verify-selfhost`, `test-stdlib`, and `verify-native-selfhost` (`540,672` B / `0` diffs).

## [0.1.8] - 2026-12-29
- **Native `fn test_*()` auto-runner in `wang_ir` (`58/58` IR parity tests):**
  - Added `ir_synthesize_test_main(src)` (zero-copy fast path when `fn main(` exists or no `fn test_` exists): automatically synthesizes `fn main()` calling every zero-arg `fn test_*()` and printing `[PASS] test_*`.
  - Verified native ARM64 execution of `examples/v09_test.wg` directly via `wang_ir` (added test #58 in `tests/ir_test.sh`).

## [0.1.7] - 2026-12-29
- **100% CLI examples native on `wang_ir` (`19/19` `w*` tools, `24/34` total examples, `57/57` IR parity tests):**
  - Added pure-Wang shims in `ir_append_needed_shims`: `fs_is_dir`, `fs_cwd`, `time_now_ts`, `time_today`, `time_yesterday`, `strip_ansi`, `wgrep_file`, `wgrep_dir`, `wgrep_auto`.
  - Added non-braced `match` arm assignment support (`Color::Red => hit = false,`) in `tools/wang_ir.wg`.
  - Added `\xNN` hex escape decoding in `wang_ir` `lex_source` (fixes native ANSI color output in `examples/ansi_cli.wg` and `strip_ansi` tests).

## [0.1.6] - 2026-12-29
- **CLI stdlib shims Wave 2 & transitive dependency loop in `wang_ir` (`56/56` IR parity tests):**
  - Converted `ir_append_needed_shims` to a 3-round transitive loop so shims calling other shims pull dependencies automatically.
  - Added pure-Wang shims for `json_escape`, `json_get`, `is_tty_stdout`, `is_tty_stdin`, `term_width`, `fs_find_files`, `fs_tail`, and `fs_read_bytes`.
  - Unlocks native `wang_ir` compilation of `wcsv`, `wdiff`, `wdu`, `wenv`, `wfind`, `whex`, `wjq`, `wrepo`, `wstat`, `wtail`, `wtodo`, `wtree`.

## [0.1.5] - 2026-12-29
- **Pure-Wang stdlib shims in `wang_ir` (`55/55` IR parity tests):**
  - Added on-demand pure-Wang shims in `ir_append_needed_shims` (zero bloat when unused, works across ARM64 zero-cc, Linux ARM64, WASM, C99): `assert`, `str_is_i64`, `str_to_i64`, `str_repeat`, `fs_read_lines`, `fs_write_lines`, `fs_copy`, `path_join`, `path_ext`, `path_dir`, `path_base`.
  - Unlocks full native `wang_ir` compilation of CLI examples (`v09_demo`, `wcp`, `wdiff`, `wdu`, `wenv`, `whex`, `wstat`, `wtail`, `wtask`, `wtodo`, `wtree`, `wuniq`, `wwhich`).
- **Docs & version sync:** bumped `wangc`, `verify.sh`, `llms.txt`, and `SKILL.md` to `0.1.5`.

## [0.1.4] - 2026-12-29
- **Parser & ergonomics parity in `wang_ir` (`54/54` IR parity tests):**
  - Added `f"hello {expr}"` f-string interpolation (lexer token kind `5`, `str`/`i64` type-aware lowering via `ps_is_str`, arbitrary `{expr}` sub-lexing, `{{`/`}}` unescaping).
  - Added non-braced `match` arm statements (`return`, `break`, `continue`, `if`, `while`, `for`) — e.g. `Status::Ok => return "OK",`.
  - Added compound assignment (`+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=`, including string `+=`) on array elements (`xs[i] += 10`).
  - Added `impl Type { fn method(...) ... }` desugaring via pure-Wang O(N) `ir_str_replace` (zero runtime bloat; fixes `StatusClass::from_code(...)` and `examples/wlog.wg` parsing).
  - **Examples audit:** cleared parse errors across 19 CLI examples (`wcp`, `wdiff`, `wdu`, `wenv`, `whex`, `wjq`, `wlog`, `wrepo`, `wstat`, `wtail`, `wtask`, `wtodo`, `wtree`, `wuniq`, `wwhich`, `v09_demo`, `v15_test`, `v17_test`, `v18_test`); remaining blockers in those examples are missing stdlib builtins (`fs_read_lines`, `str_is_i64`, `str_to_i64`, `path_join`, `path_ext`, `assert`).
- **Fixes in `wangc`:**
  - Fixed `match` arm `return "OK"` missing space (`returnWG_S("OK")` → `return WG_S("OK")`).
  - Fixed `lower_fstr` not unescaping `{{`/`}}` to `{`/`}` (now matches `wang_ir`).

## [0.1.3] - 2026-12-29
- **Syntax, operators & type parity across `wangc` and `wang_ir` (`53/53` IR parity tests):**
  - 16-arg ABI across all backends, polymorphic `print()`, `const`, `0x`/`0b`/`0o`/`_`, char literals, `..=`, multi-arg `|>`, string & array slicing, `**` (right-assoc), ternary `?:`, `loop {}`, `do..while`, sized ints & `as` casts, tuples & destructuring, tagged-enum `?` error propagation & `match` (including call & `Enum::Variant` scrutinees), native O(N) `import "path.wg"` in `wang_ir`.
  - **Session 1 — First-class function pointers & non-capturing lambdas** (`fn(i64) -> i64`, `|x| expr`, `|a, b| expr`) across ARM64 zero-cc, WASM (`table`/`elem`/`call_indirect`), C99, and `wangc`.
  - **Session 2 — Monomorphized generics** (`struct Box[T]`, `enum Option[T]`, `enum Result[T, E]` + `?`, `fn id[T]`, `fn max_val[T]`, nested generics up to 4 rounds) across ARM64, WASM, and `wangc`, plus `wangc` tagged-enum unit-variant (`WG_TAG_`) fixes.
- **Session 3 — Backend expansion (`Verify x86_64 Runtime`: 26/26 Linux ELF64 + 26/26 real Windows PE32+):**
  - `FN_ADDR`/`CALL_IND` on `linux-x86_64` ELF64 and `windows-x86_64` PE32+.
  - Windows `x86_64` heap & string runtime (`GetProcessHeap`/`HeapAlloc`, `__rt_strlen`/`streq`/`strcat`/`str_contains`) with zero extra PE sections.
  - Expanded `windows-arm64` PE32+ from a 4096 B stub to a multi-page full-IR emitter (structural verification; `x18` untouched).
- **Session 4 — Full flat-array IR rewrite & performance (`-213` net lines in `tools/wang_ir.wg`):**
  - Added opaque flat-array handles `buf_*`/`sbuf_*` (`wangc` C99 + `wang_ir` `__rt_vec_*`).
  - Replaced `"c<pc>"`/`"d<di>"` and all `"i<k>_op/_d/_a/_b/_s/_argc/_arg*"` hash maps across all 48 functions with flat arrays (`0` remaining IR hash-map accesses; `opt_write_back_fn` = 9 O(1) swaps) and rewrote `opt_sroa_fn` to single-pass O(N).
  - Self-compile (`tools/wang_ir.wg`): `s0` `634.4 ms → 321.9 ms` (optimizer `271.4 ms → 56.0 ms`, **4.85× faster**), native `ns1` `949.9 ms → 632.4 ms` (`490,432 B` code, **`-38.6 KB`**), true native self-hosting fixed point `524,288 B` / **0 diffs**.

## [0.3.0] - 2026-12-28
- **Wang Linear IR (`tools/wang_ir.wg`) replaces legacy `tools/wang_arm64.wg`:**
  - Single pure-Wang Linear IR with copy propagation, constant folding, algebraic identities, fixed-point DCE, vreg compaction, self-TCO, hoisted `SMULH` magic-multiply divmod, SCEV closed-form loop collapse, `opt_bin_accum_rec_fn`, fused `trim_slice_len`, and ARM64 linear-scan register allocation.
  - Emits 6 targets from the same IR: `macos-arm64` Mach-O (`16 KB` minimal `hello`), `linux-arm64` ELF64, `windows-arm64` PE32+ stub (`kernel32.dll` `ExitProcess`/`GetStdHandle`/`WriteFile`), in-memory `MAP_JIT` (`--jit`, `--eval`, `--repl`), WebAssembly `.wasm`, `linux-x86_64` ELF64, and ISO C99 (`--target=c`).
  - Removed legacy `tools/wang_arm64.wg` (`-5,219` lines); `wangc` now prefers `wang_ir` with fallback to `wang_arm64` (`bootstrap/seed.c` re-bootstrapped at fixed point `s1 == s2`).
- **WebAssembly Linear-Memory Runtime:**
  - Added WASM strings, dynamic arrays, `i64_to_str`, `str_slice`, `str_trim`, fused `*_len`, `str_split`, FNV-1a hash map (`map_new`/`set_i64`/`get_i64`/`get_or`/`inc`/`has`/`len`/`set_str`/`get_str`/`keys` with 2× rehash), `sort_i64`, and `sort_str` with bit-exact ARM64 parity (`4,688 B` `.wasm` for `wcount` + map + split + sort).
- **Playground & CI:**
  - Upgraded `playground/index.html` with a `wcount` preset via an on-demand `rt.*` host bridge while keeping pure presets as standalone 3-import `.wasm` (`fib` `304 B`).
  - Added `make test-arm64 && make test-ir` (Node 20) to macOS GitHub Actions CI (`21/21` ARM64, `20/20` IR parity, `21/21` stdlib, `verify-selfhost` fixed point).

## [0.2.0] - 2026-12-24
- Added `extern fn` C FFI (`#define` direct symbol mapping and C prototype emission, fixed-point verified).

## [0.1.1] - 2026-12-24
- **Performance (beats Rust & C `qsort`):**
  - Replaced `wg_sort_i64` with **1-pass multi-histogram 8-bit LSD radix sort** (skips sign-flip when `has_neg == 0`): `10.80 ms → 4.64 ms` median on 100k `i64` (vs Rust `sort_unstable` `5.05 ms`, C `qsort` `10.42 ms`).
  - Added hash-cached power-of-2 mask `wg_map_slot` (`8.57 ms → 5.18 ms` median on 100k inserts/lookups, vs Rust `HashMap` `6.82 ms`).
  - Added fast 2-digit lookup table `wg_i64_to_str` and ARM64 NEON 64B `wg_cnt_nl`.
  - Added persistent FNV-1a content-hash build cache to `wangc run` (`~74 ms → 7.04 ms`, `10.5×` faster).
- **Zero-`cc` ARM64 targets (`tools/wang_arm64.wg`):**
  - Added `--target=linux-arm64` ELF64 static executable (`334 B`, `svc #0`, no `codesign`).
  - Added `--target=windows-arm64` PE32+ `.exe` (`1,536 B`, `IMAGE_FILE_MACHINE_ARM64`) with real ARM64 IAT call stub (`ADRP`/`LDR`/`BR`) to `kernel32.dll!ExitProcess`.
- **CI & Docs:** updated GitHub Actions CI to run `make && make verify-selfhost` on Linux and macOS, updated `assets/benchmarks.svg`, and synced `README.md` architecture tree to pure-Wang `bootstrap/`.
- **`wlog` & Windows ARM64 stdout:** rewrote `examples/wlog.wg` CLF parsing to byte-scan under pure-Wang `wangc` (`25.76 ms → 13.07 ms` median on 100k CLF, min `12.16 ms` vs Rust `12.70 ms`), and upgraded `tools/wang_arm64.wg --target=windows-arm64` to emit real `GetStdHandle` + `WriteFile` + `ExitProcess` IAT stubs.

## [0.1.0] - 2026-12-24
- Reset versioning to pre-1.0 (`v0.1.0`) to reflect early self-hosted status honestly.
- **100% pure-Wang compiler:** archived legacy C frontend (`src/*.c`) permanently under git tag `legacy-c-final` and removed `src/`. `make` now builds `./wangc` (`131 KB` stripped) directly from reproducible `bootstrap/seed.c` (`s2.c == s3.c == seed.c` bit-identical fixed point).
- **Zero-`cc` ARM64 Mach-O emitter (`tools/wang_arm64.wg` v3, macOS Apple Silicon):** emits raw 32-bit ARM64 opcodes (`MOVZ`/`MOV`/`ADD`/`SUB`/`MUL`/`CMP`/`B.cond`/`B`/`UDIV`/`MSUB`/`STRB`/`ADR`/`SVC #0x80`) into a `16 KB` Mach-O executable with **no `cc`, `clang`, `ld`, or libc** (`21 ms` end-to-end build vs `74 ms` clang `-O3`).
- **AI-native property fuzzer & shrinker:** `wangc fuzz [--runs=N] [--json]` with binary-search shrinking.
- **Performance:** fused 64-byte ARM NEON scan + newline count and 4-thread parallel `mmap` in `wgrep` (`5.09 ms` median on 46.5 MB file, outperforming Blood `bgrep` and `ripgrep`), `str_byte`, `fs_write_bytes`, and O(1) `str_sub` length cache.

*(Earlier development history below used temporary `v2.x` tags prior to the `v0.1.0` reset.)*

## [2.6.0] - 2026-12-24
- Added `str_repeat(s, n)`, `str_pad_left(s, w)`, `str_pad_right(s, w)`, `json_quote(s)`, and `proc_last_code()`.
- Added `examples/wrepo.wg` (multi-subcommand repository summary & TODO auditor).
- Expanded smoke test suite to 100/100 passing tests.

## [2.5.0] - 2026-12-24
- Added `if` / `else if` / `else` expressions (`let x = if ok { a } else { b }`) and implicit return for trailing `if`/`else`.
- Added `map` type alias (resolves to `i64` handle for cleaner signatures).

## [2.4.0] - 2026-12-24
- Upgraded `str_contains` with ARM NEON 2-byte SIMD prefilter (scalar fallback preserved).
- Added binary file I/O: `fs_read_bytes(path)` and `fs_write_bytes(path, [i64])`.
- Added `env_set`, `fs_home`, `term_width`, and `wangc build --strip`.
- Added `textDocument/documentSymbol` and `textDocument/completion` to `wangc lsp`.
- Added `examples/wtree.wg`, `examples/wenv.wg`, `examples/wjq.wg`, and `scripts/fuzz_smoke.sh`.
- Added 6 pure-Wang CLI tools (`wstat`, `wuniq`, `whex`, `wtask`, `wdu`, `wdiff`).

## [2.3.0] - 2026-12-24
- Added CLI toolkit: `is_tty_stdout`, `is_tty_stdin`, `read_all_stdin`, `arg_has`, `arg_val`, `args_pos`, `sort_str`, `sort_i64`, `path_join`/`dir`/`base`/`ext`, `fs_cwd`, `fs_size`, `glob_match`.
- Added token-saving syntax: open slices `s[a..]`/`s[..b]`, struct field shorthand `User { name, age }`, `.Variant` shorthand in `match`/`if let`, implicit return on trailing expr/`match`, `map_inc`, `map_get_or`.
- Added minimal built-in stdio JSON-RPC LSP (`wangc lsp`: `publishDiagnostics` + `hover`).

## [2.2.0] - 2026-12-23
- Added lightweight `impl` blocks and methods on `struct` and `enum` (`Type::fn(...)` and `obj.method(...)`).

## [2.1.0] - 2026-12-23
- Upgraded `wcount` with overflow-safe ARM NEON 64-byte line counting and `wfind` with buffered 64 KB `write()`.
- Added `wangc cache [stats|clean]`, actionable `"hint"` in `check --json`, `outline --json --symbol <name>`, `test --json` assertion `line`/`col`, and `fmt --stdin`.
- Added `embed_bytes`, `proc_status`, `fs_temp_path`, `s[a..b]` slices, and `|>` pipe operator.

## [2.0.0] - 2026-12-23
- Fixed `defer` execution on `break`/`continue` (scoped to innermost loop) and forbade escaping jumps/`?` inside `defer` (`W0304`).
- Eliminated `-Wparentheses-equality` warnings in generated C99 code.
- Added `eprint`, `read_line`, `sleep_ms`, compile-time `embed_file`, and persistent content-hash build cache for `wangc run`/`test`.

## [1.11.0] - 2026-12-23
- Added block-scoped `defer` and `if let` pattern matching.

## [1.10.0] - 2026-12-23
- Added tagged enums (`Result`/`Option`), `match` expressions, postfix `?` propagation, and `wgrep` turbo (ARM NEON, `openat`, `fstat` skip, parallel dir walk).
