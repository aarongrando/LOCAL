# SPDX-License-Identifier: GPL-3.0-only
"""Exercise Local against the host DSP, input scanner and display."""
import argparse
import os
import subprocess
import sys
from host_target import ROOT, FLAGS
sys.path.insert(0, str(ROOT/'tools'))
from signe.ambience.preserved import preserved_media  # noqa: E402

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--reuse-dsp', action='store_true')
args = parser.parse_args()
if os.environ.get('BR_HOST_TARGET') == 'smk37':
    print('Local runs on FM-1 only')
    raise SystemExit(0)
out = ROOT / 'build/signe-test'
out.mkdir(parents=True, exist_ok=True)
subprocess.run([sys.executable, 'tests/check_signe_waves.py'], cwd=ROOT, check=True)
subprocess.run(['cc', '-std=c11', '-O2', 'tests/test_signe_lcd.c',
                '-o', str(out/'test_signe_lcd')], cwd=ROOT, check=True)
subprocess.run([str(out/'test_signe_lcd')], cwd=ROOT, check=True)
# Use the device's ring, resampler and packet code without the USB registers.
usb = (ROOT / 'firmware/src/usb.c').read_text()
state = usb[usb.index('#define UA_N 1024u'):usb.index('} rs;\n#endif\n') + len('} rs;\n#endif\n')]
capture = usb[usb.index('static __attribute__((noinline)) void uac_render_start'):
              usb.index('/* TIMER5, 2 kHz, also nested')]
(out / 'signe_uac.inc').write_text(state + capture)
subprocess.run(['cc', '-std=c11', '-O2', '-Ifirmware/hal', '-Ifirmware/src', '-I' + str(out),
                'tests/test_signe_uac.c', '-o', str(out/'test_signe_uac')], cwd=ROOT, check=True)
subprocess.run([str(out/'test_signe_uac')], cwd=ROOT, check=True)
if not args.reuse_dsp:
    subprocess.run(['sh', 'tools/build_plaits_host.sh'], cwd=ROOT, check=True)
objects = sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
# The two engines outside Local that address the entire wave bank
# directly are absent from its engine registry. Use the device decoder.
objects = [p for p in objects if not p.name.endswith(
    ('_engine_chord_engine.cc.o', '_engine2_wave_terrain_engine.cc.o'))]
for rel in ('dsp/voice.cc', 'dsp/engine/speech_engine.cc',
            'dsp/engine/wavetable_engine.cc', 'dsp/engine2/six_op_engine.cc',
            'resources.cc'):
    source = ROOT / 'firmware/plaits/upstream/plaits' / rel
    name = 'plaits_upstream_plaits_' + rel.replace('/', '_') + '.o'
    obj = out / name
    subprocess.run(['c++', '-std=c++14', '-O2', '-DTEST', '-ffp-contract=off',
                    '-fno-exceptions', '-fno-rtti', '-fno-threadsafe-statics',
                    '-Dstmlib=plaits_stmlib', '-DPLAITS_SIGNE_VOICES=1', '-DPLAITS_SIGNE_WAVES=1',
                    '-Ifirmware/plaits', '-Ifirmware/src', '-Ifirmware/plaits/upstream',
                    '-c', str(source), '-o', str(obj)],
                   cwd=ROOT, check=True)
    objects = [obj if other.name == name else other for other in objects]
flags = [*FLAGS, '-DFM1_DEVELOPMENT_DIAGNOSTICS=1']
subprocess.run(['cc', *flags, '-c', 'firmware/src/audio_fixed8_plan_unit.c',
                '-o', str(out/'planner.o')], cwd=ROOT, check=True)
for name in ('test_signe_midi', 'test_signe', 'test_signe_display'):
    # The LCD test compares emitted RGB565 words, never host wall time.
    options = ['-O0'] if name.endswith('display') else []
    subprocess.run(['c++', '-x', 'c', *flags, *options, 'tests/' + name + '.c',
                    '-x', 'none', str(out/'planner.o'), *map(str, objects),
                    '-o', str(out/name)], cwd=ROOT, check=True)
    subprocess.run([str(out/name)], cwd=ROOT, check=True)
# Decode all 18 streams again with the V15 settings page left in place.
bank = out/'ambience-preserved.bin'
bank.write_bytes(preserved_media((ROOT/'tools/signe/ambience/signe_ambience.bin').read_bytes()))
subprocess.run([str(out/'test_signe'), '--preserved', str(bank)], cwd=ROOT, check=True)
# Interrupting an autosave needs a clean instrument for each run.
subprocess.run([str(out/'test_signe'), '--save-cuts'], cwd=ROOT, check=True)
# The start screen, from a cold start of its own.
subprocess.run([str(out/'test_signe_display'), 'cover'], cwd=ROOT, check=True)
subprocess.run([sys.executable, 'tools/signe/start/pack.py', '--check',
                str(out/'cover.rgb565')], cwd=ROOT, check=True)
