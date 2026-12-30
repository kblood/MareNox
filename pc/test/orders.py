#!/usr/bin/env python3
"""The one way out of the PC game: no pc/*.c calls the core's order functions directly (docs/MULTIPLAYER.md, "The orders").

  python pc/test/orders.py

The orders of a war leave hand.c by order_give and reach the engine (net/) in game.c; the core carries them out at the step.
head.c is the script program: its own commands (army, hunt, click ...) may call the core directly, as they always did. Exit 1 when
another file in pc/ does; the names and the one file that may call nox_tick are listed here. Nothing is built or run."""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PC = HERE.parent
ORDERS = ("nox_order", "nox_hit", "nox_build", "nox_make", "nox_field", "nox_fire")   # the core's orders: only head.c's script commands
TICK_OK = "game.c"                                                                    # the one place that steps the core (wc_tick)
SCRIPT_OK = "head.c"
CALL = re.compile(r"\b(%s|nox_tick)\s*\(" % "|".join(ORDERS))


def strip_comments(text):
    """the text without /* */ comments and // comments, so a comment naming a call is not a call"""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def check():
    bad = []
    for path in sorted(PC.glob("*.c")):
        if path.name == SCRIPT_OK:
            continue
        code = strip_comments(path.read_text(encoding="utf-8"))
        for n, line in enumerate(code.splitlines(), 1):
            for m in CALL.finditer(line):
                name = m.group(1)
                if name == "nox_tick" and path.name == TICK_OK:
                    continue
                bad.append("%s:%d: %s" % (path.relative_to(PC.parent).as_posix(), n, name))
    return bad


def main(argv):
    bad = check()
    for b in bad:
        print("direct core call: " + b)
    if bad:
        print("FAIL: %d direct call(s); they must go through order_give (hand.c) or the engine (game.c)" % len(bad))
        return 1
    print("orders: every pc/*.c goes through order_give; only head.c calls the core's orders directly")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
