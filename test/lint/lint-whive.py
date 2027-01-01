#!/usr/bin/env python3
# Copyright (c) 2026 The Whive Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

"""Check the tree against Whive's golden values in whive/golden.json.

Upstream merges and rebases have repeatedly replaced Whive values with
Bitcoin's without leaving any "whive" token behind, so a text search cannot
find the loss. This lint extracts each value from wherever its definition
lives and compares it with the manifest, which sits in a path upstream does
not have.

  test/lint/lint-whive.py               check the working tree
  test/lint/lint-whive.py --rev REV     check a git revision instead
  test/lint/lint-whive.py --root DIR    check another checkout

Exit status is 1 if any FAIL is reported. WARN lines are decisions that are
still pending or checks that are informational only.
"""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

# Whive's own class first; upstream's name is the fallback for revisions from
# before the chain parameters moved to src/whive/chainparams.cpp.
CHAIN_CLASSES = {
    "main": ("WhiveMainParams", "CMainParams"),
    "test": ("WhiveTestNetParams", "CTestNetParams"),
    "testnet4": ("WhiveTestNet4Params", "CTestNet4Params"),
    "signet": ("WhiveSigNetParams", "SigNetParams"),
    "regtest": ("WhiveRegTestParams", "CRegTestParams"),
}
RPC_DIRS = {"": "main", "testnet3": "test", "testnet4": "testnet4", "signet": "signet", "regtest": "regtest"}


class Tree:
    """Read files from a checkout or from a git revision."""

    def __init__(self, root, rev=None):
        self.root = Path(root)
        self.rev = rev
        self._files = None

    def _git(self, *args):
        return subprocess.run(["git", "-C", str(self.root), *args], capture_output=True, text=True, check=False)

    def files(self):
        if self._files is None:
            # Working tree: tracked plus untracked-but-not-ignored, so files
            # not yet added are checked too.
            args = (["ls-tree", "-r", "--name-only", self.rev] if self.rev
                    else ["ls-files", "--cached", "--others", "--exclude-standard"])
            self._files = self._git(*args).stdout.splitlines()
        return self._files

    def read(self, path):
        if self.rev:
            res = self._git("show", f"{self.rev}:{path}")
            return res.stdout if res.returncode == 0 else None
        p = self.root / path
        return p.read_text(errors="replace") if p.is_file() else None

    def grep(self, pattern, pathspec, word=False):
        # git grep's ERE has no \b; callers wanting word boundaries pass word=True.
        # Options must precede the pattern; git grep reads anything after it
        # as a revision or path.
        args = ["grep", "-n", "-E", *(["-w"] if word else []), *([] if self.rev else ["--untracked"]), pattern]
        if self.rev:
            args.append(self.rev)
        args += ["--", *pathspec]
        return self._git(*args).stdout.splitlines()


class Report:
    def __init__(self):
        self.fails = []
        self.warns = []

    def fail(self, key, msg):
        self.fails.append(f"FAIL {key}: {msg}")

    def warn(self, key, msg):
        self.warns.append(f"WARN {key}: {msg}")

    def check(self, key, expected, actual, where):
        if actual is None:
            self.fail(key, f"not found ({where}); expected {expected!r}")
        elif actual != expected:
            self.fail(key, f"expected {expected!r}, found {actual!r} ({where})")


def class_body(text, name):
    m = re.search(r"\bclass\s+" + re.escape(name) + r"\b[^{;]*\{", text)
    if not m:
        return None
    depth, i = 1, m.end()
    while i < len(text) and depth:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
    return text[m.end():i]


