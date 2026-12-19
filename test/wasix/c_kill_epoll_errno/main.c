// kill and epoll_ctl fail with -1 and errno, not with the errno value as
// the return value.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

int main(void)
{
    errno = 0;
    int r = kill(999999, SIGTERM);
    if (r != -1 || errno != ESRCH) {
        printf("kill(no such pid): r %d errno %d, want -1 ESRCH\n", r, errno);
        return 1;
    }

    int ep = epoll_create1(0);
    if (ep < 0) {
        printf("epoll_create1: %s\n", strerror(errno));
        return 1;
    }
    struct epoll_event ev = {.events = EPOLLIN, .data.fd = 1000};
    errno = 0;
    r = epoll_ctl(ep, EPOLL_CTL_ADD, 1000, &ev);
    // Linux says EBADF; runtimes differ, but it must be -1 with errno set.
    if (r != -1 || errno == 0) {
        printf("epoll_ctl(bad fd): r %d errno %d, want -1 and an errno\n", r, errno);
        return 1;
    }
    errno = 0;
    r = epoll_ctl(1000, EPOLL_CTL_DEL, 0, NULL);
    if (r != -1 || errno != EBADF) {
        printf("epoll_ctl(bad epfd): r %d errno %d, want -1 EBADF\n", r, errno);
        return 1;
    }
    printf("ok\n");
    return 0;
}
