// Copyright (c) 2026-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <dbwrapper.h>
#include <kernel/chainparams.h>
#include <pow.h>
#include <primitives/block.h>
#include <test/util/setup_common.h>
#include <uint256.h>
#include <util/fs.h>
#include <whive/hashdb.h>
#include <whive/pow_hash.h>

#include <boost/test/unit_test.hpp>

#include <memory>
#include <utility>
#include <vector>

BOOST_FIXTURE_TEST_SUITE(whive_hashdb_tests, BasicTestingSetup)

namespace {
DBParams MemoryParams()
{
    return DBParams{.path = "hashes", .cache_bytes = 1 << 20, .memory_only = true};
}

const Consensus::Params& MainConsensus()
{
    static const auto params{CChainParams::Main()};
    return params->GetConsensus();
}

//! Mainnet's genesis header: its hash meets its own target.
CBlockHeader ValidHeader()
{
    return CBlockHeader{CChainParams::Main()->GenesisBlock()};
}

//! The genesis header with a nonce whose hash misses the target.
CBlockHeader JunkHeader()
{
    CBlockHeader header{ValidHeader()};
    do {
        ++header.nNonce;
    } while (CheckProofOfWork(SerializeHashYespower(header), header.nBits, MainConsensus()));
    return header;
}
} // namespace

BOOST_AUTO_TEST_CASE(reference_keeps_cache_open)
{
    BOOST_REQUIRE(GetHashDB() == nullptr);
    SetHashDB(std::make_shared<CHashDB>(MemoryParams(), MainConsensus()));

    // A caller that took the cache before it was closed can still use it...
    std::shared_ptr<CHashDB> held{GetHashDB()};
    BOOST_REQUIRE(held != nullptr);
    const std::weak_ptr<CHashDB> watch{held};
    SetHashDB(nullptr);
    BOOST_CHECK(GetHashDB() == nullptr);
    BOOST_CHECK(!watch.expired());
    BOOST_CHECK(held->BlockHash(ValidHeader()) == MainConsensus().hashGenesisBlock);

    // ...and the database closes when the last such caller lets go.
    held.reset();
    BOOST_CHECK(watch.expired());
}

BOOST_AUTO_TEST_CASE(stores_only_valid_proof_of_work)
{
    CHashDB db{MemoryParams(), MainConsensus()};
    const CBlockHeader valid{ValidHeader()};
    const CBlockHeader junk{JunkHeader()};

    BOOST_CHECK(db.BlockHash(valid) == MainConsensus().hashGenesisBlock);
    BOOST_CHECK(db.Exists(valid));

    const uint256 junk_hash{SerializeHashYespower(junk)};
    BOOST_CHECK(db.BlockHash(junk) == junk_hash);
    BOOST_CHECK(!db.Exists(junk));
    // Asked again, the junk header's hash still comes out right (from memory).
    BOOST_CHECK(db.BlockHash(junk) == junk_hash);
    BOOST_CHECK(!db.Exists(junk));
}

BOOST_AUTO_TEST_CASE(recent_junk_hashes_stay_apart)
{
    // More junk headers than the ring holds, each asked for twice: every
    // answer must be that header's own hash, whether it comes from the ring or
    // is recomputed after its slot was reused.
    CHashDB db{MemoryParams(), MainConsensus()};
    std::vector<std::pair<CBlockHeader, uint256>> junk;
    CBlockHeader header{ValidHeader()};
    while (junk.size() < 80) {
        ++header.nNonce;
        const uint256 hash{SerializeHashYespower(header)};
        if (!CheckProofOfWork(hash, header.nBits, MainConsensus())) junk.emplace_back(header, hash);
    }
    for (int round{0}; round < 2; ++round) {
        for (const auto& [h, hash] : junk) {
            BOOST_CHECK(db.BlockHash(h) == hash);
            BOOST_CHECK(!db.Exists(h));
        }
    }
}

BOOST_AUTO_TEST_CASE(failed_digest_is_a_miss)
{
    CHashDB db{MemoryParams(), MainConsensus()};
    const CBlockHeader valid{ValidHeader()};
    for (const uint256& bad : {uint256::ZERO, uint256{"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"}}) {
        db.Write(valid, bad);
        BOOST_CHECK(db.BlockHash(valid) == MainConsensus().hashGenesisBlock);
        uint256 stored;
        BOOST_CHECK(db.Read(valid, stored) && stored == MainConsensus().hashGenesisBlock);
    }
}

BOOST_AUTO_TEST_CASE(old_cache_is_rebuilt)
{
    const DBParams params{.path = m_path_root / "hashes", .cache_bytes = 1 << 20};
    const CBlockHeader valid{ValidHeader()};

    // A cache written by an earlier release: entries, no version.
    {
        CHashDB old{params, MainConsensus()};
        old.Write(valid, uint256::ZERO);
        BOOST_CHECK(!old.HasCurrentVersion());
    }
    {
        const auto db{OpenHashDB(params, MainConsensus())};
        BOOST_CHECK(db->HasCurrentVersion());
        BOOST_CHECK(!db->Exists(valid));
        db->BlockHash(valid);
    }
    // A current cache is kept as it is.
    {
        const auto db{OpenHashDB(params, MainConsensus())};
        BOOST_CHECK(db->HasCurrentVersion());
        BOOST_CHECK(db->Exists(valid));
    }
    // A new, empty cache just gets the version.
    const auto fresh{OpenHashDB(DBParams{.path = m_path_root / "hashes2", .cache_bytes = 1 << 20}, MainConsensus())};
    BOOST_CHECK(fresh->HasCurrentVersion());
}

BOOST_AUTO_TEST_SUITE_END()