def find_chain_bodies(tree):
    """Locate each chain class wherever it is defined under src/."""
    found = {}
    for path in tree.files():
        if not path.startswith("src/") or not path.endswith(".cpp"):
            continue
        text = tree.read(path) or ""
        if "Params : public CChainParams" not in text:
            continue
        for chain, names in CHAIN_CLASSES.items():
            for rank, cls in enumerate(names):
                body = class_body(text, cls)
                if body is not None and (chain not in found or rank < found[chain][0]):
                    found[chain] = (rank, path, cls, body)
    return {chain: (path, cls, body) for chain, (_, path, cls, body) in found.items()}


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def as_int_expr(expr):
    expr = expr.strip()
    if not re.fullmatch(r"[0-9\s*]+", expr):
        return None
    product = 1
    for part in expr.split("*"):
        product *= int(part)
    return product


def uint256_value(expr):
    """uint256{"..."}, uint256S("0x..."), uint256{} or uint256() -> int."""
    expr = expr.strip()
    if re.fullmatch(r"uint256\s*(\{\s*\}|\(\s*\))", expr):
        return 0
    m = re.search(r'"(?:0x)?([0-9a-fA-F]+)"', expr)
    return int(m.group(1), 16) if m else None


def assigned(body, lhs):
    m = re.search(re.escape(lhs) + r"\s*=\s*([^;]+);", body)
    return m.group(1).strip() if m else None


