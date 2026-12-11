#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A release's notes: the tagline, its section of CHANGELOG.md, then the files and how to install them.

  python3 tools/release_notes.py v0.9 > notes.md
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def section(version):
    out, on = [], False
    for line in (ROOT / "CHANGELOG.md").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^## +v?(\S+)\s*$", line)
        if m:
            if on:
                break
            on = m.group(1) == version
            continue
        if on:
            if line.strip() in ("New", "Changed", "Fixed", "Removed") or line.startswith("Changed, "):
                line = f"**{line.strip()}**"
            out.append(line)
    return "\n".join(out).strip()


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    v = sys.argv[1].lstrip("v")
    body = section(v) or "_No CHANGELOG.md section for this version._"
    print(f"""# Son of Perk {v}

Original 4-voice drum synth inspired by the workflow of the Erica Synths Perkons HD-01. Not affiliated with or \
endorsed by Erica Synths.

{body}

Full manual: [docs/MANUAL.md](https://github.com/ShadyBaklawa/son-of-perk/blob/v{v}/docs/MANUAL.md) · \
all changes: [CHANGELOG.md](https://github.com/ShadyBaklawa/son-of-perk/blob/v{v}/CHANGELOG.md)

## Install
1. Download **son-of-perk-{v}-installer.html** below and open it in Chrome or Edge on a computer.
2. Connect the FM-1, switched on, with a USB data cable, press **Install** and allow MIDI. Don't unplug part way.

Or install with one click from the FM-1 Firmware Hub. `son-of-perk-{v}.fwsc` is the bare package for other \
installers, `SHA256SUMS` its checksums.

**Back to stock:** M-VAVE's V15 installer (or the Hub's *Back to official V15*), or hold OCT− at power-on for USB \
rescue. Identity FM-1_847: projects are its own and don't touch another firmware's. GPL-3.0, built on Dinghy, \
Felucca and SLOOP.""")


if __name__ == "__main__":
    main()
