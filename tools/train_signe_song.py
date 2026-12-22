# SPDX-License-Identifier: GPL-3.0-only
"""Whole-song recurrence and section transitions for Local.

SALAMI 2.0 (Smith et al., ISMIR 2011), CC0. Structure annotations only.
Use --extract path/to/salami.zip to recreate tools/signe/songs.tsv.
A phrase here is a listener's lowercase unit. Its duration isn't a bar
annotation. Firmware performs one such decision per two bars.
"""
import argparse
from bisect import bisect_right
from collections import Counter, defaultdict
import csv
from hashlib import sha256
from io import StringIO
from math import log
from pathlib import Path
import re
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "tools/signe/songs.tsv"
REV = "8e4f95d18a3ab628c53011fa5a43e9d3be27965d"
SCENES = ("SG_PORTER", "SG_SURF", "SG_WOODS", "SG_TRAIN")
# A genre match increases a whole song's weight. No title, artist, note
# or audio is an input to the player. Every model also gets the shared set.
GROUPS = (
    r"alternative_pop|rock|dance_pop|r_b_-_soul|soul_jazz|funk|electronica",
    r"electronica|hip_hop|acid_jazz|instrumental_pop|latin_jazz|fusion|r_b|reggae",
    r"instrumental_pop|electronica|folk|cool_jazz|post-bop|avant-garde|classical|world_-_(asian|indian)",
    r"dance_pop|funk|electronica|hip_hop|contemporary_r_b|acid_jazz",
)
# Map annotated functions to the four orchestrations. Unmapped sections
# still contribute phrase identity and section boundaries.
FUNCTION = {
    "F": "chorus head main_theme theme recap",
    "R": "verse instrumental groove",
    "V": "interlude bridge solo secondary_theme break breakdown",
    "L": "pre-chorus transition pre-verse",
}
NAME = {n: k for k, names in FUNCTION.items() for n in names.split()}


def extract(source):
    """Read aligned labels only. No extraction of archive paths to disk."""
    with ZipFile(source) as z:
        if z.comment.decode() != REV:
            raise ValueError("expected DDMAL/salami-data-public at " + REV)
        root = z.namelist()[0].split("/")[0] + "/"
        rows = csv.DictReader(StringIO(z.read(root + "metadata/metadata.csv").decode("latin1")))

        def read(path):
            points = []
            for line in z.read(path).decode("latin1").splitlines():
                stamp, tag = line.split(None, 1)
                points.append((float(stamp), tag.strip()))
            if any(b[0] < a[0] for a, b in zip(points, points[1:])):
                raise ValueError("out of order")
            return points

        def layer(points):
            times, labels = zip(*points)
            return lambda t: labels[max(0, bisect_right(times, t + .001) - 1)]

        print("id\treader\tfold\tfocus\ttrajectory")
        for r in sorted(rows, key=lambda r: int(r["SONG_ID"])):
            if r["SONG_WAS_DISCARDED_FLAG"] != "FALSE" or r["GENRE"] in ("Spoken", "Humour"):
                continue
            song = r["SONG_ID"]
            focus = sum(1 << i for i, expr in enumerate(GROUPS)
                        if re.search(expr, r["GENRE"], re.I))
            # Hold all listeners and editions of the same named work together.
            key = (r["ARTIST"] + "/" + r["SONG_TITLE"]).lower().replace("_", " ")
            fold = int(sha256(key.encode()).hexdigest()[:8], 16) % 5
            for listener in (1, 2, 3):
                file = root + f"annotations/{song}/parsed/textfile{listener}_"
                try:
                    lower = read(file + "lowercase.txt")
                    upper = layer(read(file + "uppercase.txt"))
                    function = layer(read(file + "functions.txt"))
                except (ValueError, KeyError):
                    continue
                if not lower or lower[-1][1].lower() != "end":
                    continue
                # An apostrophe denotes a variant of the same idea. Keep
                # the base letter and the order across section boundaries.
                trajectory, last = [], None
                for (t, token), (end, _) in zip(lower, lower[1:]):
                    u = upper(t).rstrip("'")
                    x = token.rstrip("'")
                    if end <= t or not re.fullmatch("[a-z]", x) or not re.fullmatch("[A-Z]", u):
                        continue
                    role = NAME.get(function(t).lower(), "-")
                    if last != (u, role):
                        trajectory.append(u + role)
                    last = u, role
                    trajectory[-1] += x
                if len(trajectory) >= 2 and sum(len(p)-2 for p in trajectory) >= 8:
                    print(song, listener, fold, f"{focus:x}", " ".join(trajectory), sep="\t")