def check_chain(rep, chain, spec, path, cls, raw):
    body = strip_comments(raw)
    where = f"{path} {cls}"
    k = f"chains.{chain}"

    if "magic" in spec:
        bytes_ = re.findall(r"pchMessageStart\[(\d)\]\s*=\s*0x([0-9a-fA-F]{2})", body)
        actual = "".join(b for _, b in sorted(bytes_)).lower() if len(bytes_) == 4 else None
        rep.check(f"{k}.magic", spec["magic"], actual, where)
    if "p2p_port" in spec:
        v = assigned(body, "nDefaultPort")
        rep.check(f"{k}.p2p_port", spec["p2p_port"], int(v) if v and v.isdigit() else v, where)
    if "bech32_hrp" in spec:
        m = re.search(r'bech32_hrp\s*=\s*"([^"]*)"', body)
        rep.check(f"{k}.bech32_hrp", spec["bech32_hrp"], m.group(1) if m else None, where)

    for field, prefix in (("pubkey", "PUBKEY_ADDRESS"), ("script", "SCRIPT_ADDRESS"), ("secret", "SECRET_KEY")):
        if field in spec.get("base58", {}):
            m = re.search(r"base58Prefixes\[" + prefix + r"\]\s*=\s*std::vector<unsigned char>\(1,\s*(\d+)\)", body)
            rep.check(f"{k}.base58.{field}", spec["base58"][field], int(m.group(1)) if m else None, where)
    for field, prefix in (("ext_public", "EXT_PUBLIC_KEY"), ("ext_secret", "EXT_SECRET_KEY")):
        if field in spec.get("base58", {}):
            m = re.search(r"base58Prefixes\[" + prefix + r"\]\s*=\s*\{([^}]*)\}", body)
            actual = "".join(b[2:].lower() for b in re.findall(r"0x[0-9a-fA-F]{2}", m.group(1))) if m else None
            rep.check(f"{k}.base58.{field}", spec["base58"][field], actual, where)

    g = spec.get("genesis")
    if g:
        m = re.search(r"genesis\s*=\s*CreateGenesisBlock\(\s*(\d+)\s*,\s*(\d+)\s*,\s*0x([0-9a-fA-F]+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\*\s*COIN\s*\)", body)
        if not m:
            rep.fail(f"{k}.genesis", f"CreateGenesisBlock(...) not found ({where})")
        else:
            actual = {"time": int(m.group(1)), "nonce": int(m.group(2)), "bits": m.group(3).lower(),
                      "version": int(m.group(4)), "reward_coins": int(m.group(5))}
            for f in ("time", "nonce", "bits", "version", "reward_coins"):
                rep.check(f"{k}.genesis.{f}", g[f], actual[f], where)
        for f, lhs in (("hash", "consensus.hashGenesisBlock"), ("merkle", "genesis.hashMerkleRoot")):
            m = re.search(re.escape(lhs) + r"\s*==\s*(uint256S?\s*[\{(][^;]*?[\})])\s*\)", body)
            actual = uint256_value(m.group(1)) if m else None
            rep.check(f"{k}.genesis.{f}", int(g[f], 16), actual, where)
    if "genesis_reward_coins" in spec:
        m = re.search(r"genesis\s*=\s*CreateGenesisBlock\([^;]*?,\s*(\d+)\s*\*\s*COIN\s*\)", body)
        rep.check(f"{k}.genesis_reward_coins", spec["genesis_reward_coins"], int(m.group(1)) if m else None, where)

    simple = {
        "pow_limit": ("consensus.powLimit", uint256_value, lambda s: int(s, 16)),
        "subsidy_halving_interval": ("consensus.nSubsidyHalvingInterval", as_int_expr, int),
        "pow_target_spacing": ("consensus.nPowTargetSpacing", as_int_expr, int),
        "pow_target_timespan": ("consensus.nPowTargetTimespan", as_int_expr, int),
        "pow_allow_min_difficulty_blocks": ("consensus.fPowAllowMinDifficultyBlocks", lambda s: s == "true", bool),
        "pow_no_retargeting": ("consensus.fPowNoRetargeting", lambda s: s == "true", bool),
        "minimum_chain_work": ("consensus.nMinimumChainWork", uint256_value, lambda s: int(s, 16)),
    }
    for field, (lhs, parse, norm) in simple.items():
        if field in spec:
            v = assigned(body, lhs)
            rep.check(f"{k}.{field}", norm(spec[field]), parse(v) if v is not None else None, where)
    if "default_assume_valid" in spec:
        v = assigned(body, "consensus.defaultAssumeValid")
        rep.check(f"{k}.default_assume_valid", int(spec["default_assume_valid"]["hash"], 16),
                  uint256_value(v) if v else None, where)
    for name, lhs in (("bip34", "BIP34Height"), ("bip65", "BIP65Height"), ("bip66", "BIP66Height"),
                      ("csv", "CSVHeight"), ("segwit", "SegwitHeight")):
        if name in spec.get("heights", {}):
            v = assigned(body, "consensus." + lhs)
            rep.check(f"{k}.heights.{name}", spec["heights"][name], as_int_expr(v) if v else None, where)
    tr = spec.get("taproot")
    if tr:
        for field, member in (("bit", "bit"), ("start_time", "nStartTime"), ("timeout", "nTimeout"),
                              ("min_activation_height", "min_activation_height"),
                              ("threshold", "threshold"), ("period", "period")):
            v = assigned(body, f"consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].{member}")
            rep.check(f"{k}.taproot.{field}", tr[field], as_int_expr(v) if v else None, where)
    hs = spec.get("headers_sync")
    if hs:
        for field in ("commitment_period", "redownload_buffer_size"):
            m = re.search(r"\." + field + r"\s*=\s*(\d+)", body)
            rep.check(f"{k}.headers_sync.{field}", hs[field], int(m.group(1)) if m else None, where)
    seeds = re.findall(r'vSeeds\.emplace_back\("([^"]+)"\)', body)
    for s in spec.get("dns_seeds", []):
        if s not in seeds:
            rep.fail(f"{k}.dns_seeds", f"{s!r} missing; found {seeds} ({where})")

    must_not = spec.get("must_not", {})
    if must_not:
        bytes_ = re.findall(r"pchMessageStart\[(\d)\]\s*=\s*0x([0-9a-fA-F]{2})", body)
        magic = "".join(b for _, b in sorted(bytes_)).lower()
        if magic == must_not.get("magic"):
            rep.fail(f"{k}.must_not.magic", f"carries Bitcoin's magic {magic} ({where})")
        m = re.search(r'bech32_hrp\s*=\s*"([^"]*)"', body)
        if m and m.group(1) == must_not.get("bech32_hrp"):
            rep.fail(f"{k}.must_not.bech32_hrp", f"carries Bitcoin's HRP {m.group(1)!r} ({where})")
        bad = [s for s in seeds if must_not.get("seed_substring", "\0") in s]
        if bad:
            rep.fail(f"{k}.must_not.seeds", f"carries Bitcoin seeds {bad} ({where})")

    pending = spec.get("pending", {})
    if pending:
        rep.warn(f"{k}.pending", f"{', '.join(pending)} awaiting a decision; see decisions_pending")


