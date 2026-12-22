# SPDX-License-Identifier: GPL-3.0-only
"""Local training cases. Targets concern the other instruments only."""
from pathlib import Path
import numpy as np
from mapping import load, project, style_weights, degree, NAMES, REV

PATH = Path(__file__).parent
# During either evaluation or inference, the player is known first.
# 'tone' in the returned training records includes the scene offset.
SHAPES = dict(enter=(36,9,2), strike=(36,16,7,3), note=(36,2,16,8),
              gate=(36,3,4,16), level=(36,9), accent=(36,2))


def code(task,*columns):
    return np.ravel_multi_index(np.broadcast_arrays(*columns),SHAPES[task])


def make(d,s):
    assigned,active,previous = project(d,s)
    # Each bar has one observed hand and eight candidate complements.
    # This counts each (other) instrument once, including those resting.
    rows, hand = d['row'], d['player']
    player = assigned[rows,hand]
    ii,tt = np.where(d['valid'][:,None] & (player[:,None]!=np.arange(9)))
    x = code('enter',9*s+tt,player[ii],previous[ii,tt].astype(int))
    yield 'enter',d['song'][ii],x,active[ii,tt].astype(int)
    # Only study sounding companions for note choices. Whole-bar
    # silence has its own decision. The target cannot be the hand.
    i,j = np.where((assigned>=0)&(np.arange(4)!=hand[:,None]))
    tone = 9*s+assigned[i,j]
    midi = d['pitch'][i,j].astype(np.int16)
    on = midi>0
    pos = np.arange(16,dtype=np.int16)
    vel = d['velocity'][i,j].astype(np.int16)
    ph = d['pitch'][i,hand[i]].astype(np.int16)
    vh = d['velocity'][i,hand[i]].astype(np.int16)
    gh = d['gate16'][i,hand[i]].astype(np.int16)
    # Hand contact and actual sounded pitch at this instant. An attack
    # takes precedence over the held state, including a repeated note.
    prev_hand = np.maximum.accumulate(np.where(ph,pos,-1),axis=1)
    hand_idx = (np.arange(len(i))[:,None],prev_hand)
    sounding = (prev_hand>=0) & (gh[hand_idx]>16*(pos-prev_hand))
    action = np.where(ph>0,2,sounding.astype(np.int16))
    at = np.maximum.accumulate(np.where(on,pos,-1),axis=1)
    last = np.concatenate([np.full((len(i),1),-1,np.int16),at[:,:-1]],axis=1)
    gap = pos-last
    # Own previous-attack distance 1 / 2 / 3 / 4 / 5..7 / 8+ / absent.
    recent = np.where(last<0,6,np.minimum(gap-1,4)+(gap>=8))
    x = code('strike',tone[:,None],pos,recent,action)
    yield 'strike',np.repeat(d['song'][i],16),x.ravel(),on.ravel().astype(np.int8)
    # Pairwise bar dynamics need no future information to normalize
    # against a recording. A song's absolute recording gain cancels.
    mv = vel.sum(1)/on.sum(1)
    mh = vh.sum(1)/(ph>0).sum(1)
    yield 'level',d['song'][i],code('level',tone,player[i]),np.rint(mv-mh).astype(int)
    u,t = np.where(on)
    beat = (t%4==0).astype(np.int8)
    yield 'accent',d['song'][i[u]],code('accent',tone[u],beat),np.rint(vel[u,t]-mv[u]).astype(int)
    # Every case knows the available space because rhythm is chosen
    # before duration. Never claim a gate beyond the next own attack.
    future = np.minimum.accumulate(np.where(on,pos,16)[:,::-1],axis=1)[:,::-1]
    until = np.pad(future[:,1:],((0,0),(0,1)),constant_values=16)[u,t]-t
    y = np.minimum(d['gate16'][i[u],j[u],t],until*16)
    prior = d['gate16'][i[u],j[u],last[u,t]]
    phrasing = np.where(last[u,t]<0,2,(prior>=12*gap[u,t]).astype(int))
    spare = np.digitize(until,[3,5,9])
    yield 'gate',d['song'][i[u]],code('gate',tone[u],phrasing,spare,until-1),y
    # Key and chord labels use a relative-major diatonic grid. The
    # table is transposition invariant and has an explicit silent hand.
    key = d['key'][i]
    root = d['chord'][i]
    u,t = np.where(on & (key>=0) & (root>=0))
    key = key[u,t]
    c = degree(root[u,t]-key)
    def rel(notes):
        return (degree(notes-key)-c)%7
    start = (last[u,t]<0)
    before = np.where(start,7,rel(midi[u,last[u,t]]))
    player_note = np.where(sounding[u,t],rel(ph[u,prev_hand[u,t]]),7)
    at_beat = (t%4==0)
    x = code('note',tone[u],start.astype(int),2*before+at_beat,player_note)
    yield 'note',d['song'][i[u]],x,rel(midi[u,t])


def read(task,s):
    with np.load(PATH/f'_{task}{s}.npz',allow_pickle=False) as f:
        return f['song'].astype(np.int32),f['x'].astype(np.int32),f['y'].astype(np.int16)


def prepare():
    d=load()
    w=style_weights(d)
    weights=np.ones((4,910))
    weights[:,d['song']]=w
    centers=[]
    counts=[]
    for s in range(4):
        for k,song,x,y in make(d,s):
            assert y.min()>=-127 and y.max()<=255 and x.max()<65536
            np.savez_compressed(PATH/f'_{k}{s}.npz',song=song.astype(np.uint16),
                                x=x.astype(np.uint16),y=y.astype(np.uint8 if k=='gate' else np.int8))
            print(NAMES[s,0],k,len(x),len(np.unique(song)),flush=True)
        a,active,prev=project(d,s)
        ctr=[]
        for j in range(9):
            p,q=np.where(a==j)
            den=(d['pitch'][p,q]>0).sum(1)
            cents=d['pitch'][p,q].sum(1)/den
            ctr.append(round(np.average(cents,weights=w[s,p])))
        centers.append(ctr)
        counts.append(active.sum(0))
    np.savez_compressed(PATH/'_corpus.npz',weights=weights,centers=centers,
        names=NAMES,revision=REV,counts=counts,songs=np.unique(d['song'][d['valid']]).size,
        eligible=len(d['song']),active=int(d['valid'].sum()),attacks=np.count_nonzero(d['pitch']))


if __name__ == '__main__':
    prepare()
