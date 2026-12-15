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

extern std::unique_ptr<CHashDB> phashdb;

#endif // BITCOIN_WHIVE_HASHDB_H
