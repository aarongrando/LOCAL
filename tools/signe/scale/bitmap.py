# SPDX-License-Identifier: GPL-3.0-only
"""Bitmap input for labels.py, from the two LOCAL display fonts."""
import json
from pathlib import Path

faces = json.loads(Path(__file__).with_name("letters.json").read_text())


def raster(char, cap, stroke):
    rows = faces[str(cap)][char]
    width = len(rows[0])
    assert all(len(row) == width for row in rows)
    values = [".+*#".index(ch)*5 for row in rows for ch in row] + [0]
    return width, bytes(a | b << 4 for a, b in zip(values[::2], values[1::2]))
