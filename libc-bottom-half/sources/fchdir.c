// WASIX changes the working directory by path only, and a descriptor does
// not tell its path. fchdir checks the descriptor and then fails with
// ENOSYS until the runtime can change directory by descriptor.
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

int fchdir(int fd) {
    struct stat st;
    if (fstat(fd, &st) != 0)
        return -1;
    if (!S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return -1;
    }
    errno = ENOSYS;
    return -1;
}
