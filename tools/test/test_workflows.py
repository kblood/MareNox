"""Tests of the repairs in .github/workflows and docs/RELEASE.md: the wiring that no other check would notice.

    python tools/test/test_workflows.py

Reads the workflow files only (no GitHub, nothing is run); writes nothing.
"""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent


def text(name):
    """A file of the repository by its name in .github/workflows, or a path from the root such as docs/RELEASE.md."""
    path = ROOT / ".github" / "workflows" / name if name.endswith(".yml") else ROOT / name
    return path.read_text(encoding="utf-8")


class Release(unittest.TestCase):
    def test_publish_takes_the_reviewed_run_and_its_commit(self):
        t = text("release.yml")
        self.assertIn("publish = yes needs the reviewed run", t)
        self.assertIn('gh run download "$REVIEWED"', t)
        self.assertNotIn('gh run download "$GITHUB_RUN_ID"', t)
        self.assertIn('[ "$rhead" = "$sha" ]', t)

    def test_docs_is_a_required_run(self):
        t = text("release.yml")
        self.assertIn("for w in pc dos c64 web docs; do", t)
        self.assertIn('run_of "$sha" docs', t)

    def test_release_doc_passes_the_same_commit_and_the_reviewed_run(self):
        t = text("docs/RELEASE.md")
        self.assertIn("`reviewed` input", t)
        self.assertIn("five required runs", t)


class Docs(unittest.TestCase):
    def test_the_texts_follow_the_version_in_progress(self):
        t = text("docs.yml")
        self.assertNotIn("check_release_texts.py 0.1.0", t)
        self.assertIn("grep -m1 -oE '^## [0-9]+\\.[0-9]+\\.[0-9]+' CHANGELOG.md", t)

    def test_the_recorded_tunes_are_checked(self):
        t = text("docs.yml")
        self.assertIn("python3 tools/test/test_full_music.py", t)
        self.assertIn("python3 tools/full_music.py check", t)


class Pc(unittest.TestCase):
    def test_the_linux_package_is_unpacked_and_run_alone(self):
        t = text("pc.yml")
        self.assertIn('tar -xzf pc/built/mare-nox-linux.tar.gz -C "$pkg"', t)
        self.assertIn("ldd ./marenox", t)
        self.assertIn("timeout 6 ./marenox", t)


class Web(unittest.TestCase):
    def test_web_shots_are_pushed_only_from_a_green_run(self):
        t = text("web.yml")
        step = t[t.index("Push the pictures to the branch web-shots"):]
        step = step[: step.index("\n      - ")] if "\n      - " in step else step
        self.assertIn("if: success()", step)
        self.assertNotIn("--allow-empty", step)
        self.assertNotIn("2>/dev/null || true", step)


class AmigaPlayer(unittest.TestCase):
    def test_the_a1200_run_can_fail(self):
        self.assertNotIn("|| true", text("amiga-player.yml"))

    def test_the_emulator_codes_are_checked(self):
        self.assertGreaterEqual(text("amiga-player.yml").count("if code != 0:"), 4)


if __name__ == "__main__":
    unittest.main(verbosity=2)