CHECKPOINTS_FILE = "src/whive/checkpoints.cpp"


def check_checkpoints(rep, tree, chains):
    """Each chain's checkpoint list must equal golden.json's, entry for entry."""
    text = strip_comments(tree.read(CHECKPOINTS_FILE) or "")
    for chain, spec in chains.items():
        if "checkpoints" not in spec:
            continue
        key = f"chains.{chain}.checkpoints"
        name = f"{chain.upper()}_CHECKPOINTS"
        m = re.search(re.escape(name) + r"\s*\{(.*?)\};", text, flags=re.S)
        if not m:
            rep.fail(key, f"{name} not found in {CHECKPOINTS_FILE}")
            continue
        actual = {int(h): x.lower() for h, x in
                  re.findall(r'\{\s*(\d+)\s*,\s*uint256\{"([0-9a-fA-F]{64})"\}\s*\}', m.group(1))}
        expected = {int(h): x.lower() for h, x in spec["checkpoints"]["entries"].items()}
        # Every hash in the list must have been parsed as an entry, so one
        # written in another style cannot slip in unchecked.
        written = len(re.findall(r"uint256\s*[{(]", m.group(1)))
        if written != len(actual):
            rep.fail(key, f"{written} hashes in {name} but only {len(actual)} parse as {{height, uint256{{\"...\"}}}}")
        for h in sorted(expected.keys() | actual.keys()):
            rep.check(f"{key}.{h}", expected.get(h), actual.get(h), CHECKPOINTS_FILE)


def check_rpc_ports(rep, tree, chains):
    path = "src/chainparamsbase.cpp"
    text = tree.read(path)
    if text is None:
        rep.fail("rpc_ports", f"{path} not found")
        return
    found = {RPC_DIRS.get(d): int(p) for d, p in re.findall(r'make_unique<CBaseChainParams>\(\s*"([^"]*)"\s*,\s*(\d+)', text)}
    for chain, spec in chains.items():
        if "rpc_port" in spec:
            rep.check(f"chains.{chain}.rpc_port", spec["rpc_port"], found.get(chain), path)


def check_subsidy(rep, tree, golden):
    hits = tree.grep(r"^CAmount GetBlockSubsidy\(", ["src/*.cpp", "src/**/*.cpp"])
    if not hits:
        rep.fail("economics.base_subsidy_coins", "GetBlockSubsidy definition not found")
        return
    line = hits[0][len(tree.rev) + 1:] if tree.rev else hits[0]
    path = line.split(":", 1)[0]
    text = strip_comments(tree.read(path) or "")
    m = re.search(r"CAmount GetBlockSubsidy\([^)]*\)\s*\{(.*?)\n\}", text, re.S)
    body = m.group(1) if m else ""
    want = golden["economics"]["base_subsidy_coins"]
    lit = re.search(r"nSubsidy\s*=\s*(\d+)\s*\*\s*COIN", body)
    if lit:
        rep.check("economics.base_subsidy_coins", want, int(lit.group(1)), path)
    else:
        ident = re.search(r"nSubsidy\s*=\s*([A-Za-z_][\w:]*)", body)
        name = ident.group(1).split("::")[-1] if ident else None
        defs = tree.grep(re.escape(name), ["src"], word=True) if name else []
        pat = re.compile(r"\b" + re.escape(name or "") + r"\b[^;=]*[={]\s*\(?\s*(\d+)\s*\*\s*COIN")
        vals = {int(m.group(1)) for m in (pat.search(d) for d in defs) if m}
        rep.check("economics.base_subsidy_coins", want, vals.pop() if len(vals) == 1 else None,
                  f"{path} via {name}" if name else path)
    cut = re.search(r"halvings\s*>=\s*(\d+)", body)
    hc = golden["economics"]["halving_cutoff"]
    if hc.get("status") == "decided":
        rep.check("economics.halving_cutoff", hc["value"], int(cut.group(1)) if cut else None, path)
    elif cut:
        rep.warn("economics.halving_cutoff", f"tree has >= {cut.group(1)}; master {hc['master']}, pending decision")


