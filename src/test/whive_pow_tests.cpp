// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <arith_uint256.h>
#include <chain.h>
#include <consensus/params.h>
#include <random.h>
#include <uint256.h>
#include <whive/pow.h>

#include <boost/test/unit_test.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

BOOST_AUTO_TEST_SUITE(whive_pow_tests)

namespace {
/** Consensus values DGW reads, as deployed on mainnet and testnet
 *  (origin/master). Built by hand so this test does not depend on the
 *  chain parameters in the tree under test. */
Consensus::Params DeployedParams()
{
    Consensus::Params p{};
    p.powLimit = uint256{"0000ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"};
    p.nPowTargetSpacing = 10 * 60;
    p.nPowTargetTimespan = 14 * 24 * 60 * 60;
    p.fPowAllowMinDifficultyBlocks = false;
    p.fPowNoRetargeting = false;
    return p;
}

/** origin/master's DarkGravityWaveCrane (src/pow.cpp), arithmetic verbatim,
 *  reading the same 13 ancestors from a window instead of walking pprev.
 *  This is the code that validated the deployed chain. */
unsigned int MasterDGW(std::span<const DgwWindowEntry> w, int64_t parent_height, const Consensus::Params& params)
{
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    int64_t nPastBlocks = 12;
    if (parent_height <= nPastBlocks) return bnPowLimit.GetCompact();

    const size_t last{w.size() - 1}; // pindexLast
    arith_uint256 bnPastTargetAvg = 0;
    for (unsigned int nCountBlocks = 1; nCountBlocks <= nPastBlocks; nCountBlocks++) {
        arith_uint256 bnTarget = arith_uint256().SetCompact(w[last - (nCountBlocks - 1)].nBits);
        bnPastTargetAvg += bnTarget;
    }
    bnPastTargetAvg /= nPastBlocks;

    arith_uint256 bnNew(bnPastTargetAvg);
    int64_t nActualTimespan = w[last].nTime - w[last - nPastBlocks].nTime;
    int64_t nTargetTimespan = nPastBlocks * params.nPowTargetSpacing;
    if (nActualTimespan < nTargetTimespan/3)
        nActualTimespan = nTargetTimespan/3;
    if (nActualTimespan > nTargetTimespan*3)
        nActualTimespan = nTargetTimespan*3;
    bnNew *= nActualTimespan;
    bnNew /= nTargetTimespan;
    if (bnNew > bnPowLimit) bnNew = bnPowLimit;
    return bnNew.GetCompact();
}

/** A random valid target in [1, powLimit], in compact form. */
uint32_t RandomBits(FastRandomContext& rng, const arith_uint256& pow_limit)
{
    arith_uint256 t{UintToArith256(rng.rand256())};
    t >>= rng.randrange(256); // spread magnitudes across the whole range
    if (t > pow_limit) t = pow_limit;
    if (t == 0) t = 1;
    return t.GetCompact();
}
} // namespace

BOOST_AUTO_TEST_CASE(matches_master_on_random_windows)
{
    const Consensus::Params params{DeployedParams()};
    const arith_uint256 pow_limit{UintToArith256(params.powLimit)};
    FastRandomContext rng{/*fDeterministic=*/true};

    for (int iter = 0; iter < 100'000; ++iter) {
        std::array<DgwWindowEntry, DGW_WINDOW_SIZE> w;
        int64_t t{1'580'658'322 + int64_t(rng.randrange(400'000'000))};
        // Mostly realistic difficulty, sometimes every target at powLimit.
        const bool all_limit{rng.randrange(20) == 0};
        for (DgwWindowEntry& e : w) {
            e.nBits = all_limit ? pow_limit.GetCompact() : RandomBits(rng, pow_limit);
            // Gaps from -2h to +3h: timestamps may go backwards, and the
            // spread hits both timespan clamps.
            t += int64_t(rng.randrange(5 * 3600)) - 2 * 3600;
            e.nTime = t;
        }
        const int64_t height{13 + int64_t(rng.randrange(1'000'000))};
        BOOST_REQUIRE_EQUAL(DarkGravityWaveCraneFromWindow(w, height, params), MasterDGW(w, height, params));
    }
}

BOOST_AUTO_TEST_CASE(below_window_is_pow_limit)
{
    const Consensus::Params params{DeployedParams()};
    const unsigned int limit{UintToArith256(params.powLimit).GetCompact()};
    std::array<DgwWindowEntry, DGW_WINDOW_SIZE> w{};
    for (DgwWindowEntry& e : w) e = {0x1e008422, 1'700'000'000};
    for (int64_t h = 0; h <= 12; ++h) {
        BOOST_CHECK_EQUAL(DarkGravityWaveCraneFromWindow(w, h, params), limit);
    }
    // Too few entries is also powLimit, whatever the height.
    BOOST_CHECK_EQUAL(DarkGravityWaveCraneFromWindow(std::span{w}.first(12), 500, params), limit);
}

BOOST_AUTO_TEST_CASE(block_index_form_matches_window_form)
{
    const Consensus::Params params{DeployedParams()};
    FastRandomContext rng{/*fDeterministic=*/true};
    const arith_uint256 pow_limit{UintToArith256(params.powLimit)};

    std::vector<CBlockIndex> chain(40);
    int64_t t{1'580'658'322};
    for (size_t i = 0; i < chain.size(); ++i) {
        chain[i].nHeight = int(i);
        chain[i].pprev = i ? &chain[i - 1] : nullptr;
        chain[i].nBits = RandomBits(rng, pow_limit);
        t += int64_t(rng.randrange(1200));
        chain[i].nTime = uint32_t(t);
    }
    for (size_t tip = 0; tip < chain.size(); ++tip) {
        DgwHeaderWindow win;
        win.Seed(chain[tip]);
        BOOST_CHECK_EQUAL(DarkGravityWaveCrane(&chain[tip], params),
                          DarkGravityWaveCraneFromWindow(win.Entries(), chain[tip].nHeight, params));
    }
}

BOOST_AUTO_TEST_CASE(transition_check_requires_exact_target)
{
    const Consensus::Params params{DeployedParams()};
    std::array<DgwWindowEntry, DGW_WINDOW_SIZE> w{};
    int64_t t{1'700'000'000};
    for (DgwWindowEntry& e : w) e = {0x1e008422, t += 600};
    const unsigned int expected{DarkGravityWaveCraneFromWindow(w, 1000, params)};
    BOOST_CHECK(PermittedDifficultyTransitionDGW(params, w, 1000, expected));
    BOOST_CHECK(!PermittedDifficultyTransitionDGW(params, w, 1000, expected + 1));
    BOOST_CHECK(!PermittedDifficultyTransitionDGW(params, w, 1000, expected - 1));
    // Below the window the expected target is powLimit, required exactly.
    const unsigned int limit{UintToArith256(params.powLimit).GetCompact()};
    BOOST_CHECK(PermittedDifficultyTransitionDGW(params, w, 5, limit));
    BOOST_CHECK(!PermittedDifficultyTransitionDGW(params, w, 5, 0x1e008422));
}

BOOST_AUTO_TEST_SUITE_END()
