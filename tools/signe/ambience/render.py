# SPDX-License-Identifier: GPL-3.0-only
"""Render the four places to WAV. Run tests/run_signe.py once first: its objects are reused.
python3 tools/signe/ambience/render.py <output folder> [place 0..3]"""
import subprocess,sys,wave
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]; sys.path.insert(0,str(ROOT/'tests'))
from host_target import FLAGS
to=Path(sys.argv[1]).resolve(); to.mkdir(parents=True,exist_ok=True)
if len(sys.argv)>3 or (len(sys.argv)==3 and sys.argv[2] not in list('0123')):
    raise SystemExit('expected an output folder and optionally a place 0..3')
places=sys.argv[2:3] or '0123'
out=ROOT/'build/signe-test'
objs=sorted((ROOT/'build/host/plaits_reference').glob('*.o'))
objs=[p for p in objs if not p.name.endswith(('_engine_chord_engine.cc.o','_engine2_wave_terrain_engine.cc.o'))]
objs=[out/p.name if (out/p.name).exists() else p for p in objs]
subprocess.run(['c++','-x','c',*FLAGS,'-DFM1_DEVELOPMENT_DIAGNOSTICS=1','-w','-I.','tools/signe/ambience/render.c','-x','none',
                str(out/'planner.o'),*map(str,objs),'-o',str(out/'render')],cwd=ROOT,check=True)
jobs=[subprocess.Popen([str(out/'render'),str(ROOT/'tools/signe/ambience/signe_ambience.bin'),str(to),p],stdout=subprocess.PIPE,text=True)
      for p in places]
for j in jobs:
    print(j.communicate()[0],end='')
    if j.returncode: raise SystemExit('render failed')
# Only convert files created by this run.
names=['porter','downshore','hudson','undercity']
for raw in (to/(names[int(p)]+part+'.raw') for p in places for part in ('','-band','-place')):
    with wave.open(str(raw.with_suffix('.wav')),'wb') as w:
        w.setparams((2,2,44100,0,'NONE','')); w.writeframes(raw.read_bytes())
    raw.unlink()
