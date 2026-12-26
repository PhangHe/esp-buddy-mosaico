"""Build the compact Chinese UI charset and bake the subset Source Han font.

The Mosaico ui_apps partition is 1 MiB. A full GB2312 subset at two font sizes
does not fit, so the dynamic UI text uses one 16 px CJK font and the most
frequent 1,800 simplified characters plus every character used by the host
demo, ASCII, and common CJK punctuation. The committed charset and OTF are the
source of truth; rerun this only when the coverage needs to change.

Requires fontTools (`python -m pip install fonttools`). The source OTF comes
from the LVGL built-in font directory in the sibling esp32s3-buddy checkout,
or from SOURCE_HAN_OTF in the environment.
"""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FREQ_FILE = ROOT / "tools" / "data" / "chinese_freq_top3000.txt"
HOST_DEMO = ROOT / "components" / "app_buddy" / "host" / "platform_pc.c"
UI_SOURCES = (
    ROOT / "tools" / "buddy_ui_generate.py",
    ROOT / "components" / "app_buddy" / "app_buddy.c",
    ROOT / "components" / "app_buddy" / "include" / "app_buddy.h",
)
CHARSET_FILE = ROOT / "components" / "app_buddy" / "ui" / "fonts" / "charset_buddy.txt"
OUT_FONT = ROOT / "components" / "app_buddy" / "ui" / "fonts" / "SourceHanSansSC-Buddy.otf"
DEFAULT_SOURCE = Path(
    r"D:\esp32s3-buddy\components\third_party\lvgl__lvgl\scripts\built_in_font"
    r"\SourceHanSansSC-Normal.otf"
)
TOP_N = 1800

# Curated punctuation and symbols that appear in agent prompts and the UI.
# Chinese full-width punctuation is kept even though most of it is not in the
# 3,000-character frequency list (which covers Han ideographs only).
EXTRA_SYMBOLS = "…—–·•●○■□▶◀✓✕×÷°±→←↑↓“”‘’（）【】《》〈〉、。，；：？！　￥"


def build_charset() -> str:
    frequency = FREQ_FILE.read_text(encoding="utf-8").strip()
    if not frequency:
        raise SystemExit(f"empty frequency list: {FREQ_FILE}")
    source_text = HOST_DEMO.read_text(encoding="utf-8")
    for source in UI_SOURCES:
        source_text += "\n" + source.read_text(encoding="utf-8")
    required_cjk = {ch for ch in source_text if "\u4e00" <= ch <= "\u9fff"}
    ascii_chars = "".join(chr(code) for code in range(0x20, 0x7F))
    selected = list(ascii_chars + EXTRA_SYMBOLS)
    selected.extend(sorted(required_cjk))
    selected.extend(frequency[:TOP_N])
    seen: set[str] = set()
    ordered: list[str] = []
    for char in selected:
        if char not in seen:
            seen.add(char)
            ordered.append(char)
    return "".join(ordered)


def main() -> int:
    source = Path(os.environ.get("SOURCE_HAN_OTF", str(DEFAULT_SOURCE)))
    if not source.is_file():
        raise SystemExit(f"Source Han Sans OTF not found: {source}; set SOURCE_HAN_OTF")

    from fontTools.ttLib import TTFont

    charset = build_charset()
    cmap = TTFont(source).getBestCmap()
    available = [ch for ch in charset if ord(ch) in cmap]
    missing = [ch for ch in charset if ord(ch) not in cmap]
    if missing:
        # Keep the build deterministic and report dropped coverage explicitly.
        print("dropping characters absent from the source font: " + "".join(missing))
    charset = "".join(available)
    CHARSET_FILE.write_text(charset + "\n", encoding="utf-8", newline="\n")
    hanzi = sum(1 for ch in charset if "\u4e00" <= ch <= "\u9fff")
    print(f"charset: {len(charset)} characters ({hanzi} Han); {CHARSET_FILE}")
    subprocess.run(
        [
            sys.executable,
            "-m",
            "fontTools.subset",
            str(source),
            f"--text-file={CHARSET_FILE}",
            f"--output-file={OUT_FONT}",
            "--layout-features=*",
            "--no-hinting",
            "--desubroutinize",
            "--name-IDs=*",
            "--name-languages=*",
        ],
        check=True,
    )
    print(f"font: {OUT_FONT.stat().st_size} bytes -> {OUT_FONT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
