# SPDX-License-Identifier: GPL-3.0-only
"""Project observed performances onto Local sounds.

These anchors describe how a sound could be played, not transcriptions
of timbral identity. Every active source phrase competes for all nine
sounds. No exclusive register groups or hardware destinations.
"""
import csv
import os
from pathlib import Path
import re
import numpy as np
from extract import CACHE, REV

ROOT = Path(os.environ.get('SIGNE_ROOT', Path(__file__).resolve().parents[3]))
PLACES = ('PORTER ST','DOWNSHORE','HUDSON','UNDERCITY')
CODES = ('stoop','surf','hemlock','train')
BPM = (122,82,76,115)
TONIC = (38,38,41,37)
# Broad source-pitch centres and preferred rhythmic activity (attacks/bar).
# Durations use the actual tone envelope. Velocity, beat location, current
# chord, interval direction and the preceding bar are never used to assign.
CENTERS = np.array([
    [46,50,44,61,67,62,75,73,70],
    [43,47,50,62,61,68,74,79,72],
    [48,44,52,61,64,66,72,79,74],
    [44,48,51,61,65,67,72,76,77]])
ACTIVITY = np.array([
    [3.5,6,2,5,3,8,4,7,5],
    [2,5.5,4,2,6,4,3,7,5],
    [3.5,1.5,5.5,8,5,2,5,3,2],
    [2,4,7,5,8,2.5,5,3,8]])
# Match chords by number of simultaneous tones. A setting of .7 is
# 1.7 tones per onset. These are soft costs, never routing constraints.
CHORD = np.array([
    [.08,.08,.2,.85,.33,.28,.09,.08,.1],
    [.14,.11,.07,.88,.47,.20,.17,.04,.05],
    [.11,.14,.20,.36,.82,.57,.12,.13,.02],
    [.14,.07,.07,.74,.50,.52,.03,.15,.11]])


def read_tones():
    names, values = [], []
    for fields in re.findall(r'SG_TONE\("([^"]+)",([^\)]+)\)',(ROOT/'firmware/src/signe_tones.h').read_text()):
        name, args = fields
        names.append(name)
        # trim, model, harmonics, timbre, morph, aux, a, d, s, r
        values.append(list(map(int,args.split(',')[:10])))
    assert len(names) == len(set(names)) == 36
    return np.array(names).reshape(4,9), np.array(values).reshape(4,9,10)


NAMES, TONES = read_tones()


def refs():
    with (ROOT/'tools/signe/references.tsv').open(encoding='utf-8') as f:
        rows = list(csv.DictReader(f,delimiter='\t'))
    profiles = []
    for code in CODES:
        region = [r for r in rows if r['scene']==code and int(r['weight'])]
        w = np.array([int(r['weight'])*max(0,float(r['confidence'])-.15) for r in region])
        v = np.array([[[float(r[band+str(i)]) for i in range(4)] for band in ('low','mid','high')] for r in region])
        profiles.append(np.average(v,axis=0,weights=w))
    return np.array(profiles)


def degree(p):
    return 7*(p//12)+np.array([0,0,1,1,2,3,3,4,4,5,5,6])[p%12]


def load(path=CACHE):
    with np.load(path,allow_pickle=False) as f:
        if str(f['revision'])!=REV:
            raise ValueError('Use the pinned POP909 archive')
        d = dict(f)
    # Candidate player is uniform over active source phrases, seeded
    # before looking at any scene or prediction. A silent bar has no
    # candidate and breaks the continuity feature in the next bar.
    valid = (d['pitch']>0).any(-1)
    d['player'] = np.argmax(np.random.default_rng(117).random(valid.shape)*valid,axis=1)
    d['valid'] = valid.any(1)
    d['row'] = np.arange(len(valid))
    d['consecutive'] = (d['valid'] & np.roll(d['valid'],1)
                     & (d['song']==np.roll(d['song'],1))
                     & (d['beat']==np.roll(d['beat'],1)+4))
    return d


def project(d,s):
    pitch = d['pitch']
    on = (pitch>0)
    valid = on.any(-1)
    n = np.maximum(1,on.sum(-1))
    key = pitch.sum(-1)/n
    mult = (d['multiplicity'].sum(-1)/n - 1).clip(0,1.5)
    duration = np.log2(d['gate'].clip(1,16)).sum(-1)/n
    a, decay, sustain, release = TONES[s,:,6:10].T
    # Envelope time is in patch units. Treat a slow rise and sustained
    # level as an invitation to hold rather than retrigger rapidly.
    hold = .25 + .024*a + .020*sustain + .003*release
    cost = (((key[:,:,None]-CENTERS[s])/6.)**2 +
            ((duration[:,:,None]-hold)/1.12)**2 +
            ((np.log2(n[:,:,None]/ACTIVITY[s]))/1.17)**2 +
            ((mult[:,:,None]-CHORD[s])/.73)**2)
    # Greedy one-to-one matching, closest supported phrases first.
    cost[~valid] = 1.e5
    idx = np.arange(len(cost))
    assigned = np.full(valid.shape,-1,dtype=np.int16)
    for _ in range(4):
        best = cost.reshape(len(idx),-1).argmin(1)
        src, tone = best//9, best%9
        mask = valid[idx,src] & (assigned[idx,src]<0)
        assigned[idx[mask],src[mask]] = tone[mask]
        cost[idx,src,:] = 1.e6
        cost[idx,:,tone] = 1.e6
    assert np.array_equal((assigned>=0),valid)
    # Every tone's participation and the previous realized roster, even
    # if other high voices happened to play at the same time.
    active = (assigned[:,:,None]==np.arange(9)).any(1)
    assert np.array_equal(active.sum(-1),valid.sum(-1))
    prior = np.roll(active,1,axis=0) & d['consecutive'][:,None]
    return assigned,active,prior


def style_weights(d):
    # Accent matching reweights complete songs. No audio excerpt can
    # reveal a specific instrument. Compare beat subdivisions only.
    obs = (d['pitch']>0)
    intensity = obs.reshape(len(obs),4,4,4).sum(2)
    four = np.stack((intensity[:,0],intensity[:,1],intensity[:,2:].sum(1)),1)
    song = d['song']
    totals = np.zeros((910,3,4))
    np.add.at(totals,song,four)
    totals = (totals+1)/(totals.sum(-1,keepdims=True)+4)
    mean = np.bincount(song,weights=d['bpm'],minlength=910)/np.maximum(1,np.bincount(song,minlength=910))
    w = []
    for i,target in enumerate(refs()):
        mse = np.mean((totals-target)**2,axis=(1,2))
        tempo = np.abs(np.log2(np.maximum(1,mean)/BPM[i]))
        w.append((.25 + 1.75*np.exp(-35*mse - 2.3*tempo**2))[song])
    return np.array(w)


if __name__ == '__main__':
    d=load()
    w=style_weights(d)
    for s in range(4):
        a,active,prev = project(d,s)
        print(PLACES[s], 'weights',np.round(np.percentile(w[s],[0,25,75,100]),2))
        print('instrument   bars    pct    pitch  attacks  length  sources')
        for t,name in enumerate(NAMES[s]):
            i,j = np.where(a==t)
            p=d['pitch'][i,j]
            x=p>0
            print(f'{name:10s}  {len(i):5}    {100*len(i)/len(a):4.1f}   {p[x].mean():5.1f}    {x.sum(1).mean():4.1f}    {d["gate"][i,j][x].mean():4.1f}    {np.bincount(j,minlength=4)}')
