// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_POW_H
#define BITCOIN_WHIVE_POW_H

#include <consensus/params.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

class CBlockHeader;
class CBlockIndex;

/** The fields of one ancestor header that DarkGravityWave reads. */
struct DgwWindowEntry {
    uint32_t nBits;
    int64_t nTime;
};

/** DarkGravityWave averages 12 ancestor targets and divides by the timespan
 *  between the newest of them and the one before the oldest, so it needs 13
 *  ancestors in total. */
static constexpr size_t DGW_WINDOW_SIZE{13};

/** DarkGravityWave's expected nBits for the child of window.back().
 *
 *  `window` is oldest-first; `parent_height` is the height of window.back().
 *  Below height 13, or with fewer than DGW_WINDOW_SIZE entries, the answer is
 *  powLimit. Arithmetic is exact and overflow-safe; where origin/master's
 *  version does not overflow -- every input on mainnet and testnet -- the
 *  result is identical to it. */
unsigned int DarkGravityWaveCraneFromWindow(std::span<const DgwWindowEntry> window,
                                            int64_t parent_height,
                                            const Consensus::Params& params);

/** DarkGravityWave for the child of `pindexLast`, read from the block index. */
unsigned int DarkGravityWaveCrane(const CBlockIndex* pindexLast, const Consensus::Params& params);

/** Whive's GetNextWorkRequired. Upstream's delegates here. */
unsigned int WhiveGetNextWorkRequired(const CBlockIndex* pindexLast, const CBlockHeader* pblock,
                                      const Consensus::Params& params);

/** DGW-aware difficulty transition check for a header whose ancestors are
 *  known only as a window. `window` must hold DGW_WINDOW_SIZE entries
 *  whenever `parent_height` exceeds 12. */
bool PermittedDifficultyTransitionDGW(const Consensus::Params& params,
                                      std::span<const DgwWindowEntry> window,
                                      int64_t parent_height,
                                      unsigned int current_nBits);

/** Rolling window of the ancestors DGW reads, for headers sync, which must
 *  check difficulty without consulting the block index. */
class DgwHeaderWindow
{
public:
    /** Seed from the fork point: up to DGW_WINDOW_SIZE ancestors ending at
     *  `chain_start`. The only block-index read. */
    void Seed(const CBlockIndex& chain_start);
    /** Append a header accepted on top of the window. */
    void Push(const CBlockHeader& header);
    std::span<const DgwWindowEntry> Entries() const { return m_entries; }

private:
    std::vector<DgwWindowEntry> m_entries; // oldest first
};

#endif // BITCOIN_WHIVE_POW_H
