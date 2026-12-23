#!/usr/bin/env python3
"""Reproducible benchmark suite for Wang (make bench)."""
import os
import shutil
import subprocess
import time

DIR = os.environ.get("BENCH_DIR", "src")
PAT = os.environ.get("BENCH_PAT", "fn ")


def bench(cmd, runs=5):
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.perf_counter()
    for _ in range(runs):
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return (time.perf_counter() - t0) / runs * 1000.0


def build(src, out):
    subprocess.run(["./wangc", "build", src, "-o", out], check=True)


def main():
    build("examples/wgrep.wg", "/tmp/wang_b_wgrep")
    build("examples/wcount.wg", "/tmp/wang_b_wcount")
    build("examples/wfind.wg", "/tmp/wang_b_wfind")
    build("examples/fib.wg", "/tmp/wang_b_fib")

    print(f"=== Search dir={DIR} pat={PAT!r} (avg 5) ===")
    s_tools = [("Wang (wgrep)", ["/tmp/wang_b_wgrep", PAT, DIR])]
    if shutil.which("rg"):
        s_tools.append(("ripgrep (rg)", ["rg", "--no-heading", "--color=never", PAT, DIR]))
    for dt, name in sorted((bench(c, 5), n) for n, c in s_tools):
        print(f"  {name:14s}: {dt:6.2f} ms")

    print(f"=== Find dir={DIR} (avg 10) ===")
    for dt, name in sorted((bench(c, 10), n) for n, c in [
        ("Wang (wfind)", ["/tmp/wang_b_wfind", DIR]),
        ("find", ["find", DIR, "-not", "-path", "*/.*", "-type", "f"]),
    ]):
        print(f"  {name:14s}: {dt:6.2f} ms")

    big = "/tmp/wang_b_big.txt"
    chunk = ("fn main() { let x = 42; print(\"hello from wang!\"); }\n" * 1000).encode()
    with open(big, "wb") as f:
        for _ in range(1000):
            f.write(chunk)
    print("=== Count 1,000,000 lines / 50.5 MB (avg 3) ===")
    for dt, name in sorted((bench(c, 3), n) for n, c in [
        ("Wang (wcount)", ["/tmp/wang_b_wcount", big]),
        ("wc -l", ["wc", "-l", big]),
    ]):
        print(f"  {name:14s}: {dt:6.2f} ms")
    os.remove(big)

    print("=== Pure CPU fib(40) (1 run) ===")
    f_tools = [("Wang (fib)", ["/tmp/wang_b_fib"])]
    if shutil.which("node"):
        f_tools.append(("Node.js", ["node", "-e", "function fib(n){return n<=1?n:fib(n-1)+fib(n-2);} console.log(fib(40));"]))
    for dt, name in sorted((bench(c, 1), n) for n, c in f_tools):
        print(f"  {name:14s}: {dt:7.2f} ms")

    for p in ["/tmp/wang_b_wgrep", "/tmp/wang_b_wcount", "/tmp/wang_b_wfind", "/tmp/wang_b_fib"]:
        if os.path.exists(p):
            os.remove(p)


if __name__ == "__main__":
    main()
