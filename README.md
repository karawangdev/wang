# Wang (`.wg`)

[![CI](https://github.com/karawangdev/wang/actions/workflows/ci.yml/badge.svg)](https://github.com/karawangdev/wang/actions/workflows/ci.yml)

A clean, offline-first programming language built for **CLI tools, automation scripts, and tiny single-binary utilities** — compiling to **~33–51 KB** native binaries via a zero-dependency **lexer -> parser -> AST -> type checker -> C99** compiler (`wangc v2.6.0`).

> **AI-Friendly & Token-Efficient:** Compact references in [`llms.txt`](llms.txt) and [`SKILL.md`](SKILL.md), plus `wangc outline --json`, `wangc check --json`, `wangc test --json`, and built-in `wangc lsp`.

> **v1.0.0+ Stability:** Core syntax (`fn`, `struct`, `enum`, `impl`, `match`, `if let`, `if` expressions, `defer`, `?`, `|>`, `import`, `let`/`var`, `while`, `for`, `return`, `break`, `continue`) and CLI commands (`init`, `fmt`, `outline`, `check`, `emit-c`, `build --strip`, `run`, `test`, `cache`, `lsp`, `doctor`) are stable.

## Why Wang? (Sweet Spot)

Wang intentionally stays small and focused instead of bundling an HTTP server, database, VM, or GC. It shines when you want **native speed and modern safety in a tiny binary** you can drop anywhere:

- **CLI tools** — fast searchers, line counters, file finders, CSV/JSON processors, log filters (`wgrep`, `wcount`, `wfind`, `wcsv`).
- **Automation & dev tooling** — replace slow or fragile Bash/Python scripts with statically typed, bounds-checked native code (`proc_exec`, `fs_*`, `json_get`/`json_escape`, `eprint`, `read_line`, `sleep_ms`).
- **Single-binary utilities** — ship one self-contained **~35 KB** executable with assets baked in at compile time via `embed_file("path")`, zero runtime required.
- **Built for AI coding agents** — `wangc outline --json` (signature-only repo reading), multi-error `check --json`, and `test --json` cut agent round-trips and tokens.

> **Non-goals:** For web/HTTP/WebSocket backends, embedded databases, heavy async concurrency, or GPU/ML workloads, use a broader platform (e.g. Go, Rust, or Mora).

## Benchmarks (`v2.4.0`–`v2.6.0`)

![Wang v2.6.0 CLI Benchmarks](assets/benchmarks.svg)

Measured on Apple Silicon macOS (8 cores, `wangc build --strip` compiles with `cc -O3 -march=native`; lower is faster):

| Workload | Methodology | Wang | Comparison | Ratio |
| :--- | :--- | :---: | :---: | :--- |
| **Search `src/`** (`"fn "`) | `make bench`, avg 5 | `5.87 ms` (`wgrep`) | `rg`: `9.09 ms` | ~1.55× faster |
| **Search nested repo** (`Mora`, `"fn "`) | 15 runs, 2 warmups | **`9.02 ms`** (`34.8 KB`) | `rg`: `14.38 ms` | **~1.6× faster** |
| **Find nested repo** (`Mora`) | 15 runs, 2 warmups | **`6.54 ms`** (`33.2 KB`) | `find`: `13.47 ms` | **~2.1× faster** |
| **Count 1M lines** (`50.5 MB`) | `make bench`, avg 3 | **`15.24 ms`** (`wcount`) | `wc -l`: `57.55 ms` | **~3.8× faster** |
| **Pure CPU `fib(40)`** | `make bench`, 1 run | **`304.81 ms`** | Node.js: `1009.81 ms` | **~3.3× faster** |
| **TODO scan** (`Mora`, *pure Wang*) | 10 runs, 2 warmups | **`21.45 ms`** (`34.0 KB`) | Node: `57.22 ms` · Py: `69.88 ms` | **~2.7× vs Node · ~3.3× vs Py** |
| **Log analysis** (100k CLF, *pure Wang*) | 5 runs, 1 warmup | **`25.72 ms`** (`33.7 KB`) | Python 3: `115.69 ms` | **~4.5× faster** |
| **Word frequency** (100k lines, *pure Wang*) | 5 runs, 2 warmups | **`39.15 ms`** (`33.8 KB`) | Python 3: `175.71 ms` | **~4.5× faster** |
| **Duplicate count** (100k lines, *pure Wang*) | 5 runs, 2 warmups | **`12.66 ms`** (`33.7 KB`) | Python 3: `43.51 ms` | **~3.4× faster** |
| **Disk usage** (`Mora`, *pure Wang*) | 10 runs, 2 warmups | **`7.46 ms`** (`33.8 KB`) | Python 3: `27.53 ms` | **~3.7× faster** |
| **Line diff** (20k lines, *pure Wang*) | 10 runs, 2 warmups | **`6.09 ms`** (`33.5 KB`) | Python 3: `25.46 ms` | **~4.2× faster** |
| **Hex dump** (4 KB binary, *pure Wang*) | 10 runs, 2 warmups | `5.23 ms` (`33.6 KB`) | `xxd`: `3.01 ms` | ~1.7× behind C `xxd` |

> **Methodology note:** `fib(40)`, `wtodo`, `wlog`, `wstat`, `wuniq`, `wdu`, `wdiff`, and `whex` measure **pure Wang code** compiled to C99 (with Node.js/Python given the same fast-path skip optimization in `wtodo`). `wgrep`, `wcount`, and `wfind` wrap Wang's selective built-in C99 CLI stdlib (`openat`, `read`/`mmap`, `ARM NEON` 2-byte prefilter, `dirent d_type`/`d_namlen`, parallel `pthread` dir walk). On tiny flat dirs like `src/` (~7 files), `wfind` vs `find` is startup-bound (~3.4 ms).

## CLI Examples Suite (`examples/`)

16 ready-to-build CLI utilities included in `examples/`:
`wgrep`, `wcount`, `wfind`, `wcsv`, `wtodo`, `wlog`, `wtree`, `wenv`, `wjq`, `wstat`, `wuniq`, `whex`, `wtask`, `wdu`, `wdiff`, and `wrepo`.

## Highlights (`v2.3.0`–`v2.6.0`)

- **Token-Saving & Ergonomic Syntax** — `if`/`else if`/`else` expressions, implicit return on trailing expr/`match`/`if`, struct shorthand `User { name, age }`, open slices `s[a..]`/`s[..b]`, `.Variant` shorthand in `match`/`if let`, `map` type alias, `map_inc`/`map_get_or`, `str_repeat`, `str_pad_left`/`str_pad_right`, and `json_quote`.
- **Complete CLI Toolkit** — `arg_has`/`arg_val`/`args_pos`, `is_tty_stdout`/`is_tty_stdin`, `read_all_stdin`, `term_width`, `env_set`, `fs_home`, `fs_cwd`, `fs_size`, `fs_read_bytes`/`fs_write_bytes`, `path_join`/`path_dir`/`path_base`/`path_ext`, `sort_str`/`sort_i64`, `glob_match`, `proc_last_code`, and `wangc build --strip`.
- **Built-in Language Server (`wangc lsp`)** — zero-dependency stdio JSON-RPC server supporting `publishDiagnostics` (`W0102`–`W0306` + `hint`), `hover`, `documentSymbol`, and `completion`.
- **SIMD `str_contains` & Robustness Harness** — ARM NEON 2-byte prefilter speeds up pure-Wang text tools automatically; `scripts/fuzz_smoke.sh` verifies zero crashes on malformed inputs.

## Features (`v2.2.0`)

- **Lightweight `impl` Blocks & Methods** — `impl User { fn create(name: str, age: i64) -> User { ... } fn label(self) -> str { ... } }`, supporting `Type::fn(...)` associated functions and `obj.method(...)` calls on both `struct` and `enum` with zero runtime overhead (desugared directly to C99 functions and visible in `wangc outline`).

- **AI-First Tooling 2.0** — actionable `"hint"` field in `wangc check --json`, targeted `wangc outline --json --symbol <name>` (with `file` + `line`), assertion `line`/`col` in `wangc test --json`, and `wangc fmt --stdin`.
- **Single-Binary & CLI Stdlib Additions** — `embed_bytes("path") -> [i64]` (NUL-safe binary asset embedding), `s[a..b]` string slice syntax, `|>` pipe operator (`x |> f |> g(arg)`), `proc_status([str]) -> i64`, `fs_temp_path(prefix) -> str`, and `wangc cache [stats|clean]` (with auto-prune > 128 binaries).
- **`wcount` ARM NEON SIMD & `wfind` Buffered I/O** — `fs_count_lines` uses overflow-safe `ARM NEON` 64-byte loops (`15.72 ms` for 1M lines / `50.5 MB`, **3.8× faster** than `wc -l`); `fs_find_dir` uses `memcpy` + direct 64 KB `write()` buffering.

- **Loop-Safe `defer`, `if let` & Clean C99 Output** — `defer <stmt>` / `defer { ... }` executes LIFO on block exit, `return`, `?` early return, **and `break`/`continue` (scoped to the innermost loop boundary)**; `return`/`break`/`continue`/`?` escaping a `defer` body are rejected at compile time with `W0304`. `if let Enum::Variant(v) = expr { ... } else { ... }`; clean `if`/`while` codegen emits zero `-Wparentheses-equality` warnings under Apple Clang.
- **Single-Binary CLI Ergonomics** — compile-time `embed_file("path") -> str` (for UTF-8/text assets without NUL bytes; config, templates, SQL), polymorphic `eprint(x)` (stderr), `read_line() -> str` (stdin, arena-allocated), `sleep_ms(ms)`, and persistent content-hash build cache for `wangc run` / `wangc test`.
- **`wgrep` Turbo** — `ARM NEON` 2-byte SIMD prefilter, `openat()`, `fstat`-skip `read()` for files `< 64 KB`, direct `write()`, and dynamic worker count (`9.14 ms` vs `ripgrep` `14.58 ms` on a multi-hundred-file repo, **35 KB** binary).

- **Tagged Enums (`Result` / `Option` style) + `match` Expressions & `?`** — `enum Res { Ok(str), Err(str) }` and `enum Opt { Some(i64), None }` with C99 tagged-union codegen, `match` payload binding (`Res::Ok(v) => ...` or `Res::Ok(_) => ...`), `match` as an expression (`let x = match opt { ... }`), postfix `?` propagation (`let v = safe_div(a, b)?`), type/arity checks (`W0301`/`W0303`), and `wangc outline [--json]` payload signatures.

- **Arena Allocator (`wg_arena`)** — emitted C99 programs allocate temporary strings/lines/splits from a fast linked-list bump arena and free everything cleanly at exit via `atexit(wg_arena_free)` (zero leaked `malloc`s across string-heavy loops).
- **Multi-Error Parser Recovery** — `parser.c` synchronizes at statement and top-level boundaries to report up to 16 `W0201` syntax errors per file in one pass, so `wangc check --json` catches multiple typos in a single turn.
- **Division & Modulo Safety** — `i64` `/` and `%` go through `wg_div_i64` / `wg_mod_i64`, exiting cleanly instead of C99 UB / `SIGFPE`.
- **Recursive Directory Formatting** — `wangc fmt [--check] <dir>` formats or verifies every `.wg` file under a directory (skipping dotfiles, `node_modules`, and `target`).
- **AI Code Outline (`wangc outline [--json]`)** — emits a compact signature map (`struct`, `enum`, `fn` signatures across all imported modules, zero function bodies) so agents read entire codebases at a fraction of the tokens.
- **Tombstone-Safe `map_del` & Complete Core Stdlib** — adds `map_del(id, key) -> bool` (open-addressing tombstones keep probe chains intact), `str_upper`/`str_lower`, `str_index_of`, `fs_mkdir`, and `fs_remove`.
- **Complete Maps, Arrays & File Lines** — `map_keys(id) -> [str]`, polymorphic `pop(var [T]) -> T` (checks `W0304` and empty-array safety), and `fs_write_lines(path, [str]) -> bool` paired with `fs_read_lines`.
- **Structured Test Runner (`wangc test --json`)** — executes all `fn test_*()` functions (continuing after assertion failures) and emits single-line JSON (`ok`, `file`, `passed`, `failed`, `tests[{name,ok,message}]`) for 1-turn agent feedback.
- **String Interpolation (`f"..."`)** — embed `i64`, `f64`, `bool`, `str` expressions directly (e.g. `f"files={len(xs)} ok={flag}"`, `{{`/`}}` for literal braces); cuts formatting boilerplate significantly for humans and AI.
- **Token-Saving Stdlib** — `str_join([str], sep) -> str` and pure `fs_read_lines(path) -> [str]` (strips `\r` and trailing EOF newline), plus `%=` modulo compound assignment (`+=`, `-=`, `*=`, `/=`, `%=`).
- **AI-Friendly Tooling** — `wangc check --json [file.wg]` outputs single-line structured JSON diagnostics (`ok`, `file`, `diagnostics[{code,file,line,col,message}]`), paired with ultra-compact [`llms.txt`](llms.txt) and [`SKILL.md`](SKILL.md).
- **Compound Assignment** — `+=`, `-=`, `*=`, `/=` for `var` variables, struct fields, array elements, and `str += "..."` concatenation (inherits `W0301`/`W0304` checks).
- **Safe Array Bounds Checking** — every `arr[i]` read and write checks `0 <= i < len` (including non-lvalue calls like `str_split(...)[i]`) and exits cleanly instead of silent UB/segfault.
- **Pure `fs_find_files(dir) -> [str]`** — returns a dynamic array of file paths without printing to stdout (keeps `fs_find_dir` for fast streaming).
- **Hardened `json_escape`** — escapes all control characters `< 0x20` as `\u00XX` with dynamic buffer growth.
- **Real Compiler Pipeline** — Lexer, parser, AST, and static type checker (`i64`, `f64`, `bool`, `str`, `void`, `struct`, `enum`, `[T]` arrays) with diagnostics `W0102`–`W0306`.
- **Project Tooling** — `wangc init [dir]` (`wang.toml`, `src/main.wg`, `tests/main_test.wg`), automatic `wang.toml` entry resolution, `wangc fmt [--check|--stdout]`, `wangc test`, and `wangc doctor`.
- **Exhaustive `enum` & `match`** — `enum Status { Ok, Warn, Err }`, `Status::Ok`, `match s { ... _ => ... }`, rejecting missing variants with `W0305`.
- **Exhaustive Return Checking (`W0306`) & Improved Inference** — all non-`void` control paths (including `if/else` chains and exhaustive `match`) must return a value, preventing C99 missing-return UB. Untyped functions now infer `i64`, `f64`, `bool`, `str`, and `[str]` returns.
- **Hardened Stdlib** — safe `proc_exec([str])` via `fork`/`execvp` (zero shell), nesting/escape-aware `json_get` with string unescaping, validated `str_to_i64`/`str_to_f64` + `str_is_i64`/`str_is_f64`, and pure `fs_count_lines` (no stdout side effect).
- **Reproducible Benchmarks** — run `make bench` (`scripts/bench.py`). Note: `proc_run(cmd)` uses `/bin/sh -c` — prefer `proc_exec([str])` for untrusted arguments.
- **Modules & Data Structures** — `import "./mod.wg"` (canonical dedup, circular-import safe), `struct` literals/mutation, and dynamic `[T]` arrays with `len()`, `push()`, indexing, and `arr[i] = v`.
- **Control Flow & Safety** — `let` vs `var` immutability checks, typed functions with forward calls, `if / else if / else`, `while`, `for i in a..b`, `for x in arr`, `break`, `continue`, polymorphic `print()`, and `assert()`.
- **String, Map, JSON, OS & CLI Stdlib** — Hash maps (`map_new`, `map_set_str`/`map_get_str`, `map_set_i64`/`map_get_i64`, `map_has`, `map_len`), number parsing (`str_to_i64`, `str_to_f64`), JSON helpers (`json_get`, `json_escape`), OS/time (`time_ms`, `os_exit`, `proc_run`), `str + str`, `str_split`, `str_sub`, `str_trim`, `str_replace`, `str_starts_with`, `str_ends_with`, `str_contains`, `str_len`, `i64_to_str`, `f64_to_str`, `args_count`, `arg`, `env_get`, `fs_read`, `fs_exists`, `fs_is_dir`, `fs_write`, `fs_append`, `fs_count_lines`, `fs_find_dir`, and thread-safe `wgrep_file`/`wgrep_dir`/`wgrep_auto`.
- **Single C99 Native Backend** — selective runtime emission (**~35 KB** output binaries, zero `-Wparentheses-equality` warnings under Apple Clang) with `\xNN`/`\x1b` ANSI escapes supported from day one.

## Install

One-line install (Linux & macOS, requires `cc` and `git`):

```bash
curl -fsSL https://raw.githubusercontent.com/karawangdev/wang/main/install.sh | sh
```

Or build from source:

```bash
make                                  # builds ./wangc (v2.6.0)
make test                             # runs all 100 smoke tests
sh scripts/fuzz_smoke.sh              # runs robustness / fuzz harness
make bench                            # runs reproducible benchmarks (scripts/bench.py)
make install                          # installs wangc to ~/.local/bin

wangc init my_app                     # scaffold wang.toml, src/main.wg, tests/main_test.wg
cd my_app
wangc check                           # uses wang.toml entry
wangc run                             # compiles & runs src/main.wg
wangc test tests/main_test.wg         # runs fn test_*() functions
wangc fmt --check src/main.wg         # verifies canonical formatting
```

### Editor Support

VS Code syntax highlighting for `.wg` files is included in [`editors/vscode`](editors/vscode). Copy or symlink that folder to `~/.vscode/extensions/wang-lang`.

## Compiler Architecture

```text
src/
├── wangc.h     # Shared types, AST, and module interfaces
├── util.c      # Memory, path, and type helpers
├── lexer.c     # Tokenizer and \xNN escape validation
├── parser.c    # Recursive-descent parser, module loader, and AST free
├── checker.c   # Static type checker, builtins, and exhaustiveness checks
├── codegen.c   # Selective C99 runtime and AST code generator
├── lsp.c       # Minimal stdio JSON-RPC LSP (diagnostics, hover, symbols, completion)
└── main.c      # CLI (init, doctor, cache, fmt, outline, check, emit-c, build, run, test, lsp)
```

## Diagnostics

| Code | Meaning |
| :--- | :--- |
| `W0102` | Invalid string literal or `\xNN` escape sequence |
| `W0103` | Unexpected character / unterminated block comment |
| `W0201` | Syntax / parse error |
| `W0202` | Cannot resolve imported module |
| `W0301` | Type mismatch |
| `W0302` | Undefined variable / function / struct / enum / variant / missing `main` |
| `W0303` | Duplicate declaration or wrong argument count |
| `W0304` | Reassignment / `push()` to immutable `let`, or `break`/`continue` outside loop |
| `W0305` | Non-exhaustive `match` on enum (missing variant or `_`) |
| `W0306` | Not all control paths return a value in non-`void` function |

## License

MIT — see [LICENSE](LICENSE).
