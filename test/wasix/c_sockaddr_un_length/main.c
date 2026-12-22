// The socket address conversion of bind, connect, sendto and sendmsg:
// - an AF_UNIX path ends at its NUL, so addrlen = sizeof(struct sockaddr_un)
//   works (it failed, and errno was -1);
// - errors are real errno values: ENAMETOOLONG, EINVAL, EAFNOSUPPORT.
// The descriptor is -1: an address that converts reaches the runtime and
// fails with EBADF there, one that does not fails before it. AF_UNIX names
// go to the runtime's *_path calls (engine-only).
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>

static int expect(const char *what, int r, int want)
{
    if (r != -1 || errno != want) {
        printf("%s: r %d errno %d, want -1 and errno %d\n", what, r, errno, want);
        return 1;
    }
    return 0;
}

// The address converted and the runtime refused the descriptor -1.
static int reached_runtime(const char *what, int r)
{
    if (r != -1 || (errno != EBADF && errno != ENOTSOCK)) {
        printf("%s: r %d errno %d, want -1 and EBADF or ENOTSOCK\n", what, r, errno);
        return 1;
    }
    return 0;
}

int main(void)
{
    struct sockaddr_un sun;
    memset(&sun, 0, sizeof sun);
    sun.sun_family = AF_UNIX;
    strcpy(sun.sun_path, "/tmp/sock");

    errno = 0;
    if (reached_runtime("bind(sizeof sun)", bind(-1, (struct sockaddr *)&sun, sizeof sun)))
        return 1;
    errno = 0;
    if (reached_runtime("connect(sizeof sun)", connect(-1, (struct sockaddr *)&sun, sizeof sun)))
        return 1;
    errno = 0;
    // No AF_UNIX datagrams in the runtime: an address for sendto is refused
    // after it is checked.
    if (expect("sendto(sizeof sun)", (int)sendto(-1, "x", 1, 0, (struct sockaddr *)&sun, sizeof sun), EOPNOTSUPP))
        return 1;

    // 107 bytes of path still fit; 108 do not.
    memset(sun.sun_path, 'a', 107);
    sun.sun_path[107] = '\0';
    errno = 0;
    if (reached_runtime("bind(107-byte path)", bind(-1, (struct sockaddr *)&sun, sizeof sun)))
        return 1;
    memset(sun.sun_path, 'a', sizeof sun.sun_path);
    errno = 0;
    if (expect("bind(108-byte path)", bind(-1, (struct sockaddr *)&sun, sizeof sun), ENAMETOOLONG))
        return 1;

    errno = 0;
    if (expect("bind(addrlen too big)", bind(-1, (struct sockaddr *)&sun, sizeof sun + 1), EINVAL))
        return 1;

    struct sockaddr_in sin;
    memset(&sin, 0, sizeof sin);
    sin.sin_family = AF_INET;
    errno = 0;
    if (expect("bind(short sockaddr_in)", bind(-1, (struct sockaddr *)&sin, 4), EINVAL))
        return 1;
    sin.sin_family = 12345;
    errno = 0;
    if (expect("bind(unknown family)", bind(-1, (struct sockaddr *)&sin, sizeof sin), EAFNOSUPPORT))
        return 1;
    printf("ok\n");
    return 0;
}
