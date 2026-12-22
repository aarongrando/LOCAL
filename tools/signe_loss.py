# SPDX-License-Identifier: GPL-3.0-only
"""From the firmware root, run python3 tools/signe_loss.py > losses.csv."""
import contextlib
import csv
import io
from pathlib import Path
import subprocess
import sys
import numpy as np
import train_signe as model


def loss(rows, trace):
    x = np.asarray(rows, float)
    margin = np.einsum('ij,kj->ki', x, trace)
    return np.logaddexp(0, -margin).mean(axis=1)


def report(data):
    header = io.StringIO()
    with contextlib.redirect_stdout(header):
        model.emit(data)
    if header.getvalue() != Path('firmware/src/signe_weights.h').read_text():
        raise ValueError('retrained weights do not match the firmware')
    writer = csv.writer(sys.stdout, lineterminator='\n')
    writer.writerow(('place','hand','task','fold','n_pairs','stage','update','log_loss','train_objective'))
    refs = model.references()
    for scene, name in enumerate(('stoop','surf','hemlock','train')):
        bars = data[data[:, 0] == scene].reshape(32, 16, 12)
        prior = model.profile([r for r in refs if r['scene'] == name])
        for player, hand in enumerate(('bass','keys','lead')):
            for fold in range(-1, 4):
                held = np.arange(32)//8 == fold
                train = model.examples(bars[~held], player)
                test = model.examples(bars[held], player) if fold >= 0 else train
                paths = [[], []]
                quant = [model.fit(x, t) for x, t in zip(train[1:], paths)]
                final = model.condition((train[0], quant[0].copy(), quant[1].copy()), prior, player)
                for k, task in enumerate(('timing','pitch')):
                    trace = np.array(paths[k]+[quant[k]/48, final[k+1]/48])
                    values = loss(test[k+1], trace)
                    for i, value in enumerate(values):
                        # The final two steps are postprocessing, outside optimization.
                        stage = 'fit' if i<=240 else 'int8' if i==241 else 'references'
                        obj = value + .008*np.sum(trace[i]**2) if fold<0 and i<=240 else ''
                        writer.writerow([name,hand,task,fold,len(test[k+1]),stage,min(i,240),value,obj])


if __name__ == '__main__':
    scores = subprocess.check_output(['build/signe-test/test_signe', '--scores'])
    report(np.loadtxt(scores.splitlines(), dtype=int))
