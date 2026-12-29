# SPDX-License-Identifier: GPL-3.0-only
"""Use the LOCAL engine layout in tests and offline performance renders."""
import subprocess


def local_dsp(root, out):
    # Keep the shared host cache usable for the other products. Replace
    # the units using the small wave and FM banks, the C ABI wrapper
    # that owns Voice, and the kit that carries LOCAL's shell modes.
    objects = sorted((root / 'build/host/braids').glob('*.o'))
    objects += sorted((root / 'build/host/plaits_reference').glob('*.o'))
    by_name = {o.name: o for o in objects if not o.name.endswith((
        '_engine_chord_engine.cc.o',
        '_engine2_wave_terrain_engine.cc.o'))}
    flags = ['-std=c++14', '-O2', '-DTEST', '-ffp-contract=off', '-fno-exceptions',
             '-fno-rtti', '-fno-threadsafe-statics', '-Dstmlib=plaits_stmlib',
             '-DSIGNE_HOST=1', '-DPLAITS_SIGNE_VOICES=1', '-DPLAITS_SIGNE_WAVES=1',
             '-DFM1_PLAITS_DIRECT_OUTPUT=1', '-DFM1_SIX_OP_PACK_BANKS=0',
             '-Ifirmware/plaits', '-Ifirmware/src',
             '-Ifirmware/plaits/upstream', '-Ifirmware/braids/upstream']
    for rel in ('plaits_c_api.cc', 'plaits_kit_c_api.cc', 'upstream/plaits/dsp/voice.cc',
                'upstream/plaits/dsp/engine/speech_engine.cc',
                'upstream/plaits/dsp/engine/wavetable_engine.cc',
                'upstream/plaits/dsp/engine2/phase_distortion_engine.cc',
                'upstream/plaits/dsp/engine2/six_op_engine.cc',
                'upstream/plaits/dsp/fm/algorithms.cc',
                'upstream/plaits/dsp/engine/bass_drum_engine.cc',
                'upstream/plaits/dsp/engine/waveshaping_engine.cc',
                'upstream/plaits/resources.cc'):
        name = 'plaits_' + rel.replace('/', '_') + '.o'
        if name not in by_name:
            raise SystemExit(f'Missing host DSP object {name}. Rebuild the synths first.')
        by_name[name] = out / name
        folder = 'firmware/plaits_kit/' if rel == 'plaits_kit_c_api.cc' else 'firmware/plaits/'
        subprocess.run(['c++', *flags, '-c', folder + rel, '-o', str(out/name)],
                       cwd=root, check=True)
    return list(by_name.values()), flags
