#!/usr/bin/env python3
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


DIR_LINK_RE = re.compile(r'<a class="el" href="(dir_[^"]+\.html)"[^>]*>([^<]+)</a>')
FILE_LINK_RE = re.compile(r'<a class="el" href="[^"]+"[^>]*>([^<]+\.(?:cpp|hpp|py|pyw))</a>')
ROOT_DIR_RE = re.compile(r'\[\s*"([^"]+)"\s*,\s*"(dir_[^"]+\.html)"')


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Verify that expected source files appear in the generated Doxygen file list."
    )
    parser.add_argument("html_dir", type=Path, help="Path to the generated Doxygen HTML directory.")
    parser.add_argument("expected", nargs="+", help="Repository-relative source files that must appear.")
    return parser.parse_args()


def collect_documented_files(html_dir: Path) -> set[str]:
    documented: set[str] = set()
    files_dup = (html_dir / "files_dup.js").read_text(encoding="utf-8")
    stack: list[tuple[Path, Path]] = [
        (html_dir / href, Path(dirname)) for dirname, href in ROOT_DIR_RE.findall(files_dup)
    ]
    visited: set[Path] = set()

    while stack:
        page, prefix = stack.pop()
        if page in visited:
            continue
        visited.add(page)
        text = page.read_text(encoding="utf-8")

        for href, dirname in DIR_LINK_RE.findall(text):
            stack.append((html_dir / href, prefix / dirname))

        for filename in FILE_LINK_RE.findall(text):
            documented.add(str(prefix / filename))

    return documented


def main() -> int:
    args = parse_args()
    documented = collect_documented_files(args.html_dir.resolve())
    expected = sorted({str(Path(path)) for path in args.expected})
    missing = [path for path in expected if path not in documented]

    if not missing:
        print(f"Doxygen file list covers all {len(expected)} expected style files.")
        return 0

    print("Doxygen file list is missing style files:", file=sys.stderr)
    for path in missing:
        print(f"  {path}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