def check_money(rep, tree, golden):
    e = golden["economics"]
    for path in ("src/consensus/amount.h", "src/amount.h"):
        text = tree.read(path)
        if text is None:
            continue
        m = re.search(r"MAX_MONEY\s*=\s*(\d+)\s*\*\s*COIN", strip_comments(text))
        rep.check("economics.max_money_coins", e["max_money_coins"]["value"], int(m.group(1)) if m else None, path)
        break
    else:
        rep.fail("economics.max_money_coins", "MAX_MONEY definition not found")
    path = "src/policy/feerate.h"
    m = re.search(r'CURRENCY_UNIT\s*=\s*"([^"]*)"', tree.read(path) or "")
    rep.check("economics.currency_unit", e["currency_unit"], m.group(1) if m else None, path)


def check_build(rep, tree, b):
    args = tree.read("src/common/args.cpp") or ""
    m = re.search(r'BITCOIN_CONF_FILENAME\s*(?:=|\{)\s*"([^"]+)"', args)
    rep.check("build.conf_filename", b["conf_filename"], m.group(1) if m else None, "src/common/args.cpp")
    code = strip_comments(args)
    for key in ("unix", "macos", "windows"):
        needle = b["datadir"][key]
        if f'"{needle}"' not in code:
            rep.fail(f"build.datadir.{key}", f'"{needle}" not in src/common/args.cpp')
    for bad in ('"Library/Application Support/Bitcoin"', '/ "Bitcoin"', '".bitcoin"'):
        if bad in code:
            rep.fail("build.datadir.must_not", f"{bad} still in src/common/args.cpp: a default launch "
                     "would open Bitcoin Core's data directory")
    init = tree.read("src/init.cpp") or ""
    m = re.search(r'BITCOIN_PID_FILENAME\s*(?:=|\{)\s*"([^"]+)"', init)
    rep.check("build.pid_filename", b["pid_filename"], m.group(1) if m else None, "src/init.cpp")

    root_cmake = tree.read("CMakeLists.txt") or ""
    m = re.search(r'set\(CLIENT_NAME\s+"([^"]+)"\)', root_cmake)
    rep.check("build.client_name", b["client_name"], m.group(1) if m else None, "CMakeLists.txt")
    if "whiveio/whive" not in root_cmake:
        rep.fail("build.bugreport_url", "CLIENT_BUGREPORT does not point at whiveio/whive (CMakeLists.txt)")

    produced = set()
    for path in tree.files():
        if path.endswith("CMakeLists.txt") or (path.startswith("cmake/") and path.endswith(".cmake")):
            text = strip_comments(tree.read(path) or "").replace("#", "\n#")
            text = "\n".join(l for l in text.splitlines() if not l.lstrip().startswith("#"))
            produced.update(re.findall(r"add_executable\(\s*([\w.-]+)", text))
            produced.update(re.findall(r"OUTPUT_NAME\s+\"?([\w.-]+)", text))
            # cmake/whive.cmake renames targets from a (target, name) list.
            m = re.search(r"set\(WHIVE_OUTPUT_NAMES\s+(.*?)\)", text, re.S)
            if m:
                produced.update(m.group(1).split()[1::2])
    if "set(WHIVE_OUTPUT_NAMES" in (tree.read("cmake/whive.cmake") or "") and \
            "include(cmake/whive.cmake)" not in root_cmake:
        rep.fail("build.binaries", "cmake/whive.cmake exists but the root CMakeLists.txt does not include it")
    for name in b["binaries"]:
        if name not in produced:
            rep.fail("build.binaries", f"nothing builds {name!r} (no add_executable or OUTPUT_NAME)")


