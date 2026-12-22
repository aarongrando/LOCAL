#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fit four small regressions for the shape of a reply to a played phrase.

The label is a musical performance. We keep the entrance, direction,
articulation and number of attacks, never a lookup table of responses. The
per-part models in train_signe.py still choose the notes and accent positions.
"""
from pathlib import Path
import argparse
import subprocess
import numpy as np
from train_signe import PLACES

DATA = Path(__file__).with_name('signe') / 'exchanges.txt'
N_VARIANTS = 16


def parse(column):
    if column.strip() == '.':
        return []
    score = []
    for word in column.split():
        time, note, gate = word.split(':')
        score.append((round(float(time)*256), int(note), int(gate)))
    assert all(0 <= n < 16 and 0 < g < 256 for _, n, g in score)
    assert all(a[0] < b[0] for a, b in zip(score, score[1:]))
    return score


def load():
    for line in DATA.read_text().splitlines():
        if line and not line.startswith('#'):
            call, *answers = map(parse, line.split('|'))
            assert len(answers) == 4 and all(len(a) <= 3 for a in answers)
            assert call and call[-1][0] < 32*256
            yield call, answers


def augment(score, rng):
    # Keep every call and its variants on the same side of a validation split.
    yield score
    for _ in range(N_VARIANTS-1):
        shift = int(rng.integers(-min(n for _, n, _ in score), 16-max(n for _, n, _ in score)))
        stretch = rng.uniform(.78, 1.18)
        yield [(t+int(rng.integers(0, 55)), n+shift, max(1, round(g*stretch)))
               for t, n, g in score]


def features(call):
    # Integer units exactly as in sg_listen. Summarize the complete gesture,
    # including the lead-in to the bar that is about to be answered.
    start = call[-1][0] // 4096 * 4096
    now = [(t-start, k, g) for t, k, g in call if t >= start]
    first, last = now[0], now[-1]
    n = len(now)
    edge, room, opening = 0, 0, 0
    for t, _, g in now + [(4096,0,0)]:
        if t//16-edge >= room:
            room, opening = t//16-edge, edge
        edge = max(edge, t//16+g)
    def contour(d):
        return min(6, max(-6, d))*3
    return [
        16, min(8, n)*4-12,
        sum(min(g, 80) for _, _, g in now)//(2*n)-12,
        (first[0]//256)*2-8, (last[0]//256)*2-16,
        16 if len(call)>n else 0,
        contour(call[-n-1][1]-call[0][1]) if len(call)>n else 0,
        contour(last[1]-first[1]),
        min(4, sum(b[0]-a[0]<384 for a,b in zip(now,now[1:])))*5,
        sum(min(g, 80) for _, _, g in call)//(2*len(call))-12,
        sum(16 if (t//256)%4==0 else 0 for t, _, _ in now)//n,
        contour(call[-1][1]-call[0][1]),
        opening//8-16, room//8-8,
        max(0,256-last[0]//16-last[2])//8-8,
        sum(16*(a[1]==b[1]) for a,b in zip(call,call[1:]))//len(call),
        sum(abs(a[1]-b[1])*4 for a,b in zip(call,call[1:]))//len(call),
        sum(3*(k-call[0][1]) for _, k, _ in call)//len(call),
    ]


def target(score):
    # An absent note has no direction or duration. Exclude those targets
    # from their regressions rather than fitting artificial zeros.
    n = len(score)
    return [8*n, score[0][0]/128 if n else np.nan,
            (score[-1][1]-score[0][1])*4 if n>1 else np.nan,
            sum(g for _, _, g in score)/(4*n) if n else np.nan]


def fit(x, y):
    result = []
    for col in y.T:
        ok = np.isfinite(col)
        a = x[ok]
        # Penalise large coefficients. Extra correlated variants of a call
        # must not weaken the penalty.
        gram = a.T@a/len(a) + np.diag([0]+[4]*(a.shape[1]-1))
        result.append(np.linalg.solve(gram, a.T@col[ok]/len(a)))
    return np.rint(np.array(result)*64).clip(-127,127).astype(int)


def predict(call, x, w, scene=0):
    """Decode on an absolute timeline, independently of the packed C events."""
    def clip(v, low, high):
        return max(low, min(int(v), high))
    y = (w @ x.astype(int)+32)//64
    bar = call[-1][0]//4096
    phases = [(t+128)%256-128 for t, _, _ in call if t//4096 == bar]
    count = 0 if len(phases)>=9 else clip((y[0]+4)//8,0,3)
    late = clip((int(sum(phases)/len(phases))+8)//17,0,2)
    def swung(t):
        phase = t % 256
        return t + ((256-phase if t & 256 else phase)*(8,4,5,0)[scene]+64)//128
    span = swung(call[-1][0])+16*call[-1][2]-swung(call[0][0])
    period = max((call[-1][0]//256-call[0][0]//256)//16+1, (span+4095)//4096)*256
    room = 0
    if count:
        for i in range(16):
            t = bar*256+i*16+late
            if all(max(gate,12) <= (t-time//16)%period <= period-12
                   for time, _, gate in call):
                room |= 1 << i
    return (count, clip(y[1],0,30), clip(y[2],-16,16),
            clip((4*y[3]-5)//6,0,15), late, room)


def compare(binary, calls, x, weights):
    lines = [' '.join(map(str, [len(c)] + [v for hit in c for v in hit])) for c in calls]
    out = subprocess.run([binary, '--exchanges'], input='\n'.join(lines)+'\n',
                         capture_output=True, text=True, check=True)
    results = out.stdout.splitlines()
    assert len(results) == len(calls)*len(weights)
    for i, call in enumerate(calls):
        for place, w in enumerate(weights):
            reference = predict(call, x[i], w, place)
            result = tuple(map(int,results[len(weights)*i+place].split()))
            if reference != result:
                raise ValueError(f'{PLACES[place]} {call}: Python {reference} vs C {result}')
    print(f'{len(results)} matching inferences across {len(weights)} places')


def train(report=False, check=None):
    rows = list(load())
    rng = np.random.default_rng(122)
    calls = [perf for call,_ in rows for perf in augment(call,rng)]
    x = np.array([features(call) for call in calls], dtype=float)
    index = np.arange(len(x))//N_VARIANTS
    if check:
        weights = [fit(x, np.array([target(a[k]) for _, a in rows])[index])
                   for k in range(len(PLACES))]
        return compare(check, calls, x, weights)
    if report:
        print(f'{len(rows)} written calls x {N_VARIANTS} performances per place')
        print('Held-out mean absolute errors, fitted / constant')
        print('             attacks       entry steps    direction       gate steps')
    else:
        print('/* SPDX-License-Identifier: GPL-3.0-only */')
        print('/* Generated by tools/train_signe_exchange.py. Q6 weights. */')
        print('static const int8_t sg_exchange[SG_SCENES][4][18] = {')
    for k,name in enumerate(PLACES):
        y = np.array([target(a[k]) for _, a in rows])[index]
        if report:
            pred, base = np.zeros_like(y), np.zeros_like(y)
            for fold in range(5):
                keep = index%5 != fold
                w = fit(x[keep],y[keep])
                pred[~keep] = x[~keep]@w.T/64
                base[~keep] = np.nanmean(y[keep], axis=0)
            def error(p):
                return np.nanmean(abs(p-y), axis=0)/[8,2,4,4]
            print(f'{name:12}', *(f'{v:5.2f} / {b:4.2f} ' for v,b in zip(error(pred),error(base))))
        else:
            print('    ['+name+'] = {')
            for row in fit(x,y):
                print('        {'+','.join(map(str,row))+'},')
            print('    },')
    if not report:
        print('};')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--report', action='store_true')
    mode.add_argument('--check', metavar='HOST_BINARY', type=Path,
                      help='verify trained predictions against build/signe-test/test_signe')
    args = parser.parse_args()
    train(args.report, args.check)
