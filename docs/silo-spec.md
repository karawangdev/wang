# Wang Silo Specification v1

A **silo** is a reusable pure-Wang library package managed by `wang_pkg` (and discovered via `krwg` / `krwg-tap`).

## 1. Directory Layout

```text
my-silo/
├── wang.toml        # Required package manifest
├── lib.wg           # Library entrypoint (or src/lib.wg)
├── tests/           # Optional unit/property tests (*_test.wg)
└── README.md        # Usage examples & license
```

## 2. Manifest (`wang.toml`)

```toml
[package]
name = "kopi"
version = "0.2.1"
license = "MIT"
description = "Tiny pure-Wang helper silo"

[dependencies]
gula = { path = "../gula", req = "^0.1.0" }
susu = { git = "https://github.com/karawangdev/susu.git", req = "^0.3.0" }
```

- `name`: lowercase ASCII `[a-z0-9_-]`.
- `version`: SemVer `MAJOR.MINOR.PATCH` (`0.x` pre-1.0 allows breaking changes on minor).
- `req`: SemVer constraint (`^x.y.z`, `~x.y.z`, `>=x.y.z`, exact `x.y.z`), verified with `wang_pkg check <ver> <req>`.

## 3. Lockfile (`wang.lock`) & Integrity

`wang_pkg install` and `wang_pkg update` write `wang.lock` atomically via `fs_atomic_write` containing:
- `h:<name>` — SHA-256 hash over the silo's directory contents.
- `s:<name>` — resolved source (`path` or `git` URL).
- `v:<name>` — locked version string when present in the dependency's `wang.toml`.

`wang_pkg verify` fails closed (non-zero exit) on:
1. **Missing dep** on disk (`.wang/deps/<name>`).
2. **SHA-256 mismatch** (tampered or drifted files).
3. **Lockfile drift** (a dependency declared in `wang.toml` missing from `wang.lock`, or an orphaned entry in `wang.lock` no longer in `wang.toml`).

## 4. Publishing Checklist

1. `wang_fmt --check .`
2. `wang_ir lib.wg --check-ast`
3. `wang_test tests/`
4. Tag `vX.Y.Z` and submit metadata to `karawangdev/krwg-tap` (optional).
