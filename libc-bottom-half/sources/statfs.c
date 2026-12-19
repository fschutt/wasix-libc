// WASIX has no call that reports file system statistics (statvfs fails
// too). statfs and fstatfs report a bad path or descriptor as such and
// otherwise fail with ENOSYS.
#include <errno.h>
#include <sys/stat.h>
#include <sys/statfs.h>

int statfs(const char *path, struct statfs *buf) {
    struct stat st;
    if (stat(path, &st) != 0)
        return -1;
    errno = ENOSYS;
    return -1;
}

int fstatfs(int fd, struct statfs *buf) {
    struct stat st;
    if (fstat(fd, &st) != 0)
        return -1;
    errno = ENOSYS;
    return -1;
}
