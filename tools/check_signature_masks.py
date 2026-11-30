#!/usr/bin/env python3
"""Audit reviewed modern x64 signature masks against instruction boundaries.

Maintenance only: GNU objdump is used to decode stored reference bytes, not a
player's executable. This is deliberately NOT a runtime decoder or a tool for
blindly approving new native code. Only complete external relative operands
are masked; internal control flow and object fields remain exact. Special
native fields may be relaxed by explicit cross-validated C++ contracts.
"""
from __future__ import annotations
import re
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def instructions(code: bytes):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / 'function.bin'
        path.write_bytes(code)
        output = subprocess.check_output(
            ['objdump', '-D', '-b', 'binary', '-m', 'i386:x86-64', '-Mintel',
             '--insn-width=16', str(path)], text=True)
    decoded = []
    for line in output.splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s*((?:[0-9a-f]{2} )+)\s*(.*?)\s*$', line)
        if match:
            offset, data, asm = int(match[1], 16), bytes.fromhex(match[2]), match[3]
            if not asm or '(bad)' in asm or asm.startswith('.byte'):
                raise ValueError(f'Undecodable instruction at {offset:#x}')
            decoded.append((offset, data, asm))
    if b''.join(row[1] for row in decoded) != code:
        raise ValueError('Instruction decode did not consume the complete function')
    return decoded


def relocation_mask(code: bytes) -> bytes:
    mask = bytearray(b'\xff' * len(code))
    for offset, data, asm in instructions(code):
        if '[rip' in asm:
            match = re.search(r'#\s*0x([0-9a-f]+)', asm)
            if match is None:
                raise ValueError(f'No RIP target at {offset:#x}')
            displacement = (int(match[1], 16) - offset - len(data)) & 0xffffffff
            raw = struct.pack('<I', displacement)
            positions = [i for i in range(2, len(data)-3) if data[i:i+4] == raw]
            if len(positions) != 1:
                raise ValueError(f'Ambiguous RIP displacement at {offset:#x}; review manually')
            start = offset + positions[0]
            mask[start:start+4] = bytes(4)
        elif data[0] in (0xe8, 0xe9) or (
                len(data) == 6 and data[0] == 0x0f and 0x80 <= data[1] <= 0x8f):
            if len(data) not in (5, 6):
                raise ValueError(f'Unexpected relative instruction length at {offset:#x}')
            destination = offset + len(data) + int.from_bytes(data[-4:], 'little', signed=True)
            if not 0 <= destination < len(code):
                start = offset + len(data) - 4
                mask[start:start+4] = bytes(4)
    return bytes(mask)


def byte_array(text: str, name: str) -> bytes:
    match = re.search(r'\b'+re.escape(name)+r'\[\]\s*=\s*\{(.*?)\};', text, re.S)
    if not match:
        raise ValueError(f'Missing array: {name}')
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', match[1]))


def audit(root: Path = ROOT) -> int:
    checked = 0
    for name, prefix in [('New3479Signatures.h', 'New'), ('New3663Signatures.h', 'Patch'),
                         ('New3850Signatures.h', 'Latest')]:
        text = (root/'source'/name).read_text()
        stems = re.findall(r'\b('+prefix+r'\w+)Bytes\[\]\s*=\s*\{', text)
        if not stems:
            raise ValueError(f'No patterns in {name}')
        for stem in stems:
            code = byte_array(text, stem+'Bytes')
            actual = byte_array(text, stem+'Mask')
            expected = bytearray(relocation_mask(code))
            if stem == 'NewInput':
                # validateSharedInput separately proves these four branch
                # destinations. They are deliberate reviewed exceptions.
                for start in (0xB1, 0xB9, 0xEA, 0xFE):
                    expected[start:start+4] = bytes(4)
            if actual != expected:
                differences = [hex(i) for i, (a, b) in enumerate(zip(actual, expected)) if a != b]
                raise ValueError(f'{stem}: incorrect mask length or operand(s): {differences[:16]}')
            checked += 1
    return checked


if __name__ == '__main__':
    print(f'PASS {audit()} reviewed modern instruction masks; complete relocation operands and exact internal fields')
