# SPDX-License-Identifier: GPL-3.0-only
"""Second disassembly parser for the pi32v2-llvm (LLVM 23) toolchain variant.

tools/build.py's audits read the text of JieLi's objdump (LLVM 4.0.1 for pi32v2). llvm-objdump 23
(--mcpu=r3, from the drop-in's common/bin/objdump wrapper) prints the same instructions in a different
layout. normalize() rewrites its output into the vendor layout so every existing check runs unchanged:

  function label   "02000120 <_start>:"           -> "_start:"
  instruction      " 2000124: 64 e0 00 1b  \t\tasm" -> " 2000124:    64 e0 00 1b \tasm"
  branch target    "call 143710 <fm1_cstart>"      -> "call 143710 <fm1_cstart : 20232b4 >"
  immediate        "r3 = 29392640"                 -> "r3 = 29392640 <imm : 1c07f00 >"

The branch address is pc + instruction length + immediate. That rule was checked against the vendor
objdump's own annotations on the vendor-built 3413-equivalent ELF (25,189 branches, no difference); here it
is also checked against the symbol llvm-objdump names, when that symbol is unique, and a disagreement
raises instead of guessing. The vendor objdump annotates immediates only where it finds a symbol;
this annotates every bare immediate operand, so the ROM/flash reference checks see at least as much.
"""
import re

_HEADER = re.compile(r"^([0-9a-f]+) <(.+)>:$")
_INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t+(.*)$")
_BRANCH = re.compile(r"\b(goto|call\w*)\s+(-?\d+)\s+<([^<>]*)>")
_IMMEDIATE = re.compile(r"(=\s*)(-?\d+|0x[0-9a-fA-F]+)\s*$")
_SYMREF = re.compile(r"^(.*?)(?:([+-])0x([0-9a-fA-F]+))?$")


def symbol_addresses(table):
    """objdump -t text -> {name: address} for names defined exactly once (others are ambiguous)."""
    seen = {}
    for line in table.splitlines():
        fields = line.split()
        if len(fields) >= 4 and re.fullmatch(r"[0-9a-fA-F]{8}", fields[0]):
            seen.setdefault(fields[-1], set()).add(int(fields[0], 16))
    return {name: next(iter(addrs)) for name, addrs in seen.items() if len(addrs) == 1}


def normalize(text, symbols):
    out = []
    for line in text.splitlines():
        header = _HEADER.match(line)
        if header:
            out.append(header[2] + ":")
            continue
        insn = _INSN.match(line)
        if not insn:
            out.append(line)
            continue
        pc, raw, asm = int(insn[1], 16), insn[2], insn[3].rstrip()
        length = len(raw.split())
        branch = _BRANCH.search(asm)
        if branch:
            target = (pc + length + int(branch[2])) & 0xFFFFFFFF
            ref = _SYMREF.match(branch[3].strip())
            name = ref[1]
            if name in symbols:
                offset = int(ref[3], 16) if ref[3] else 0
                named = (symbols[name] + (-offset if ref[2] == "-" else offset)) & 0xFFFFFFFF
                if named != target:
                    raise ValueError(f"branch at {pc:#x} resolves to {target:#x} but names "
                                     f"{branch[3]} = {named:#x}: {asm}")
            asm = asm[:branch.start(3) - 1] + f"<{branch[3].strip()} : {target:x} >" + asm[branch.end(3) + 1:]
        else:
            imm = _IMMEDIATE.search(asm)
            if imm:
                value = int(imm[2], 0) & 0xFFFFFFFF
                decimal = value - (1 << 32) if value & 0x80000000 else value
                asm = asm[:imm.start()] + f"{imm[1]}{decimal} <imm : {value:x} >"
        out.append(f" {insn[1].lstrip('0') or '0'}:    {raw}\t{asm}")
    return "\n".join(out) + ("\n" if text.endswith("\n") else "")


# Vendor clang 4 flags that pi32v2-llvm (LLVM 23) names differently or lacks: flag -> replacement list.
#   -mfprev1  vendor target feature +fprev1; LLVM 23 has no such option ("unknown argument"). With -mcpu=r3 (which
#             tools/build.py always passes) vendor clang 4 emitted byte-identical assembly with and without it for
#             additive, modal, VA-VCF and six-op engines (NOTES.md), and LLVM's -mcpu=r3 enables the same FPU. Dropped.
#   -flto     refused: a mixed image is linked by the vendor GNU ld 2.26, which cannot read LLVM 23 bitcode.
TRANSLATE = {"-mfprev1": []}
REFUSE = {"-flto": "LTO bitcode from LLVM 23 cannot be linked by the vendor GNU ld (mixed image)"}


def translate_flags(args):
    out = []
    for a in args:
        if isinstance(a, str) and a in REFUSE:
            raise SystemExit(f"pi32v2-llvm: {a}: {REFUSE[a]}")
        out.extend(TRANSLATE.get(a, [a]) if isinstance(a, str) else [a])
    return out


def weak_definitions(path):
    """Names of the weak (COMDAT: inline functions, template instances) symbols an ELF32 little-endian object
    defines. Read directly (no tool run): a mixed image must not let the linker pick one compiler's copy of a
    function that the other compiler's code then calls."""
    import struct
    data = open(path, "rb").read()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise ValueError(f"{path}: not an ELF32 little-endian object")
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum = struct.unpack_from("<HH", data, 0x2E)
    sections = [struct.unpack_from("<IIIIIIIIII", data, shoff + i * shentsize) for i in range(shnum)]
    names = set()
    for sh in sections:
        if sh[1] != 2:              # SHT_SYMTAB
            continue
        strtab = sections[sh[6]]
        for off in range(sh[4], sh[4] + sh[5], 16):
            st_name, _, _, st_info, _, st_shndx = struct.unpack_from("<IIIBBH", data, off)
            if st_info >> 4 == 2 and st_shndx != 0:     # STB_WEAK, defined
                end = data.index(b"\0", strtab[4] + st_name)
                names.add(data[strtab[4] + st_name:end].decode())
    return names
