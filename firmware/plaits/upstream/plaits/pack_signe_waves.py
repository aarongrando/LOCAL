# SPDX-License-Identifier: GPL-3.0-only
"""Regenerate the random-access form of the stock Plaits wavetable."""
from pathlib import Path
import re
import struct
import zlib


def encode(samples):
    # Keep the first four samples verbatim. The signed third differences
    # integrate back to the original 16-bit signal, including wraparound.
    data = [s & 65535 for s in samples[:4]]
    widths = []
    payload = []
    for first in range(4, len(samples), 16):
        values = []
        for i in range(first, first + 16):
            v = samples[i] - 3*(samples[i-1] - samples[i-2]) - samples[i-3]
            values.append((v + 32768) % 65536 - 32768)
        bits = 1 + max((v if v >= 0 else ~v).bit_length() for v in values)
        widths.append(bits)
        mask = (1 << bits) - 1
        stream = sum((v & mask) << (i*bits) for i, v in enumerate(values))
        payload.extend((stream >> (16*i)) & 65535 for i in range(bits))
    data.extend(a + (b << 8) for a, b in zip(widths[::2], widths[1::2]))
    return data + payload


def array(name, data, bits=16):
    lines = [f'static const uint{bits}_t {name}[] = {{']
    for start in range(0, len(data), 12):
        lines.append('  ' + ', '.join(f'0x{v:0{bits//4}x}' for v in data[start:start+12]) + ',')
    return '\n'.join(lines + ['};', ''])


def main():
    here = Path(__file__).parent
    raw = (here/'resources.cc').read_text()
    text = raw.split('const int16_t wav_integrated_waves[] FM1_FAST_CONST = {')[1].split('};')[0]
    samples = list(map(int, re.findall(r'-?\d+', text)))
    crc = zlib.crc32(struct.pack('<25344h', *samples))
    if crc != 0x8e3e64cb:
        raise ValueError('unexpected Plaits wavetable')
    # Local uses x,y < 5, including all live controls and LFOs. Store
    # columns and rows 0..5 for both neighbours and the ramp from zero.
    # The fourth bank permutes all three stock banks. Preserve the old
    # first-bank aliases during that ramp, even before the first attack.
    def scattered(i):
        return i * 101 % 192

    original = {scattered(i) for i in range(64)}

    def source(w):
        return w + 64 if w < 64 and w not in original else w

    needed = set()
    for y in range(6):
        for x in range(6):
            i = 8*y + x
            needed.update((source(i), i+64, i+128, scattered(i)))

    slots = {w: i for i, w in enumerate(sorted(needed))}
    offsets = []
    data = []
    for w in slots:
        wave = samples[132*w:132*(w+1)]
        # The second half of many integrated waves is an exact reflection,
        # including the interpolation guards. Flag those rows in bit 15.
        mirrored = wave[68:] == wave[4:68][::-1]
        offsets.append(len(data) | (0x8000 if mirrored else 0))
        data.extend(encode(wave[:68] if mirrored else wave))
    offsets.append(len(data))

    # Out-of-profile addresses still decode to a valid, checked wave.
    # The firmware exercises each address during the boot check.
    ids = []
    heard = []
    for w in range(192):
        a = source(w)
        if a not in slots:
            a = 0
        ids.append(slots[a])
        heard.extend(samples[132*a:132*(a+1)])
    assert len(slots) <= 256 and len(data) < 32768
    print(f'{len(slots)} waves in {len(data)*2} bytes plus the two maps')
    print('UnpackWave CRC 0x%08x' % zlib.crc32(struct.pack('<25344h', *heard)))
    (here/'signe_waves.inc').write_text(
        '/* Generated from the stock Plaits waves by pack_signe_waves.py. */\n'
        + array('wave_slots', ids, 8) + array('wave_offsets', offsets) + array('wave_data', data))


if __name__ == '__main__':
    main()
