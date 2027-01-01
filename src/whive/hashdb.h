// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_HASHDB_H
#define BITCOIN_WHIVE_HASHDB_H

#include <consensus/params.h>
#include <dbwrapper.h>
#include <sync.h>
#include <uint256.h>

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

class CBlockHeader;

/** Cache of yespower block hashes in <datadir>/hashes, keyed by the
 *  serialized 80-byte header, with the hash as the value, as in earlier
 *  releases.
 *
 *  Only hashes that meet their header's own proof-of-work target are stored,
 *  so junk headers cannot fill the disk: every stored entry cost real work.
 *  Earlier releases stored every hash they computed, and v29 could store an
 *  all-zero hash when hashing failed, so a cache without CACHE_VERSION is
 *  wiped when opened and refills as blocks are read. */
class CHashDB : public CDBWrapper
{
public:
    static constexpr int CACHE_VERSION{1};

    CHashDB(const DBParams& params, const Consensus::Params& consensus);

    /** The header's yespower hash: cached if present, else computed. */
    uint256 BlockHash(const CBlockHeader& header) EXCLUSIVE_LOCKS_REQUIRED(!m_recent_mutex);

    bool HasCurrentVersion() const;
    void WriteCurrentVersion();

private:
    struct Recent {
        std::vector<std::byte> header;
        uint256 hash;
    };
    //! Hashes too weak to store are remembered briefly, so a junk header that
    //! is hashed several times while it is rejected costs one evaluation.
    static constexpr size_t RECENT_SIZE{64};

    const Consensus::Params m_consensus;
    Mutex m_recent_mutex;
    std::array<Recent, RECENT_SIZE> m_recent GUARDED_BY(m_recent_mutex);
    size_t m_recent_next GUARDED_BY(m_recent_mutex){0};
};

/** Open the cache described by params, wiping it first if it was not
 *  written with the current CACHE_VERSION. */
std::shared_ptr<CHashDB> OpenHashDB(DBParams params, const Consensus::Params& consensus);

/** The cache the node has open, or nullptr. A caller keeps the database alive
 *  for as long as it holds the returned pointer, so closing the cache while
 *  another thread is hashing cannot free the database under it. */
std::shared_ptr<CHashDB> GetHashDB();
void SetHashDB(std::shared_ptr<CHashDB> db);

#endif // BITCOIN_WHIVE_HASHDB_H
