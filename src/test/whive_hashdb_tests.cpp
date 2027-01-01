// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <dbwrapper.h>
#include <test/util/setup_common.h>
#include <uint256.h>
#include <whive/hashdb.h>

#include <boost/test/unit_test.hpp>

#include <memory>

BOOST_FIXTURE_TEST_SUITE(whive_hashdb_tests, BasicTestingSetup)

namespace {
DBParams MemoryParams()
{
    return DBParams{.path = "hashes", .cache_bytes = 1 << 20, .memory_only = true};
}
} // namespace

BOOST_AUTO_TEST_CASE(reference_keeps_cache_open)
{
    BOOST_REQUIRE(GetHashDB() == nullptr);
    SetHashDB(std::make_shared<CHashDB>(MemoryParams()));

    // A caller that took the cache before it was closed can still use it...
    std::shared_ptr<CHashDB> held{GetHashDB()};
    BOOST_REQUIRE(held != nullptr);
    const std::weak_ptr<CHashDB> watch{held};
    SetHashDB(nullptr);
    BOOST_CHECK(GetHashDB() == nullptr);
    BOOST_CHECK(!watch.expired());
    held->Write(1, uint256::ONE);
    uint256 read;
    BOOST_CHECK(held->Read(1, read) && read == uint256::ONE);

    // ...and the database closes when the last such caller lets go.
    held.reset();
    BOOST_CHECK(watch.expired());
}

BOOST_AUTO_TEST_SUITE_END()
