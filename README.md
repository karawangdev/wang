# Wang (`.wg`)

A clean, offline-first, general-purpose systems & CLI programming language that transpiles directly to standalone **C99**.

## Why Wang?

- **Single C99 native backend** — zero split between a limited native mode and a heavy runtime
- **Full string escapes from day one** — supports `\xNN` / `\x1b` ANSI terminal colors out of the box
- **Zero external dependencies** — compiles with `cc`, `gcc`, or `clang` in milliseconds
- **Tiny binaries & instant startup** — no VM, no GC, no Cargo/Python runtime required

## Quick Start

```bash
make                                  # builds ./wangc (v0.1)
make test                             # runs all 5 smoke tests

./wangc doctor                        # check local toolchain
./wangc check examples/hello.wg       # validate syntax & escapes
./wangc run examples/ansi_cli.wg      # run with native \x1b ANSI colors
./wangc emit-c examples/hello.wg      # inspect generated C99
./wangc build examples/hello.wg -o hello
```

## License

MIT — see [LICENSE](LICENSE).
