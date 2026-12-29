#!/usr/bin/env python3
"""A million calls with orders for things that do not exist (junk.c), from a fixed seed.

  - on the PC, built as C89 with -Werror: a run that changes the state in a call the core refuses fails; the number printed is
    the same for every build;
  - on the PC with the address and undefined-behaviour sanitizers (when clang has them): no read or write outside an array;
  - as WebAssembly (when clang can make wasm32 here and node runs it): the same number as the PC.

Usage: python core/test/junk.py [--calls N]     N calls instead of a million (the sanitizer run takes longest)
Tools: PC_CLANG in the environment (else the place on the PC where this was written); node on the PATH for WebAssembly.
"""
import glob
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
OUT = os.path.join(CORE, "built")
PC = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables".split()]
PC_OPTS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-D_CRT_SECURE_NO_WARNINGS"]


def sh(cmd, limit=600, env=None):
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=limit, env=env)
    return r.returncode, r.stdout + r.stderr


def calls_opt():
    return ["-DJUNK_N=%d" % int(sys.argv[sys.argv.index("--calls") + 1])] if "--calls" in sys.argv else []


def pc_run(name, extra):
    exe = os.path.join(OUT, name + ".exe")
    code, text = sh([PC, *PC_OPTS, "-DJUNK_MAIN", *calls_opt(), *extra, os.path.join(HERE, "junk.c"), *SRC, "-o", exe])
    if code:
        raise SystemExit("PC build of junk.c (%s) failed:\n%s" % (name, text))
    return sh([exe])


def pc_plain():
    code, out = pc_run("junk", ["-O2"])
    m = re.search(r"junk calls (\d+), refused (\d+), changed (\d+), sum ([0-9a-f]{4})", out)
    if code or not m:
        return False, "PC: FAILED\n" + out[-400:], None
    refused, changed, total = int(m.group(2)), int(m.group(3)), int(m.group(1))
    ok = changed == 0 and refused > 0
    text = "PC: %d calls, %d refused, %d changed the state" % (total, refused, changed)
    return ok, text, m.group(4)


def pc_sanitized():
    lib = sorted(glob.glob("C:/Program Files/LLVM/lib/clang/*/lib/windows"))
    exe = os.path.join(OUT, "junk-asan.exe")
    code, text = sh([PC, *PC_OPTS, "-DJUNK_MAIN", *calls_opt(), "-O1", "-g", "-fsanitize=address,undefined",
                     "-fno-sanitize-recover=undefined", os.path.join(HERE, "junk.c"), *SRC, "-o", exe])
    if code:
        return None, "sanitizers: clang without them here (%s)" % text.strip().splitlines()[-1][:80]
    env = dict(os.environ, PATH=(lib[0] if lib else "") + os.pathsep + os.environ.get("PATH", ""))
    code, out = sh([exe], env=env)
    m = re.search(r"sum ([0-9a-f]{4})", out)
    ok = code == 0 and m is not None
    return ok, "PC with address and undefined sanitizers: " + ("no fault, same sum %s" % m.group(1) if ok else "FAILED\n" + out[-400:])


WASM_ZIG = "E:/Devstuff/GameDev/MareNox-tools/zig/ziglang/zig.exe"   # the web build's compiler: pip install --target <folder> ziglang


def wasm_cc():
    """The compiler the web build uses: WASM_CLANG, else zig, else a clang that knows wasm32; None when there is none."""
    if os.environ.get("WASM_CLANG"):
        return [os.environ["WASM_CLANG"], "--target=wasm32"]
    if os.path.exists(WASM_ZIG):
        return [WASM_ZIG, "cc", "--target=wasm32-freestanding"]
    code, _ = sh(["clang", "--target=wasm32", "-x", "c", "-c", "-", "-o", os.devnull])
    return ["clang", "--target=wasm32"] if code == 0 else None


def wasm(expected):
    """The same orders as WebAssembly: junk() is exported and node calls it. None when this PC cannot."""
    node = shutil.which("node")
    cc = wasm_cc()
    if not node or not cc:
        return None, "WebAssembly: no %s here" % ("node" if not node else "compiler for wasm32")
    wasm_file = os.path.join(OUT, "junk.wasm")
    code, text = sh([*cc, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-O2", "-ffreestanding", "-nostdlib", "-fno-builtin",
                     "-Wl,--no-entry", "-Wl,--export=junk", *calls_opt(), os.path.join(HERE, "junk.c"), *SRC, "-o", wasm_file])
    if code:
        return False, "WebAssembly: FAILED to build\n" + text[-400:]
    js = ("const fs=require('fs');WebAssembly.instantiate(fs.readFileSync(process.argv[1]),{}).then(({instance})=>{"
          "console.log((instance.exports.junk()&0xffff).toString(16).padStart(4,'0'));});")
    code, out = sh([node, "-e", js, wasm_file], limit=900)
    got = out.strip().splitlines()[-1] if out.strip() else ""
    ok = code == 0 and got == expected
    return ok, "WebAssembly: sum %s, %s" % (got or "none", "the same as the PC" if ok else "DIFFERENT from the PC (%s)" % expected)


def main():
    os.makedirs(OUT, exist_ok=True)
    ok, text, expected = pc_plain()
    lines = [text]
    if expected is None:
        return False, "\n     ".join(lines)
    results = [ok]
    s_ok, s_text = pc_sanitized()
    if s_ok is not None:
        results.append(s_ok)
    lines.append(s_text)
    w_ok, w_text = wasm(expected)
    if w_ok is not None:
        results.append(w_ok)
    lines.append(w_text)
    return all(results), "\n     ".join(lines)


if __name__ == "__main__":
    passed, report = main()
    print("ok  " if passed else "FAIL", "junk orders\n     " + report)
    sys.exit(0 if passed else 1)
