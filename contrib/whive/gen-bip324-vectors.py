#!/usr/bin/env python3
# Copyright (c) 2026-present The Whive Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Recompute the BIP324 packet vectors in src/test/bip324_tests.cpp for Whive.

BIP324 salts its key derivation with the network magic, so upstream's vectors
(written for Bitcoin's f9beb4d9) cannot match a Whive node. This keeps every
input and recomputes the outputs for Whive's mainnet magic with the test
framework's BIP324 implementation, which is independent of the node's C++.

Usage (from the repository root):
  contrib/whive/gen-bip324-vectors.py [--check-upstream]

--check-upstream recomputes with Bitcoin's magic and verifies that upstream's
vectors are reproduced, without writing anything.
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "test" / "functional"))
from test_framework import messages  # noqa: E402
from test_framework.v2_p2p import EncryptedP2PState  # noqa: E402

TEST = ROOT / "src" / "test" / "bip324_tests.cpp"
CALL = re.compile(r"^    TestBIP324PacketVector\(\n(.*?)\);", re.S | re.M)
OUTPUTS = range(9, 14)  # send/recv garbage terminators, session id, ciphertext, endswith


def compute(args, net):
    idx, priv, ours, theirs, initiating, contents, multiply, aad, ignore = args[:9]
    unq = lambda s: bytes.fromhex(s.strip('"'))
    initiating = initiating == "true"
    state = EncryptedP2PState(initiating=initiating, net=net)
    state.initialize_v2_transport(EncryptedP2PState.v2_ecdh(unq(priv), unq(theirs), unq(ours), initiating))
    for _ in range(int(idx)):
        state.v2_enc_packet(b"", ignore=True)
    ciphertext = state.v2_enc_packet(unq(contents) * int(multiply), aad=unq(aad), ignore=ignore == "true")
    want_full, want_tail = args[12].strip('"'), args[13].strip('"')
    full = ciphertext.hex() if want_full else ""
    tail = ciphertext[-(len(want_tail) // 2):].hex() if want_tail else ""
    p = state.peer
    return [p["send_garbage_terminator"].hex(), p["recv_garbage_terminator"].hex(), p["session_id"].hex(), full, tail]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check-upstream", action="store_true")
    opts = parser.parse_args()
    src = TEST.read_text()
    if opts.check_upstream:
        messages.MAGIC_BYTES["bitcoin"] = bytes.fromhex("f9beb4d9")
    net = "bitcoin" if opts.check_upstream else "mainnet"

    out, pos, n, mismatches = [], 0, 0, 0
    for m in CALL.finditer(src):
        args = [a.strip() for a in m.group(1).split(",\n")]
        new = compute(args, net)
        if opts.check_upstream:
            mismatches += any(new[i] != args[9 + i].strip('"') for i in range(5))
        for i, v in zip(OUTPUTS, new):
            args[i] = f'"{v}"'
        out.append(src[pos:m.start(1)] + "        " + ",\n        ".join(args))
        pos, n = m.end(1), n + 1
    out.append(src[pos:])
    if opts.check_upstream:
        print(f"{n - mismatches}/{n} upstream vectors reproduced")
        sys.exit(1 if mismatches else 0)
    TEST.write_text("".join(out))
    print(f"wrote {n} vectors to {TEST.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
