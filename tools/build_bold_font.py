"""Build the bold CJK subset used by large state / page headings.

The regular subset (`build_font_charset.py`) stays in a 350 weight; the
three-page concept asks for heavy Chinese status words, page titles and
buttons, so headings use the Source Han Sans SC Bold face at the same
character coverage.  GSPC still bakes only the glyphs actually referenced by
labels at each pixel size, so this source OTF is a build-time input, not a
runtime payload.

Requires `fonttools` and the OFL Source Han Sans SC Bold OTF (set
SOURCE_HAN_BOLD_OTF or pass --source).
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CHARSET_FILE = ROOT / "components" / "app_buddy" / "ui" / "fonts" / "charset_buddy.txt"
OUT_FONT = ROOT / "components" / "app_buddy" / "ui" / "fonts" / "SourceHanSansSC-Buddy-Bold.otf"
DEFAULT_SOURCE = Path(os.environ.get("SOURCE_HAN_BOLD_OTF", r"D:\esp\SourceHanSansSC-Bold.otf"))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--output", type=Path, default=OUT_FONT)
    args = parser.parse_args()
    if not args.source.is_file():
        raise SystemExit(f"Source Han Sans SC Bold OTF not found: {args.source}")
    if not CHARSET_FILE.is_file():
        raise SystemExit(f"charset file not found: {CHARSET_FILE}")
    subprocess.run(
        [
            sys.executable,
            "-m",
            "fontTools.subset",
            str(args.source),
            f"--text-file={CHARSET_FILE}",
            f"--output-file={args.output}",
            "--layout-features=*",
            "--no-hinting",
            "--desubroutinize",
            "--name-IDs=*",
            "--name-languages=*",
        ],
        check=True,
    )
    print(f"bold font: {args.output.stat().st_size} bytes -> {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
