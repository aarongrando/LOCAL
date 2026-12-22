# SPDX-License-Identifier: GPL-3.0-only
"""Keep the DX patches of the second bank that the fixed instruments load."""
from pathlib import Path
import re

KEEP = (0, 1, 3, 6, 9)


def main():
    here = Path(__file__).parent
    text = (here/'resources.cc').read_text().split('const uint8_t syx_bank_1[] = {')[1].split('};')[0]
    bank = list(map(int, re.findall(r'\d+', text)))
    assert len(bank) == 4096
    out = ['/* Generated from syx_bank_1 by pack_signe_patches.py. Another number gives',
           ' * the nearest kept patch below it. */',
           'static const uint8_t signe_patch[] = {' + ', '.join(
               str(sum(k <= i for k in KEEP) - 1) for i in range(32)) + '};',
           'static const uint8_t signe_patches[] = {']
    for k in KEEP:
        for at in range(128*k, 128*k + 128, 16):
            out.append('  ' + ', '.join(map(str, bank[at:at+16])) + ',')
    (here/'signe_patches.inc').write_text('\n'.join(out + ['};', '']))


if __name__ == '__main__':
    main()
