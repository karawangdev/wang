# Wang (`.wg`) Support Matrix (`v0.1.102`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`82/82` IR parity; native fixed-point **`868,352 B / 0 diffs`**).
> - Pure-Wang stdlib (`std/`, **17 modules**): `base64`, `csv`, `datetime`, `dns`, `dotenv`, `hmac`, `http`, `http_server`, `http_tls`, `json` (full UTF-8 + surrogate pairs via `chr()`), `jwt`, `kv`, `path`, `regex`, `sha256`, `toml`, `url`.
> - Selective opt-in bindings (`wangc` only — zero bloat when unused): SQLite3 (`sqlite_*`, `-lsqlite3`) and verified OpenSSL TLS 1.2/1.3 (`net_tls_*`, `SSL_VERIFY_PEER` + SNI + hostname check).
> - Tooling (`tools/`): `wang_pkg.wg` (`wangc pkg`, zero-shell pure-Wang SHA-256 `wang.lock`), `wang_lsp.wg` (`wangc lsp`, stdio JSON-RPC 2.0).

## Verified Apples-to-Apples Backend Benchmarks (Apple Silicon, `v0.1.95–v0.1.98`)

| Workload | C (`clang -O3`) | **Wang (`wangc`)** | **Wang (`wang_ir` zero-`cc`)** | Node.js `v26` | Python `3.15` |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **HTTP `/health` (500 req, `Connection: close`)** | `7,562 RPS` (`0.114 ms`) | **`6,869 RPS`** (`0.120 ms`) | **`7,018 RPS`** (`0.117 ms`, `32 KB`) | `5,768 RPS` (`0.173 ms`) | `5,730 RPS` (`0.173 ms`) |
| **HTTP 20-client keep-alive (1,000 req)** | — | **`10,095 RPS`** (med `1.055 ms`) | **`9,644 RPS`** (med `1.293 ms`) | `14,006 RPS` (`1.044 ms`) | `12,516 RPS` (`1.206 ms`) |
| **JWT HS256 (200× sign+verify)** | — | **`3.0 ms`** (pure Wang!) | `~30 ms` (in-proc) | `3.33 ms` (OpenSSL) | **`0.97 ms`** (OpenSSL) |
| **SQLite3 (1k tx inserts + count)** | — | **`1 ms`** | — | — | `2.30 ms` |

## Target Summary (`39` runnable `examples/*.wg`, excluding `math_mod.wg`)

| Target | Output Format | Examples | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`39/39`** | Local Apple Silicon (`82/82` IR parity, `chr()`, UTF-8 JSON, `poll`, `wapi_poll_server` `32 KB`, `dns_test` `13 KB`) |
| **`c`** | ISO C99 (`cc -O2`) | **`39/39`** | Full POSIX/C99 runtime incl. `chr()`, `fs_append`, `net_poll_fd`, `net_udp_query_hex` (live UDP DNS PASS) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`39/39`** | GitHub Actions `ubuntu-latest` (run `5285485`: **`45/45 PASS`**, live `http_server`, `net_poll_fd`, SSE2 `7.60×`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | **`39/39`** | GitHub Actions `ubuntu-24.04-arm` (run `5285485`: **`10/10 runtime + 39/39 compile PASS`**, `ppoll`, live `http_server`) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`38/39`** | GitHub Actions `windows-latest` (run `5285485`: **PASS**, 10-import `ws2_32.dll` live `http_server`; `WSAPoll` pending) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`38/39`** | GitHub Actions `windows-11-arm` (run `5285485`: **PASS**, 10-import `ws2_32.dll` live `http_server`; `WSAPoll` pending) |
| **`wasm`** | Raw `.wasm` (3/6/12 host imports) | **`22/39`** | Zero-syscall stdlib incl. `chr()`, full UTF-8 JSON, `toml`, `dotenv`, `datetime`, `path`, `dns`, `hmac`, `jwt` |
| **`wasi`** | Raw `.wasm` (`wasi_snapshot_preview1`) | **`22/39`** | Live `node:wasi`: `json_utf8` `19 KB`, `config` `12.5 KB`, `util` `12.2 KB`, `dns` `9.8 KB`, `auth` `17.5 KB` |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
sh tests/ir_test.sh ~/.local/bin/wang_ir
make verify-native-selfhost
```
