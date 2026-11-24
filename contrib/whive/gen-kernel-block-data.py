#!/usr/bin/env python3
# Copyright (c) 2026-present The Whive Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Re-solve src/test/kernel/block_data.h's regtest chain for Whive.

Upstream's 206 regtest blocks build on Bitcoin's regtest genesis with SHA-256d
proof of work. Every transaction is kept byte for byte (so txids, spends and
witness commitments are unchanged); only each header's previous-block hash is
re-linked to Whive's regtest genesis and its nonce re-ground until the yespower
hash meets the block's nBits. Run once: re-running on Whive data is a no-op.

Usage (from the repository root, after building libwhive_yespower):
  contrib/whive/gen-kernel-block-data.py [--builddir build]
"""
import argparse
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "test" / "functional"))
from test_framework import whive  # noqa: E402

DATA = ROOT / "src" / "test" / "kernel" / "block_data.h"
WHIVE_REGTEST_GENESIS = "26aced0e5050a125ec5348ab71fb6948b0cc68256d8170f57e3395c6c1cdd4c1"


def target(bits):
    exponent, mantissa = bits >> 24, bits & 0x7fffff
    return mantissa << (8 * (exponent - 3))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--builddir", default=str(ROOT / "build"))
    args = parser.parse_args()
    whive.export_yespower_lib(args.builddir)

    text = DATA.read_text()
    blocks = re.findall(r'^"([0-9a-f]+)",?$', text, re.M)
    prev = bytes.fromhex(WHIVE_REGTEST_GENESIS)[::-1]
    out = []
    for raw_hex in blocks:
        raw = bytearray(bytes.fromhex(raw_hex))
        raw[4:36] = prev
        bits = struct.unpack_from("<I", raw, 72)[0]
        nonce = 0
        while True:
            struct.pack_into("<I", raw, 76, nonce)
            h = whive.yespower_hash(bytes(raw[:80]))
            if int.from_bytes(h, "little") <= target(bits):
                break
            nonce += 1
        out.append(raw.hex())
        prev = h
    for old, new in zip(blocks, out):
        text = text.replace(old, new, 1)
    DATA.write_text(text)
    print(f"re-solved {len(out)} blocks; tip {prev[::-1].hex()}")


if __name__ == "__main__":
    main()
