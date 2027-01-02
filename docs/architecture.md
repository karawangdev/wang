# Wang Architecture

This document maps the actual repository layout as of `v0.1.219`.

## Directory Overview

| Path | Responsibility |
| :--- | :--- |
| `compiler/` | Modular pure-Wang Linear IR compiler pipeline (**25 files**, incl. `ast.wg`, `typeck.wg`, `lower.wg`, `arm64_rt.wg`, `x64_elf.wg`, `x64_pe.wg`, `backend_c99.wg`). |
| `tools/` | Thin CLI entrypoints: `wang.wg` (unified CLI), `wang_ir.wg`, `wang_lsp.wg`, `wang_pkg.wg`, `wang_fmt.wg`, `wang_test.wg`. |
| `bootstrap/` | Reproducible self-hosted C99 bootstrap compiler (`wangc_mini.wg` + `seed.c` + `verify.sh`). |
| `std/` | 43 pure-Wang standard library modules (`41/41` offline & ARM64, `30/30` WASM). |
| `apps/` | Reference production applications (`tap_lint.wg`, `wang_site.wg`, `notes_api.wg`). |
| `examples/` | 19 daily-driver CLI tools (`w*`) locked in `tests/apps_test.sh`, plus language & server demos. |
| `tests/` | Unit, stdlib, deep compiler, AST/typeck, LSP, tools, apps/soak, ARM64, and 85-test multi-backend IR parity suites. |

## Linear IR Compiler Pipeline (`compiler/`)

`tools/wang_ir.wg` is a thin CLI driver that imports all stages from `compiler/`:

| Stage | Module | Role |
| :--- | :--- | :--- |
| Shared | `bytes.wg` | Binary LE/LEB128 encoders, alignment, and fatal error helper |
| Frontend | `lexer.wg` | Lexer and token-stream cursor helpers |
| Frontend | `ast.wg` | Structured flat-arena AST builder, `--dump-ast`, and `--dump-ast-json` |
| Frontend | `typeck.wg` | Static checker (`A0303`–`A0306`, `A0401`–`A0402`, `A0501`–`A0504`) for `--check-ast [--json] [--strict]` |
| Frontend | `lower.wg` | Structured AST → Linear IR lowering pass (`--ast-ir`, reuses `desugar.wg` + `ir_map_rt()`, `40/40` offline stdlib tests PASS) |
| Frontend | `desugar.wg` | Import loader, shim injector (`ir_has_fn_def`), lambdas, generics mono, `impl` & test synthesis |
| Frontend | `parser.wg` | Recursive-descent parser, lexical scopes, `defer`, `parse_program()` |
| IR | `ir_core.wg` | Linear IR container, string interning, vreg/label builders |
| Optimizer | `opt_core.wg` | Copy/const propagation, DCE, peephole (`opt_fn`) |
| Optimizer | `opt_loops.wg` | SCEV, loop unroll, LICM, dead write elimination |
| Optimizer | `opt_ctfe.wg` | CTFE mini-VM, `opt_program()` driver, `dump_ir()` |
| ARM64 | `arm64_enc.wg` | ARM64 encoder, NEON-128, shift-reduce, RCE matchers |
| ARM64 | `arm64_ra.wg` | Linear-scan register allocator, spill/reload, shrink-wrap (570 lines) |
| ARM64 | `arm64_rt.wg` | ARM64 macOS/Linux runtime syscalls & built-in helpers |
| ARM64 | `arm64_emit.wg` | `emit_arm64_code`, Mach-O, Linux ELF64, JIT & REPL |
| WinARM64 | `backend_win_arm64.wg` | Windows ARM64 PE32+ (`.exe`) backend |
| WASM | `backend_wasm.wg` | WebAssembly & WASI Preview 1 binary backend |
| x86_64 | `x64_enc.wg` | x86_64 encoder and SSE2 shift-reduce matcher |
| x86_64 | `x64_ra.wg` | x86_64 linear-scan register allocator |
| x86_64 | `x64_rt.wg` | x86_64 runtime helper emitter |
| x86_64 | `x64_elf.wg`, `x64_pe.wg` | Split Linux ELF64 & Windows PE32+ (`.exe`) emitters |
| C99 | `backend_c99.wg` | Portable C99 backend emitted from Linear IR (**117 runtime helpers**, `scripts/check_c99_parity.sh`) |

## Verification Gates

- `make verify-selfhost` — `bootstrap/seed.c == s2.c == s3.c` fixed point.
- `make verify-native-selfhost` — `wang_ir` compiles `tools/wang_ir.wg` + all 23 `compiler/*.wg` modules to a byte-identical ARM64 Mach-O binary (`0` diffs before `LC_CODE_SIGNATURE`).
- `make test-ast` — structured AST + static checker (`A0303`–`A0504`) + `--ast-ir` lowering & 7 real stdlib E2E tests across 104 files (`std/*.wg`, `examples/w*.wg`, `api_starter.wg`, `compiler/*.wg`, `tools/*.wg`, `apps/*.wg`).
- `make test-std-all` — `41/41` offline stdlib suites.
- `make test-arm64` — `41/41` zero-`cc` ARM64 tests.
- `make test-ir` — `85/85` multi-backend parity tests.
- `make test-tools` — `wang_fmt` idempotency across `std/`, `compiler/`, `tools/`, `apps/` (75 files), `wang_test --list`/`--bail`, zero-shell `wang_pkg` (`audit`, `outdated`, lockfile tamper checks).
- `sh scripts/check_c99_parity.sh` — verifies `backend_c99.wg` implements all portable `__rt_*` helpers used by `parser.wg`/`lower.wg`.
- `make test-apps` — `tap_lint`, `wang_site`, `19/19` `w*` CLIs, implicit return + `-Werror=return-type`, `sqlite_test`, `notes_api` 5k soak + 200 WAL cycles + `PRAGMA integrity_check`.
