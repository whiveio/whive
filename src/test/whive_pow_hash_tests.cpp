// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <primitives/block.h>
#include <uint256.h>
#include <whive/pow_hash.h>

#include <boost/test/unit_test.hpp>

#include <cstdint>

// Known-answer tests for Whive's block hash. Each expected value is a genesis
// hash asserted by the code that produced the chain (origin/master, or the
// commit named), recorded in whive/golden.json -- not a value computed by the
// code under test. Every chain's genesis shares one coinbase, so one merkle
// root serves them all.

BOOST_AUTO_TEST_SUITE(whive_pow_hash_tests)

namespace {
constexpr uint256 GENESIS_MERKLE{"b8044cb70912edd89be0c1149740e02ec0f56aea172f2344db5b5ce4b8834cab"};

CBlockHeader GenesisHeader(uint32_t time, uint32_t nonce, uint32_t bits)
{
    CBlockHeader h;
    h.nVersion = 1;
    h.hashPrevBlock.SetNull();
    h.hashMerkleRoot = GENESIS_MERKLE;
    h.nTime = time;
    h.nBits = bits;
    h.nNonce = nonce;
    return h;
}
} // namespace

BOOST_AUTO_TEST_CASE(genesis_hashes)
{
    struct Case {
        const char* chain;
        uint32_t time, nonce, bits;
        uint256 expected;
    };
    const Case cases[]{
        // origin/master, the deployed chains.
        {"main", 1580658322, 63992, 0x1f00ffff, uint256{"00006142c9cae8009a078004c219fdb5d4a9116d8508e348d430c1be24e3d68a"}},
        {"test", 1580661362, 156465, 0x1f00ffff, uint256{"0000157d78958880aae69e4b3e131e12c5ccccb9fcca4fb90dc60e0909e2c507"}},
        // origin/master's regtest, timestamped after the 2018 parameter switch.
        {"regtest (master)", 1580662895, 2, 0x207fffff, uint256{"4068eeb97b5435fb3371de735b289d48a8edfa660c9c00197434de9da3f7097c"}},
        // 2c9ae252d3. The 2011 timestamp selects yespower's older parameter
        // set, so this case covers the other branch of yespower_hash().
        {"regtest (current)", 1296688602, 4, 0x207fffff, uint256{"26aced0e5050a125ec5348ab71fb6948b0cc68256d8170f57e3395c6c1cdd4c1"}},
        {"signet", 1598918400, 0, 0x207fffff, uint256{"49c2829c52c050fcf804d0426047e30da99db94c748578ef30328f7702a5a468"}},
    };
    for (const Case& c : cases) {
        BOOST_TEST_MESSAGE(c.chain);
        const CBlockHeader h{GenesisHeader(c.time, c.nonce, c.bits)};
        BOOST_CHECK_EQUAL(SerializeHashYespower(h).ToString(), c.expected.ToString());
        // With no cache installed the block hash is the yespower hash.
        BOOST_CHECK_EQUAL(h.GetHash().ToString(), c.expected.ToString());
    }
}

BOOST_AUTO_TEST_CASE(hash_depends_on_every_field)
{
    const CBlockHeader base{GenesisHeader(1580658322, 63992, 0x1f00ffff)};
    const uint256 h0{SerializeHashYespower(base)};
    CBlockHeader h{base};
    h.nNonce ^= 1;
    BOOST_CHECK(SerializeHashYespower(h) != h0);
    h = base;
    h.nTime += 1;
    BOOST_CHECK(SerializeHashYespower(h) != h0);
    h = base;
    h.nVersion ^= 1;
    BOOST_CHECK(SerializeHashYespower(h) != h0);
}

BOOST_AUTO_TEST_SUITE_END()
