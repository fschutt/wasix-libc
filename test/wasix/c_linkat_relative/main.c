// linkat() with two relative names: each of them is expanded on its own.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    struct stat a, b;
    int fd = open("linkat_from", O_WRONLY | O_CREAT, 0644);
    if (fd < 0 || write(fd, "a", 1) != 1 || close(fd)) return 1;
    unlink("linkat_to");
    if (linkat(AT_FDCWD, "linkat_from", AT_FDCWD, "linkat_to", 0)) {
        printf("linkat: %s\n", strerror(errno));
        return 1;
    }
    if (stat("linkat_from", &a) || stat("linkat_to", &b) || b.st_size != 1) {
        printf("the names are not one file\n");
        return 1;
    }
    unlink("linkat_from");
    unlink("linkat_to");
    printf("ok\n");
    return 0;
}
