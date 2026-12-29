# SPDX-License-Identifier: GPL-3.0-only
"""LOCAL's bank keeps every recording, picture and letter of build 9386 byte for byte.

python3 tests/check_signe_bank.py [9386 bank]   Also compare directly with that file."""
from hashlib import sha256
from pathlib import Path
import re
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
MODELS, A, B, DIR, TAIL, END = 0x600, 0x1000, 0x4000, 0x30ed0, 0x30ff0, 0x31000
ASSETS = {'SOUND_MODELS': 0x900, 'ART_MODELS': 1184, 'ART_0': None, 'ART_1': None, 'ART_2': None,
          'ART_3': None, 'FONT_1': 384, 'FONT_2': 1020, 'FONT_3': 3425, 'TITLE': 3789}
# First 16 digits of SHA-256, from the bank in build 9386 (content af142780).
# A recording covers its encoded stream and the rest of its directory entry.
KEPT = {
    'RECORDING_0': '7fb2f3b5f155b7d8', 'RECORDING_1': '794432ead9fc0aa0', 'RECORDING_2': '2a79e407f30d2c41',
    'RECORDING_3': '16449082f10022b2', 'RECORDING_4': 'd7a97a822e7a7ff5', 'RECORDING_5': 'a5cce5e782e21492',
    'RECORDING_6': 'f10d79b190680271', 'RECORDING_7': 'f2382ab9b95ff3c5', 'RECORDING_8': '4966783b65d78de3',
    'RECORDING_9': '73758e6e1e7e5a03', 'RECORDING_10': '80d047f97eb903ba', 'RECORDING_11': 'd2180c49f672f1cd',
    'RECORDING_12': '280f0377b52018f8', 'RECORDING_13': '419e4ecc15d05c3c', 'RECORDING_14': '12d40b0ea8dcbd08',
    'RECORDING_15': 'fa5fe85e5e2f18a8', 'RECORDING_16': 'dafdb2b8f5c31074', 'RECORDING_17': 'e78d83fcd7d8eac7',
    'SOUND_MODELS': 'e43c0bfc6cde268a', 'ART_MODELS': '06f5669c903f6dac', 'ART_0': '9d825e02db9bd1c4',
    'ART_1': '02f448086025ddb2', 'ART_2': '44c24d8fd6728b1e', 'ART_3': 'd91476a70c2e122c',
    'FONT_1': '4c9064dc659d7f0a', 'FONT_2': 'ab3be336e2bf4bb8', 'FONT_3': 'c46edd6f8a360136',
    'TITLE': '664de78419810ab5',
}


def offset(at):
    return at - (0x92000 if at < 0x93000 else 0x93000 if at < 0x97000 else 0xad000)


def contents(bank, where):
    """Name -> (first byte, end, content), from the addresses alone."""
    found = {}
    for k in range(18):
        entry = bank[DIR+16*k:DIR+16*k+16]
        at, size = offset(struct.unpack_from('<I', entry)[0]), struct.unpack_from('<H', entry, 14)[0]
        found[f'RECORDING_{k}'] = at, at+size, entry[4:]+bank[at:at+size]
    starts = {name: offset(where[name]) for name in ASSETS}
    for name, size in ASSETS.items():
        at = starts[name]
        # The inlays run up to the next asset, including at most one byte of padding.
        end = at+size if size else min(n for n in starts.values() if n > at)
        data = bank[at:end]
        found[name] = at, end, data if size else data.rstrip(b'\xff')
    return found


def digests(found):
    return {name: sha256(data).hexdigest()[:16] for name, (_, _, data) in found.items()}


def check(bank, where):
    assert len(bank) == END == where['AMB_BYTES'] and where['MEDIA_BYTES'] == END-A
    found = contents(bank, where)
    changed = [name for name, digest in digests(found).items() if digest != KEPT[name]]
    assert not changed, f'Changed since 9386: {changed}'

    # Only the sound models leave the media, and each span keeps to its own flash.
    assert found['SOUND_MODELS'][:2] == (MODELS, MODELS+0x900) and where['SOUND_MODELS'] == 0x92600
    assert bank[:MODELS]+bank[MODELS+0x900:A] == b'\xff'*(A-0x900)
    end = {'A': A, 'B': B}
    for name, (lo, hi, _) in found.items():
        if name == 'SOUND_MODELS':
            continue
        side = 'A' if name in ('RECORDING_3', 'RECORDING_13', 'RECORDING_14') else 'B'
        assert end[side] <= lo <= end[side]+1 and hi <= (B if side == 'A' else DIR), name
        assert bank[end[side]:lo] in (b'', b'\xff')
        end[side] = hi
    assert set(bank[end['A']:B]+bank[end['B']:DIR]) <= {255}

    assert where['AMB_DIR'] == 0xb1000+DIR-B and where['AMB_TAIL'] == 0xb1000+TAIL-B
    assert bank[TAIL:] == b'SGAM'+struct.pack('<III', where['AMB_ID'], 18, where['AMB_DIR'])
    assert where['AMB_ID'] == zlib.crc32(bank[A:TAIL])
    assert where['AMB_CRC_A'] == zlib.crc32(bank[A:B]) and where['AMB_CRC_B'] == zlib.crc32(bank[B:TAIL])
    assert where['SOUND_MODELS_BYTES'] == 0x900
    assert where['SOUND_MODELS_CRC'] == zlib.crc32(bank[MODELS:MODELS+0x900])
    assert where['AMB_SOUND'] == 0xdfa1fc93
    # Older loaders must not mistake a sector for an update record.
    for sector in range(0x1000, END+1, 0x1000):
        assert bank[sector-250:sector-248] != b'AT'


def addresses(text):
    return {name: int(value, 16) for name, value in re.findall(r'#define SG_(\w+) (0x[0-9a-f]+)u', text)}


if __name__ == '__main__':
    bank = (ROOT/'tools/signe/ambience/signe_ambience.bin').read_bytes()
    where = addresses((ROOT/'firmware/src/signe_ambience_map.h').read_text())
    check(bank, where)
    if len(sys.argv) > 1:
        old = Path(sys.argv[1]).read_bytes()
        assert zlib.crc32(old[:-16]) == 0xaf142780, 'Expected the bank from build 9386'
        starts = dict(zip(ASSETS, (0xd5da6, 0xd66a6, 0xd6b46, 0xd7c50, 0xd8e18, 0xd9eec,
                                   0xdb48e, 0xdb60e, 0xdba0a, 0xdc76c)))
        before, now = contents(old, starts), contents(bank, where)
        assert all(before[name][2] == now[name][2] for name in KEPT)
    print('All 18 recordings, the sound models, art and lettering match build 9386')
