"""Makes the PC's test of the loader: test/work/disk.adf with three files (packed text, a stored random file, an empty one), its
raw MFM (disk.mfm), and the files' sums in sums.txt. Run from anywhere: python amiga/disk/test/make_floppy_test.py"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE.parent.parent))
import layout  # noqa: E402
import mfm  # noqa: E402
import testfiles  # noqa: E402


def make(work):
    work.mkdir(parents=True, exist_ok=True)
    files = testfiles.test_files()
    packed = [layout.pack_file(name, data) for name, data in files.items()]
    entries, image = layout.place(packed, layout.BOOT + layout.DIRECTORY)
    adf = bytearray(layout.DISK)
    adf[layout.BOOT:layout.BOOT + layout.DIRECTORY] = layout.directory(entries)
    adf[layout.BOOT + layout.DIRECTORY:layout.BOOT + layout.DIRECTORY + len(image)] = image
    (work / "disk.adf").write_bytes(bytes(adf))
    mfm.write_mfm(bytes(adf), work / "disk.mfm")
    lines = []
    for name, data in files.items():
        lines.append("%s %d %d" % (name, len(data), sum(data) & 0xFFFFFFFF))
    (work / "sums.txt").write_text("\n".join(lines) + "\n")
    for name, data in files.items():
        (work / ("file-" + name)).write_bytes(data)
    print("packed:", [(p[0], len(p[1]), p[2], p[3]) for p in packed])


if __name__ == "__main__":
    make(HERE / "work")
