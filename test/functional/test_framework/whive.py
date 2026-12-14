#!/usr/bin/env python3
# Copyright (c) 2026-present The Whive Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Whive's values for the functional test framework.

Every Whive-specific constant the framework needs lives here, so upstream's
framework files change by an import and a name, not by a value. The values
must agree with whive/golden.json; test/lint/lint-whive.py checks the framework.
"""
import configparser
import ctypes
import functools
import glob
import os
import sys
from pathlib import Path


# Config file the node reads by default (BITCOIN_CONF_FILENAME).
CONF_FILENAME = "whive.conf"

# Default data directory under HOME (macOS, other Unix) or APPDATA (Windows),
# as GetDefaultDataDir() in src/common/args.cpp builds it.
DATADIR_UNIX = ".whive"
DATADIR_MACOS = "Library/Application Support/Whive"
DATADIR_WINDOWS = "Whive"

# bech32 human-readable parts.
BECH32_HRP_MAIN = "wv"
BECH32_HRP_TEST = "tw"
BECH32_HRP_TESTNET4 = "tw4"
BECH32_HRP_SIGNET = "twv"
BECH32_HRP_REGTEST = "wvrt"
BECH32_HRPS = [BECH32_HRP_MAIN, BECH32_HRP_TEST, BECH32_HRP_TESTNET4, BECH32_HRP_SIGNET, BECH32_HRP_REGTEST]

# Base block subsidy in whole coins; regtest halves it every 150 blocks.
COINBASE_COINS = 200

# Network magic (pchMessageStart). Regtest and the default signet keep
# Bitcoin's; signet's is derived from the challenge, which Whive shares.
MAGIC_MAINNET = b"INDO"
MAGIC_TESTNET4 = b"whv4"

# MAX_MONEY in whole coins (src/consensus/amount.h); consensus-critical.
MAX_MONEY_COINS = 100_000_000

# Datadir entry the node creates for its yespower hash cache. It is a
# directory, and worth keeping in the shared test chain cache.
HASH_CACHE_DIR = "hashes"


# ---------------------------------------------------------------------------
# Block hashing
#
# Whive's block hash is yespower, a memory-hard function far too slow in pure
# Python. The build produces lib/libwhive_yespower from the node's own sources
# (cmake/whive.cmake); this loads it on first use. Transactions are still
# hashed with double SHA-256, exactly as on the node.

_yespower = None
_MODULE_PATH = Path(os.path.abspath(__file__))  # captured at import, before any chdir


def _lib_in(builddir):
    hits = sorted(glob.glob(os.path.join(builddir, "lib", "*whive_yespower*.*")))
    return hits[0] if hits else None


def export_yespower_lib(builddir):
    """Called by the framework once it has read BUILDDIR from config.ini."""
    path = _lib_in(builddir)
    if path:
        os.environ.setdefault("WHIVE_YESPOWER_LIB", path)


def _find_yespower_lib():
    path = os.environ.get("WHIVE_YESPOWER_LIB")
    if path:
        return path
    # Running from a build tree: test/config.ini names the build directory. The
    # build tree symlinks these files from the source tree, so look beside the
    # unresolved path first.
    # The test script's own path is unresolved, so it points into the build tree.
    for config_path in (Path(os.path.abspath(sys.argv[0])).parents[1] / "config.ini",
                        _MODULE_PATH.parents[2] / "config.ini",
                        _MODULE_PATH.resolve().parents[2] / "config.ini"):
        if not config_path.is_file():
            continue
        config = configparser.ConfigParser()
        config.read(config_path, encoding="utf8")
        builddir = config["environment"]["BUILDDIR"]
        hits = sorted(glob.glob(os.path.join(builddir, "lib", "*whive_yespower*.*")))
        if hits:
            return hits[0]
    raise RuntimeError("libwhive_yespower not found: build the tree, or set WHIVE_YESPOWER_LIB")


@functools.lru_cache(maxsize=1 << 16)
def yespower_hash(header: bytes) -> bytes:
    """The yespower hash of an 80-byte block header, in internal byte order.

    Memoised: the framework reads block hashes far more often than it changes
    headers, and each yespower evaluation is a memory-hard computation. The
    result depends only on these 80 bytes, so caching cannot go stale."""
    global _yespower
    if _yespower is None:
        lib = ctypes.CDLL(_find_yespower_lib())
        lib.yespower_hash.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
        lib.yespower_hash.restype = ctypes.c_int
        _yespower = lib
    assert len(header) == 80, len(header)
    out = ctypes.create_string_buffer(32)
    if _yespower.yespower_hash(header, out) != 0:
        raise RuntimeError("yespower hashing failed")
    return out.raw
