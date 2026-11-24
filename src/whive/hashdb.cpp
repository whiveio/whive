// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/hashdb.h>

std::unique_ptr<CHashDB> phashdb;

CHashDB::CHashDB(DBParams params) : CDBWrapper{std::move(params)} {}
