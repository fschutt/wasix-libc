// mprotect, madvise, posix_madvise and mincore on the mmap emulation.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            printf("line %d: %s (errno %d)\n", __LINE__, #cond, errno);  \
            return 1;                                                    \
        }                                                                \
    } while (0)

int main(void)
{
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    unsigned char *p = mmap(NULL, 3 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    CHECK(p != MAP_FAILED);
    memset(p, 0xab, 3 * page);

    // mprotect: accessible requests succeed, the rest fail loudly.
    CHECK(mprotect(p, 3 * page, PROT_READ | PROT_WRITE) == 0);
    CHECK(mprotect(p, page, PROT_READ) == 0);
    CHECK(mprotect(p, 0, PROT_READ | PROT_WRITE) == 0);
    errno = 0;
    CHECK(mprotect(p, page, PROT_NONE) == -1 && errno == ENOTSUP);
    errno = 0;
    CHECK(mprotect(p, page, PROT_READ | PROT_EXEC) == -1 && errno == ENOTSUP);
    errno = 0;
    CHECK(mprotect(p + 1, page, PROT_READ | PROT_WRITE) == -1 && errno == EINVAL);
    uint64_t mem = (uint64_t)__builtin_wasm_memory_size(0) * 65536;
    if (mem + page <= UINTPTR_MAX) {
        errno = 0;
        CHECK(mprotect((void *)(uintptr_t)mem, page, PROT_READ | PROT_WRITE) == -1 && errno == ENOMEM);
    }

    // madvise: MADV_DONTNEED zero-fills, other advice is ignored.
    CHECK(madvise(p, page, MADV_DONTNEED) == 0);
    CHECK(p[0] == 0 && p[page - 1] == 0 && p[page] == 0xab);
    CHECK(madvise(p, 3 * page, MADV_WILLNEED) == 0);
    CHECK(p[page] == 0xab);
    errno = 0;
    CHECK(madvise(p, page, 12345) == -1 && errno == EINVAL);
    CHECK(posix_madvise(p, page, POSIX_MADV_SEQUENTIAL) == 0);
    CHECK(posix_madvise(p, page, POSIX_MADV_DONTNEED) == 0);
    CHECK(p[page] == 0xab);
    CHECK(posix_madvise(p, page, 99) == EINVAL);

    // mincore: every mapped page is resident; an unmapped page is ENOMEM.
    unsigned char vec[3] = {0, 0, 0};
    CHECK(mincore(p, 3 * page, vec) == 0);
    CHECK(vec[0] == 1 && vec[1] == 1 && vec[2] == 1);
    CHECK(munmap(p + page, page) == 0);
    errno = 0;
    CHECK(mincore(p, 3 * page, vec) == -1 && errno == ENOMEM);
    CHECK(munmap(p, 3 * page) == 0);

    // A shared file mapping made read-only cannot be made writable: its
    // writes would never reach the file.
    int fd = open("/work/m.bin", O_RDWR | O_CREAT | O_TRUNC, 0644);
    CHECK(fd >= 0);
    CHECK(ftruncate(fd, (off_t)page) == 0);
    unsigned char *f = mmap(NULL, page, PROT_READ, MAP_SHARED, fd, 0);
    CHECK(f != MAP_FAILED);
    CHECK(mprotect(f, page, PROT_READ) == 0);
    errno = 0;
    CHECK(mprotect(f, page, PROT_READ | PROT_WRITE) == -1 && errno == ENOTSUP);
    errno = 0;
    CHECK(madvise(f, page, MADV_DONTNEED) == -1 && errno == EINVAL);
    CHECK(munmap(f, page) == 0);
    close(fd);

    printf("ok\n");
    return 0;
}
