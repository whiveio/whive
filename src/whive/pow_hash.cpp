// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <whive/pow_hash.h>

#include <primitives/block.h>
#include <serialize.h>
#include <util/check.h>

#include <cstddef>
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
} // namespace

uint256 SerializeHashYespower(const CBlockHeader& header)
{
    HeaderBytes w;
    ::Serialize(w, header);
    Assert(w.bytes().size() == 80);

    // The result must never be a digest that was not actually computed: a
    // zero-initialised uint256 is below every difficulty target, so a
    // silently failed hash would make any block appear to satisfy
    // proof-of-work. yespower writes an all-ones digest on failure and returns
    // non-zero; Assert() refuses either way and, unlike assert(), cannot be
    // compiled out with NDEBUG.
    uint256 result;
    Assert(yespower_hash(reinterpret_cast<const char*>(w.bytes().data()),
                         reinterpret_cast<char*>(result.begin())) == 0);
    return result;
}

uint256 WhiveBlockHash(const CBlockHeader& header)
{
    if (const BlockHashCacheHook hook{g_block_hash_cache_hook.load(std::memory_order_acquire)}) {
        return hook(header);
    }
    return SerializeHashYespower(header);
}
