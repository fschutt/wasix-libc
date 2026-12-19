// stat reports default permission bits (0644 files, 0755 directories,
// 0777 symlinks) instead of 0, as the filestat carries none.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int check(const char *what, int r, const struct stat *st, mode_t type, mode_t perm)
{
    if (r != 0) {
        printf("%s: %s\n", what, strerror(errno));
        return 1;
    }
    if ((st->st_mode & S_IFMT) != type || (st->st_mode & 07777) != perm) {
        printf("%s: st_mode %o, want %o\n", what, (unsigned)st->st_mode, (unsigned)(type | perm));
        return 1;
    }
    return 0;
}

int main(void)
{
    struct stat st;
    int fd = open("/work/f", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        printf("open: %s\n", strerror(errno));
        return 1;
    }
    if (check("fstat(file)", fstat(fd, &st), &st, S_IFREG, 0644))
        return 1;
    close(fd);
    if (check("stat(file)", stat("/work/f", &st), &st, S_IFREG, 0644))
        return 1;
    if (check("stat(dir)", stat("/work", &st), &st, S_IFDIR, 0755))
        return 1;
    if (symlink("f", "/work/l") == 0 &&
        check("lstat(symlink)", lstat("/work/l", &st), &st, S_IFLNK, 0777))
        return 1;
    printf("ok\n");
    return 0;
}
