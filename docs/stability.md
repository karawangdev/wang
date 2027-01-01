# Wang (`.wg`) Versioning & Stability Policy

Wang uses **slow pre-1.0 SemVer** (`0.1.PATCH` on `main` only):

- Every meaningful verified release promoted via **`nekat` → `racik` → `main`** bumps `PATCH` by **`+1`** (current: **`v0.1.200`**).
- Version strings are synchronized across `bootstrap/wangc_mini.wg`, `bootstrap/seed.c`, `bootstrap/verify.sh`, `CHANGELOG.md`, `llms.txt`, and `SKILL.md`.
- Every release is gated by:
  - `make bootstrap` (`s1 == s2`)
  - `make verify-selfhost` (`seed.c == s2.c == s3.c`, fuzz, zero-`cc` ARM64 Mach-O)
  - `make test-stdlib` (`26/26`)
  - `make test-deep` (`DEEP_SUITE_ALL_PASS`)
  - `make test-std-all` (`41/41` offline suites across `43` `std/` modules)
  - `make test-lsp` (`299` completions, 12 LSP methods)
  - `make test-tools` (`wang_fmt`, `wang_pkg`, `wang_test`)
  - `make test-apps` (`tap_lint`, `wang_site` XSS/sitemap, **19/19** daily `w*` CLIs, implicit return + `-Werror=return-type`, `sqlite_test` parameterized SQLi, `notes_api` security + `5,000`-req RSS soak + `200` mixed `POST/GET/DELETE` WAL cycles + `PRAGMA integrity_check=ok` + `SIGTERM`)
  - `make test-ast` (structured AST + `typeck.wg` checks `A0303`/`A0304`/`A0305`/`A0306`/`A0401`/`A0402`/`A0501`/`A0502` + `--strict` across **91+ files**)
  - `tests/arm64_test.sh` (`41/41`) & `tests/ir_test.sh` (`85/85` parity)
  - `make verify-native-selfhost` (`wang_ir` zero-`cc` fixed point, `0` differing bytes before `LC_CODE_SIGNATURE`)
  - GitHub Actions `CI` (`ubuntu-latest`, `macos-latest`, `Fast WASM Parity Smoke` with `30/30` zero-syscall `std/` modules) & `Release` (`darwin-arm64`, `linux-x86_64` tarballs + `SHA256SUMS`).

## Scope & Non-Goals
Wang targets **daily personal production use** for:
1. Single-binary **CLI & automation tools** (`~33–82 KB` stripped `wangc`, or `~16 KB` zero-`cc` native binaries via `wang_ir`).
2. **Micro API services** running behind a reverse proxy (**Caddy / Nginx / Cloudflare Tunnel**) using `std/http_server.wg`, parameterized SQLite3 (`sqlite_*_params*`), HS256 JWT (`jwt_verify_hs256_at`), per-request `arena_mark()`/`arena_reset()`, and graceful `SIGINT`/`SIGTERM` shutdown.

**Intentional non-goals:** Wang does **not** ship a built-in HTTPS/TLS *server* terminator, multi-threaded actor/async runtime, or GPU/ML framework. For production HTTPS, terminate TLS in front of the Wang binary via Caddy, Nginx, or Cloudflare Tunnel. Outbound HTTPS *client* requests (`std/http_tls.wg`) use OpenSSL with `SSL_VERIFY_PEER` + SNI + hostname verification.

See [`docs/support-matrix.md`](support-matrix.md) and [`docs/production.md`](production.md) for verified capabilities and deployment recipes.