def check_symbols(rep, tree, symbols):
    for sym in symbols:
        if not tree.grep(re.escape(sym), ["src"], word=True):
            rep.fail("pow.required_symbols", f"{sym} is not defined or used anywhere under src/")


def check_functional(rep, tree, f):
    fw = "test/functional/test_framework/"
    texts = {p: tree.read(p) or "" for p in tree.files() if p.startswith(fw) and p.endswith(".py")}
    blob = "\n".join(texts.values())
    if '"whived"' not in blob:
        rep.fail("functional.binaries", "test framework never maps the on-disk binary name \"whived\"")
    if re.search(r'"bitcoind"\s*:\s*"BITCOIND"', blob):
        rep.fail("functional.binaries", "test framework maps \"bitcoind\", which this tree does not install")
    if f'"{f["conf_filename"]}"' not in blob:
        rep.fail("functional.conf_filename", f'"{f["conf_filename"]}" not used anywhere in the test framework')
    for hrp in f["bech32_hrps"]:
        if f"'{hrp}'" not in blob and f'"{hrp}"' not in blob:
            rep.fail("functional.bech32_hrps", f"{hrp!r} not known to the test framework")
    m = re.search(r"def create_coinbase\([^)]*nValue=(\w+)", texts.get(fw + "blocktools.py", ""))
    if m and m.group(1).isdigit() and int(m.group(1)) != f["coinbase_coins"]:
        rep.fail("functional.coinbase_coins", f"create_coinbase defaults to {m.group(1)}, expected {f['coinbase_coins']}")


def check_conflict_markers(rep, tree):
    hits = tree.grep(r"^(<<<<<<<|>>>>>>>) ", ["."])
    for h in hits[:20]:
        rep.fail("conflict_markers", h)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", default=".", help="checkout to inspect (default: current directory)")
    ap.add_argument("--rev", help="inspect this git revision instead of the working tree")
    ap.add_argument("--golden", help="manifest path (default: <root>/whive/golden.json)")
    opts = ap.parse_args()

    root = Path(opts.root).resolve()
    golden_path = Path(opts.golden) if opts.golden else root / "whive" / "golden.json"
    golden = json.loads(golden_path.read_text())
    tree = Tree(root, opts.rev)
    rep = Report()

    bodies = find_chain_bodies(tree)
    for chain, spec in golden["chains"].items():
        if chain not in bodies:
            if chain == "testnet4" and spec.get("class") == "undecided":
                continue  # removing testnet4 entirely is one of the allowed outcomes
            rep.fail(f"chains.{chain}", f"none of {CHAIN_CLASSES[chain]} found under src/")
            continue
        check_chain(rep, chain, spec, *bodies[chain])
    check_checkpoints(rep, tree, golden["chains"])
    check_rpc_ports(rep, tree, golden["chains"])
    check_subsidy(rep, tree, golden)
    check_money(rep, tree, golden)
    check_build(rep, tree, golden["build"])
    check_symbols(rep, tree, golden["pow"]["required_symbols"])
    check_functional(rep, tree, golden["functional"])
    check_conflict_markers(rep, tree)
    for key, text in golden.get("decisions_pending", {}).items():
        rep.warn(f"decisions_pending.{key}", text.split(". ")[0] + ".")

    for line in rep.fails + rep.warns:
        print(line)
    print(f"\n{len(rep.fails)} failure(s), {len(rep.warns)} warning(s) against {golden_path.name}"
          f" [{opts.rev or 'working tree'}]")
    return 1 if rep.fails else 0


if __name__ == "__main__":
    sys.exit(main())
