// chmod, fchmod and fchmodat check their target: a missing path is ENOENT,
// a bad descriptor EBADF, an invalid flag EINVAL. An existing file gives 0.
// Run with a host directory mounted at /work.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define EXPECT(what, cond)                                       \
    do {                                                         \
        if (!(cond)) {                                           \
            printf("%s: errno %d (%s)\n", what, errno, strerror(errno)); \
            return 1;                                            \
        }                                                        \
    } while (0)

int main(void)
{
    int fd = open("/work/f", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    EXPECT("open", fd >= 0);
    int dir = open("/work", O_RDONLY | O_DIRECTORY);
    EXPECT("open dir", dir >= 0);

    EXPECT("chmod existing", chmod("/work/f", 0600) == 0);
    EXPECT("chmod dir", chmod("/work", 0755) == 0);
    EXPECT("fchmod open fd", fchmod(fd, 0600) == 0);
    EXPECT("fchmodat existing", fchmodat(dir, "f", 0600, 0) == 0);

    errno = 0;
    EXPECT("chmod missing is ENOENT", chmod("/work/missing", 0600) == -1 && errno == ENOENT);
    errno = 0;
    // The error is the one stat gives for this path (Linux: ENOTDIR).
    EXPECT("chmod under a file fails as stat does",
           chmod("/work/f/x", 0600) == -1 && (errno == ENOTDIR || errno == ENOENT));
    errno = 0;
    EXPECT("fchmod(-1) is EBADF", fchmod(-1, 0600) == -1 && errno == EBADF);
    errno = 0;
    EXPECT("fchmodat missing is ENOENT", fchmodat(dir, "missing", 0600, 0) == -1 && errno == ENOENT);
    errno = 0;
    EXPECT("fchmodat bad flag is EINVAL", fchmodat(dir, "f", 0600, 0x4000) == -1 && errno == EINVAL);

    if (symlink("f", "/work/l") == 0) {
        EXPECT("fchmodat follows the link", fchmodat(dir, "l", 0600, 0) == 0);
        errno = 0;
        EXPECT("fchmodat NOFOLLOW on a link is EOPNOTSUPP",
               fchmodat(dir, "l", 0600, AT_SYMLINK_NOFOLLOW) == -1 && errno == EOPNOTSUPP);
    }
    close(fd);
    errno = 0;
    EXPECT("fchmod closed fd is EBADF", fchmod(fd, 0600) == -1 && errno == EBADF);
    printf("ok\n");
    return 0;
}
