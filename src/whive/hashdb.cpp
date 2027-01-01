// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/hashdb.h>

#include <sync.h>

#include <utility>

namespace {
GlobalMutex g_hashdb_mutex;
std::shared_ptr<CHashDB> g_hashdb GUARDED_BY(g_hashdb_mutex);
} // namespace

CHashDB::CHashDB(const DBParams& params) : CDBWrapper{params} {}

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
