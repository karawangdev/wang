# Wang (`.wg`) Support Matrix (`v0.1.63`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`74/74` IR parity; native fixed-point `753,664 B / 0 diffs`).

## Target Summary

| Target | Output Format | `examples/*.wg` (35 runnable) | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`35/35`** | Local Apple Silicon (`74/74` IR parity, `26/26` stdlib, `753,664 B / 0 diffs` self-host) |
| **`c`** | ISO C99 (`cc -O2`) | **`35/35`** | All 35 runnable examples compile & link with `cc -O2` (`74/74` IR parity) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`35/35`** | GitHub Actions `ubuntu-latest` (`v0.1.62` run `52703984479`: **`39/39 PASS`**) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`35/35`** | GitHub Actions `windows-latest` (`v0.1.62` run `52703984479`: **`40/40 PASS`**) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`35/35`** | GitHub Actions `windows-11-arm` (`10.0.26200.0`) (`v0.1.62` runs `52703984479`, `52703973245`: **`21/21 PASS`**) |
| **`wasm`** | Raw `.wasm` | **`9/35`** | Local Node.js execution (`tests/ir_test.sh`, `74/74`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | — | Structural & syscall checks in `tests/ir_test.sh` (untested on Linux ARM64 CI) |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Capability Matrix (`tools/wang_ir.wg`)

| Capability | `macos-arm64` | `c` (`cc -O2`) | `linux-x86_64` | `windows-x86_64` | `windows-arm64` | `wasm` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `i64`, control flow, bitwise, `FN_ADDR`/`CALL_IND` | pass | pass | pass | pass | pass | pass |
| IEEE-754 `f64` scalar FP | pass | pass (`memcpy`) | pass (SSE2) | pass (SSE2) | pass (AAPCS64) | pass (`reinterpret`) |
| `struct`, `enum`, `match` guards, generic `impl` | pass | pass | pass | pass | pass | pass |
| `vec_*` (`new/clone/len/get/set/push/pop`) | pass | pass | pass | pass | pass | pass |
| `i64_to_str` (`INT64_MIN`-safe) & `strslice` | pass | pass | pass | pass | pass | pass |
| CLI args (`args_count`, `arg`) | pass | pass | pass (`_start`) | pass (`GetCommandLineA`) | pass (`GetCommandLineA`) | unported |
| `strbyte`, `str_starts`, `str_ends`, `str_trim`, `str_upper`, `str_lower`, `str_join`, `str_split`, `str_index_of` | pass (native) | pass | pass (native+shim) | pass (native+shim) | pass (native+shim) | partial (4/6) |
| `map_*` (`new/len/has/get/set/inc/del/keys`) & `sort_{str,i64}` | pass | pass | pass (shim) | pass (shim) | pass (shim) | pass |
| `fs_exists`, `fs_write`, `fs_remove`, `fs_count_lines` | pass (SWAR) | pass | pass (syscalls) | pass (Win32) | pass (Win32) | unported |
| `fs_read`, `fs_size`, `fs_append`, `time_ms` | pass | pass | pass (syscalls) | pass (Win32) | pass (Win32) | unported |
| `read_all_stdin`, `env_get` | pass | pass | pass (syscalls/`envp`) | pass (Win32) | pass (Win32) | unported |
| `proc_run`, `proc_last_code`, `fs_cat` | pass | pass | pass (syscalls) | pass (Win32) | pass (Win32) | unported |

## Notes on Semantics & Next Wave
- **`str_len(s)`** returns the **byte length** (ASCII/UTF-8 bytes), consistent across `wangc`, `wang_ir`, and C99.
- **Native `windows-arm64` PE32+ requirements:** `ImageBase = 0x140000000`, `DllCharacteristics = 0x8140` (`DYNAMIC_BASE | NX_COMPAT | TERMINAL_SERVER_AWARE`), OS/Subsystem `6.2`, `.reloc` section (empty 12B block), `x18` preserved. Verified on real Windows 11 ARM64 (`10.0.26200.0`).
- **Wave 7 milestone:** **All five native/C backends** (`macos-arm64`, `c`, `linux-x86_64`, `windows-x86_64`, `windows-arm64`) compile **35/35 (100%)** of all runnable `examples/*.wg` (`math_mod.wg` is a library module).
- **Measured `v0.1.62` loop performance note (Apple Silicon):**
  - 50M XOR loop (`arg`-driven): Wang scalar 4-way unroll **`46.53 ms`** vs Clang `-O2` **`19.68 ms`** (`2.36×`). Disassembly confirmed Clang `-O2` auto-vectorizes with NEON (`add.2d` / `ushr.2d` / `eor.16b`).
  - A shifted-register `eor ..., asr #3` fusion experiment was measured `+6.5%` slower at 200M iterations (`379.03 ms` vs `356.02 ms`) and **reverted**.
  - **Wave 8 candidate:** Emit NEON `2 × i64` SIMD (`ushr.2d`, `eor.16b`, `add.2d`) for qualifying pure integer reduction loops on `macos-arm64` / `windows-arm64`, plus WASI filesystem exploration for `wasm`.

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
rm -f /tmp/wang_ir_test && bash tests/ir_test.sh
make verify-native-selfhost
```
