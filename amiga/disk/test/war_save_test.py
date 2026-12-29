"""Build and run the Amiga war save test on the host. Output goes in work/."""
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
CORE = HERE.parents[2] / "core"
DISK = HERE.parent
WORK = HERE / "work"


def main():
    WORK.mkdir(exist_ok=True)
    compiler = os.environ.get("PC_CLANG") or os.environ.get("CC") or "clang"
    exe = WORK / ("war_save_test.exe" if os.name == "nt" else "war_save_test")
    sources = [CORE / (name + ".c") for name in ("nox", "see", "way", "move", "fight", "work", "ai", "tables", "mission", "save")]
    flags = ["-std=c89", "-pedantic", "-Wall", "-Wextra", "-Werror", "-O1", "-g", "-DNOX_SAVE", "-DNOX_MISSIONS",
             "-D_CRT_SECURE_NO_WARNINGS", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    subprocess.run([compiler, *flags, *sources, DISK / "war_save.c", DISK / "save.c", HERE / "war_save_test.c",
                    "-o", exe], check=True)
    subprocess.run([exe, WORK / "war-save.adf"], check=True)


if __name__ == "__main__":
    main()
