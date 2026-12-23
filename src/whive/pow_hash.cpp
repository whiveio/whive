// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/pow_hash.h>

#include <primitives/block.h>
#include <serialize.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

extern "C" int yespower_hash(const char* input, char* output);

std::atomic<BlockHashCacheHook> g_block_hash_cache_hook{nullptr};

namespace {
/** Collects a header's serialization, the 80 bytes yespower hashes. */
class HeaderBytes
{
public:
    void write(std::span<const std::byte> src) { m_buf.insert(m_buf.end(), src.begin(), src.end()); }
    template <typename T>
    HeaderBytes& operator<<(const T& obj)
    {
        ::Serialize(*this, obj);
        return *this;
    }
    const std::vector<std::byte>& bytes() const { return m_buf; }

private:
    std::vector<std::byte> m_buf;
};

/** Stops the process. Unlike assert(), this cannot be compiled out with NDEBUG. */
[[noreturn]] void HashFailure(const char* what)
{
    std::fputs("Whive: block hash failed: ", stderr);
    std::fputs(what, stderr);
    std::fputs("\n", stderr);
    std::abort();
}
} // namespace

uint256 SerializeHashYespower(const CBlockHeader& header)
{
    HeaderBytes w;
    ::Serialize(w, header);
    if (w.bytes().size() != 80) HashFailure("header is not 80 bytes");

    // The result must never be a digest that was not actually computed: a
    // zero-initialised uint256 is below every difficulty target, so a
    // silently failed hash would make any block appear to satisfy
    // proof-of-work. yespower writes an all-ones digest on failure and returns
    // non-zero; either way the process stops here.
    uint256 result;
    if (yespower_hash(reinterpret_cast<const char*>(w.bytes().data()),
                      reinterpret_cast<char*>(result.begin())) != 0) {
        HashFailure("yespower returned an error");
    }
    return result;
}

uint256 WhiveBlockHash(const CBlockHeader& header)
{
    if (const BlockHashCacheHook hook{g_block_hash_cache_hook.load(std::memory_order_acquire)}) {
        return hook(header);
    }
    return SerializeHashYespower(header);
}
