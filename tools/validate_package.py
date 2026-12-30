#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Independently inspect an FM-1 or SMK-37 Pro package, its flash image and its RAM loader.

The package identity selects the product: "FM-1_<digits>" or "SMK-37 Pro_<digits>"
(SMK-37: app slot 0x97400, flash 0x9D000, V016 region table, JAMESOS-K loader).

Uses Python's CRC implementation and a bounds-checked LZ4 decoder, rather than
round-tripping the packer's own parsing code. Never opens a MIDI port.
"""
from __future__ import annotations

import argparse
import binascii
import hashlib
import json
import re
import struct
from pathlib import Path

APP_SLOT = 0x8DFBC
FLASH_SIZE = 0x93000
SDK_HASHES = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}
# M-VAVE FM1 Open revision 4c7496daac04a95ff10d1afdcc8f9ead2dbabc41,
# sdk/tools/pack/uboot.boot. The package stores its banks encoded; the JLFS
# content CRC is calculated on this decoded file, not the encoded bytes.
MVAVE_BOOT_SHA256 = "b88747cb72afc554d6ca078594a89f4fdcea5a74d26345b633f8e2524e7e3415"
# m-bootloader for the FM-1 (github.com/jvitkauskas/m-bootloader, MIT), the release file fm1-uboot.boot by its
# SHA256SUMS. Accepted only in a whole-flash FM-1 package carried by the maker's update loader: the package
# that moves a unit from the stock boot area to m-bootloader. Such a package must declare its VM region
# "keep" (option 0x81): with 0x80 the maker's loader erases 0x93000-0xE7FFF, the project store included.
MBOOT_FM1_SHA256 = {
    "ea52dcec2658904c26fb3c9204dfa9437f094fbce341e0184af583954151e02d": "3.0-cd3eecf",
}
# The same release's smk37-uboot.boot, by the same SHA256SUMS: accepted only in a whole-flash SMK-37 package
# carried by the maker's loader. The SMK-37 region table is pinned below with its VM region marked keep.
MBOOT_SMK37_SHA256 = {
    "29e4df85df53bb8dc9b9e85e245cd1cda7a83e87604ec7de3d3c4ae4d8ed44d8": "3.0-cd3eecf",
}
MBOOT_SHA256 = {**MBOOT_FM1_SHA256, **MBOOT_SMK37_SHA256}
MVAVE_V15_OTA_SHA256 = "ef1f2db89b011fa53e71df363f0122de0ea896618c53fb53e8da676322004541"
# LOCAL since ota-FM-1_906: two resources with their flash addresses, and the sound models at the end
# of the flash image. Written out here rather than imported, so a packer error cannot agree with itself.
LOCAL_FILES = (("ambience-a.bin", 0x94000, 0x3000), ("ambience-b.bin", 0xB1000, 0x2D000))
LOCAL_MODELS, LOCAL_MODELS_END = 0x92600, 0x92F00
LOCAL_DIR, LOCAL_ITEMS = 0xDDED0, 18
# ota-FM-1_907 only takes a unit back to LOCAL 9386: these exact files of the released package.
RETURN_IDENTITY = "FM-1_9679386"
RETURN_FLASH_SHA256 = "d92da378c8ec6334745610d36a9d2393b20676480adf498c2aa1189e5a9d6365"
RETURN_SAMPLES_SHA256 = "a6e0eace291e58b599bbc434d4e96223b2ed15334ab9f8e9cbe7309862afee8d"


def require(test, message):
    if not test:
        raise ValueError(message)


def crc(data):
    return binascii.crc_hqx(data, 0)


def decrypt(data, key=0xFFFF):
    result = bytearray()
    for value in data:
        result.append(value ^ (key & 255))
        key = ((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xFFFF
    return bytes(result)


def cut(data, offset, size, label):
    require(offset >= 0 and size >= 0 and offset + size <= len(data), f"{label}: outside image")
    return data[offset:offset + size]


def jlfs(data, offset, label):
    raw = cut(data, offset, 32, label)
    require(crc(raw[2:]) == struct.unpack_from("<H", raw)[0], f"{label}: header CRC")
    _, dcrc, position, size, flags, reserved, index, name = struct.unpack("<HHIIBBH16s", raw)
    return dict(crc=dcrc, offset=position, size=size, flags=flags, reserved=reserved,
                index=index, name=name.split(b"\0")[0].decode("ascii"))


def file_data(data, entry, label):
    result = cut(data, entry["offset"], entry["size"], label)
    require(crc(result) == entry["crc"], f"{label}: content CRC")
    return result


def boot_data(data, entry):
    encoded = cut(data, entry["offset"], entry["size"], "SDK bootloader")
    if crc(encoded) == entry["crc"]:
        return encoded
    # Manufacturer format: each 16-byte bank header and its payload use the
    # same reset cipher. Decode and validate every bank before trusting the
    # outer CRC or accepting a known vendor hash.
    require(len(encoded) >= 16, "SDK bootloader: missing bank header")
    first = decrypt(encoded[:16])
    count = struct.unpack_from("<H", first)[0]
    require(1 <= count <= len(encoded) // 16, "SDK bootloader: invalid bank count")
    plain = bytearray(encoded)
    previous = count * 16
    for i in range(count):
        off = i * 16
        header = decrypt(encoded[off:off + 16])
        require(crc(header[:14]) == struct.unpack_from("<H", header, 14)[0], "SDK bootloader: bank header CRC")
        length = struct.unpack_from("<H", header, 2)[0]
        start = struct.unpack_from("<i", header, 8)[0]
        require(length > 0 and start >= previous and start + length <= len(encoded), "SDK bootloader: bank bounds")
        payload = decrypt(encoded[start:start + length])
        require(crc(payload) == struct.unpack_from("<H", header, 12)[0], "SDK bootloader: bank content CRC")
        plain[off:off + 16] = header
        plain[start:start + length] = payload
        previous = start + length
    require(crc(plain) == entry["crc"], "SDK bootloader: decoded content CRC")
    require(hashlib.sha256(plain).hexdigest() in (MVAVE_BOOT_SHA256, *MBOOT_SHA256),
            "SDK bootloader: unrecognized decoded bytes")
    return bytes(plain)


def lz4_block(raw, expected, prefix=b""):
    out = bytearray(prefix[-65535:])
    prefix_len = len(out)
    pos = 0
    while pos < len(raw):
        token = raw[pos]
        pos += 1
        literal = token >> 4
        if literal == 15:
            while True:
                require(pos < len(raw), "LZ4: truncated literal length")
                count = raw[pos]; pos += 1; literal += count
                if count != 255: break
        out += cut(raw, pos, literal, "LZ4 literals")
        pos += literal
        require(len(out) - prefix_len <= expected, "LZ4: expanded past output block")
        if pos == len(raw): break
        require(pos + 2 <= len(raw), "LZ4: truncated offset")
        distance = raw[pos] | raw[pos + 1] << 8
        pos += 2
        require(0 < distance <= len(out), "LZ4: invalid match offset")
        match = (token & 15) + 4
        if (token & 15) == 15:
            while True:
                require(pos < len(raw), "LZ4: truncated match length")
                count = raw[pos]; pos += 1; match += count
                if count != 255: break
        require(len(out) - prefix_len + match <= expected, "LZ4: match expands past output block")
        for _ in range(match): out.append(out[-distance])
    require(pos == len(raw) and len(out) - prefix_len == expected, "LZ4: wrong output length")
    return bytes(out[prefix_len:])


def loader_identity(image, *, smk37=False):
    """Read the updater's own identity, independent of the app's identity.

    Read the exact identity from the packaged updater. Its version may differ
    from both the app identity and previously installed updater versions.
    """
    pattern = rb"ota-SMK-37 Pro_[0-9]+\x00" if smk37 else rb"ota-FM-1_[0-9]+\x00"
    identities = set(re.findall(pattern, image))
    require(len(identities) == 1, "missing or ambiguous RAM update-loader identity")
    identity = identities.pop()[:-1].decode("ascii")
    require(len(identity) <= 27, "RAM update-loader identity exceeds handshake field")
    return identity


def no_update_record(samples):
    require(all(samples[i - 0xFA:i - 0xF8] != b"AT" for i in range(0x1000, len(samples) + 1, 0x1000)),
            "sample file could read as an update record")


def local_resources(files):
    """Check LOCAL's two resources and their directory. -> (joined bytes, ID)"""
    for name, _, size in LOCAL_FILES:
        require(len(files[name]) == size, f"{name}: wrong length")
        no_update_record(files[name])
    samples = b"".join(files[name] for name, _, _ in LOCAL_FILES)
    magic, ident, items, directory_at = struct.unpack("<4sIII", samples[-16:])
    require(magic == b"SGAM" and ident == binascii.crc32(samples[:-16]) and
            (items, directory_at) == (LOCAL_ITEMS, LOCAL_DIR), "sample file contents")
    # Recordings keep their order inside each region, never overlap and never cross out of it.
    ends = [at for _, at, _ in LOCAL_FILES]
    limits = [ends[0] + LOCAL_FILES[0][2], LOCAL_DIR]
    for i in range(items):
        at, count, step, _, index, loop, size = struct.unpack_from("<IIHhBBH", samples, len(samples) - 16 - 16 * (items - i))
        side = int(at >= LOCAL_FILES[1][1])
        require(ends[side] <= at and size > 3 and at + size <= limits[side], f"recording {i}: outside its region or out of order")
        require(count and step and index <= 88 and loop <= 1, f"recording {i}: invalid directory entry")
        ends[side] = at + size
    return samples, ident


