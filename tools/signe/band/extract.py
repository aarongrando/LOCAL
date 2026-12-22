# SPDX-License-Identifier: GPL-3.0-only
"""Train from POP909's played MIDI and beat/chord labels.

No synth, fader, mute or ensemble instrument annotations exist in this
corpus. Preserve pitch, velocity, articulation and ensemble timing as
observed, then let the caller project these onto the available sounds.
The temporary cache is local and never part of the fitted tables.
"""
from bisect import bisect_right
from collections import defaultdict
import argparse
from io import BytesIO
import os
from pathlib import Path
from zipfile import ZipFile
import numpy as np

REV = 'd83e6edba6872a704f5d3b8b32f5cb540088dae6'
SOURCE = Path(os.environ.get('SIGNE_POP909', 'pop909.zip'))
CACHE = Path(__file__).with_name('_performance.npz')
SOURCE_NAMES = ['PIANO ↓', 'PIANO ↑', 'MELODY', 'BRIDGE']


def pc(s):
    return ('C D EF G A B'.index(s[0])+s.count('#')-s.count('b')) % 12


def labeler(lines, is_key):
    times = [float(row[0]) for row in lines]
    def read(t):
        label = lines[max(0, bisect_right(times,t+.05)-1)][2]
        name, quality, *_ = label.split(':') + ['']
        if not name or name[0] not in 'ABCDEFG':
            return -1
        return (pc(name) + 3*int(is_key and quality.startswith('min'))) % 12
    return read


def elapsed(midi):
    ticks, seconds, tempi = [0], [0.], [500000]
    def read(t):
        i = bisect_right(ticks, t) - 1
        return seconds[i] + (t-ticks[i])*tempi[i]/midi.ticks_per_beat/1e6
    at = 0
    for e in midi.tracks[0]:
        at += e.time
        if e.type == 'set_tempo':
            seconds.append(read(at))
            ticks.append(at)
            tempi.append(e.tempo)
    return read


def attacks(track):
    # Pair physical releases by pitch and channel. Pedal events do not
    # replace the performed gate. Keep all simultaneous chord attacks.
    down = defaultdict(list)
    tick = 0
    for e in track:
        tick += e.time
        if e.type not in ('note_on', 'note_off'):
            continue
        stack = down[(e.channel,e.note)]
        if e.type == 'note_on' and e.velocity:
            stack.append((tick,e.velocity))
        elif stack:
            at, velocity = stack.pop(0)
            if tick > at:
                yield at, tick, e.note, velocity


def read_song(arg):
    import mido
    archive_path, song = arg
    with ZipFile(archive_path) as z:
        base = z.namelist()[0].split('/')[0]+f'/POP909/{song:03}/'
        def rows(name):
            return [line.split() for line in z.read(base+name+'.txt').decode().splitlines() if line.strip()]
        beats = rows('beat_midi')
        starts = [float(row[0]) for row in beats]
        down = np.flatnonzero([float(row[2])>.5 for row in beats])
        key = labeler(rows('key_audio'), True)
        chord = labeler(rows('chord_midi'), False)
        midi = mido.MidiFile(file=BytesIO(z.read(base+f'{song:03}.mid')))
    calc = elapsed(midi)
    def grid(t):
        i = min(len(starts)-2,max(0,bisect_right(starts, t)-1))
        return 4*(i + (t-starts[i])/max(.01,starts[i+1]-starts[i]))
    # The beat grid takes precedence over the heterogeneous MIDI meters.
    # A bar is eligible only between downbeats four annotated beats apart.
    good = down[:-1][np.diff(down)==4]
    if not len(good):
        return None
    size = (4*len(beats)+1,4)
    pitch, gate, vel, mult, gate16 = (np.zeros(size, np.uint8) for _ in range(5))
    for track in midi.tracks:
        name = track.name.upper()
        if name not in ('MELODY','BRIDGE','PIANO'):
            continue
        for t, release, note, velocity in attacks(track):
            on = grid(calc(t))
            step = round(on)
            if step<0 or step>=len(pitch):
                continue
            src = (2 if name=='MELODY' else 3 if name=='BRIDGE' else int(note>=54))
            idx = step, src
            mult[idx] = min(15,int(mult[idx])+1)
            # The four candidate voices need not all sound. Compress
            # keyboard chords to their outer voice for a monophonic line.
            if not pitch[idx] or (note>pitch[idx] if src else note<pitch[idx]):
                pitch[idx] = note
                length = max(.0625,grid(calc(release))-on)
                gate[idx] = min(64,max(1,round(length)))
                gate16[idx] = min(255,max(1,round(16*length)))
                vel[idx] = velocity
    ix = good[:,None]*4+np.arange(16)[None,:]
    timing = np.array([round(240/(starts[i+4]-starts[i])) for i in good])
    def labels(read):
        return np.array([read(starts[i]) for i in range(len(starts))], np.int16)
    def notes(a):
        return a[ix].transpose(0,2,1)
    return (np.full(len(ix),song),good,timing,
            labels(key)[ix//4],labels(chord)[ix//4],
            *map(notes,(pitch,gate,vel,mult,gate16)))


def extract(source=SOURCE, cache=CACHE, jobs=3):
    import multiprocessing
    with ZipFile(source) as z:
        if z.comment.decode() != REV:
            raise ValueError('Use POP909-Dataset at '+REV)
    with multiprocessing.get_context('spawn').Pool(jobs) as pool:
        results = []
        for i,arr in enumerate(pool.imap(read_song,[(source,n) for n in range(1,910)],chunksize=10),1):
            if arr is not None:
                results.append(arr)
            if i%100==0:
                print('Read',i,flush=True)
    a = dict(zip(('song','beat','bpm','key','chord','pitch','gate','velocity','multiplicity','gate16'),
                 [np.concatenate(x) for x in zip(*results)]))
    assert len(a['song']) == 69968
    assert np.array_equal(a['pitch']>0,a['gate']>0)
    assert np.array_equal(a['pitch']>0,a['velocity']>0)
    print('Songs',len(results),'bars',len(a['song']),'attacks',np.count_nonzero(a['pitch']))
    np.savez_compressed(cache, revision=REV, **a)


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',default=SOURCE,type=Path)
    parser.add_argument('--cache',default=CACHE,type=Path)
    parser.add_argument('--jobs',default=3,type=int)
    args=parser.parse_args()
    extract(args.source,args.cache,args.jobs)
