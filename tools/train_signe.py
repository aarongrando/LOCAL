# SPDX-License-Identifier: GPL-3.0-only
"""Run python3 tests/run_signe.py first.
Then python3 tools/train_signe.py > firmware/src/signe_weights.h
NumPy is used only here. The scores teach interaction. Independent recording summaries teach
metrical emphasis, reply density and interval preferences.
"""
import csv
from pathlib import Path
import subprocess
import numpy as np

SCALE = [0, 2, 4, 5, 7, 9, 11]
PLACES = ['SG_PORTER', 'SG_SURF', 'SG_WOODS', 'SG_TRAIN']


def degree(n):
    # Round chromatic bass pickups to the next degree for context.
    return 7*(n//12) + sum(step < n%12 for step in SCALE)


def hot(n, k):
    return [int(i == k) for i in range(n)]


def timing(t, hand, gates):
    return (hot(16, t) + hot(4, t % 4)
            + [int(hand[(t+d) % 16] is not None) for d in range(-4, 4)]
            + [int(any(gates[(t-d) % 16] > 16*d for d in range(1, 16)))])


def pitch(p, chord, k, last, low):
    return (hot(7, (p-chord) % 7) + hot(7, (p-k) % 7) + hot(15, p-low)
            + hot(9, p-last+4 if last is not None else -1)
            + hot(7, (p-chord) % 7 if last is None else -1))


def fit(rows, trace=None):
    # Regularized pairwise logistic regression. Each example is a difference
    # between the written choice and one of its alternatives.
    x = np.array(rows, float)
    w = np.zeros(x.shape[1])
    if trace is not None:
        trace.append(w.copy())
    for _ in range(240):
        margin = np.einsum('ij,j->i', x, w)
        w += 2*(np.einsum('i,ij->j', 1/(1+np.exp(margin)), x)/len(x) - 0.016*w)
        if trace is not None:
            trace.append(w.copy())
    return np.clip(np.rint(w*48), -127, 127).astype(int)


def examples(bars, player):
    source = 5 + player*2
    target = 7 if player == 2 else 9
    low = 2 if target == 7 else 11
    times, pitches, counts = [], [], []
    for bar in bars:
        tonic, chord = bar[0, 3:5]
        hand = [degree(n-tonic) if n else None for n in bar[:, source]]
        if not any(k is not None for k in hand):
            continue
        beats = np.array([timing(i, hand, bar[:, source+1]) for i in range(16)])
        last = None
        counts.append(np.count_nonzero(bar[:, target]))
        for t, note in enumerate(bar[:, target]):
            if not note:
                continue
            times.extend(beats[t] - beats[bar[:, target] == 0])
            k = next(hand[(t-d) % 16] for d in range(16) if hand[(t-d) % 16] is not None)
            p = degree(note-tonic)
            written = np.array(pitch(p, chord, k, last, low))
            pitches.extend(written - pitch(q, chord, k, last, low)
                           for q in range(low, low+15) if q != p)
            last = p
    return min(3, max(1, round(np.mean(counts)))), times, pitches


def train(bars, player):
    count, times, pitches = examples(bars, player)
    return count, fit(times), fit(pitches)


def profile(rows):
    # A full mix supplies a soft prior, never labels for individual instruments.
    # Count each song once regardless of length. Weak pulses have less influence.
    metric = np.zeros((3, 4))
    intervals = np.zeros(7)
    rates, weights = [], []
    for row in rows:
        w = int(row['weight'])
        if not w:
            continue
        regularity = float(row['confidence'])
        metric += w*max(0, regularity-0.15)*np.array([
            [float(row[band+str(i)]) for i in range(4)] for band in ('low', 'mid', 'high')])
        changes = np.array([float(row['change'+str(i)]) for i in range(7)])
        intervals += w*changes/max(40, changes.sum())
        if row['onsets_sec']:
            rates.append(float(row['onsets_sec']))
            weights.append(w)
    # Circular semitone distances 0..6, mapped to absolute diatonic steps
    # 0..4 (four steps can sound a fourth below when reduced to pitch class).
    jumps = np.array([intervals[0], intervals[1:3].sum(), intervals[3:5].sum(),
                      intervals[5:].sum(), intervals[5:].sum()])
    return metric / metric.sum(axis=1, keepdims=True), jumps / jumps.sum(), np.average(rates, weights=weights)


def condition(fitted, summary, player):
    count, times, pitches = fitted
    metric, jumps, rate = summary
    # Blend smoothed log frequencies into the fitted log odds. Do not infer
    # chord labels or the direction of a melodic leap from spectral changes.
    pulse = .6*metric[1] + .4*metric[0 if player == 2 else 2]
    times[16:20] += np.rint(27*np.log((pulse+.04)/.29)).astype(int)
    biases = np.rint(22*np.log((jumps+.06)/.26)).astype(int)
    pitches[29:38] += biases[np.abs(np.arange(-4, 5))]
    # A busy mix should still leave space for the hand.
    count = min(3, max(1, round(.6*count + .4*(rate-1.6))))
    return count, times.clip(-127, 127), pitches.clip(-127, 127)


def references():
    with Path(__file__).with_name('signe').joinpath('references.tsv').open(encoding='utf8') as f:
        return list(csv.DictReader(f, delimiter='\t'))


def emit(data):
    corpus = references()
    summaries = [profile([r for r in corpus if r['scene'] == place])
                 for place in ('stoop', 'surf', 'hemlock', 'train')]
    print('/* SPDX-License-Identifier: GPL-3.0-only */')
    print('/* Generated by tools/train_signe.py. Within each place the player is Bass, Keys, Lead. */')
    print('static const int8_t sg_accents[SG_SCENES][3][4] = {')
    for name, (metric, _, _) in zip(PLACES, summaries):
        accents = np.rint(30*(metric-.25)).astype(int)
        print('    [' + name + '] = {' + ','.join('{' + ','.join(map(str, a)) + '}' for a in accents) + '},')
    print('};')
    print('static const sg_model sg_models[SG_SCENES] = {')
    for i, name in enumerate(PLACES):
        bars = data[data[:, 0] == i].reshape(32, 16, 12)
        assert np.array_equal(bars[:, :, 1], np.repeat(np.arange(32)[:, None], 16, axis=1))
        print('    [' + name + '] = {')
        for player in range(3):
            count, times, pitches = condition(train(bars, player), summaries[i], player)
            print('        {' + str(count) + ',')
            for weights in (times, pitches):
                print('         {' + ','.join(map(str, weights)) + '},')
            print('        },')
        print('    },')
    print('};')


if __name__ == '__main__':
    scores = subprocess.check_output(['build/signe-test/test_signe', '--scores'])
    emit(np.loadtxt(scores.splitlines(), dtype=int))
