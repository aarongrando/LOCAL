#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LOCAL's USB rescue on the host: start gate, screen, JCP release, identity and update request.

    python3 tests/run_signe_rescue.py [--out DIR] [--root CHECKOUT]

Builds only in a temporary folder and never touches hardware. --out saves the 240 x 240 screens as PNG.
Two deliberately broken copies of ota.c must fail, so the JCP checks are known to bite.
"""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = Path(__file__).resolve().parent


def cut(text, start, end, name, keep_end=False):
    if text.count(start) != 1:
        sys.exit(f'signe rescue: {name}: start found {text.count(start)} times: {start!r}')
    i = text.index(start)
    j = text.find(end, i)
    if j < 0:
        sys.exit(f'signe rescue: {name}: end not found: {end!r}')
    return text[i:j + (len(end) if keep_end else 0)]


def swap(text, old, new):
    if text.count(old) != 1:
        sys.exit(f'signe rescue: control: {old!r} found {text.count(old)} times in ota.c')
    return text.replace(old, new)


def png(ppm, path):
    raw = ppm.read_bytes()
    head = b'P6\n240 240\n255\n'
    assert raw.startswith(head) and len(raw) == len(head) + 240 * 240 * 3
    raw = raw[len(head):]
    rows = b''.join(b'\0' + raw[y * 720:(y + 1) * 720] for y in range(240))

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 240, 240, 8, 2, 0, 0, 0)) +
                     chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', type=Path)
    ap.add_argument('--root', type=Path, default=HERE.parent)
    args = ap.parse_args()
    if os.environ.get('BR_HOST_TARGET') == 'smk37':
        print('Local runs on FM-1 only')
        return 0
    fw = args.root.resolve() / 'firmware'
    if not (fw / 'src/recovery.c').is_file():
        sys.exit(f'signe rescue: no firmware in {args.root}; pass --root CHECKOUT')
    env = {k: v for k, v in os.environ.items() if not k.startswith('BR_HOST_')}
    usb = (fw / 'src/usb.c').read_text()
    platform = (fw / 'src/platform.c').read_text()
    ota = (fw / 'src/ota.c').read_text()
    parts = {
        'usb': cut(usb, 'static struct {\n    uint8_t up, config,', 'static void midi_out_event', 'usb state') +
        cut(usb, 'static void sysex_byte(uint8_t b)\n', 'static void ep1_rx(void)', 'usb receive') +
        cut(usb, 'static uint8_t sx_open;', '#endif', 'usb send'),
        'commands': cut(platform, 'static uint8_t recovery_active;\n', '/* Rescue diagnostics', 'command hooks') +
        cut(platform, 'static void fm1_rescue_word(', '\n}\n', 'fm1_rescue_word', True) +
        cut(platform, 'static int fm1_rescue_command(uint32_t cmd,', '\n}\n', 'fm1_rescue_command', True),
        'gate': cut(platform, '    if (flash_worker_park() == 0) {\n        flash_ok = fl_jedec_known(',
                    '    ota_boot_cleanup();\n', 'start gate', True) +
        cut(platform, '#ifdef BR_SIGNE\n    fm1_start_note.storage = ', '#endif\n', 'storage note', True),
    }
    release = 'if (recovery_active) ota_frame_done();'
    builds = [('actual', ota, None),
              ('control: no release in rescue', swap(ota, release, ';'), 'JCP in rescue: receive slot released'),
              ('control: release in the app too', swap(ota, release, 'ota_frame_done();'), 'JCP in the app: frame kept intact')]
    with tempfile.TemporaryDirectory(prefix='signe-rescue-') as tmp:
        t = Path(tmp)
        for name, text in parts.items():
            (t / f'signe_rescue_{name}.h').write_text(text)
        exe = t / 'test_signe_rescue'
        for name, text, must_fail in builds:
            (t / 'signe_rescue_ota.h').write_text(text)
            subprocess.run(['cc', '-std=gnu11', '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-Wno-unused-variable',
                            '-Wno-unused-parameter', '-Wno-unused-const-variable', '-Wno-sign-compare',
                            '-DBR_PRODUCT=BR_PRODUCT_ID_FM1', '-DSIGNE_HOST=1', '-DDINGHY_HOST=1',
                            '-DFM1_MBOOT_RUNTIME_396=1', '-DFM1_DEVELOPMENT_DIAGNOSTICS=0',
                            '-DFM1_FAULT_RAM_CODE_CAPTURE_READ=0', '-I', str(t), '-I', str(fw), '-I', str(fw / 'src'),
                            '-I', str(fw / 'hal'), str(HERE / 'test_signe_rescue.c'), '-o', str(exe)], check=True, env=env)
            r = subprocess.run([str(exe)] + ([str(t)] if not must_fail else []), capture_output=True, text=True, env=env)
            if must_fail:
                if r.returncode != 1 or f'FAIL: {must_fail}' not in r.stdout:
                    print(r.stdout + r.stderr)
                    print(f'signe rescue: {name}: was not caught')
                    return 1
                print(f'caught {name}')
                continue
            print(r.stdout + r.stderr, end='')
            if args.out:
                args.out.mkdir(parents=True, exist_ok=True)
                for ppm in sorted(t.glob('*.ppm')):
                    png(ppm, args.out / (ppm.stem + '.png'))
            if r.returncode:
                return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
