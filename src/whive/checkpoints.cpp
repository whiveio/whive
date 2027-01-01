// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/checkpoints.h>

#include <node/blockstorage.h>

#include <atomic>
#include <ranges>

namespace whive {
namespace {

// Up to 250000: from the Whive v29 build the live mainnet nodes run
// (fc45c09c63 src/kernel/chainparams.cpp). Guarded by whive/golden.json.
const Checkpoints MAIN_CHECKPOINTS{
    {11111, uint256{"0000002160e0166d61a870f71d2539435f82b23d6dd62dc30b130f3e7e2f6ef4"}},
    {33333, uint256{"000000f3d6ece60807f11ec7db2b3ab81bf6168d0debb738aee09def276993f9"}},
    {74000, uint256{"0000007789b5c8dd87f2a8fb31d18b3639fc60b1866991e191d6828c92ebc45a"}},
    {105000, uint256{"0000000a1fc213f643f073e02dfbbac76cc540980b52bed2594734cfaf67c10c"}},
    {134444, uint256{"0000000305dc9b1fc7f5a80db1775504bfe8269d2d1212a50012f318846fd762"}},
    {168000, uint256{"000000259a253a9ac6d87ffb829d4be85a8b5f2f8bf2afb18888248c36d000db"}},
    {193000, uint256{"0000002e0d43bc178b6956d69ff6a5b3801e3f1845e5e3886546852c00711b9f"}},
    {210000, uint256{"0000003848bb322d9f644bb8349e7cc842c5020f5167e946410cd3e8bb676523"}},
    {216116, uint256{"0000007c05a79cbb762d53539939aa7ca75f9003bcff9718e8abe56db1096c73"}},
    {225430, uint256{"000001366e106deb7e4b5f5b1f20037035fd27198b881830fa2efda89e1cef31"}},
    {250000, uint256{"000000a7d49c4f4a6110e6e4e2224a72c7c57fa1d1d7fcef945758117d2fab06"}},
    // Added for 31.4; the same block as defaultAssumeValid.
    {354000, uint256{"0000065b5792d49c7a773a42c9f48ae4fc135666de36a30eeed973bd67e8eb9f"}},
};

const Checkpoints NO_CHECKPOINTS{};

std::atomic<const Checkpoints*> g_regtest_checkpoints{nullptr};

} // namespace

const Checkpoints& GetCheckpoints(ChainType chain)
{
    switch (chain) {
    case ChainType::MAIN:
        return MAIN_CHECKPOINTS;
    case ChainType::REGTEST:
        if (const Checkpoints* override{g_regtest_checkpoints.load(std::memory_order_acquire)}) return *override;
        return NO_CHECKPOINTS;
    case ChainType::TESTNET:
    case ChainType::TESTNET4:
    case ChainType::SIGNET:
        return NO_CHECKPOINTS;
    }
    return NO_CHECKPOINTS;
}

const CBlockIndex* GetLastCheckpoint(const Checkpoints& checkpoints, const node::BlockManager& blockman)
{
    AssertLockHeld(::cs_main);
    for (const auto& [height, hash] : checkpoints | std::views::reverse) {
        if (const CBlockIndex* pindex{blockman.LookupBlockIndex(hash)}) return pindex;
    }
    return nullptr;
}

RegtestCheckpointsForTesting::RegtestCheckpointsForTesting(Checkpoints checkpoints)
    : m_checkpoints{std::move(checkpoints)}
{
    g_regtest_checkpoints.store(&m_checkpoints, std::memory_order_release);
}

RegtestCheckpointsForTesting::~RegtestCheckpointsForTesting()
{
    g_regtest_checkpoints.store(nullptr, std::memory_order_release);
}

} // namespace whive
