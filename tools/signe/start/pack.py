# SPDX-License-Identifier: GPL-3.0-only
"""Pack Local's title (title.png) into firmware/gen/signe_title.inc.
Run from any directory. Needs Python only.

Each pixel is first guessed from its neighbours: left, above, and the two
above it on the diagonals. A wrong guess spells out the colour, most common
first. Every yes or no goes through an adaptive range coder. The decoder is
sa_cover_open() in firmware/src/signe_cover.h. Both must learn alike."""
import struct
import sys
import zlib
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / 'firmware/gen/signe_title.inc'
LEFT, TOP = 35, 10      # where the title stands on the 240 x 240 screen
FLAGS, TREE = 1024, 8192


def read_png(path):
    """(width, height, [(r, g, b, a)]) of an 8-bit RGBA PNG"""
    data = Path(path).read_bytes()
    at, body, head = 8, b'', None
    while at < len(data):
        size, kind = struct.unpack_from('>I4s', data, at)
        chunk = data[at + 8:at + 8 + size]
        head = struct.unpack('>IIBBBBB', chunk) if kind == b'IHDR' else head
        body += chunk if kind == b'IDAT' else b''
        at += size + 12
    w, h = head[:2]
    if head[2:] != (8, 6, 0, 0, 0):
        raise ValueError('expected an 8-bit RGBA PNG')
    raw, rows, last = zlib.decompress(body), [], bytes(4 * w)
    for y in range(h):
        kind, line = raw[y * (4 * w + 1)], bytearray(raw[y * (4 * w + 1) + 1:(y + 1) * (4 * w + 1)])
        for i in range(4 * w):
            a, b, c = line[i - 4] if i > 3 else 0, last[i], last[i - 4] if i > 3 else 0
            p = a + b - c
            near = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            line[i] = (line[i] + (0, a, b, (a + b) // 2, near)[kind]) & 255
        rows += [tuple(line[i:i + 4]) for i in range(0, 4 * w, 4)]
        last = bytes(line)
    return w, h, rows


def load():
    """(width, height, inks, pixels): 0 is clear, n is the ink n-1 in RGB565"""
    w, h, rgba = read_png(HERE / 'title.png')
    if {p[3] for p in rgba} - {0, 255}:
        raise ValueError('the title is either clear or solid')
    solid = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 if a else None for r, g, b, a in rgba]
    count = Counter(p for p in solid if p is not None)
    inks = sorted(count, key=lambda c: (-count[c], c))
    place = {c: i + 1 for i, c in enumerate(inks)}
    return w, h, inks, [place[p] if p is not None else 0 for p in solid]


class Odds:
    """12 bits of likelihood that the next answer is yes, 4 bits of how often it was asked"""
    def __init__(self):
        self.table = [2048 << 4] * (FLAGS + TREE)

    def learn(self, i, bit):
        p, n = self.table[i] >> 4, self.table[i] & 15
        n += n < 4
        p += -(p >> n) if bit else (4096 - p) >> n
        self.table[i] = min(max(p, 31), 4065) << 4 | n


class Encoder(Odds):
    def __init__(self):
        super().__init__()
        self.low, self.range, self.out, self.held, self.cache = 0, 0xffffffff, bytearray(), 0, None

    def code(self, i, bit):
        bound = (self.range >> 12) * (self.table[i] >> 4)
        if bit:
            self.low += bound
            self.range -= bound
        else:
            self.range = bound
        self.learn(i, bit)
        if self.range < 1 << 24:
            self.range <<= 8
            self.shift()

    def shift(self):
        if self.low < 0xff000000 or self.low >> 32:
            if self.cache is not None:
                self.out.append(self.cache + (self.low >> 32) & 255)
            self.out += bytes([(255 + (self.low >> 32)) & 255]) * self.held
            self.held, self.cache = 0, self.low >> 24 & 255
        else:
            self.held += 1
        self.low = (self.low & 0xffffff) << 8

    def close(self):
        for _ in range(5):
            self.shift()
        while not self.out[-1]:
            self.out.pop()
        return bytes(self.out)


class Decoder(Odds):
    def __init__(self, data):
        super().__init__()
        self.data, self.at, self.range = data + bytes(8), 4, 0xffffffff
        self.value = int.from_bytes(data[:4], 'big')

    def code(self, i, _=None):
        bound = (self.range >> 12) * (self.table[i] >> 4)
        bit = self.value >= bound
        if bit:
            self.value -= bound
            self.range -= bound
        else:
            self.range = bound
        self.learn(i, bit)
        if self.range < 1 << 24:
            self.range <<= 8
            self.value = self.value << 8 | self.data[self.at]
            self.at += 1
        return int(bit)


def walk(w, h, coder, pixels=None):
    """Code pixels, or decode them when there are none"""
    stride = w + 4
    seen = [0] * (stride * (h + 2))
    for y in range(h):
        for x in range(w):
            at = (y + 2) * stride + x + 2
            a, b = seen[at - 1], seen[at - stride]
            guess = a, b, seen[at - stride - 1], seen[at - stride + 1]
            # Clear and outline (0 and 1) are long runs. Separate those
            # edges from colour inside a letter. For a miss, use the
            # pixel above to predict the next ink in the vertical stroke.
            same = ((a == b) | (a == guess[2]) << 1 | (b == guess[2]) << 2 | (b == guess[3]) << 3 |
                    (a == seen[at - 2]) << 4 | (b == seen[at - 2 * stride]) << 5 |
                    (a < 2) << 6 | (b < 2) << 7)
            v = pixels[y * w + x] if pixels else None
            for k, g in enumerate(guess):
                if g not in guess[:k] and not coder.code(4 * same + k, v != g):
                    v = g
                    break
            else:
                n = 1
                while n < 256:
                    n = 2 * n + coder.code(FLAGS + (n + 300 * b) % TREE, v >> 7 - n.bit_length() + 1 & 1
                                           if pixels else 0)
                v = n - 256
            seen[at] = v
    return [seen[(y + 2) * stride + x + 2] for y in range(h) for x in range(w)]


def pack(w, h, pixels):
    class Tee(Encoder):
        def code(self, i, bit):
            super().code(i, int(bit))
            return int(bit)
    coder = Tee()
    if walk(w, h, coder, pixels) != pixels:
        raise ValueError('the walk lost its place')
    data = coder.close()
    decoder = Decoder(data)
    if walk(w, h, decoder) != pixels:
        raise ValueError('the title does not come back')
    return data + bytes(max(0, decoder.at - len(data)))     # the decoder reads this far


def lines(values, form, n):
    return ['    ' + ','.join(form % v for v in values[i:i + n]) + ',' for i in range(0, len(values), n)]


def text():
    w, h, inks, pixels = load()
    data = pack(w, h, pixels)
    return '\n'.join(
        ['/* SPDX-License-Identifier: GPL-3.0-only */',
         '/* Written by tools/signe/start/pack.py from title.png. */',
         'enum { SA_LOGO_X=%d, SA_LOGO_Y=%d, SA_LOGO_W=%d, SA_LOGO_H=%d, SA_LOGO_INKS=%d };' %
         (LEFT, TOP, w, h, len(inks)),
         'static const uint16_t sa_logo_ink[]={'] + lines(inks, '0x%04x', 14) +
        ['};', 'static const uint8_t sa_logo[]={'] + lines(data, '%d', 26) + ['};', '']), len(inks), len(data)


if __name__ == '__main__':
    body, inks, size = text()
    if '--check' in sys.argv:
        if OUT.read_text() != body:
            raise SystemExit('signe_title.inc is not the packed title.png')
        for screen in sys.argv[2:]:         # 240 x 240 in RGB565, as drawn by the firmware
            w, h, colours, pixels = load()
            seen = struct.unpack('<57600H', Path(screen).read_bytes())
            for i, n in enumerate(pixels):
                if n and seen[240 * (TOP + i // w) + LEFT + i % w] != colours[n - 1]:
                    raise SystemExit('the title differs at %d, %d' % (i % w, i // w))
    else:
        OUT.write_text(body)
    print('%d inks and %d bytes of title, %d in all' % (inks, size, 2 * inks + size))
