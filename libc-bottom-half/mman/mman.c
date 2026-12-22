// mmap, munmap and msync: the runtime maps memory (engine-only).
//
// The runtime maps objects of the host into linear memory, so MAP_SHARED is
// shared: with the children of a fork, and with every program of the run
// that maps the same file. It keeps the table of the mappings, places them,
// and grows the memory for them.
//
// The page is the wasm page of 64 KiB, which sysconf(_SC_PAGESIZE) reports.
// Protections are not enforced: PROT_NONE and PROT_EXEC are refused rather
// than silently not meaning what the caller intended.

#ifdef __wasilibc_unmodified_upstream
#define _WASI_EMULATED_MMAN
#else
#define _WASI_EMULATED_MMAN 1
#endif
#include <errno.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <wasi/api.h>

void *mmap(void *addr, size_t length, int prot, int flags,
           int fd, off_t offset) {
    if (prot == PROT_NONE || (prot & PROT_EXEC) != 0 || offset < 0) {
        errno = EINVAL;
        return MAP_FAILED;
    }
    if (length >= PTRDIFF_MAX) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    uintptr_t at = 0;
    __wasi_errno_t error = __wasi_mmap((uintptr_t)addr, length, (uint32_t)prot,
                                       (uint32_t)flags, (__wasi_fd_t)fd,
                                       (__wasi_filesize_t)offset, &at);
    if (error != 0) {
        errno = error;
        return MAP_FAILED;
    }
    return (void *)at;
}

int munmap(void *addr, size_t length) {
    __wasi_errno_t error = __wasi_munmap((uintptr_t)addr, length);
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}

int msync(void *addr, size_t length, int flags) {
    __wasi_errno_t error = __wasi_msync((uintptr_t)addr, length, (uint32_t)flags);
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}
