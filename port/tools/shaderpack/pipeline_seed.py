"""Build the Vulkan prewarm seed from matching pairs of local packs and observed keys.

    python pipeline_seed.py --extend port/data/pipeline_seed.bin --capture PACK KEYS --out updated.bin

Capture with a clean data directory and prewarming enabled. Include a run with
HALO3_PIPELINE_LIBRARY=0 for drivers without graphics pipeline libraries. Existing
seeds cover some draws before the game records new observations. Pass --extend
to preserve those entries. Only shader identities and graphics state are exported.
"""

import argparse
from pathlib import Path
import struct
import zlib


def fnv(data):
    value = 2166136261
    for byte in data:
        value = (value ^ byte) * 16777619 & 0xffffffff
    return value


def shader_table(path):
    # Read only v3 ABI 5 metadata. Reproduce xe_key_pack_signature before using
    # any observed indices, even when two packs have the same number of shaders.
    with path.open("rb") as src:
        header = struct.unpack("<26I", src.read(104))
        if header[:2] != (0x50533348, 3) or header[4] != 5:
            raise ValueError(f"{path}: expected a v3 ABI 5 pack")
        src.seek(0)
        data = src.read(header[20])
    if len(data) != header[20] or zlib.crc32(data[header[2]:]) != header[21]:
        raise ValueError(f"{path}: corrupt shader table")
    mapping = bytearray(struct.pack("<6I", 3, 5, header[5], header[7], header[22], header[23]))
    table = []
    for i in range(header[7]):
        row = struct.unpack_from("<IIIBBBBIIIII", data, header[8] + i * 60)
        lo, hi, module, stage, model, _, _, flags, outputs, inputs, size, name = row
        start = header[18] + name
        mapping.extend(struct.pack("<7I", module, stage, model, flags, outputs, inputs, size))
        mapping.extend(data[start:data.index(0, start, header[18] + header[17]) + 1])
        table.append((lo, hi, stage, model))
    return fnv(mapping), table


def build(captures, extend=None):
    states, entries = {}, {}
    if extend:
        seed = extend.read_bytes()
        count, nstates = struct.unpack_from("<2I", seed)
        start = 8 + count * 24
        if count > 8192 or nstates > count or len(seed) != start + nstates * 308:
            raise ValueError(f"{extend}: invalid seed size")
        for i in range(nstates):
            states[seed[start + i * 308:start + (i + 1) * 308]] = i
        if len(states) != nstates:
            raise ValueError(f"{extend}: duplicate states")
        for offset in range(8, start, 24):
            kind, index = struct.unpack_from("<2I", seed, offset + 16)
            if (kind & 0x7fffffff) > 3 or index >= nstates:
                raise ValueError(f"{extend}: invalid entry at {offset}")
            entries[seed[offset:offset + 24]] = None
    for pack, keys in captures:
        signature, table = shader_table(pack)
        data = keys.read_bytes()
        magic, version, stride, expected, count, checksum = struct.unpack_from("<6I", data)
        if (magic, version, stride) != (0x4b503348, 2, 324) or count > 8192 or \
                len(data) != 24 + count * stride or fnv(data[24:]) != checksum:
            raise ValueError(f"{keys}: invalid observed keys")
        if expected != signature:
            raise ValueError(f"{keys}: requires pack {expected:08x}, got {signature:08x}")
        for offset in range(24, len(data), stride):
            vertex, pixel, kind, _ = struct.unpack_from("<4I", data, offset)
            mode = kind & 0x7fffffff
            vs = table[vertex]
            ps = table[pixel] if pixel != 0xffffffff else (0, 0, 1, 4)
            if mode > 3 or vs[2:] != (0, 2 if mode == 2 else 0) or ps[2:] != (1, 4):
                raise ValueError(f"{keys}: invalid shader stages at {offset}")
            state = data[offset + 16:offset + stride]
            index = states.setdefault(state, len(states))
            # Geometry helpers are chosen by the destination pack, never copied.
            entries[struct.pack("<6I", *vs[:2], *ps[:2], kind, index)] = None
    if not 0 < len(entries) <= 8192:
        raise ValueError("expected 1 to 8192 distinct pipelines")
    return struct.pack("<2I", len(entries), len(states)) + b"".join(entries) + b"".join(states)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture", nargs=2, action="append", type=Path, required=True)
    parser.add_argument("--extend", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    args.out.write_bytes(build(args.capture, args.extend))
