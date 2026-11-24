// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_POW_HASH_H
#define BITCOIN_WHIVE_POW_HASH_H

#include <uint256.h>

#include <atomic>

class CBlockHeader;

/** The yespower hash of a block header, computed directly. On Whive this is
 *  the block hash as well as the proof-of-work hash. */
uint256 SerializeHashYespower(const CBlockHeader& header);

/** Optional block-hash cache.
 *
 * Computing a yespower hash is a memory-hard evaluation, so the node caches
 * results in a LevelDB (see whive/hashdb.h). That database lives in the node
 * library and the consensus library must not depend on it, so the cache is
 * reached through this hook instead of by name. With no hook installed -- in
 * bitcoin-tx and bitcoin-util, in tests, and before the node opens the
 * database -- the hash is computed directly.
 *
 * The pointer is atomic because block hashes are computed on many threads
 * while the hook is installed and cleared on the init/shutdown thread.
 */
using BlockHashCacheHook = uint256 (*)(const CBlockHeader&);
extern std::atomic<BlockHashCacheHook> g_block_hash_cache_hook;

/** The block hash: from the cache when one is installed, else computed. */
uint256 WhiveBlockHash(const CBlockHeader& header);

#endif // BITCOIN_WHIVE_POW_HASH_H
