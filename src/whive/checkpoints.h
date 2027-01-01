// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_CHECKPOINTS_H
#define BITCOIN_WHIVE_CHECKPOINTS_H

#include <kernel/cs_main.h>
#include <sync.h>
#include <uint256.h>
#include <util/chaintype.h>

#include <map>

class CBlockIndex;
namespace node {
class BlockManager;
} // namespace node

namespace whive {

/** Block hashes, by height, that the chain must contain. */
using Checkpoints = std::map<int, uint256>;

/** A chain's checkpoints. Mainnet has the 11 that Whive v29 nodes enforce,
 *  up to height 250000, and one at 354000; the other chains have none.
 *  Upstream removed checkpoints in v30 (#31649); Whive keeps them so this
 *  release rejects at least the deep reorgs the live network rejects. */
const Checkpoints& GetCheckpoints(ChainType chain);

/** The highest checkpoint whose block is in the block index, or nullptr.
 *  As in v29, a header that would fork off below it is rejected; until the
 *  checkpoint block's header is known the checkpoint has no effect. */
const CBlockIndex* GetLastCheckpoint(const Checkpoints& checkpoints, const node::BlockManager& blockman)
    EXCLUSIVE_LOCKS_REQUIRED(::cs_main);

/** For unit tests: give regtest these checkpoints while the object lives.
 *  Only regtest can be overridden, so a test cannot change another chain's
 *  rules. */
class RegtestCheckpointsForTesting
{
public:
    explicit RegtestCheckpointsForTesting(Checkpoints checkpoints);
    ~RegtestCheckpointsForTesting();
    RegtestCheckpointsForTesting(const RegtestCheckpointsForTesting&) = delete;
    RegtestCheckpointsForTesting& operator=(const RegtestCheckpointsForTesting&) = delete;

private:
    const Checkpoints m_checkpoints;
};

} // namespace whive

#endif // BITCOIN_WHIVE_CHECKPOINTS_H
