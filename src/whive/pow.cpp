// Copyright (c) 2014 The Dash Core developers (DarkGravityWave)
// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/pow.h>

#include <arith_uint256.h>
#include <chain.h>
#include <primitives/block.h>
#include <util/check.h>

unsigned int DarkGravityWaveCraneFromWindow(std::span<const DgwWindowEntry> window,
                                            int64_t parent_height,
                                            const Consensus::Params& params)
{
    /* current difficulty formula, dash - DarkGravity v3, written by Evan Duffield - evan@dash.org */
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    const int64_t nPastBlocks = 12;

    // make sure we have at least (nPastBlocks + 1) blocks, otherwise just return powLimit
    if (parent_height <= nPastBlocks || window.size() < DGW_WINDOW_SIZE) {
        return bnPowLimit.GetCompact();
    }

    // window is oldest-first: window.back() is the parent, window[size-1-i] is
    // the i-th ancestor, and window.front() is the parent's 12th ancestor,
    // which supplies the older end of the timespan.
    const size_t last{window.size() - 1};

    // Average the last nPastBlocks targets. Summing them first would overflow
    // arith_uint256 on a chain whose powLimit is near 2^256 (Whive's signet is
    // 2^255, and 12 such targets sum past 2^258), so accumulate the quotients
    // and the remainders separately. This is exact --
    // floor(sum/n) == sum(floor(t_i/n)) + floor(sum(t_i mod n)/n) -- and cannot
    // overflow: the quotient sum is at most powLimit and the remainder sum at
    // most nPastBlocks*(nPastBlocks-1).
    arith_uint256 bnPastTargetAvg = 0;
    arith_uint256 bnRemainders = 0;
    const arith_uint256 bnPastBlocks{static_cast<uint64_t>(nPastBlocks)};

    for (int64_t nCountBlocks = 1; nCountBlocks <= nPastBlocks; nCountBlocks++) {
        arith_uint256 bnTarget = arith_uint256().SetCompact(window[last - (nCountBlocks - 1)].nBits);
        arith_uint256 bnQuotient{bnTarget};
        bnQuotient /= bnPastBlocks;
        bnPastTargetAvg += bnQuotient;
        bnRemainders += bnTarget - bnQuotient * bnPastBlocks;
    }

    bnRemainders /= bnPastBlocks;
    bnPastTargetAvg += bnRemainders;

    arith_uint256 bnNew(bnPastTargetAvg);

    int64_t nActualTimespan = window[last].nTime - window[last - nPastBlocks].nTime;
    // NOTE: is this accurate? nActualTimespan counts it for (nPastBlocks - 1) blocks only...
    int64_t nTargetTimespan = nPastBlocks * params.nPowTargetSpacing;

    if (nActualTimespan < nTargetTimespan/3)
        nActualTimespan = nTargetTimespan/3;
    if (nActualTimespan > nTargetTimespan*3)
        nActualTimespan = nTargetTimespan*3;

    // Retarget: bnNew = bnNew * nActualTimespan / nTargetTimespan.
    //
    // Multiplying first overflows arith_uint256 on a chain whose powLimit is
    // near 2^256, because nActualTimespan can be up to nTargetTimespan*3. So
    // divide first to bound the product and add the remainder term back, which
    // keeps the result exact:
    //   q = bnNew / T,  r = bnNew - q*T,  result = q*A + (r*A)/T
    // Here r < T, so r*A < T*A <= 3*T^2, which is tiny. Only q*A can still
    // exceed the range, and exactly when it does the true result is >= 2^256
    // and therefore above powLimit, so clamping is then the correct answer.
    const arith_uint256 bnTarget{static_cast<uint64_t>(nTargetTimespan)};
    const arith_uint256 bnActual{static_cast<uint64_t>(nActualTimespan)};
    arith_uint256 bnQuot{bnNew};
    bnQuot /= bnTarget;
    const arith_uint256 bnRem{bnNew - bnQuot * bnTarget};

    arith_uint256 bnMaxQuot{~arith_uint256{}};
    bnMaxQuot /= bnActual;
    if (bnQuot > bnMaxQuot) {
        bnNew = bnPowLimit;
    } else {
        arith_uint256 bnRemScaled{bnRem * bnActual};
        bnRemScaled /= bnTarget;
        bnNew = bnQuot * bnActual + bnRemScaled;
    }

    if (bnNew > bnPowLimit) {
        bnNew = bnPowLimit;
    }

    return bnNew.GetCompact();
}

