# Wang Architecture

This document maps the actual repository layout as of `v0.1.192`.

## Directory Overview

| Path | Responsibility |
| :--- | :--- |
| `compiler/` | Modular pure-Wang Linear IR compiler pipeline (13 focused modules, incl. `ast.wg` & `typeck.wg`). |
| `tools/` | Thin CLI entrypoints: `wang_ir.wg` (~209 lines), `wang_lsp.wg`, `wang_pkg.wg`, `wang_fmt.wg`, `wang_test.wg`. |
| `bootstrap/` | Reproducible self-hosted C99 bootstrap compiler (`wangc_mini.wg` + `seed.c` + `verify.sh`). |
| `std/` | 43 pure-Wang standard library modules (`41/41` offline & ARM64, `30/30` WASM). |
| `apps/` | Reference production applications (`tap_lint.wg`, `wang_site.wg`, `notes_api.wg`). |
| `examples/` | 19 daily-driver CLI tools (`w*`) locked in `tests/apps_test.sh`, plus language & server demos. |
| `tests/` | Unit, stdlib, deep compiler, LSP, tools, apps/soak, ARM64, and 85-test multi-backend IR parity suites. |

## Linear IR Compiler Pipeline (`compiler/`)

`tools/wang_ir.wg` is a thin CLI driver that imports all stages from `compiler/`:

```text
source (.wg)
  -> compiler/desugar.wg          (import loader, shims, lambdas, generics, impl, test main)
  -> compiler/lexer.wg            (lex_source, tk_* cursor helpers)
  -> compiler/parser.wg           (recursive-descent parser, scopes/defer, parse_program)
  -> compiler/ir_core.wg          (Linear IR container, interning, function/vreg builders)
  -> compiler/opt.wg              (CTFE, SROA, LICM, GVN-CSE, TCO, SCEV, auto-memo, dump_ir)
  -> compiler/backend_*.wg        (target emitters)
```

| Module | Role |
| :--- | :--- |
| `compiler/bytes.wg` | Binary LE/LEB128 encoders, alignment, and fatal error helper |
| `compiler/lexer.wg` | Lexer and token-stream cursor helpers |
| `compiler/ast.wg` | Structured flat-arena AST builder, `--dump-ast`, and `--dump-ast-json` |
| `compiler/typeck.wg` | AST static checker (`A0303`/`A0304`/`A0401`) for `--check-ast [--json]` |
| `compiler/ir_core.wg` | Linear IR container, string interning, vreg/label builders |
| `compiler/desugar.wg` | Import loader, shim injector, lambdas, generics monomorphization, `impl` & test synthesis |
| `compiler/parser.wg` | Recursive-descent parser, lexical scopes, `defer`, `parse_program()` |
| `compiler/opt.wg` | Linear IR optimizer passes and `dump_ir()` |
| `compiler/backend_arm64.wg` | ARM64 encoder, NEON-128, regalloc, Mach-O, Linux ELF64, JIT & REPL |
| `compiler/backend_win_arm64.wg` | Windows ARM64 PE32+ (`.exe`) backend |
| `compiler/backend_wasm.wg` | WebAssembly & WASI Preview 1 binary backend |
| `compiler/backend_x64.wg` | x86_64 encoder, SSE2, regalloc, Linux ELF64 & Windows PE32+ |
| `compiler/backend_c99.wg` | Portable C99 backend emitted from Linear IR |

## Verification Gates

- `make verify-selfhost` — `bootstrap/seed.c == s2.c == s3.c` fixed point.
- `make verify-native-selfhost` — `wang_ir` compiles `tools/wang_ir.wg` + `compiler/*.wg` to a byte-identical ARM64 Mach-O binary (`0` diffs before `LC_CODE_SIGNATURE`).
- `make test-std-all` — `41/41` offline stdlib suites.
- `make test-ast` — structured AST + static checker across **84 files** (`std/*.wg`, `examples/w*.wg`, `compiler/*.wg`) + negative `A0303`/`A0401` checks.
- `make test-arm64` — `41/41` zero-`cc` ARM64 tests.
- `make test-ir` — `85/85` multi-backend parity tests.
- `make test-apps` — `tap_lint`, `wang_site`, `19/19` `w*` CLIs, implicit return + `-Werror=return-type`, `sqlite_test`, `notes_api` 5k soak + 200 WAL cycles + `PRAGMA integrity_check`.

## Roadmap Beyond `v0.1.192`

1. **Phase 2 (`compiler/ast.wg` + `compiler/typeck.wg`)**: shared structured AST and typechecker used by `wang_ir`, `wang_lsp`, and `wangc`.
2. **Phase 3**: unify `wangc` onto `compiler/` (retiring `bootstrap/wangc_mini.wg` to a frozen bootstrap seed) and tighten `wang.toml` / `wang.lock` / silo registry verification.
