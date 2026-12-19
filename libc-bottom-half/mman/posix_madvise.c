// posix_madvise for the mmap emulation. All POSIX advice only affects
// performance (POSIX_MADV_DONTNEED included, unlike MADV_DONTNEED), so it is
// checked and ignored.

#ifdef __wasilibc_unmodified_upstream
#define _WASI_EMULATED_MMAN
#else
#define _WASI_EMULATED_MMAN 1
#endif
#include <errno.h>
#include <sys/mman.h>

#include "mman_range.h"

int posix_madvise(void *addr, size_t len, int advice) {
    uintptr_t start, end;
    int flags;
    int error = __wasilibc_mman_range(addr, len, &start, &end, &flags);
    if (error != 0)
        return error;
    switch (advice) {
    case POSIX_MADV_NORMAL:
    case POSIX_MADV_RANDOM:
    case POSIX_MADV_SEQUENTIAL:
    case POSIX_MADV_WILLNEED:
    case POSIX_MADV_DONTNEED:
        return 0;
    default:
        return EINVAL;
    }
}
