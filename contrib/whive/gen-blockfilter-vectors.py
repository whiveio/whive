#!/usr/bin/env python3
# Copyright (c) 2026-present The Whive Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Recompute src/test/data/blockfilters.json for Whive.

BIP158 keys each filter with the block hash, and a Whive block hash is the
yespower hash of the header, so upstream's filters and headers cannot match.
This keeps upstream's blocks and previous-output scripts and recomputes the
block hash, basic filter and filter header with an implementation independent
of the node's C++. Rows that follow each other by height are chained.

Usage (from the repository root, after building libwhive_yespower):
  contrib/whive/gen-blockfilter-vectors.py [--builddir build]
"""
import argparse
import hashlib
import json
import sys
from io import BytesIO
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "test" / "functional"))
from test_framework.crypto.siphash import siphash  # noqa: E402
from test_framework.messages import CBlock, ser_compact_size  # noqa: E402
from test_framework import whive  # noqa: E402

M, P = 784931, 19
DATA = ROOT / "src" / "test" / "data" / "blockfilters.json"


def dsha256(b):
    return hashlib.sha256(hashlib.sha256(b).digest()).digest()


def basic_filter(block_hash, block, prev_scripts):
    elements = set()
    for tx in block.vtx:
        for out in tx.vout:
            spk = bytes(out.scriptPubKey)
            if spk and spk[0] != 0x6a:  # skip empty and OP_RETURN outputs
                elements.add(spk)
    elements.update(s for s in prev_scripts if s)
    n = len(elements)
    k0 = int.from_bytes(block_hash[0:8], "little")
    k1 = int.from_bytes(block_hash[8:16], "little")
    f = n * M
    values = sorted((siphash(k0, k1, e) * f) >> 64 for e in elements)
    bits = []
    last = 0
    for v in values:
        delta, last = v - last, v
        bits += [1] * (delta >> P) + [0]
        bits += [(delta >> i) & 1 for i in range(P - 1, -1, -1)]
    bits += [0] * (-len(bits) % 8)
    stream = bytes(int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))
    return ser_compact_size(n) + stream


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--builddir", default=str(ROOT / "build"))
    args = parser.parse_args()
    whive.export_yespower_lib(args.builddir)

    rows = json.loads(DATA.read_text())
    prev_height, prev_header = None, None
    for row in rows[1:]:
        height, _, block_hex, prev_scripts, prev_header_hex = row[:5]
        block = CBlock()
        block.deserialize(BytesIO(bytes.fromhex(block_hex)))
        block_hash = whive.yespower_hash(block.serialize()[:80])
        if prev_height is not None and height == prev_height + 1:
            prev_header_hex = prev_header[::-1].hex()
        filt = basic_filter(block_hash, block, [bytes.fromhex(s) for s in prev_scripts])
        header = dsha256(dsha256(filt) + bytes.fromhex(prev_header_hex)[::-1])
        row[1], row[4], row[5], row[6] = block_hash[::-1].hex(), prev_header_hex, filt.hex(), header[::-1].hex()
        prev_height, prev_header = height, header

    out = "[\n" + ",\n".join(json.dumps(r) for r in rows) + "\n]\n"
    DATA.write_text(out)
    print(f"wrote {DATA.relative_to(ROOT)} ({len(rows) - 1} blocks)")


if __name__ == "__main__":
    main()
