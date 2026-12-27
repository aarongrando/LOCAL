#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pack the Hudson and Undercity cels with one dictionary of pairs.

Run from the firmware root:
    python3 tools/signe/cels.py            check that the rows decode
    python3 tools/signe/cels.py --unpack   write plain runs to edit
    python3 tools/signe/cels.py --pack     pack them and renew cels.h

A row is its byte length, then runs of (pixels - 1) * 16 + ink. Codes
from PAIR up stand for two others, which may be pairs themselves. Runs
longer than PAIR / 16 pixels are written in pieces. The drawing is the same.
"""
from collections import Counter
from pathlib import Path
import re
import sys

STUDY = Path(__file__).resolve().parents[2] / "firmware/scenes"
HEADER = STUDY / "preview/cels.h"
SCENES = [STUDY / "hudson/scene.h", STUDY / "undercity/scene.h"]
PAIR, WIDEST, DEEPEST = 0x50, 40, 4
CEL = re.compile(r"(static const uint8_t (\w+)\[\]=\{)(\s[^{}]*)(\};)")
# These arrays share the declaration but are not cels.
OTHER = {"rest", "folds", "wind", "in", "out", "plank"}


def rows(values):
    found, i = [], 0
    while i < len(values) and values[i]:
        found.append(values[i + 1:i + values[i]])
        i += values[i]
    if i != len(values) - 1:
        raise ValueError("a cel must end with one zero")
    return found


def numbers(text):
    data = [int(v, 0) for v in text.replace("\n", " ").split(",") if v.strip()]
    if any(not 0 <= v < 256 for v in data):
        raise ValueError("a cel code must fit in a byte")
    return data


def expand(row, pairs):
    out, wait = [], list(reversed(row))
    while wait:
        code = wait.pop()
        if pairs and code >= PAIR:
            wait += reversed(pairs[code - PAIR])
        else:
            out.append(code)
    return out


def pieces(row):
    """Join neighbours of one ink, then keep every run below PAIR."""
    joined = []
    for run in row:
        if joined and joined[-1][1] == run & 15:
            joined[-1][0] += (run >> 4) + 1
        else:
            joined.append([(run >> 4) + 1, run & 15])
    out = []
    for length, ink in joined:
        while length:
            n = min(length, PAIR >> 4)
            out.append((n - 1) << 4 | ink)
            length -= n
    if len(out) > WIDEST:
        raise ValueError(f"a row has {len(out)} runs, more than {WIDEST}")
    return out


def pack(all_rows):
    pairs, depth = [], {}
    while len(pairs) < 256 - PAIR:
        count = Counter(p for r in all_rows for p in zip(r, r[1:])
                        if max(depth.get(c, 0) for c in p) < DEEPEST)
        best = max(count, key=lambda p: (count[p], p))
        if count[best] < 4:
            break
        code = PAIR + len(pairs)
        pairs.append(best)
        depth[code] = 1 + max(depth.get(c, 0) for c in best)
        for r in all_rows:
            i = 0
            while i < len(r) - 1:
                if (r[i], r[i + 1]) == best:
                    r[i:i + 2] = [code]
                i += 1
    return pairs


def wrap(values, width=20):
    return "".join("\n    " + ",".join(map(str, values[i:i + width])) + ","
                   for i in range(0, len(values), width)) + "\n"


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    header = HEADER.read_text()
    table = re.search(r"(dx_pairs\[\]\[2\]=\{)([^;]*)(\};)", header)
    flat = numbers(re.sub(r"[{}]", "", table[2]))
    if len(flat) % 2 or len(flat) > 2 * (256 - PAIR):
        raise ValueError("invalid cel dictionary size")
    pairs = list(zip(flat[::2], flat[1::2]))
    # Every expansion has to fit the decoder's four pending right halves.
    depth = [0] * PAIR
    for left, right in pairs:
        if max(left, right) >= len(depth):
            raise ValueError("a cel pair refers forward or to itself")
        depth.append(1 + max(depth[left], depth[right]))
    if max(depth) > DEEPEST:
        raise ValueError("a cel pair exceeds the decoder stack")
    texts = [p.read_text() for p in SCENES]
    cels = [[(m, [expand(r, pairs) for r in rows(numbers(m[3]))])
             for m in CEL.finditer(t) if m[2] not in OTHER] for t in texts]
    if mode == "--unpack":
        pairs = []
        coded = [[c for _, c in s] for s in cels]
    elif mode == "--pack":
        coded = [[[pieces(r) for r in c] for _, c in s] for s in cels]
        pairs = pack([r for s in coded for c in s for r in c])
    elif mode:
        raise SystemExit(__doc__)
    else:
        widest = max(len(r) for s in cels for _, c in s for r in c)
        if not pairs and any(v >= PAIR for s in cels for _, c in s for r in c for v in r):
            raise SystemExit("pack long runs before building")
        if widest > WIDEST:
            raise SystemExit(f"a row has {widest} runs")
        print(f"{sum(map(len, cels))} cels, {len(pairs)} pairs, widest row {widest} runs")
        return
    for path, text, scene, data in zip(SCENES, texts, cels, coded):
        for (m, _), cel in reversed(list(zip(scene, data))):
            values = [v for r in cel for v in (len(r) + 1, *r)] + [0]
            tail = re.search(r"\n[ \t]*$|$", m[3])[0].strip("\n")
            text = text[:m.start(3)] + wrap(values) + tail + text[m.end(3):]
        path.write_text(text)
    HEADER.write_text(header[:table.start(2)] + wrap([f"{{{a},{b}}}" for a, b in pairs], 10) + header[table.end(2):])


if __name__ == "__main__":
    main()
