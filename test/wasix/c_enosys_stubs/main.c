// flock, fchdir and sched_getcpu link, report bad arguments as such, and
// otherwise fail with ENOSYS. statfs and fstatfs report a bad path or
// descriptor as such (their values are tested in c_statfs_statvfs).
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/statfs.h>
#include <sys/vfs.h>
#include <unistd.h>

#define EXPECT(call, err)                                                       \
    do {                                                                        \
        errno = 0;                                                              \
        if ((call) != -1 || errno != (err)) {                                   \
            printf("line %d: %s: errno %d, want %d\n", __LINE__, #call, errno, err); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

int main(void)
{
    int fd = open("/work/f", O_RDWR | O_CREAT, 0644);
    int dir = open("/work", O_RDONLY | O_DIRECTORY);
    struct statfs sfs;
    if (fd < 0 || dir < 0) {
        printf("open failed: errno %d\n", errno);
        return 1;
    }
    EXPECT(flock(fd, LOCK_EX), ENOSYS);
    EXPECT(flock(fd, LOCK_SH | LOCK_NB), ENOSYS);
    EXPECT(flock(fd, 99), EINVAL);
    EXPECT(flock(-1, LOCK_EX), EBADF);
    EXPECT(fchdir(dir), ENOSYS);
    EXPECT(fchdir(fd), ENOTDIR);
    EXPECT(fchdir(-1), EBADF);
    EXPECT(statfs("/work/missing", &sfs), ENOENT);
    EXPECT(fstatfs(-1, &sfs), EBADF);
    EXPECT(sched_getcpu(), ENOSYS);
    printf("ok\n");
    return 0;
}
