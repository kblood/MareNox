"""Tests of tools/check_art.py: every picture of the folders that hold the art is checked, and the logo's shared colours.

    python tools/test/test_check_art.py

Reads the art folders only; writes nothing.
"""

import os
import pathlib
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import check_art  # noqa: E402

ROOT = check_art.ROOT
# folders whose pictures must all be checked (look*.png are the overviews, which are not sheets).
# art/scenes/faces/c64 is listed although it is empty now: a picture put there later must be checked too, or this fails.
FOLDERS = ["art/scenes/faces", "art/scenes/faces/source", "art/scenes/faces/c64", "art/logo/fine", "art/logo/c64"]


def checked():
    """The pictures check_art looks at, as paths relative to the repository."""
    paths = {p for p, *_ in check_art.all_sheets()}
    paths |= {p.relative_to(ROOT).as_posix() for p, _ in check_art.pictures()}
    return paths


class Coverage(unittest.TestCase):
    def test_every_picture_of_the_art_folders_is_checked(self):
        seen = checked()
        for folder in FOLDERS:
            for p in sorted((ROOT / folder).glob("*.png")):
                if p.name.startswith("look"):
                    continue
                self.assertIn(p.relative_to(ROOT).as_posix(), seen, f"{p.name} in {folder} is not checked")

    def test_the_logo_and_the_original_faces_are_checked(self):
        seen = checked()
        self.assertIn("art/logo/fine/logo.png", seen)
        self.assertIn("art/logo/c64/logo.png", seen)
        self.assertTrue(any(p.startswith("art/scenes/faces/source/") for p in seen))

    def test_the_logo_shared_blue_is_not_a_clash(self):
        # the C64 logo has blue in every cell (its shared colour) and one free colour per cell: that is right, not a clash
        bad = check_art.look(ROOT / "art/logo/c64/logo.png", (128, 40), (4, 8), True, 0.0, False, (check_art.C64["blue"],))
        self.assertEqual(bad, [])


if __name__ == "__main__":
    unittest.main(verbosity=2)
