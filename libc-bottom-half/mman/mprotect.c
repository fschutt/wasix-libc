// mprotect: a request that keeps memory accessible is granted, as mmap grants
// it. The runtime does not enforce protections, so PROT_NONE and PROT_EXEC
// fail with ENOTSUP, as POSIX allows. PROT_WRITE for a shared mapping whose
// writes would never reach the file fails with EACCES (engine-only).

#ifdef __wasilibc_unmodified_upstream
#define _WASI_EMULATED_MMAN
#else
#define _WASI_EMULATED_MMAN 1
#endif
#include <errno.h>
#include <stdint.h>
#include <sys/mman.h>
#include <wasi/api.h>

int mprotect(void *addr, size_t len, int prot) {
    if (prot == PROT_NONE || (prot & ~(PROT_READ | PROT_WRITE)) != 0) {
        errno = ENOTSUP;
        return -1;
    }
    __wasi_errno_t error = __wasi_mprotect((uintptr_t)addr, len, (uint32_t)prot);
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}
