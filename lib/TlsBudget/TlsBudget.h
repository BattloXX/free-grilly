#pragma once
#include <stddef.h>

// Whether the heap has room for an HTTPS handshake. Plain C++ without Arduino, so
// test/test_tls_budget runs on the host: pio test -e native
//
// mbedTLS in the pinned framework keeps two 16 KB buffers per connection (in and out, each its own
// block, for the whole connection), plus smaller allocations during the handshake. See issue #113.
namespace tls {

constexpr size_t MIN_BLOCK = 17 * 1024;   // one 16 KB buffer and the allocator's overhead
constexpr size_t MIN_FREE  = 40 * 1024;   // both buffers and the handshake's own allocations

bool heap_fits(size_t free_bytes, size_t largest_block);

}  // namespace tls
