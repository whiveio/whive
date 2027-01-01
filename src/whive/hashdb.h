// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_HASHDB_H
#define BITCOIN_WHIVE_HASHDB_H

#include <dbwrapper.h>

#include <memory>

/** Cache of yespower block hashes in <datadir>/hashes, keyed by the
 *  serialized 80-byte header. The key and value formats are shared with every
 *  earlier release, so existing caches stay valid. */
class CHashDB : public CDBWrapper
{
public:
    explicit CHashDB(const DBParams& params);
};

/** The cache the node has open, or nullptr. A caller keeps the database alive
 *  for as long as it holds the returned pointer, so closing the cache while
 *  another thread is hashing cannot free the database under it. */
std::shared_ptr<CHashDB> GetHashDB();
void SetHashDB(std::shared_ptr<CHashDB> db);

#endif // BITCOIN_WHIVE_HASHDB_H
