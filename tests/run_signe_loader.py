# SPDX-License-Identifier: GPL-3.0-only
"""Local's update loader and package with the sample file, on the host."""
import os
import struct
import subprocess
import sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from signe.ambience.preserved import preserved_media  # noqa: E402
import fm1pkg_make, validate_package as vp   # noqa: E402

if os.environ.get('BR_HOST_TARGET') == 'smk37':
    print('Local runs on FM-1 only')
    raise SystemExit(0)
out = ROOT/'build/signe-test'
out.mkdir(parents=True, exist_ok=True)
subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-fsanitize=address,undefined',
                'tests/test_signe_media.c', '-o', str(out/'media')], cwd=ROOT, check=True)
subprocess.run([str(out/'media'), 'tools/signe/ambience/signe_ambience.bin'], cwd=ROOT, check=True)
samples = (ROOT/'tools/signe/ambience/signe_ambience.bin').read_bytes()
preserved = out/'preserved-media.bin'
preserved.write_bytes(preserved_media(samples))
subprocess.run([str(out/'media'), str(preserved), '--preserved'], cwd=ROOT, check=True)
head = (ROOT/'firmware/src/signe_ambience_map.h').read_text()
assert f'SG_AMB_ID 0x{struct.unpack("<I", samples[-12:-8])[0]:08x}u' in head
# A flash image with the real layout where the SDK files are absent: only the app area header is checked.
key = fm1pkg_make.KEY
flash = bytearray(bytes(range(256)) * (0x93000 // 256))


def enc(data, k=0xFFFF):
    return vp.decrypt(data, k)


blob = bytearray(34)
blob[:16] = bytes(range(16))
total = sum(blob[:16]) & 255
total = 0xAA if total >= 0xE0 else 0x55 if total <= 0x10 else total
for i in range(16):
    blob[16 + i] = blob[15 - i] ^ (total - 1 if key >> i & 1 else 0xFF)
struct.pack_into('<H', blob, 32, vp.crc(bytes(blob[:32])))
entry = struct.pack('<HIIBBH16s', 0, 0x200, 34, 0, 0, 1, b'isd_config.ini')
flash[32:64] = enc(struct.pack('<H', vp.crc(entry)) + entry)
flash[0x200:0x222] = blob
body = bytes(30)
flash[0x4000:0x4020] = enc(struct.pack('<H', vp.crc(body)) + body, key)
raw = fm1pkg_make.ufw(bytes(flash), b'\0'*600, 'FM-1_9679000', samples)
logical = b''.join(raw[i*48:i*48+47] for i in range(20)) + raw[960:]
assert logical.endswith(samples)
at = len(logical) - len(samples)
# Exercise the actual UFW reader and checksums, not a test parser.
ota = (ROOT/'firmware/src/ota.c').read_text()
def function(name):
    pos = ota.index(name)
    return ota[pos:ota.index('\n}',pos)+3]
(out/'loader-wire.h').write_text(
    ota[ota.index('static uint32_t ota_rd16('):ota.index('/* 8-to-7')] +
    function('static int ota_memeq(') + function('static int ota_ufw('))
(out/'loader-package.bin').write_bytes(logical)
subprocess.run(['cc', '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-I', str(out), '-fsanitize=address,undefined', '-DBR_PRODUCT=BR_PRODUCT_ID_FM1', '-DSIGNE_HOST=1', '-Ifirmware', '-Ifirmware/hal',
                'tests/test_signe_loader.c', '-o', str(out/'loader')], cwd=ROOT, check=True)
subprocess.run([str(out/'loader'), str(out/'loader-package.bin'), str(at), str(preserved)], check=True)
