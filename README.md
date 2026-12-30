<p align="center">
  <img src="assets/wang-logo.svg" width="470" alt="Wang — KarawangDev Language" />
  <br />
  <sub>Sister languages by <a href="https://github.com/karawangdev">KarawangDev</a>: <a href="https://github.com/karawangdev/kara"><b>Kara (<code>.kr</code>)</b></a> · <b>Wang (<code>.wg</code>)</b></sub>
</p>

# Wang (`.wg`)

[![CI](https://github.com/karawangdev/wang/actions/workflows/ci.yml/badge.svg)](https://github.com/karawangdev/wang/actions/workflows/ci.yml)

A fast, offline-first, **100% self-hosted** programming language built for **CLI tools, automation scripts, and tiny single-binary utilities** — compiling to **~33–34 KB** native binaries (or **16 KB** zero-`cc` raw ARM64 Mach-O on macOS Apple Silicon via `tools/wang_ir.wg`).

> **AI-Friendly & Token-Efficient:** Compact references in [`llms.txt`](llms.txt) and [`SKILL.md`](SKILL.md), structured JSON diagnostics, signature-only `outline --json`, AI property fuzzer/shrinker `fuzz --json`, and `lsp`. See [`CHANGELOG.md`](CHANGELOG.md) for release history.

## Why Wang?

- **Tiny Native Binaries** — compiles straight to clean ISO C99 (`cc -O3 -march=native`) with selective runtime emission and `--strip` support (`32.7–33.7 KB` typical CLI binaries, zero external runtime).
- **Fast by Default** — matches C and Rust on startup and pure CPU workloads, beats Node.js and Python by 3–4.6× on real CLI tasks, and uses ARM NEON SIMD in hot-path text/search primitives.
- **Built for AI Coding Agents** — minimal syntax (no semicolons, struct shorthand, open slices, `.Variant` inference, implicit returns, `|>` pipe) plus `outline --json`, multi-error `check --json` with actionable `hint`, and `test --json`.
- **Safe Without Complexity** — static typing with local inference, tagged enums (`Result`/`Option`) with exhaustive `match` and `?` propagation, block/loop-safe `defer`, bounds-checked arrays, safe division/modulo, and automatic bump-arena cleanup.
- **Complete CLI Stdlib** — flag/arg helpers, TTY detection, stdin streaming, sorting, path utilities, glob matching, binary & text file I/O, JSON parsing/quoting, hash maps, subprocess execution without shell (`proc_exec`/`proc_status`), and compile-time asset embedding (`embed_file`/`embed_bytes`).

> **Non-goals:** For web/HTTP/WebSocket backends, embedded databases, heavy async concurrency, or GPU/ML workloads, use a broader platform (e.g. Go or Rust).

## Benchmarks

![Wang vs C, Rust, Node.js and Python](assets/benchmarks.svg)

Measured on Apple Silicon macOS (8 cores; `clang 21 -O3`, `rustc 1.98.1 -O`, `node v26.8.1`, `python 3.15.3`, `wangc build --strip`; lower is faster):

| Workload | C (`clang`) | **Wang** | Rust (`rustc`) | Node.js | Python 3 |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Binary size** (`hello`, stripped) | `32.7 KB` | **`32.7 KB`** (`16 KB` raw ARM64) | `334.0 KB` | — | — |
| **Binary size** (`wgrep`, stripped) | — | **`34.0 KB`** | — | — | — |
| **Startup** (`hello`, med 15) | `3.23 ms` | **`3.89 ms`** | `4.72 ms` | `33.04 ms` | `18.45 ms` |
| **Pure CPU `fib(40)`** (med 3) | `308.84 ms` | **`309.18 ms`** | `328.11 ms` | `1117.44 ms` | — |
| **Primes `< 200k`** | `11.50 ms` | **`10.08 ms`** | `11.49 ms` | `49.03 ms` | `271.86 ms` |
| **Sort `100k i64`** (med 15) | `10.42 ms` (`qsort`) | **`4.64 ms`** (radix) | `5.05 ms` | `57.20 ms` | `60.30 ms` |
| **HashMap `100k`** | — | **`5.18 ms`** | `6.82 ms` | `44.74 ms` | `43.26 ms` |
| **`wgrep` 46.5 MB** (280 hits, med 15) | — | **`5.09 ms`** (~9.1 GB/s) | `12.07 ms` (`rg`) | — | — |
| **`wcount` 51.0 MB** (1M lines, med 7) | `56.56 ms` (`wc -l`) | **`14.99 ms`** zero-`cc` (`16.27 ms` `wangc`) | — | — | — |
| **`wangc run` (cached)** | — | **`7.04 ms`** (`10.5×`) | — | — | — |
| **Log analyzer** (100k CLF, med 15) | — | **`13.07 ms`** (byte-scan) | `12.70 ms` | `79.53 ms` | `118.43 ms` |

> **Honest note:** On startup, `fib(40)`, `primes < 200k`, `sort 100k i64` (1-pass multi-histogram radix), `HashMap 100k`, and `wlog` (100k CLF byte-scan: `13.07 ms` vs Rust `12.70 ms`), Wang matches or beats C and Rust while emitting **10× smaller** stripped binaries than Rust (`32.7–34 KB` vs `334 KB`), and stays **6× faster than Node.js** and **9× faster than Python 3**. Built-in CLI stdlib benchmarks (`wgrep`, `wcount`, `wfind`) are reproducible via `make bench` (`scripts/bench.py`).

## Quick Example

```wang
enum Res { Ok(i64), Err(str) }

struct User { name: str, age: i64 }

impl User {
    fn new(name: str, age: i64) -> User { User { name, age } }
    fn label(self) -> str { f"{self.name} ({self.age})" }
}

fn main() {
    let dir = arg_val("--dir", ".")
    let u = User::new("Ada", 36)
    let clean = "  hello world  " |> str_trim |> str_upper
    print(f"{u.label()} | {clean[..5]} | dir={dir}")
}
```

## CLI Examples (`examples/`)

22 ready-to-build `w*` CLI utilities (plus 15 demos/tests and 1 library module — **37/37 runnable examples** compile natively on **all 6 native/C targets**: `macos-arm64`, `c`, `linux-x86_64`, `linux-arm64`, `windows-x86_64`, and `windows-arm64`; `22/37` on `wasm`/`wasi`):
`wapi_client`, `wcat`, `wcount`, `wcp`, `wcsv`, `wdiff`, `wdu`, `wenv`, `wfind`, `wgrep`, `whex`, `wjq`, `wjson_lint`, `wlog`, `wrepo`, `wstat`, `wtail`, `wtask`, `wtodo`, `wtree`, `wuniq`, and `wwhich`.

Pure-Wang zero-syscall stdlib modules live in `std/`: `json.wg` (RFC 8259), `regex.wg` (Thompson NFA, ReDoS-immune), `http.wg` (HTTP/1.1 + chunked), `base64.wg` (RFC 4648), `url.wg`, `csv.wg` (RFC 4180), and `sha256.wg` (FIPS 180-4). Tooling includes `wangc pkg` (`tools/wang_pkg.wg`, pure-Wang SHA-256 `wang.lock`) and `wangc lsp` (`tools/wang_lsp.wg`, stdio JSON-RPC 2.0). See [`docs/support-matrix.md`](docs/support-matrix.md) for the verified 8-target matrix (CI run [`52826556071`](https://github.com/karawangdev/wang/actions/runs/52826556071)).

## Install

Via Homebrew:

```bash
brew install karawangdev/tap/wang
```

Or one-line install (Linux & macOS, requires `cc` and `git`):

```bash
curl -fsSL https://raw.githubusercontent.com/karawangdev/wang/main/install.sh | sh
```

Or build from source:

```bash
make                                  # builds 100% Wang-authored ./wangc from bootstrap/seed.c
make bootstrap                        # re-bootstraps bootstrap/seed.c purely from wangc_mini.wg
make verify-selfhost                  # verifies seed.c==s2.c==s3.c, fuzz, wgrep, ARM64 Mach-O
make install                          # installs wangc to ~/.local/bin

wangc init my_app                     # scaffold wang.toml, src/main.wg, tests/main_test.wg
cd my_app
wangc check --json                    # structured diagnostics + hint
wangc outline --json                  # compact signature map
wangc run                             # cached native compile & run
wangc build --strip -o my_app         # stripped standalone binary
wangc test --json                     # structured test runner
wangc fmt --check .                   # canonical recursive formatter
wangc lsp                             # stdio JSON-RPC language server
```

### Editor Support

Syntax highlighting for `.wg` (and sister language `.kr`) is available in [`karawangdev/krwg/editors/vscode`](https://github.com/karawangdev/krwg/tree/main/editors/vscode) or locally under [`editors/vscode`](editors/vscode).

## Compiler Architecture

Wang is **100% self-hosted**. The legacy C frontend is archived at git tag `legacy-c-final`.

```text
bootstrap/
├── wangc_mini.wg   # Pure-Wang self-hosted compiler (lexer, parser, checker, codegen, CLI, LSP, fuzzer)
├── lexer.wg        # Pure-Wang tokenizer module
├── seed.c          # Reproducible C99 bootstrap artifact (bit-identical: seed.c == s2.c == s3.c)
└── verify.sh       # End-to-end fixed-point, fuzz, wgrep, and ARM64 verification
tools/
└── wang_ir.wg      # Zero-cc Linear IR compiler (macos-arm64 Mach-O, linux-arm64 ELF64, windows-arm64 PE32+, linux-x86_64 ELF64, windows-x86_64 PE32+, MAP_JIT, wasm, wasi, c)
playground/
└── index.html      # Single-file in-browser Wang Linear IR -> WebAssembly playground
```

### Multi-Target Backend Matrix (`tools/wang_ir.wg` — `74/74` IR parity)

See [`docs/support-matrix.md`](docs/support-matrix.md) for the full evidence-backed capability matrix and [`docs/stability.md`](docs/stability.md) for the versioning & stability policy.

| Target | Format | `examples/` | Status & Verified Capabilities |
| :--- | :--- | :---: | :--- |
| `macos-arm64` | Mach-O (zero-`cc`) | **`35/35`** | Full stdlib shims, SWAR 64KB `fs_count_lines`, `f64` scalar FP, `match` guards, generic `impl` dot-methods (`Box[T]`, `Pair[A, B]`), `CBZ`/`CBNZ` fusion, `vec_pop`, tombstone `map_del`, `rmdir` |
| `c` | ISO C99 (`cc -O2`) | **`35/35`** | Full POSIX/C99 runtime (`args`, `str_*`, `fs_*`, `time_ms`, `env_get`, `proc_run`, `sort_*`, `read_all_stdin`, `vec`/`map`, strict-aliasing-safe `memcpy` `f64`) — up from `5/35` in `v0.1.32` |
| `linux-x86_64` | ELF64 (zero-`cc`) | **`35/35`** | Full parity! `i64`, SSE2 `f64`, `vec_*`, `strslice`, CLI `args`, raw `fs_*`/`fs_cat`/`time_ms`/`read_all_stdin`/`env_get`/`proc_run`/`proc_last_code` syscalls, pure-Wang `str_*`/`map_*`/`sort_*` shims — **`39/39` CI** |
| `windows-x86_64` | PE32+ `.exe` (zero-`cc`) | **`35/35`** | Full parity! `i64`, SSE2 `f64`, `vec_*`, `strslice`, `GetCommandLineA` CLI `args`, 21-import Win32 `fs_*`/`fs_cat`/`time_ms`/`read_all_stdin`/`env_get`/`proc_run`/`proc_last_code`, pure-Wang `str_*`/`map_*`/`sort_*` shims — **`40/40` CI** |
| `windows-arm64` | PE32+ `0xAA64` (zero-`cc`) | **`35/35`** | Full parity! `DYNAMIC_BASE` (`0x8140`), `.reloc`, OS/Subsys `6.2`, 21-import `.idata`, scalar `f64`, `vec_*`, `INT64_MIN`-safe `i64_to_str`, `strslice`, `__rt_strbyte`, CLI `args`, Win32 `fs_*`/`fs_cat`/`time_ms`/`read_all_stdin`/`env_get`/`proc_run`/`proc_last_code`, pure-Wang `str_*`/`map_*`/`sort_*` shims, `x18` preserved — **`21/21` real `windows-11-arm` (`10.0.26200.0`) CI** |
| `wasm` | Raw `.wasm` | **`21/35`** | 100% of non-`proc_run` examples! 3/6/12-import modes (`env.fs_*` + `env.read_all_stdin` + `fs_cat`/`fs_count_lines` shims), `i64`/`f64`, `vec_pop`, `match` guards, generic `impl` dot-methods (Node-verified) |
| `wasi` | Raw `.wasm` (`wasi_snapshot_preview1`) | **`21/35`** | 100% of non-`proc_run` examples! Standard 15-import WASI Preview 1 (`args`, `fs_*`, `env`, `time_ms`, `stdin`) + `_start` + preopen prefix stripping, tombstone `map_del`, zero custom JS host shims (`wcount.wasm` `6.4 KB`, live `node:wasi` verified) |
| `linux-arm64` | ELF64 (zero-`cc`) | **`35/35`** | Full raw ARM64 Linux syscalls; real `ubuntu-24.04-arm` CI runtime job added in `v0.1.69` |
| `linux-arm64` | ELF64 (zero-`cc`) | — | Full IR parity, `unlinkat` `AT_REMOVEDIR` fallback, Linux syscalls |
| `--jit` | `MAP_JIT` | — | In-memory ARM64 execution (macOS Apple Silicon) |

### `wang_ir.wg` Self-Compile Benchmarks (Apple Silicon)

| Release | `s0 --opt` | `s0 --no-opt` | `ns1 --opt` | `ns1 --no-opt` |
| :--- | :---: | :---: | :---: | :---: |
| `v0.1.8` baseline | `321.8 ms` | `256.7 ms` | `643.7 ms` | `407.1 ms` |
| `v0.1.13` (peak speed) | **`188.0 ms`** (min `185.2 ms`) | **`125.1 ms`** | **`505.6 ms`** (min `501.0 ms`) | **`265.7 ms`** |
| `v0.1.21` (`f64`/reachability/`match` guards) | `211.8 ms` | `133.0 ms` | `611.0 ms` | `286.1 ms` |
| `v0.1.31` (Wave 2, ~18.2k lines, `CBZ`/`CBNZ`, `impl`, SWAR `fs_count_lines`) | `209.64 ms` | `136.28 ms` | `624.98 ms` | `293.34 ms` |
| `v0.1.41` (Wave 3, ~18.9k lines, interleaved A/B vs `v0.1.40`) | `267.38 ms` (`-9.7%`) | `178.97 ms` (`-12.8%`) | `877.09 ms` (`-6.9%`) | `278.44 ms` (`-42.8%`) |

> Note: `v0.1.41` A/B deltas were measured interleaved against `v0.1.40` under the same host load (`regalloc` `O(V log C)` binary search + `opt_ctfe_program`/`opt_dead_write_fn` buffer hoists). Absolute times vary with host CPU/thermal state.

## Diagnostics

| Code | Meaning |
| :--- | :--- |
| `W0102` | Invalid string literal or `\xNN` escape sequence |
| `W0103` | Unexpected character / unterminated block comment |
| `W0201` | Syntax / parse error |
| `W0202` | Cannot resolve imported module or missing input file |
| `W0301` | Type mismatch |
| `W0302` | Undefined variable / function / struct / enum / variant / missing `main` |
| `W0303` | Duplicate declaration or wrong argument count |
| `W0304` | Reassignment / `push()` to immutable `let`, jump out of `defer`, or `break`/`continue` outside loop |
| `W0305` | Non-exhaustive `match` on enum (missing variant or `_`) |
| `W0306` | Not all control paths return a value in non-`void` function |

## License

MIT — see [LICENSE](LICENSE).
