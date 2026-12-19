// WASIX has no file locks yet: the runtime would have to hold them, so that
// other processes see them. flock checks its arguments and then fails with
// ENOSYS rather than pretending that a lock is held.
#include <errno.h>
#include <sys/file.h>
#include <sys/stat.h>

int flock(int fd, int op) {
    int kind = op & ~LOCK_NB;
    if (kind != LOCK_SH && kind != LOCK_EX && kind != LOCK_UN) {
        errno = EINVAL;
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st) != 0)
        return -1;
    errno = ENOSYS;
    return -1;
}
