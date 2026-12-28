"""The files of the loader's tests (the PC's, make_floppy_test.py, and the Amiga's loadtest.adf): the same bytes everywhere."""
import random


def test_files():
    rnd = random.Random(12)
    return {
        "text": (b"Mare Nox: the moon, the cold and the war of the moon. " * 300),
        "noise": bytes(rnd.getrandbits(8) for _ in range(9000)),
        "empty": b"",
        "pattern": bytes(i * 7 % 251 for i in range(20000)),
    }
