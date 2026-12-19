// madvise for the mmap emulation. Advice that only affects performance is
// accepted and ignored. MADV_DONTNEED zero-fills anonymous memory, as Linux
// does for private anonymous mappings; file-backed pages would have to be
// read from the file again, which the emulation cannot do, so that fails.

#define _GNU_SOURCE
#ifdef __wasilibc_unmodified_upstream
#define _WASI_EMULATED_MMAN
#else
#define _WASI_EMULATED_MMAN 1
#endif
#include <errno.h>
#include <string.h>
#include <sys/mman.h>

#include "mman_range.h"

int madvise(void *addr, size_t len, int advice) {
    uintptr_t start, end;
    int flags;
    int error = __wasilibc_mman_range(addr, len, &start, &end, &flags);
    if (error != 0) {
        errno = error;
        return -1;
    }
    switch (advice) {
    case MADV_NORMAL:
    case MADV_RANDOM:
    case MADV_SEQUENTIAL:
    case MADV_WILLNEED:
    case MADV_FREE:
    case MADV_DONTFORK:
    case MADV_DOFORK:
    case MADV_MERGEABLE:
    case MADV_UNMERGEABLE:
    case MADV_HUGEPAGE:
    case MADV_NOHUGEPAGE:
    case MADV_DONTDUMP:
    case MADV_DODUMP:
    case MADV_KEEPONFORK:
    case MADV_COLD:
    case MADV_PAGEOUT:
        return 0;
    case MADV_DONTNEED:
        if ((flags & __WASILIBC_MMAN_FILE) != 0) {
            errno = EINVAL;
            return -1;
        }
        memset((void *)start, 0, end - start);
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
}
