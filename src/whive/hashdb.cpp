// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/hashdb.h>

#include <logging.h>
#include <pow.h>
#include <primitives/block.h>
#include <streams.h>
#include <sync.h>
#include <util/fs.h>
#include <whive/pow_hash.h>

#include <algorithm>
#include <string>
#include <utility>

namespace {
//! Serializes to 14 bytes, so it cannot collide with a header key (80 bytes).
const std::string VERSION_KEY{"cache_version"};

//! A digest yespower did not really produce: v29 stored all-zero hashes when
//! hashing failed, and yespower writes all-ones on failure.
bool IsFailedDigest(const uint256& hash)
{
    return hash.IsNull() || std::ranges::all_of(hash, [](unsigned char b) { return b == 0xff; });
}

GlobalMutex g_hashdb_mutex;
std::shared_ptr<CHashDB> g_hashdb GUARDED_BY(g_hashdb_mutex);
} // namespace

CHashDB::CHashDB(const DBParams& params, const Consensus::Params& consensus)
    : CDBWrapper{params}, m_consensus{consensus} {}

bool CHashDB::HasCurrentVersion() const
{
    int version{0};
    return Read(VERSION_KEY, version) && version == CACHE_VERSION;
}

void CHashDB::WriteCurrentVersion()
{
    Write(VERSION_KEY, CACHE_VERSION, /*fSync=*/true);
}

uint256 CHashDB::BlockHash(const CBlockHeader& header)
{
    uint256 hash;
    if (Read(header, hash) && !IsFailedDigest(hash)) return hash;

    DataStream serialized{};
    serialized << header;
    std::vector<std::byte> key{serialized.begin(), serialized.end()};
    {
        LOCK(m_recent_mutex);
        for (const Recent& r : m_recent) {
            if (r.header == key) return r.hash;
        }
    }

    hash = SerializeHashYespower(header);
    if (CheckProofOfWork(hash, header.nBits, m_consensus)) {
        Write(header, hash);
    } else {
        LOCK(m_recent_mutex);
        m_recent[m_recent_next] = Recent{std::move(key), hash};
        m_recent_next = (m_recent_next + 1) % RECENT_SIZE;
    }
    return hash;
}

std::shared_ptr<CHashDB> OpenHashDB(DBParams params, const Consensus::Params& consensus)
{
    auto db{std::make_shared<CHashDB>(params, consensus)};
    if (db->HasCurrentVersion()) return db;
    if (!db->IsEmpty()) {
        LogInfo("Rebuilding the yespower hash cache in %s: it was written by an earlier release\n", fs::PathToString(params.path));
        db.reset();
        params.wipe_data = true;
        db = std::make_shared<CHashDB>(params, consensus);
    }
    db->WriteCurrentVersion();
    return db;
}

std::shared_ptr<CHashDB> GetHashDB()
{
    LOCK(g_hashdb_mutex);
    return g_hashdb;
}

void SetHashDB(std::shared_ptr<CHashDB> db)
{
    std::shared_ptr<CHashDB> old;
    {
        LOCK(g_hashdb_mutex);
        old = std::exchange(g_hashdb, std::move(db));
    }
    // old is released here, outside the lock: if it is the last reference,
    // closing LevelDB must not hold up callers of GetHashDB.
}
