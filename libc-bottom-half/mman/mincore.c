// mincore for the mmap emulation. Linear memory is never paged out from
// the program's point of view, so every mapped page is resident.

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

int mincore(void *addr, size_t len, unsigned char *vec) {
    uintptr_t start, end;
    int flags;
    int error = __wasilibc_mman_range(addr, len, &start, &end, &flags);
    if (error != 0) {
        errno = error;
        return -1;
    }
    memset(vec, 1, (end - start) / PAGESIZE);
    return 0;
}
