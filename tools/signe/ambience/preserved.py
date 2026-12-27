# SPDX-License-Identifier: GPL-3.0-only
"""Independent reference for the LOCAL media layout that leaves page zero alone."""
import struct
import zlib


def preserved_media(source):
    assert len(source) == 0x31000
    result = bytearray(source)
    directory = len(source) - 16 - 18*16
    # Use only synthetic data for the reserved page. Never check in a backup.
    result[:256] = bytes.fromhex('55aaaa55') + bytes(range(234)) + bytes([255])*18

    def offset(address):
        return address - (0x93000 if address < 0x97000 else 0xad000)

    def entry(data, index):
        pos = directory + index*16
        address, length = struct.unpack_from('<I10xH', data, pos)
        start = offset(address)
        return start, start+length

    def place(start, indices, end):
        for index in indices:
            a, b = entry(source, index)
            struct.pack_into('<I', result, directory + index*16, start)
            result[offset(start):offset(start)+b-a] = source[a:b]
            start += b-a
        assert start <= end
        result[offset(start):offset(end)] = bytes([255])*(end-start)

    result[256:320] = bytes([255])*64
    place(0x93140, (13, 10), 0x96640)
    place(0xcec94, (6, 14), 0xd0e8a)
    place(0xdd700, (12,), 0xdded0)
    struct.pack_into('<I', result, len(result)-12, zlib.crc32(result[256:-16]))
    assert len(result) == len(source)
    ranges = []
    for k in range(18):
        a, b = entry(source, k)
        c, d = entry(result, k)
        assert c >= 320 and (d <= 0x4000 or c >= 0x4000) and d <= directory
        assert all(d <= lo or c >= hi for lo, hi in ranges)
        ranges.append((c, d))
        assert result[c:d] == source[a:b]
        pos = directory + 16*k
        assert result[pos+4:pos+16] == source[pos+4:pos+16]
    assert result[offset(0xd5da6):offset(0xdd700)] == source[offset(0xd5da6):offset(0xdd700)]
    # Do not introduce a false update record for older loaders.
    for end in range(4096, len(result)+1, 4096):
        assert result[end-250:end-248] != b'AT'
    return bytes(result)
