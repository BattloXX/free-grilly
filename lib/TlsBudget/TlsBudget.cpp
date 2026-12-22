#include "TlsBudget.h"

namespace tls {

bool heap_fits(size_t free_bytes, size_t largest_block){
    return free_bytes >= MIN_FREE && largest_block >= MIN_BLOCK;
}

}  // namespace tls
