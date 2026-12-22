// Range checks shared by mprotect, madvise, posix_madvise and mincore.
//
// Without an MMU every byte of linear memory below its current size is
// mapped readable and writable. Pages that the mmap emulation in mman.c has
// taken back into its free pool count as unmapped, as they would be after
// munmap on any system.

#ifndef __wasilibc_mman_range_h
#define __wasilibc_mman_range_h

#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include <__macro_PAGESIZE.h>

#define __WASILIBC_MMAN_FILE 1
#define __WASILIBC_MMAN_SHARED_NO_WRITEBACK 2

#ifndef __WASILIBC_MMAN_QUERY_DEFINITION
// Defined in mman.c. Weak, so that these functions do not link mman.c in.
__attribute__((__weak__, __visibility__("hidden")))
int __wasilibc_mman_query(uintptr_t start, uintptr_t end, int *flags);

// Returns 0 or an errno value; on success [*start, *end) is the range
// rounded up to whole pages and *flags describes it.
static inline int __wasilibc_mman_range(void *addr, size_t len,
                                        uintptr_t *start, uintptr_t *end,
                                        int *flags) {
    uintptr_t s = (uintptr_t)addr;
    if ((s & (PAGESIZE - 1)) != 0)
        return EINVAL;
    uint64_t e = (uint64_t)s + (((uint64_t)len + PAGESIZE - 1) & ~(uint64_t)(PAGESIZE - 1));
    uint64_t mem = (uint64_t)__builtin_wasm_memory_size(0) * 65536;
    if (e > mem || e > UINTPTR_MAX)
        return ENOMEM;
    *start = s;
    *end = (uintptr_t)e;
    *flags = 0;
    if (s != *end && __wasilibc_mman_query &&
        __wasilibc_mman_query(s, *end, flags) != 0)
        return ENOMEM;
    return 0;
}
#endif

#endif
