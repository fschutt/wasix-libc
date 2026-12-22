// ioctl(FIOCLEX) and ioctl(FIONCLEX) set and clear close-on-exec, the same
// flag fcntl(F_GETFD) reports.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(void)
{
    int fds[2];
    if (pipe(fds) != 0) {
        printf("pipe: %s\n", strerror(errno));
        return 1;
    }
    if (ioctl(fds[0], FIOCLEX) != 0) {
        printf("FIOCLEX: %s\n", strerror(errno));
        return 1;
    }
    if ((fcntl(fds[0], F_GETFD) & FD_CLOEXEC) == 0) {
        printf("FIOCLEX did not set FD_CLOEXEC\n");
        return 1;
    }
    if (ioctl(fds[0], FIONCLEX) != 0) {
        printf("FIONCLEX: %s\n", strerror(errno));
        return 1;
    }
    if ((fcntl(fds[0], F_GETFD) & FD_CLOEXEC) != 0) {
        printf("FIONCLEX did not clear FD_CLOEXEC\n");
        return 1;
    }
    if (ioctl(-1, FIOCLEX) != -1 || errno != EBADF) {
        printf("FIOCLEX on a bad descriptor: errno %d, want EBADF\n", errno);
        return 1;
    }
    printf("ok\n");
    return 0;
}
