# Wang (`.wg`) Versioning & Stability Policy

Wang uses **slow pre-1.0 SemVer** (`0.1.PATCH` on `main` only):

- Every meaningful verified release promoted via **`nekat` → `racik` → `main`** bumps `PATCH` by **`+1`** (`v0.1.47 → v0.1.48`).
- Version strings are kept strictly synchronized across `bootstrap/wangc_mini.wg`, `bootstrap/seed.c`, `bootstrap/verify.sh`, `CHANGELOG.md`, `llms.txt`, and `SKILL.md`.
- Every release must pass:
  - `make bootstrap` (`s1 == s2`)
  - `make verify-selfhost` (`seed.c == s2.c == s3.c`, fuzz, zero-`cc` ARM64 Mach-O)
  - `make test-stdlib` (`26/26`)
  - `tests/ir_test.sh` (`74/74` parity across IR/ARM64/WASM/C99/ELF64/PE32+)
  - `make verify-native-selfhost` (`wang_ir` self-hosting fixed point, 0 diffs)
  - GitHub Actions `Verify x86_64 Runtime` (`ubuntu-latest`, `windows-latest`, `windows-11-arm`) when backends change.

## Scope & Non-Goals
Wang intentionally focuses on **fast CLI tools, automation scripts, and tiny single-binary utilities** (`16–34 KB` stripped binaries, sub-second self-compile). It does **not** aim to ship a heavyweight runtime with bundled TLS/HTTP servers, embedded SQLite, async schedulers, or GPU tensor frameworks.

See [`docs/support-matrix.md`](support-matrix.md) for verified per-target capabilities.