def local_models(flash, area, end):
    """Check the sound models and the blank flash around them. area is flash from 0x4000, decrypted."""
    models = bytes(area[LOCAL_MODELS - 0x4000:LOCAL_MODELS_END - 0x4000])
    require(0x4000 + end <= LOCAL_MODELS, "sound models overlap the SDK files")
    require(set(flash[0x4000 + end:LOCAL_MODELS] + flash[LOCAL_MODELS_END:]) <= {255},
            "unexpected data around the sound models")
    # 64 contexts for each recording choose one of 72 rows. A row holds 16 rising bounds ending at 255.
    lookup, rows = models[:LOCAL_ITEMS * 64], models[LOCAL_ITEMS * 64:]
    require(max(lookup) < len(rows) // 16, "sound models: lookup outside the table")
    for i in range(0, len(rows), 16):
        row = rows[i:i + 16]
        require(row[15] == 255 and all(a <= b for a, b in zip(row, row[1:])), "sound models: invalid row")
    return models


def local_return(identity, logical, directory, files):
    """Check the package that returns a unit to 9386: its identity, both files and the exact layout"""
    require(list(files) == ["flash.bin", "ota.bin", "ambience.bin"], "the 907 loader requires the three files of LOCAL 9386")
    require(identity == RETURN_IDENTITY, "the 907 loader only returns to LOCAL 9386: wrong package identity")
    require(hashlib.sha256(files["flash.bin"]).hexdigest() == RETURN_FLASH_SHA256,
            "the 907 loader only returns to LOCAL 9386: wrong flash image")
    require(hashlib.sha256(files["ambience.bin"]).hexdigest() == RETURN_SAMPLES_SHA256,
            "the 907 loader only returns to LOCAL 9386: wrong sample file")
    end = 1024
    for i, (name, payload) in enumerate(files.items()):
        entry = decrypt(directory[i * 80:(i + 1) * 80])
        offset = struct.unpack_from("<I", entry, 8)[0]
        require(entry[20:] == bytes(44) + name.encode().ljust(16, b"\0"), f"{name}: unexpected directory entry")
        require(offset == (end + 255) & ~255 and set(logical[end:offset]) <= {255}, f"{name}: out of order or data before it")
        end = offset + len(payload)
    require(end == len(logical), "data after the last package file")


def validate(raw, app=None, loader=None, expected_identity=None, bank=None):
    """bank: LOCAL's host bank, to compare with every byte of it in the package"""
    require(len(raw) >= 1044, "package is too short")
    chars, ended = [], False
    logical = bytearray()
    for index in range(20):
        block = raw[index * 48:(index + 1) * 48]
        logical += block[:47]
        if block[47] == 0x7D: ended = True
        else:
            require(not ended, "identity has a gap")
            chars.append(chr((block[47] - index - 1) & 255))
    identity = "".join(chars)
    smk37 = bool(re.fullmatch(r"SMK-37 Pro_[0-9]+", identity))
    require(smk37 or re.fullmatch(r"FM-1_[0-9]+", identity), "unrecognized package identity")
    flash_size, app_slot = (0x9D000, 0x97400) if smk37 else (FLASH_SIZE, APP_SLOT)
    if expected_identity: require(identity == expected_identity, "unexpected package identity")
    logical += raw[960:]
    header = decrypt(logical[:64])
    require(crc(header[2:]) == struct.unpack_from("<H", header)[0], "package header CRC")
    total, count = struct.unpack_from("<IH", header, 4)
    require(total == len(logical), "package length differs from header")
    require((count == 2 or count in (3, 4) and not smk37) and header[16:22] == b"AC791N", "wrong chip or file count")
    directory = cut(logical, 64, count * 80, "package directory")
    require(crc(directory) == struct.unpack_from("<H", header, 2)[0], "package directory CRC")
    expected = [(0, 0, 0, "flash.bin"), (100, 1, 0, "ota.bin"), (101, 2, 0, "ambience.bin")]
    if count == 4:
        expected[2:] = [(101, 2 + i, 0, name) for i, (name, _, _) in enumerate(LOCAL_FILES)]
    files, intervals = {}, []
    for i in range(count):
        entry = decrypt(directory[i * 80:(i + 1) * 80])
        kind, index, checksum, reserved, offset, length, aligned = struct.unpack_from("<HHHHIII", entry)
        name = entry[64:80].split(b"\0")[0].decode("ascii")
        require((kind, index, reserved, name) == expected[i], "unexpected package file")
        if count == 4:
            address = LOCAL_FILES[i - 2][1] if i > 1 else 0
            require(entry[20:] == struct.pack("<I", address) + bytes(40) + name.encode().ljust(16, b"\0"),
                    f"{name}: wrong flash address or directory entry")
            previous = intervals[-1][1] if intervals else 1024
            require(offset == (previous + 255) & ~255 and set(logical[previous:offset]) <= {255},
                    f"{name}: out of order or data before it")
        require(offset >= 1024 and offset % 256 == 0 and length > 0, f"{name}: invalid extent")
        require(aligned == (length + 31) & ~31, f"{name}: invalid alignment length")
        payload = cut(logical, offset, length, name)
        require(crc(payload) == checksum, f"{name}: payload CRC")
        for start, stop in intervals:
            require(offset >= stop or offset + length <= start, "overlapping package files")
        intervals.append((offset, offset + length)); files[name] = payload
    require(count != 4 or intervals[-1][1] == total, "data after the last package file")
    # Logical bytes 224 (end of the file directory) up to the first file: no checksum covers them
    # and the device never reads them; every package the tools produced has 0xFF there.
    first = min(start for start, _ in intervals)
    require(logical[64 + count * 80:first] == b"\xff" * (first - 64 - count * 80),
            "padding between the file directory and the first file is not 0xFF")
    flash, ota, samples = files["flash.bin"], files["ota.bin"], files.get("ambience.bin")
    if count == 4:
        samples, ident = local_resources(files)
    elif samples is not None:
        # Local's samples fill 0x93000-0x96FFF and 0xB1000-0xDDFFF, around the project area.
        require(len(samples) == 0x31000, "sample file has wrong length")
        magic, ident, _, directory_at = struct.unpack("<4sIII", samples[-16:])
        require(magic == b"SGAM" and ident == binascii.crc32(samples[:-16]) and 0xB1000 <= directory_at < 0xDE000,
                "sample file contents")
        require(samples[:0x600] != b"\xff" * 0x600, "bank for addressed resources packed as one sample file")
        no_update_record(samples)
    require(len(flash) == flash_size, "flash image has wrong length")
    plain_header = b"".join(decrypt(flash[i:i + 32]) for i in range(0, 160, 32))
    require(crc(plain_header[2:32]) == struct.unpack_from("<H", plain_header)[0], "flash header CRC")
    top = [jlfs(plain_header, i, "flash directory") for i in range(32, 160, 32)]
    require([e["name"] for e in top] == ["uboot.boot", "isd_config.ini", "app_dir_head", "key_mac"],
            "wrong flash directory")
    spl = boot_data(flash, top[0])
    isd = file_data(flash, top[1], "chip key blob")
    require(len(isd) >= 34 and crc(isd[:32]) == struct.unpack_from("<H", isd, 32)[0], "chip key CRC")
    threshold = sum(isd[:16]) & 255
    threshold = 0xAA if threshold >= 0xE0 else 0x55 if threshold <= 0x10 else threshold
    key = sum(1 << i for i in range(16) if (isd[16 + i] ^ isd[15 - i]) < threshold)
    require(key == 0x980F, "unexpected FM-1 chip key")
    area = bytearray()
    for i in range(0x4000, len(flash), 32):
        area += decrypt(flash[i:i + 32], key ^ ((i - 0x4000) >> 2))
    area_header = jlfs(area, 0, "application area")
    require(area_header["name"] == "app_area_head" and area_header["offset"] == 0x02000120,
            "wrong XIP application address")
    end = area_header["size"]
    require(end >= 0x120 and end <= len(area), "application area extent")
    require(crc(area[32:end]) == area_header["crc"], "application area body CRC")
    names = ["app.bin", "cfg_tool.bin", "VM", "PRCT", "BTIF"]
    names += ["USRTRIM", "USRFLASH", "USR"] if smk37 else ["USR"]
    entries = [jlfs(area, 32 + i * 32, "application directory") for i in range(len(names))]
    require([e["name"] for e in entries] == names, "wrong application directory")
    if smk37:
        regions = [
            (0x9D000, 0x23000, 0x12, 0x81, 0),
            (0x00000, 0x9D000, 0x92, 0x82, 0),
            (0xC0000, 0x01000, 0x92, 0x82, 0),
            (0xC1000, 0x01000, 0x92, 0x81, 0),
            (0xC2000, 0x29000, 0x92, 0x81, 0),
            (0xF4000, 0x0A000, 0x92, 0x81, 1),
        ]
        require([tuple(e[key] for key in ("offset", "size", "flags", "reserved", "index"))
                 for e in entries[2:]] == regions, "incorrect SMK-37 flash region table")
    application = file_data(area, entries[0], "application")
    require(entries[0]["offset"] == 0x120 and len(application) == app_slot, "application slot extent")
    require(application[:4] == bytes.fromhex("04818000"), "wrong FM-1 entry stub")
    if app is not None:
        require(len(app) <= app_slot and application[:len(app)] == app, "packaged application differs from ELF image")
        require(application[len(app):] == b"\xff" * (app_slot - len(app)), "non-padding data after application")
    cfg_tool = file_data(area, entries[1], "SDK config tool")
    cfg_header = jlfs(area, end, "SDK config directory")
    require(cfg_header["name"] == "cfg" and cfg_header["offset"] == 32, "wrong SDK config directory")
    cfg_body = cut(area, end + 32, cfg_header["size"] - 32, "SDK config body")
    require(crc(cfg_body) == cfg_header["crc"], "SDK config directory body CRC")
    eq_entry = jlfs(area, end + 32, "EQ configuration")
    require(eq_entry["name"] == "eq_cfg_hw.bin" and eq_entry["offset"] == 64, "wrong EQ configuration")
    eq = cut(area, end + eq_entry["offset"], eq_entry["size"], "EQ configuration bytes")
    require(crc(eq) == eq_entry["crc"], "EQ configuration content CRC")
    for name, payload in (("uboot.boot", spl), ("cfg_tool.bin", cfg_tool), ("cfg/eq_cfg_hw.bin", eq)):
        digest = hashlib.sha256(payload).hexdigest()
        require(digest == SDK_HASHES[name] or (name == "uboot.boot" and digest in (MVAVE_BOOT_SHA256, *MBOOT_SHA256)),
                f"SDK {name}: unrecognized bytes")
    models = local_models(flash, area, end + cfg_header["size"]) if count == 4 else None
    mboot = hashlib.sha256(spl).hexdigest() in MBOOT_SHA256
    outer, inner = jlfs(ota, 0, "OTA outer header"), jlfs(ota, 32, "OTA inner header")
    require(outer["name"] == inner["name"] == "usb_hid_ota.bin", "wrong OTA program name")
    require(outer["offset"] == 32 and outer["size"] == len(ota) - 32, "OTA body extent")
    require(outer["flags"] == 0x41 and outer["size"] <= 0x4E00, "OTA loader buffer/type limit")
    require(crc(ota[32:]) == outer["crc"], "OTA body CRC")
    # The inner loader header reuses JLFS fields as (program length, RAM address).
    require(inner["size"] == 0x01C0A800 and 0 < inner["offset"] <= 0x14000, "OTA load address/length")
    expanded, pos = bytearray(), 64
    while pos < len(ota):
        packed, unpacked = struct.unpack("<II", cut(ota, pos, 8, "OTA LZ4 block header")); pos += 8
        require(0 < packed <= 4096 and 0 < unpacked <= 4096, "OTA LZ4 block extent")
        expanded += lz4_block(cut(ota, pos, packed, "OTA LZ4 block"), unpacked, expanded); pos += packed
    require(len(expanded) == inner["offset"] and crc(expanded) == inner["crc"], "expanded OTA image CRC/length")
    # The SMK-37 family's stock update loader is byte-identical to the FM-1 V15 vendor loader. A JamesOS-K
    # from-stock package carries it, like the FM-1 from-V15 package; it writes the whole flash including the boot area.
    vendor_ota = hashlib.sha256(ota).hexdigest() == MVAVE_V15_OTA_SHA256
    require(vendor_ota or b"FELUCCA-LOADER-1" in expanded, "unknown RAM update-loader protocol")
    if mboot:
        require(vendor_ota, "m-bootloader boot area outside a package carried by the maker's loader")
        require(hashlib.sha256(spl).hexdigest() in (MBOOT_SMK37_SHA256 if smk37 else MBOOT_FM1_SHA256),
                "m-bootloader of the other product")
        # VM option 0x81, "keep": the package for a unit on JamesOS 1.0b, whose projects must survive. 0x80, FM-1 only:
        # M-VAVE's loader erases 0x93000-0xE7FFF, the project store included. That is the package for an FM-1 on
        # M-VAVE's V16 firmware, whose larger image leaves its own code in the store; it is reported with V16's
        # loader name, so an installer that waits for the exact loader never writes it to another unit.
        clears_vm = entries[2]["reserved"] == 0x80 and not smk37
        require(entries[2]["reserved"] == 0x81 or clears_vm, "m-bootloader move package would erase the project store (VM option is not 0x81)")
    else:
        clears_vm = False
    # Only the bank-first updaters can publish a complete LOCAL. App-only
    # loaders and earlier LOCAL loaders both used the 904 identity.
    # 905 writes one sample file, 906 and 908 the two addressed resources. 907 returns a 906 unit to 9386.
    split = any(name in expanded for name in (b"ota-FM-1_906\x00", b"ota-FM-1_908\x00"))
    require(split == (count == 4), "LOCAL's addressed resources and the 906 or 908 loader require each other")
    local = b"ota-FM-1_905\x00" in expanded
    back = b"ota-FM-1_907\x00" in expanded
    if back:
        require(b"FELUCCA-LOADER-1907!" in ota[0x48:0x48+68], "return loader missing its staging mark")
        local_return(identity, logical, directory, files)
    require((local or back) == (count == 3), "LOCAL requires both the 905 loader and its complete media file")
    if local or split or back:
        require(not smk37 and not vendor_ota and not clears_vm, "wrong target for LOCAL")
        require(application.find(struct.pack("<I", ident)) >= 0, "samples of another build")
    if split:
        # The ID covers the resources only. Whichever program checks the sound models carries their CRC.
        mark = struct.pack("<I", binascii.crc32(models))
        require(mark in application or mark in expanded, "sound models of another build")
    if bank is not None:
        require(samples is not None, "package has no samples")
        carried = b"\xff" * 0x600 + models + b"\xff" * 0x100 + samples if split else samples
        require(carried == bank, "packaged samples differ from the bank")
    if smk37 and not vendor_ota:
        require(b"FELUCCA-LOADER-1JAMESOS-K-SMK37!" in expanded[:64], "wrong SMK-37 loader")
    if loader is not None: require(bytes(expanded) == loader, "packaged loader differs from built RAM program")
    return {"identity": identity, "size": len(raw), "sha256": hashlib.sha256(raw).hexdigest(),
            "clears_vm": clears_vm,
            "loader_identity": ("ota-SMK-37 family stock loader" if smk37 else "ota-FM-1_016" if clears_vm else "ota-FM-1_015") if vendor_ota else loader_identity(expanded, smk37=smk37),
            "loader_identity_source": "pinned V15 loader; hardware-observed" if vendor_ota else "embedded loader string",
            "app_slot": app_slot, "app_bytes": len(app) if app is not None else None,
            "ota_bytes": len(expanded), "sample_bytes": len(samples) if samples is not None else None, "chip": "AC791N", "format_valid": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("--app", type=Path)
    parser.add_argument("--loader", type=Path)
    parser.add_argument("--identity")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    try:
        report = validate(args.package.read_bytes(), args.app.read_bytes() if args.app else None,
                          args.loader.read_bytes() if args.loader else None, args.identity)
    except (ValueError, OSError, struct.error, UnicodeError) as exc:
        parser.exit(1, f"Package validation failed: {exc}\n")
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
