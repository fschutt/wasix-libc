// mprotect for the mmap emulation. There is no MMU, so memory stays
// readable and writable whatever is asked. A request that keeps memory
// accessible is granted, as mmap grants it; PROT_NONE and PROT_EXEC cannot
// be honoured and fail with ENOTSUP, as POSIX allows.

#ifdef __wasilibc_unmodified_upstream
#define _WASI_EMULATED_MMAN
#else
#define _WASI_EMULATED_MMAN 1
#endif
#include <errno.h>
#include <sys/mman.h>

#include "mman_range.h"

int mprotect(void *addr, size_t len, int prot) {
    uintptr_t start, end;
    int flags;
    int error = __wasilibc_mman_range(addr, len, &start, &end, &flags);
    if (error != 0) {
        errno = error;
        return -1;
    }
    if (prot == PROT_NONE || (prot & ~(PROT_READ | PROT_WRITE)) != 0) {
        errno = ENOTSUP;
        return -1;
    }
    // A shared file mapping made without PROT_WRITE keeps no descriptor to
    // write back through, so writes would silently never reach the file.
    if ((prot & PROT_WRITE) != 0 &&
        (flags & __WASILIBC_MMAN_SHARED_NO_WRITEBACK) != 0) {
        errno = ENOTSUP;
        return -1;
    }
    return 0;
}
