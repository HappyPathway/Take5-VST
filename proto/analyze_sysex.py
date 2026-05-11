"""
Take 5 SysEx Dump Disassembler
==============================
Analyze the raw byte layout of a Take 5 program dump to map parameter offsets.

The Take 5 uses Sequential's standard 7-bit packing:
  Every 8 bytes of packed data = 7 bytes of actual data (MSBs packed into byte 0).
  Byte 0 of each group: bit N = MSB of byte N+1 in the group.

Header (4 bytes, not packed):
  [0] F0  - SysEx start
  [1] 01  - Sequential manufacturer ID
  [2] xx  - Device ID (0x35 = Take 5)
  [3] 02  - Command: program dump
  [4..N-1] - 7-bit packed parameter data
  [N] F7  - SysEx end

Usage: python3 proto/analyze_sysex.py proto/sysex_dumps/dump_20260510_145444.syx
"""

import sys
import struct

def unpack_sequential(packed: bytes) -> list[int]:
    """Unpack Sequential's 7-bit packing into raw parameter bytes."""
    out = []
    i = 0
    while i < len(packed):
        group = packed[i:i+8]
        if len(group) == 0:
            break
        msb_byte = group[0]
        for j in range(1, len(group)):
            byte = group[j]
            if (msb_byte >> (j - 1)) & 1:
                byte |= 0x80
            out.append(byte)
        i += 8
    return out


def find_ascii_name(data: list[int], min_len: int = 4) -> list[tuple[int, str]]:
    """Find printable ASCII runs in unpacked data, return (offset, string) pairs."""
    results = []
    run = ''
    run_start = 0
    for i, b in enumerate(data):
        if 0x20 <= b <= 0x7e:
            if not run:
                run_start = i
            run += chr(b)
        else:
            if len(run) >= min_len and any(c.isalpha() for c in run):
                results.append((run_start, run))
            run = ''
    if len(run) >= min_len and any(c.isalpha() for c in run):
        results.append((run_start, run))
    return results


def hexrow(data: list[int], offset: int, count: int = 16) -> str:
    chunk = data[offset:offset+count]
    hex_part = ' '.join(f'{b:02X}' for b in chunk)
    asc_part = ''.join(chr(b) if 0x20 <= b <= 0x7e else '.' for b in chunk)
    return f'  [{offset:4d}] {hex_part:<48}  {asc_part}'


def main(path: str):
    with open(path, 'rb') as f:
        raw = f.read()

    print(f"File: {path}")
    print(f"Total bytes (raw): {len(raw)}")
    print(f"Header: F0={raw[0]:02X} MfrID={raw[1]:02X} DeviceID={raw[2]:02X} Cmd={raw[3]:02X}")
    assert raw[0] == 0xF0 and raw[-1] == 0xF7, "Not valid SysEx"
    assert raw[1] == 0x01, "Not Sequential"
    assert raw[2] == 0x35, f"Unexpected DeviceID: {raw[2]:02X} (expected 0x35 for Take 5)"

    packed = raw[4:-1]  # strip F0 header (4 bytes) and F7
    print(f"Packed payload: {len(packed)} bytes")

    unpacked = unpack_sequential(packed)
    print(f"Unpacked parameters: {len(unpacked)} bytes")

    # ── ASCII name scan ──────────────────────────────────────────────────────
    print("\n── ASCII strings in unpacked data ──")
    names = find_ascii_name(unpacked, min_len=4)
    for offset, s in names:
        print(f"  [{offset:4d}] {repr(s)}")

    # ── Raw dump: first 256 bytes of unpacked ────────────────────────────────
    print("\n── Unpacked bytes [0..255] ──")
    for row in range(0, min(256, len(unpacked)), 16):
        print(hexrow(unpacked, row))

    # ── Find the name region precisely ──────────────────────────────────────
    # Look for 'T','o','m' sequence (preset name "Tom-a-phone")
    print("\n── Searching for 'Tom' in unpacked ──")
    for i in range(len(unpacked) - 2):
        if unpacked[i] == ord('T') and unpacked[i+1] == ord('o') and unpacked[i+2] == ord('m'):
            print(f"  Found 'Tom' at unpacked offset {i}")
            print(f"  Context [{i-4}..{i+20}]:")
            for j in range(max(0, i-4), min(len(unpacked), i+24)):
                b = unpacked[j]
                ch = chr(b) if 0x20 <= b <= 0x7e else '.'
                marker = " <-- NAME START" if j == i else ""
                print(f"    [{j:4d}] 0x{b:02X} = {ch!r}{marker}")
            break

    # ── Look for sequencer-like patterns (repeated 0x3C = middle C = 60) ────
    print("\n── Regions with dense 0x3C (note=60 / C3 pattern) ──")
    i = 0
    while i < len(unpacked) - 8:
        block = unpacked[i:i+8]
        if block.count(0x3C) >= 6:
            print(f"  [{i:4d}] " + ' '.join(f'{b:02X}' for b in unpacked[i:i+16]))
            i += 16
        else:
            i += 1

    # ── Look for mod-matrix-like patterns (many 0x00 rows) ──────────────────
    print("\n── Large zero regions (possible mod matrix / unused slots) ──")
    zero_start = None
    for i in range(len(unpacked)):
        if unpacked[i] == 0x00:
            if zero_start is None:
                zero_start = i
        else:
            if zero_start is not None and (i - zero_start) >= 32:
                print(f"  [{zero_start:4d}..{i-1:4d}] {i-zero_start} zero bytes")
            zero_start = None

    print("\n── Full unpacked dump (all bytes) ──")
    for row in range(0, len(unpacked), 16):
        print(hexrow(unpacked, row))


if __name__ == '__main__':
    path = sys.argv[1] if len(sys.argv) > 1 else 'proto/sysex_dumps/dump_20260510_145444.syx'
    main(path)
