#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Learn how much to trust the beat for each arriving Local key.

The targets are written rhythms, with a mixture of intentional phrasing
and simulated finger error. No subjective ratings are available.
The original call, all its answers and every variation share a fold.
"""
import argparse
from pathlib import Path
import re
import subprocess

import numpy as np
from train_signe import PLACES, profile, references
from train_signe_exchange import load

ROOT = Path(__file__).resolve().parents[1]
SCENES = ['stoop', 'surf', 'hemlock', 'train']
# Amount of deliberate push/pull and fraction of performances played
# loosely in each collection. Hudson breathes, Undercity locks in.
FEEL = [(39, .24), (49, .31), (57, .38), (34, .17)]


# The drum and bass roots in the score are a soft cue even during the
# quiet count. Derive these from the same written score used on FM-1.
def anchors():
    score = (ROOT / 'firmware/src/signe_score.h').read_text()
    rows = re.findall(r'(0x\w+),(0x\w+),\{(?:0x\w+,){3}0x\w+\},(0x\w+),', score)
    assert len(rows) == len(PLACES)
    return [tuple(int(x,16) for x in row) for row in rows]


def context(scene):
    pulse, _, _ = profile([row for row in references() if row['scene']==SCENES[scene]])
    accent = np.rint(30*(pulse-.25)).astype(int).tolist()
    return accent, anchors()[scene]


def features(take, i, lane, ctx):
    """Use only the nearest strikes, in 1/256 of a step."""
    accent, (bass,keys,kick) = ctx
    time, key = take[i]
    t = (time+128)//256
    e = time-256*t
    d = abs(e)
    # Two similar placements are weaker evidence than three
    # consistent placements, especially close to the beat.
    same = same_side = roll = close = repeat = triple = 0
    clearance = 52
    last=i
    while last+1<len(take) and take[last+1][0]==time:
        last+=1
    for at, note in take[max(0,i-2):i]+take[i+1:last+3]:
        gap = abs(time-at)
        if gap:
            clearance = min(clearance, gap//3)
        if abs(gap-341)<45 or abs(gap-683)<45:
            triple = 1
        if gap < 175:
            roll = 1
            if gap < 64:
                close = 1
            continue
        residual = (at+128)%256-128
        if abs(residual-e) < 19:
            same += 1
        if residual*e>0 and abs(residual)>17:
            same_side+=1
        if note==key:
            repeat=1
    third = abs(time%1024-341) < 42 or abs(time%1024-683) < 42
    voice = bool((kick | (bass if lane else keys)) & (1 << (t%16)))
    return [
        16, d//8, max(0,d-48)//4, accent[lane][t%4], 12*voice,
        12*third, 12*roll, 12*close, 8*min(2,same), 5*same_side,
        12*repeat, 12*(lane==0), 12*(same>=2), 12*(d<20), 12*(third and triple),
    ], min(clearance, 128-d)


def generate(scene, rng):
    width, chance = FEEL[scene]
    for group, (call, replies) in enumerate(load()):
        for j in range(72):
            lane = j%3
            phrase = replies[scene] if j%4==0 and replies[scene] else call
            # A family of triplets, broken chords and double strokes.
            # These are independent of the written choice of pitches.
            kind = j//3
            times = [t for t,_,_ in phrase]
            if kind in (1,9,17):
                times = [round(i*1024/3) for i in range(7)]
            elif kind in (4,12):
                times = [0,118,256,386,768,1280,1408]
            elif kind==7:
                times = [0,26,60,768,823,1280,1290,1320]
            elif kind in (2,5,8,14,19):
                times = [i*512 for i in range(8)]
            loose = rng.random()<chance or kind in (2,14)
            push = int(rng.choice([-1,1])*rng.integers(23,width+9)) if loose else 0
            variance = rng.uniform(3,11) if loose else rng.uniform(18,49)
            notes = []
            for i,t in enumerate(times):
                key = phrase[i%len(phrase)][1]
                goal = t+push+int(rng.normal(0,4))
                observed = goal + round(rng.normal(0,variance))
                if notes and observed<=notes[-1][0]:
                    observed = notes[-1][0]+int(rng.integers(1,11))
                notes.append((observed,key,goal))
            # A positive origin accommodates a pickup before step zero.
            yield group, lane, [(t+4096,k,v+4096) for t,k,v in notes]


def examples(scene):
    ctx = context(scene)
    for group,lane,notes in generate(scene, np.random.default_rng(2035)):
        raw = [(t,k) for t,k,_ in notes]
        for i,(t,k,goal) in enumerate(notes):
            e = (t+128)%256-128
            meant_boundary = abs(t-e-goal) < 17
            at = min(i,2)
            x,cap = features(raw,i,lane,ctx)
            yield group,x,e,t-goal,int(meant_boundary),lane,(at,raw[i-at:i+3]),cap


def fit(x,y,e):
    # Ridge fit. Near-zero deviations barely change the sound. Weight
    # audible edits more, without letting a single missed hit dominate.
    w = (np.minimum(48,abs(e))/48)**2
    gram = (x.T*w)@x / w.sum() + np.eye(x.shape[1])*.45
    out = np.linalg.solve(gram, (x.T*w)@y/w.sum())
    return np.rint(out*1024).clip(-127,127).astype(int)


def predict(x,e,weights,cap):
    # A small extra preference for attacks in the written accompaniment.
    # No edit past the midpoint or through another hit.
    pull = ((x@weights+3)//6-32+x[:,4]).clip(0,112)
    change = np.minimum(cap,abs(e)*pull//128)
    return -np.sign(e)*change


def train(report=False,check=None):
    if not report and not check:
        print('/* SPDX-License-Identifier: GPL-3.0-only */')
        print('/* Generated by tools/train_signe_timing.py. One row per place. */')
        print('static const int8_t sg_timing[SG_SCENES][15] = {')
    probes,expected=[],[]
    for scene,name in enumerate(PLACES):
        groups, rows, errors, jitter, labels, lanes, calls, caps = zip(*examples(scene))
        groups,x,e,j,y,cap=map(np.asarray,(groups,rows,errors,jitter,labels,caps))
        final = fit(x,y,e)
        if check:
            # Check both the written pulse and the opposite evidence
            # from a different arrangement or a muted instrument.
            for flip in range(2):
                placed=x.copy()
                if flip:
                    placed[:,4]=12-x[:,4]
                for lane,(at,take),d in zip(lanes,calls,predict(placed,e,final,cap)):
                    probes.append(' '.join(map(str,[scene,lane,at,len(take),flip<<at,
                                                    *(v for pair in take for v in pair)])))
                    expected.append(take[at][0]%256+int(d))
        elif report:
            edit = np.zeros_like(e)
            for fold in range(5):
                keep=groups%5!=fold
                edit[~keep]=predict(x[~keep],e[~keep],fit(x[keep],y[keep],e[keep]),cap[~keep])
            # Common playback tempo so the four results are comparable.
            def mae(result,mask):
                return np.mean(np.abs(result[mask]))*125/256
            print(name, len(x), 'notes. Mean absolute error at 120 BPM, ms')
            for label,mask in [('all',e==e), ('intended off-grid',abs((e-j+128)%256-128)>=20),
                               ('near pulse',abs((e-j+128)%256-128)<20)]:
                print(f'  {label:18} raw {mae(j,mask):.2f}, snap {mae(j-e,mask):.2f}, model {mae(j+edit,mask):.2f}')
        else:
            print('    ['+name+'] = {'+','.join(map(str,final))+'},')
    if check:
        run=subprocess.run([check,'--timing'],input='\n'.join(probes)+'\n',capture_output=True,text=True,check=True)
        actual=list(map(int,run.stdout.split()))
        assert len(actual)==len(expected)
        for i,(a,b) in enumerate(zip(actual,expected)):
            if a!=b:
                raise ValueError(f'{probes[i]} C={a} reference={b}')
        print(len(expected),'timing decisions matched across four places')
    elif not report:
        print('};')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument('--report', action='store_true')
    mode.add_argument('--check', metavar='HOST_BINARY')
    train(**vars(parser.parse_args()))
