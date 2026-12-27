"""Offline fixtures. Even the optional Nell smoke test uses a disposable library."""

import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

import handoff


ROOT = "/body/DocFragment[2]/body"
TARGET = ROOT + "/section[1]/p[2]/text()[2].2"
# A non-linear preface changes the chapter number. The Moon takes two UTF-16 units.
PREFIX = "Moon 🌖\nA first paragraph.\nA word, "
BODY = "<section><h1>Moon 🌖</h1><p>A first paragraph.</p><p>A <em>word</em>, here we are.</p></section>"


def make_book(path, body=BODY):
    with zipfile.ZipFile(path, "w") as book:
        book.writestr("mimetype", "application/epub+zip")
        book.writestr("META-INF/container.xml", """
            <container xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
              <rootfiles><rootfile full-path="OPS/book.opf"/></rootfiles>
            </container>""")
        book.writestr("OPS/book.opf", """
            <package xmlns="http://www.idpf.org/2007/opf" version="3.0">
              <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
                <dc:title>Moon</dc:title><dc:language>en</dc:language>
              </metadata>
              <manifest>
                <item id="a" href="extra.xhtml" media-type="application/xhtml+xml"/>
                <item id="b" href="chapters/part%201.xhtml" media-type="application/xhtml+xml"/>
              </manifest>
              <spine><itemref idref="a" linear="no"/><itemref idref="b"/></spine>
            </package>""")
        book.writestr("OPS/extra.xhtml", "<html><body><p>Extra</p></body></html>")
        book.writestr("OPS/chapters/part 1.xhtml",
                      f'<html xmlns="http://www.w3.org/1999/xhtml"><body>{body}</body></html>')


class HandoffTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.book = self.root / "test.epub"
        make_book(self.book)
        data = self.book.read_bytes()
        sha = hashlib.sha256(data).hexdigest()
        self.notes = {"version": 1, "id": sha[:16], "sha256": sha, "format": "epub",
                      "position": {"chapter": 0, "offset": len(PREFIX.encode("utf-16-le")) // 2},
                      "bookmarks": [], "highlights": [], "private": "never echo this"}
        self.progress = {"document": hashlib.md5(data[:2048], usedforsecurity=False).hexdigest(),
                         "progress": TARGET, "device_id": "never echo this"}
        self.assertLess(len(data), 4096)
        self.output = self.root / "new.json"

    def cli(self, *args, good=True, stdin=None):
        result = subprocess.run([sys.executable, "-B", handoff.__file__, self.book, *args],
                                input=stdin, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0 if good else 2, result.stderr + result.stdout)
        self.assertNotIn("never echo this", result.stderr + result.stdout)
        return result.stdout if good else result.stderr

    def fixture(self, name, value):
        path = self.root / name
        path.write_text(json.dumps(value), encoding="utf-8")
        return path

    def bookmark(self, **kw):
        return self.cli("--progress", self.fixture("progress.json", self.progress),
                        "--nell", self.fixture("notes.json", self.notes), "--bookmark", self.output, **kw)

    def test_preview(self):
        preview = self.cli("--progress", self.fixture("progress.json", self.progress))
        self.assertIn("A word, ▸ here we are.", preview)
        self.assertNotIn("Unverified", preview)
        self.assertIn("▸ A word,", self.cli("--xpath", ROOT + "/section/p[2]"))
        self.assertIn("▸ first", self.cli("--xpath", ROOT + "/section/p/text().2"))
        self.assertIn("▸ Moon", self.cli("--xpath", ROOT))

    def test_text_boundaries(self):
        make_book(self.book, "<p>🌖A<!--stop-->two<?test ok?>three<script>hidden</script>four</p>")
        self.assertIn("▸ A", self.cli("--xpath", ROOT + "/p/text().1"))
        self.assertIn("▸ threefour", self.cli("--xpath", ROOT + "/p/text()[3].0"))

    def test_no_percentage_guess(self):
        for path in ("", ROOT + "/section/p[0]", ROOT + "/section/p[9]",
                     ROOT + "/section/p/text().900", ROOT + "/section//p", ROOT + "/p.-3"):
            self.cli("--xpath", path, good=False)
        self.cli("--progress", self.fixture("percent.json", {"percentage": 0.5}), good=False)
        self.cli("--progress", "-", stdin='{"progress": null}', good=False)

    def test_malformed_epub(self):
        for content in ("<p>never echo this</p><p>", "<p><![CDATA[never echo this]]></p>"):
            make_book(self.book, content)
            self.cli("--xpath", ROOT + "/p", good=False)
        self.book.write_bytes(b"not a zip")
        self.cli("--xpath", ROOT, good=False)

    def test_wrong_editions_and_missing_identity(self):
        digest = self.progress.pop("document")
        self.assertIn("Unverified", self.cli("--progress", self.fixture("progress.json", self.progress)))
        self.assertIn("matching document", self.bookmark(good=False))
        self.progress["document"] = "0" * 32
        self.assertIn("does not match", self.bookmark(good=False))
        self.progress["document"] = digest
        self.notes["sha256"] = "0" * 64
        self.assertIn("exact EPUB", self.bookmark(good=False))
        self.assertFalse(self.output.exists())

    def test_non_linear_item(self):
        self.progress["progress"] = "/body/DocFragment[1]/body/p"
        self.assertIn("non-linear", self.bookmark(good=False))
        self.assertFalse(self.output.exists())

    def test_document_sampling(self):
        data = bytes(i % 251 for i in range(20000))
        self.book.write_bytes(data)
        samples = data[:2048] + data[4096:5120] + data[16384:17408]
        with self.book.open("rb") as stream:
            self.assertEqual(handoff.document_id(stream), hashlib.md5(samples, usedforsecurity=False).hexdigest())

    def test_disagreeing_text(self):
        with self.assertRaisesRegex(ValueError, "disagree"):
            handoff.translate("The word", "Another word", 4)

    def sidecar(self):
        card = self.root / "backup"
        folder = card / ".crosspoint" / ("book_" + self.progress["document"])
        folder.mkdir(parents=True)
        file = folder / "bookorbit_bookmarks.bin"
        data = b"BOB2" + struct.pack("<I", 1)
        for pointer in (ROOT + "/section[1]/p[1]", TARGET):
            data += struct.pack("<IIHH", 1700000000 + len(data), 1, 1, len(pointer)) + pointer.encode()
        file.write_bytes(data)
        return card, file

    def test_card_copy(self):
        card, file = self.sidecar()
        before = file.read_bytes()
        self.assertEqual(self.cli("--card", card).count("Fragment 2"), 2)
        self.assertIn("▸ here we are.", self.cli("--card", card, "--pick", "2"))
        self.cli("--card", card, "--pick", "3", good=False)
        self.assertEqual(before, file.read_bytes())
        for bad in (b"BOB1" + before[4:], before[:-1], before[:10], before.replace(b"[2]/body", b"[3]/body")):
            file.write_bytes(bad)
            self.cli("--card", card, "--pick", "1", good=False)
            self.assertEqual(file.read_bytes(), bad)

    @unittest.skipUnless(handoff.QT_TEXT.is_file(), "build the Qt helper to exercise Nell")
    def test_bookmark_from_card(self):
        card, file = self.sidecar()
        before = file.read_bytes()
        args = ("--card", card, "--pick", "2", "--nell", self.fixture("notes.json", self.notes), "--bookmark")
        self.assertIn("outside the card", self.cli(*args, card / "new.json", good=False))
        self.cli(*args, self.output)
        mark, = json.loads(self.output.read_bytes())["bookmarks"]
        self.assertEqual(mark["offset"], self.notes["position"]["offset"])
        self.assertEqual(file.read_bytes(), before)

    @unittest.skipUnless(handoff.QT_TEXT.is_file(), "build the Qt helper to exercise Nell")
    def test_both_directions_and_no_clobber(self):
        self.bookmark()
        data = self.output.read_bytes()
        self.assertNotIn(b"never echo this", data)
        self.assertNotIn("position", json.loads(data))
        mark, = json.loads(data)["bookmarks"]
        self.assertEqual(mark["chapter"], 0)
        self.assertEqual(mark["snippet"], "here we are.")
        self.assertEqual(mark["offset"], self.notes["position"]["offset"])
        self.assertIn(TARGET, self.cli("--nell", self.fixture("notes.json", self.notes)))
        self.assertIn("output already exists", self.bookmark(good=False))
        self.assertEqual(data, self.output.read_bytes())
        self.notes["bookmarks"] = [mark]
        self.assertIn("already a Nell bookmark", self.bookmark(good=False))

    @unittest.skipUnless(handoff.QT_TEXT.is_file() and shutil.which("nell"), "needs Qt helper and Nell")
    def test_real_nell_in_disposable_home(self):
        env = {"PATH": os.environ["PATH"], "HOME": str(self.root), "QT_QPA_PLATFORM": "offscreen",
               "LANG": "C.UTF-8"}
        for key in ("XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME"):
            env[key] = str(self.root / key)

        def nell(*args):
            return subprocess.run(["nell", *args], cwd=self.root, env=env, capture_output=True,
                                  text=True, check=True).stdout

        nell("add", self.book)
        self.notes["position"]["offset"] = 2
        self.notes["bookmarks"] = [{"chapter": 0, "offset": 1, "snippet": "Old mark"}]
        self.notes["highlights"] = [{"id": "existing", "chapter": 0, "start": 0, "end": 4, "text": "Moon"}]
        nell("import", self.fixture("initial.json", self.notes))
        current = nell("notes", self.book, "--json")
        self.notes = json.loads(current)
        self.assertIn("▸ on 🌖", self.cli("--nell", "-", stdin=current))
        self.cli("--progress", self.fixture("progress.json", self.progress), "--nell", "-",
                 "--bookmark", self.output, stdin=current)
        nell("import", self.output)
        result = json.loads(nell("notes", self.book, "--json"))
        self.assertEqual(result["position"], self.notes["position"])
        self.assertEqual(result["highlights"], self.notes["highlights"])
        self.assertEqual([m["snippet"] for m in result["bookmarks"]], ["Old mark", "here we are."])


if __name__ == "__main__":
    unittest.main()
