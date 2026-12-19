// open() and openat() with an access mode of 0 must open the file read-only,
// as on every POSIX system where O_RDONLY is 0.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int read_hello(int fd, const char *what)
{
    char buf[8] = {0};
    if (fd < 0) {
        printf("%s: open failed: %s\n", what, strerror(errno));
        return 1;
    }
    ssize_t n = read(fd, buf, sizeof buf);
    if (n != 5 || memcmp(buf, "hello", 5) != 0) {
        printf("%s: read returned %zd: %s\n", what, n, strerror(errno));
        return 1;
    }
    close(fd);
    return 0;
}

int main(void)
{
    int w = open("/work/f.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (w < 0 || write(w, "hello", 5) != 5) {
        printf("create: %s\n", strerror(errno));
        return 1;
    }
    close(w);

    if (read_hello(open("/work/f.txt", 0), "open(path, 0)"))
        return 1;

    int dir = open("/work", O_RDONLY | O_DIRECTORY);
    if (dir < 0) {
        printf("open dir: %s\n", strerror(errno));
        return 1;
    }
    if (read_hello(openat(dir, "f.txt", O_CLOEXEC), "openat(dir, path, O_CLOEXEC)"))
        return 1;
    close(dir);

    printf("ok\n");
    return 0;
}
