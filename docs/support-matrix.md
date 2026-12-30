# Wang (`.wg`) Support Matrix (`v0.1.116`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`82/82` IR parity; native fixed-point **`868,352 B / 0 diffs`**).
> - Pure-Wang stdlib (`std/`, **25 modules**): `base64`, `cookie`, `csv`, `datetime`, `diff`, `dns`, `dotenv`, `hmac`, `http`, `http_server` (incl. query parser, HTML/redirect/204 & MIME helpers), `http_tls`, `json` (full UTF-8 + surrogate pairs via `chr()`), `jwt`, `kv`, `log`, `markdown`, `path`, `rate_limit`, `regex`, `semver`, `sha256`, `template`, `toml`, `url`, `uuid`.
> - Selective opt-in bindings (`wangc` only — zero bloat when unused): SQLite3 (`sqlite_*`, `-lsqlite3`) and verified OpenSSL TLS 1.2/1.3 (`net_tls_*`, `SSL_VERIFY_PEER` + SNI + hostname check).
> - Tooling (`tools/`): `wang_pkg.wg` (`wangc pkg`, zero-shell pure-Wang SHA-256 `wang.lock`), `wang_lsp.wg` (`wangc lsp`, stdio JSON-RPC 2.0).

## Verified Apples-to-Apples Backend Benchmarks (Apple Silicon, `v0.1.95–v0.1.115`)

| Workload | C (`clang -O3`) | **Wang (`wangc`)** | **Wang (`wang_ir` zero-`cc`)** | Node.js `v26` | Python `3.15` |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **HTTP `/health` (500 req, `Connection: close`)** | `7,562 RPS` (`0.114 ms`) | **`6,869 RPS`** (`0.120 ms`) | **`7,018 RPS`** (`0.117 ms`, `32 KB`) | `5,768 RPS` (`0.173 ms`) | `5,730 RPS` (`0.173 ms`) |
| **HTTP 20-client keep-alive (`poll(2)` batch)** | `11,061 RPS` (`1.172 ms`) | **`10,815 RPS`** (`1.182 ms`, `66 KB`) | **`9,309 RPS`** (`1.256 ms`, `p95 3.59 ms`) | `16,024 RPS` (`0.836 ms`) | `12,516 RPS` (`1.206 ms`) |
| **HTTP 20-client keep-alive (`kqueue`/`epoll`)** | `10,790 RPS` (`1.190 ms`) | **`10,551 RPS`** (`1.160 ms`, `66 KB`) | — | `16,118 RPS` (`0.879 ms`) | — |
| **JWT HS256 (200× sign+verify)** | — | **`3.0 ms`** (pure Wang!) | `~30 ms` (in-proc) | `3.33 ms` (OpenSSL) | **`0.97 ms`** (OpenSSL) |
| **SQLite3 (1k tx inserts + count)** | — | **`1 ms`** | — | — | `2.30 ms` |

## Target Summary (`40` portable `examples/*.wg` + `2` `wangc` multi-fd servers, excluding `math_mod.wg`)

| Target | Output Format | Examples | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`40/40`** | Local Apple Silicon (`82/82` IR parity, `TCP_NODELAY` + `listen(512)`, `wapi_fullstack` `48 KB`, zero-`cc` UDP DNS `16 KB`) |
| **`c`** | ISO C99 (`cc -O2`) | **`40/40`** | Full POSIX/C99 runtime incl. `chr()`, `fs_append`, `net_poll_fd`, `net_udp_query_hex` (live UDP DNS PASS) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`40/40`** | GitHub Actions `ubuntu-latest` (run `5286412`: **PASS**, `TCP_NODELAY` + `listen(512)`, `wapi_fullstack` `88 KB`, SSE2 `7.60×`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | **`40/40`** | GitHub Actions `ubuntu-24.04-arm` (run `5286412`: **PASS**, `ppoll`, `wapi_fullstack` `42 KB`, zero-`cc` UDP DNS `15 KB`) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`40/40`** | GitHub Actions `windows-latest` (run `5286412`: **PASS**, 11-import `ws2_32.dll`, `listen(512)`, live `WSAPoll`) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`40/40`** | GitHub Actions `windows-11-arm` (run `5286412`: **PASS**, 11-import `ws2_32.dll`, `listen(512)`, live `WSAPoll`) |
| **`wasm`** | Raw `.wasm` (3/6/12 host imports) | **`22/40`** | Zero-syscall stdlib incl. `cookie`, `rate_limit`, `diff`, `uuid`, `semver`, `template`, `log`, `markdown`, `dns`, `jwt` |
| **`wasi`** | Raw `.wasm` (`wasi_snapshot_preview1`) | **`22/40`** | `web_sec` `9.3 KB`, `diff` `8.6 KB`, `template_log` `12 KB`, `markdown` `12 KB`, `uuid_semver` `12.2 KB`, `dns` `9.8 KB` |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

> Note: `examples/wapi_batch_server.wg` (`net_poll_batch`) and `examples/wapi_ev_server.wg` (`kqueue`/`epoll` `net_ev_*`) target `wangc` (`66 KB` stripped).

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
sh tests/ir_test.sh ~/.local/bin/wang_ir
make verify-native-selfhost
```
