// The range check of mincore, madvise and posix_madvise: every byte of linear
// memory below its current size is mapped.

#ifndef __wasilibc_mman_range_h
#define __wasilibc_mman_range_h

#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include <__macro_PAGESIZE.h>

// Returns 0 or an errno value; on success [*start, *end) is the range
// rounded up to whole pages.
static inline int __wasilibc_mman_range(void *addr, size_t len,
                                        uintptr_t *start, uintptr_t *end) {
    uintptr_t s = (uintptr_t)addr;
    if ((s & (PAGESIZE - 1)) != 0)
        return EINVAL;
    uint64_t e = (uint64_t)s + (((uint64_t)len + PAGESIZE - 1) & ~(uint64_t)(PAGESIZE - 1));
    uint64_t mem = (uint64_t)__builtin_wasm_memory_size(0) * 65536;
    if (e > mem || e > UINTPTR_MAX)
        return ENOMEM;
    *start = s;
    *end = (uintptr_t)e;
    return 0;
}

#endif
