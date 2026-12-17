"""Check local Markdown navigation and chapter coverage without a network."""
import re
import unittest
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
DOCS = ROOT / "docs"


def headings(page):
    for title in re.findall(r"^#+ (.+)$", page.read_text(), re.M):
        yield re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-")


class DocumentationTests(unittest.TestCase):
    def test_links(self):
        renderer = ROOT / "ddos/graphics/miniskia"
        for page in [ROOT / "README.md", *DOCS.rglob("*.md"), *renderer.glob("*.md")]:
            for link in re.findall(r"\]\(([^)]+)\)", page.read_text()):
                url = urlsplit(link)
                if url.scheme or url.netloc:
                    continue
                with self.subTest(page=page.name, link=link):
                    target = page.parent / unquote(url.path) if url.path else page
                    self.assertTrue(target.exists(), link)
                    if url.fragment:
                        self.assertIn(unquote(url.fragment), list(headings(target)))

    def test_chapters(self):
        readme = (ROOT / "README.md").read_text()
        for guide in ("edos", "ddos"):
            folder = DOCS / guide
            index = (folder / "README.md").read_text()
            chapters = sorted(folder.glob("[0-9]*.md"))
            self.assertTrue(chapters)
            for number, page in enumerate(chapters, 1):
                with self.subTest(page=page.name):
                    body = page.read_text()
                    self.assertTrue(page.name.startswith(f"{number:02}-"))
                    self.assertTrue(body.startswith(f"# {number}. "))
                    self.assertIn(f"]({page.name})", index)
                    self.assertIn(f"]({page.relative_to(ROOT).as_posix()})", readme)
                    self.assertIn("## Source files", body)
                    self.assertRegex(body.split("## Source files")[1], r"\]\(\.\./\.\./[^)]+\)")
