# SPDX-License-Identifier: GPL-3.0-only
"""Run the LOCAL updater on host flash. Optionally supply the build and 9386 return files."""
import argparse
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from signe.ambience.preserved import preserved_media  # noqa: E402
from signe.ambience.migration import previous_bank  # noqa: E402
import lz4blk  # noqa: E402
import fm1pkg_make as make, validate_package as vp  # noqa: E402

if os.environ.get('BR_HOST_TARGET') == 'smk37':
    print('Local runs on FM-1 only')
    raise SystemExit(0)


def logical(raw):
    return b''.join(raw[i * 48:i * 48 + 47] for i in range(20)) + raw[960:]


def program(identity):
    """Stand-in RAM program. Keep the wrapped file over the loader's 512-byte minimum."""
    mark = b'FELUCCA-LOADER-1' + (b'907!' if identity.startswith('ota-FM-1_907') else b'')
    return mark.ljust(64, b'\0') + identity.encode() + b'\0' + bytes(range(256)) + bytes(reversed(range(256)))


def ota(identity):
    """A stand-in loader in the real wrapper: outer head, inner head, LZ4 block"""
    image = program(identity)
    packed = lz4blk.compress(image)
    name = b'usb_hid_ota.bin\0'
    body = make.entry(vp.crc(image), len(image), 0x01C0A800, 0, 0, 0, name) + struct.pack('<II', len(packed), len(image)) + packed
    return make.entry(vp.crc(body), 32, len(body), 0x41, 0, 0, name) + body


def synthetic(bank):
    """A valid application header, a test body and production models."""
    flash = bytearray(bytes(range(256)) * (0x93000 // 256))
    flash[32:64] = vp.decrypt(make.entry(0, 0x200, 34, 0, 0, 1, 'isd_config.ini'))
    flash[0x200:0x222] = make.key_blob(make.KEY)
    body = bytes(30)
    flash[0x4000:0x4020] = vp.decrypt(struct.pack('<H', vp.crc(body)) + body, make.KEY)
    models, resources = make.split_bank(bank)
    flash[make.MODELS_AT:make.MODELS_AT+len(models)] = models
    make.sfc(flash, make.MODELS_AT, len(models), 0x4000, make.KEY)
    return make.ufw(bytes(flash), ota('ota-FM-1_906'), 'FM-1_9679000', resources=resources)


def run(out):
    def call(*args):
        subprocess.run(args, cwd=ROOT, check=True)

    flags = ['cc', '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined']
    hal = (ROOT/'firmware/hal/fm1_flash.h').read_text()
    start = hal.index('static void fl_plain_window_init(void)')
    (out/'media-window.h').write_text(hal[start:hal.index('\n}', start)+3])
    call(*flags, '-I', out, '-DBR_SIGNE=1', 'tests/test_signe_media.c', '-o', out/'media')
    call(out/'media', 'tools/signe/ambience/signe_ambience.bin')
    call(sys.executable, 'tools/signe/ambience/migration.py', '--check')
    bank = (ROOT/'tools/signe/ambience/signe_ambience.bin').read_bytes()
    old = previous_bank(bank)
    (out/'old').write_bytes(old)
    (out/'settings').write_bytes(preserved_media(old))
    (out/'split').write_bytes(bank)
    # Exercise the actual wire reader, not a test parser.
    source = (ROOT/'firmware/src/ota.c').read_text()

    def function(name):
        pos = source.index(name)
        return source[pos:source.index('\n}', pos)+3]

    (out/'loader-wire.h').write_text(
        source[source.index('static uint32_t ota_rd16('):source.index('/* 8-to-7')] +
        function('static int ota_memeq(') + function('static int ota_ufw(') +
        'static int stage_loader(const uint8_t *hdr, const uint8_t *b) {\n'
        '    uint32_t i, own, official = 0;\n' +
        source[source.index('    for (i = 0x48, own'):source.index('    if (official) {                    /* official loader')] +
        '    return 0;\n}\n')

    def exercise(raw, returning=False, previous=None):
        image = logical(raw)
        data = old if returning else bank[0x1000:]
        assert image.endswith(data)
        (out/'image').write_bytes(image)
        if previous:
            (out/'prior-flash').write_bytes(logical(previous)[0x400:0x93400])
        binary = out/('return' if returning else 'loader')
        call(*flags, '-Wno-unused-function', '-I', out, '-DBR_PRODUCT=BR_PRODUCT_ID_FM1', '-DSIGNE_HOST=1',
             '-Ifirmware', '-Ifirmware/hal', *(['-DLOCAL_RETURN_9386=1'] if returning else []),
             'tests/test_signe_loader.c', '-o', binary)
        call(binary, out/'image', str(len(image)-len(data)), out/'old', out/'settings', out/'split',
             *([out/'prior-flash'] if previous else []))

    new = args.real.read_bytes() if args.real else synthetic(bank)
    if args.real:
        assert vp.validate(new, bank=bank)['loader_identity'] == 'ota-FM-1_906'
    back = None
    if args.return_file:
        back = args.return_file.read_bytes()
    elif args.from_9386:
        import hashlib
        source = args.from_9386.read_bytes()
        assert hashlib.sha256(source).hexdigest() == '9ee828614d9603b84fa79d3744d1586d1c999f96332fc3e8613d2f79ccc4c1b4'
        assert vp.validate(source)['loader_identity'] == 'ota-FM-1_905'
        flash, media = logical(source)[0x400:0x93400], old
        assert logical(source).endswith(old)
        back = make.ufw(flash, ota('ota-FM-1_907'), 'FM-1_9679386', media)
    if back:
        assert vp.validate(back)['loader_identity'] == 'ota-FM-1_907'
    exercise(new, previous=back)
    if back:
        exercise(back, returning=True, previous=new)


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--real', type=Path, help='906 package for the new build')
choice = parser.add_mutually_exclusive_group()
choice.add_argument('--return-file', type=Path, help='complete 907 return package')
choice.add_argument('--from-9386', type=Path, help='original 9386 for a host-only return with a stand-in wrapper')
args = parser.parse_args()
with tempfile.TemporaryDirectory() as temp:
    run(Path(temp))
