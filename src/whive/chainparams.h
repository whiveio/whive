// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_CHAINPARAMS_H
#define BITCOIN_WHIVE_CHAINPARAMS_H

#include <kernel/chainparams.h>

#include <memory>

/** Whive's chain parameters. Upstream's CChainParams factories delegate here,
 *  so upstream's own classes in kernel/chainparams.cpp are never used and their
 *  per-release value updates cannot reach a Whive node. */
namespace whive {
std::unique_ptr<const CChainParams> MainParams();
std::unique_ptr<const CChainParams> TestNetParams();
std::unique_ptr<const CChainParams> TestNet4Params();
std::unique_ptr<const CChainParams> SigNetParams(const CChainParams::SigNetOptions& options);
std::unique_ptr<const CChainParams> RegTestParams(const CChainParams::RegTestOptions& options);
} // namespace whive

#endif // BITCOIN_WHIVE_CHAINPARAMS_H
