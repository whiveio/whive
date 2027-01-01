// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chain.h>
#include <consensus/validation.h>
#include <pow.h>
#include <primitives/block.h>
#include <test/util/setup_common.h>
#include <uint256.h>
#include <validation.h>
#include <versionbits.h>
#include <whive/checkpoints.h>

#include <boost/test/unit_test.hpp>

#include <string>

namespace {
struct CheckpointsSetup : public TestChain100Setup {
    /** A header with valid proof of work on top of the block at `height`. */
    CBlockHeader ForkHeader(int height, uint8_t salt)
    {
        const CBlockIndex* prev{WITH_LOCK(::cs_main, return m_node.chainman->ActiveChain()[height])};
        BOOST_REQUIRE(prev);
        CBlockHeader header;
        header.nVersion = VERSIONBITS_TOP_BITS;
        header.hashPrevBlock = prev->GetBlockHash();
        header.hashMerkleRoot = uint256{salt};
        header.nTime = prev->GetBlockTime() + 1;
        header.nBits = GetNextWorkRequired(prev, &header, m_node.chainman->GetConsensus());
        while (!CheckProofOfWork(header.GetHash(), header.nBits, m_node.chainman->GetConsensus())) ++header.nNonce;
        return header;
    }

    /** "" if the header is accepted, else the reject reason. */
    std::string Submit(const CBlockHeader& header)
    {
        BlockValidationState state;
        if (m_node.chainman->ProcessNewBlockHeaders({{header}}, /*min_pow_checked=*/true, state)) return "";
        return state.GetRejectReason();
    }

    uint256 HashAt(int height)
    {
        return WITH_LOCK(::cs_main, return m_node.chainman->ActiveChain()[height]->GetBlockHash());
    }
};
} // namespace

BOOST_AUTO_TEST_SUITE(whive_checkpoints_tests)

BOOST_AUTO_TEST_CASE(checkpoint_lists)
{
    const whive::Checkpoints& main{whive::GetCheckpoints(ChainType::MAIN)};
    BOOST_CHECK_EQUAL(main.size(), 12U);
    BOOST_CHECK_EQUAL(main.begin()->first, 11111);
    BOOST_CHECK_EQUAL(main.rbegin()->first, 354000);
    BOOST_CHECK(main.at(250000) == uint256{"000000a7d49c4f4a6110e6e4e2224a72c7c57fa1d1d7fcef945758117d2fab06"});
    BOOST_CHECK(main.rbegin()->second == uint256{"0000065b5792d49c7a773a42c9f48ae4fc135666de36a30eeed973bd67e8eb9f"});
    for (const ChainType chain : {ChainType::TESTNET, ChainType::TESTNET4, ChainType::SIGNET, ChainType::REGTEST}) {
        BOOST_CHECK(whive::GetCheckpoints(chain).empty());
    }
    {
        const whive::RegtestCheckpointsForTesting override{{{5, uint256::ONE}}};
        BOOST_CHECK_EQUAL(whive::GetCheckpoints(ChainType::REGTEST).size(), 1U);
        BOOST_CHECK(whive::GetCheckpoints(ChainType::MAIN) == main);
    }
    BOOST_CHECK(whive::GetCheckpoints(ChainType::REGTEST).empty());
}

BOOST_FIXTURE_TEST_CASE(fork_below_checkpoint, CheckpointsSetup)
{
    // No checkpoints: a fork from deep in the chain is an ordinary valid header.
    BOOST_CHECK_EQUAL(Submit(ForkHeader(40, 1)), "");

    const whive::RegtestCheckpointsForTesting override{{{50, HashAt(50)}}};
    WITH_LOCK(::cs_main, BOOST_CHECK_EQUAL(whive::GetLastCheckpoint(whive::GetCheckpoints(ChainType::REGTEST), m_node.chainman->m_blockman)->nHeight, 50));

    // Forking off below the checkpoint is rejected, as on Whive v29.
    BOOST_CHECK_EQUAL(Submit(ForkHeader(40, 2)), "bad-fork-prior-to-checkpoint");
    BOOST_CHECK_EQUAL(Submit(ForkHeader(48, 3)), "bad-fork-prior-to-checkpoint");
    // A new block at the checkpoint's own height or above is not: v29 only
    // rejects heights strictly below the checkpoint.
    BOOST_CHECK_EQUAL(Submit(ForkHeader(49, 4)), "");
    BOOST_CHECK_EQUAL(Submit(ForkHeader(60, 5)), "");
    // A header already accepted stays accepted.
    BOOST_CHECK_EQUAL(Submit(ForkHeader(40, 1)), "");
}

BOOST_FIXTURE_TEST_CASE(unknown_checkpoint_has_no_effect, CheckpointsSetup)
{
    // A checkpoint whose block is not in the index is skipped, so the
    // highest one that is indexed applies.
    const whive::RegtestCheckpointsForTesting override{{{30, HashAt(30)}, {90, uint256::ONE}}};
    WITH_LOCK(::cs_main, BOOST_CHECK_EQUAL(whive::GetLastCheckpoint(whive::GetCheckpoints(ChainType::REGTEST), m_node.chainman->m_blockman)->nHeight, 30));
    BOOST_CHECK_EQUAL(Submit(ForkHeader(20, 6)), "bad-fork-prior-to-checkpoint");
    BOOST_CHECK_EQUAL(Submit(ForkHeader(40, 7)), "");
}

BOOST_AUTO_TEST_SUITE_END()
