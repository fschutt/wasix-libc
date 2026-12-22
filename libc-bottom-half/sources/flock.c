// flock through the runtime (engine-only fd_flock): the open file
// description holds the lock, and every process of the runtime instance
// sees it.
#include <errno.h>
#include <sys/file.h>
#include <wasi/api.h>

int flock(int fd, int op) {
    int kind = op & ~LOCK_NB;
    if (kind != LOCK_SH && kind != LOCK_EX && kind != LOCK_UN) {
        errno = EINVAL;
        return -1;
    }
    __wasi_errno_t error = __wasi_fd_flock(fd, op);
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}