unsigned int DarkGravityWaveCrane(const CBlockIndex* pindexLast, const Consensus::Params& params)
{
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    constexpr int64_t nPastBlocks = 12;

    if (!pindexLast || pindexLast->nHeight <= nPastBlocks) {
        return bnPowLimit.GetCompact();
    }

    // Collect the ancestors the computation reads, oldest-first.
    DgwWindowEntry window[DGW_WINDOW_SIZE];
    const CBlockIndex* pindex = pindexLast;
    for (size_t i = 0; i < DGW_WINDOW_SIZE; ++i) {
        if (!pindex) return bnPowLimit.GetCompact(); // defensive: avoid null deref
        window[DGW_WINDOW_SIZE - 1 - i] = DgwWindowEntry{pindex->nBits, pindex->GetBlockTime()};
        pindex = pindex->pprev;
    }

    return DarkGravityWaveCraneFromWindow(window, pindexLast->nHeight, params);
}

unsigned int WhiveGetNextWorkRequired(const CBlockIndex* pindexLast, const CBlockHeader* pblock,
                                      const Consensus::Params& params)
{
    assert(pindexLast != nullptr);

    // Regtest: constant difficulty. No deployed chain sets this flag.
    if (params.fPowNoRetargeting) return pindexLast->nBits;

    // origin/master runs DarkGravityWave unconditionally. The upgrade line's
    // fc45c09c63 also returned powLimit on fPowAllowMinDifficultyBlocks chains
    // (testnet) after a 2 x spacing gap; that changes testnet validity
    // relative to deployed nodes and is pending a decision, so it is not
    // ported. See whive/golden.json decisions_pending.
    return DarkGravityWaveCrane(pindexLast, params);
}

bool PermittedDifficultyTransitionDGW(const Consensus::Params& params,
                                      std::span<const DgwWindowEntry> window,
                                      int64_t parent_height,
                                      unsigned int current_nBits)
{
    if (params.fPowAllowMinDifficultyBlocks) return true;
    if (params.fPowNoRetargeting) {
        return window.empty() || window.back().nBits == current_nBits;
    }
    // Below height 12 the expected target is powLimit; require it exactly.
    const unsigned int nBitsExpected = DarkGravityWaveCraneFromWindow(window, parent_height, params);

    arith_uint256 bnTargetExpected;
    arith_uint256 bnTargetCurrent;
    bool fNegative1, fOverflow1, fNegative2, fOverflow2;
    bnTargetExpected.SetCompact(nBitsExpected, &fNegative1, &fOverflow1);
    bnTargetCurrent.SetCompact(current_nBits, &fNegative2, &fOverflow2);

    if (fNegative1 || fOverflow1 || fNegative2 || fOverflow2) return false;
    return bnTargetCurrent == bnTargetExpected;
}

void DgwHeaderWindow::Seed(const CBlockIndex& chain_start)
{
    std::vector<DgwWindowEntry> back;
    for (const CBlockIndex* p{&chain_start}; p != nullptr && back.size() < DGW_WINDOW_SIZE; p = p->pprev) {
        back.push_back(DgwWindowEntry{p->nBits, p->GetBlockTime()});
    }
    m_entries.assign(back.rbegin(), back.rend());
}

void DgwHeaderWindow::Push(const CBlockHeader& header)
{
    m_entries.push_back(DgwWindowEntry{header.nBits, header.GetBlockTime()});
    if (m_entries.size() > DGW_WINDOW_SIZE) m_entries.erase(m_entries.begin());
}
