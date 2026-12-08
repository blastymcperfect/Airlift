"""Render Docs/manual.md and Docs/changelog.md to versioned PDFs (committed, shipped in every download).
usage: python3 tools/make_docs.py      (version is read from CMakeLists.txt)"""
import re, pathlib, markdown
from playwright.sync_api import sync_playwright

root = pathlib.Path(__file__).resolve().parent.parent
name = re.search(r"project\((\w+) VERSION ([\d.]+)", (root / "CMakeLists.txt").read_text())
product, version = name.group(1), name.group(2)
docs = root / "Docs"
for old in docs.glob("*.pdf"):
    old.unlink()

CSS = """
@page { size: Letter; margin: 18mm 16mm; }
body { font-family: -apple-system, 'Helvetica Neue', Arial, sans-serif; color: #1d2126; font-size: 10.5pt; line-height: 1.5; }
h1 { font-size: 22pt; margin: 0 0 4pt; letter-spacing: .5px; }
h1 + p em { color: #5a636c; }
h2 { font-size: 13.5pt; margin: 18pt 0 6pt; padding-bottom: 3pt; border-bottom: 2px solid #7fd6c8; }
table { border-collapse: collapse; width: 100%; margin: 6pt 0 10pt; font-size: 9.8pt; }
th, td { border: 1px solid #d6dbe0; padding: 5pt 7pt; text-align: left; vertical-align: top; }
th { background: #eef6f5; }
hr { border: none; border-top: 1px solid #e2e6ea; margin: 14pt 0; }
code { background: #f1f3f5; padding: 1px 4px; border-radius: 3px; }
li { margin: 2pt 0; }
"""

with sync_playwright() as p:
    b = p.chromium.launch()
    for src, title in [("manual.md", "Manual"), ("changelog.md", "Change Log")]:
        html = markdown.markdown((docs / src).read_text(), extensions=["tables"])
        page = b.new_page()
        page.set_content(f"<html><head><meta charset='utf-8'><style>{CSS}</style></head><body>{html}</body></html>")
        out = docs / f"{product} {title} {version}.pdf"
        page.pdf(path=str(out), format="Letter", print_background=True)
        print("wrote", out.name)
    b.close()