def songs():
    with DATA.open() as f:
        for row in csv.DictReader(f, delimiter="\t"):
            yield int(row["id"]), int(row["fold"]), int(row["focus"], 16), row["trajectory"].split()


def events(trajectory):
    """Predict using only the section already cued and the preceding phrases.
    Labels are relative to recency, never the song-specific letter itself.
    """
    # A, AA, ABA and AAA+ differ in what the next phrase tends to do.
    # Use the two preceding moves only. No lookahead or future labels.
    used, recent, last, history = set(), [], None, 0
    for block in trajectory:
        sec, role = block[:2]
        for phrase in block[2:]:
            boundary = 0 if sec == last else 1 + (sec in used)
            if recent:
                action = min(2, recent.index(phrase)) if phrase in recent else 3
                context = 8*boundary + 4*int(role == "F") + history
                yield context, action
                history = (3 if history & 1 else 1) if action == 0 else 2 if action == 1 else 0
            if phrase in recent:
                recent.remove(phrase)
            recent.insert(0, phrase)
            used.add(sec)
            last = sec


def cuts(trajectory):
    for a, b in zip(trajectory, trajectory[1:]):
        if a[1] in "FRVL" and b[1] in "FRVL":
            yield "FRVL".index(a[1]), "FRVL".index(b[1])


def prior(hist, size=4):
    total = sum(hist)
    return [(v+size)/(total+4*size) for v in hist]


def quantize(row, scale):
    # Keep each valid choice audible even for small training subsets.
    return [max(1, round(v*scale)) for v in row]


def fit(data, scene, fold=-1, mask=tuple(range(24))):
    # Count each recording once even when several people annotated it.
    readers = Counter(n for n, _, _, _ in data)
    phrase, form = defaultdict(lambda: [0]*4), [[0]*4 for _ in range(4)]
    for n, heldout, focus, track in data:
        if heldout == fold:
            continue
        weight = 6 // readers[n] * (1 + 8*((focus >> scene) & 1))
        for context, action in events(track):
            phrase[mask[context]][action] += weight
        for i, j in cuts(track):
            form[i][j] += weight
    moves = [quantize(prior(phrase[i], 48), 192) for i in mask]
    return moves, form


def loss(data, scene, mask):
    bits, decisions = 0., 0
    for fold in range(5):
        model, _ = fit(data, scene, fold, mask)
        for n, heldout, focus, track in data:
            if heldout != fold or not (focus >> scene & 1):
                continue
            for c, a in events(track):
                row = model[c]
                bits -= log(row[a]/sum(row), 2)
                decisions += 1
    return bits/decisions


def output(data):
    print("/* SPDX-License-Identifier: GPL-3.0-only */")
    print("/* Generated by tools/train_signe_song.py from SALAMI 2.0.")
    print(" * Stay, alternate, recall an older idea, introduce a new one. */")
    print("static const uint8_t sg_moves[SG_SCENES][24][4]={")
    for scene, name in enumerate(SCENES):
        moves, _ = fit(data, scene)
        print(f"    [{name}]={{")
        for i in range(0, 24, 4):
            print("        "+",".join("{"+",".join(map(str, x))+"}" for x in moves[i:i+4])+",")
        print("    },")
    print("};")


def report(data):
    print(len({t[0] for t in data}), "songs,", len(data), "readings,",
          sum(1 for _, _, _, s in data for _ in events(s)), "phrase decisions,",
          sum(1 for _, _, _, s in data for _ in cuts(s)), "functional transitions")
    print("Held-out bits per decision on the genre subset, five folds by artist and title")
    print("scene           songs  uniform  marginal  section only  baseline  turn history")
    for i, name in enumerate(SCENES):
        count = len(set(n for n, _, f, _ in data if f >> i & 1))
        scores = [loss(data, i, mask) for mask in
                  ([0]*24, [(c>>2)&1 for c in range(24)],
                   [2*(c//4)+(c&1) for c in range(24)], range(24))]
        print(f"{name:12} {count:7}    2.000   {scores[0]:7.4f}     {scores[1]:7.4f}    {scores[2]:7.4f}    {scores[3]:7.4f}")
        print("    section counts", fit(data, i)[1])


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--extract", type=Path)
    p.add_argument("--report", action="store_true")
    args = p.parse_args()
    if args.extract:
        extract(args.extract)
    elif args.report:
        report(list(songs()))
    else:
        output(list(songs()))
