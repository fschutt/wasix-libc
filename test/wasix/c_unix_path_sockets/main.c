// ENGINE: needs sock_bind_path, sock_connect_path, sock_addr_local_path and
// sock_addr_peer_path (fschutt/wasmer feat/wasix-unix-path-sockets).
// AF_UNIX stream sockets through the libc: bind with addrlen = sizeof(struct
// sockaddr_un) on a path of 40 bytes and on an abstract name, a forked child
// connects and sends, getsockname and getpeername report the names (a path
// counts its NUL in addrlen, an abstract name does not, an accepted peer is
// unnamed), EADDRINUSE, ECONNREFUSED, ENOENT, ENAMETOOLONG and EOPNOTSUPP
// for a sendto address.
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("line %d: ", __LINE__);                                     \
            printf(__VA_ARGS__);                                               \
            printf(" (errno %d)\n", errno);                                    \
            fails++;                                                           \
        }                                                                      \
    } while (0)

#define OFF offsetof(struct sockaddr_un, sun_path)

// A path of 40 bytes: longer than the 16 bytes __wasi_addr_port_t can hold.
static const char PATH[] = "/tmp/c-unix-path-sockets-0123456789.sock";
static const char ABSTRACT[] = "\0c-unix-path-sockets";

static socklen_t make(struct sockaddr_un *sun, const char *name, size_t len)
{
    memset(sun, 0, sizeof *sun);
    sun->sun_family = AF_UNIX;
    memcpy(sun->sun_path, name, len);
    return sizeof *sun;
}

static void round_trip(const char *what, const char *name, size_t len, int is_path)
{
    struct sockaddr_un sun, got;
    socklen_t sl = make(&sun, name, len);
    // An abstract name is given with its exact length.
    if (!is_path)
        sl = OFF + len;

    int l = socket(AF_UNIX, SOCK_STREAM, 0);
    CHECK(l >= 0, "%s: socket", what);
    CHECK(bind(l, (struct sockaddr *)&sun, sl) == 0, "%s: bind", what);
    CHECK(listen(l, 4) == 0, "%s: listen", what);

    socklen_t want = OFF + len + (is_path ? 1 : 0);
    socklen_t gl = sizeof got;
    memset(&got, 0xff, sizeof got);
    CHECK(getsockname(l, (struct sockaddr *)&got, &gl) == 0, "%s: getsockname", what);
    CHECK(gl == want && got.sun_family == AF_UNIX && memcmp(got.sun_path, name, len) == 0,
          "%s: getsockname length %u, want %u", what, (unsigned)gl, (unsigned)want);

    int again = socket(AF_UNIX, SOCK_STREAM, 0);
    errno = 0;
    CHECK(bind(again, (struct sockaddr *)&sun, sl) == -1 && errno == EADDRINUSE, "%s: second bind", what);
    close(again);

    pid_t pid = fork();
    if (pid == 0) {
        int c = socket(AF_UNIX, SOCK_STREAM, 0);
        if (c < 0 || connect(c, (struct sockaddr *)&sun, sl) != 0)
            _exit(2);
        struct sockaddr_un peer;
        socklen_t pl = sizeof peer;
        if (getpeername(c, (struct sockaddr *)&peer, &pl) != 0 || pl != want ||
            memcmp(peer.sun_path, name, len) != 0)
            _exit(3);
        if (write(c, "hi", 2) != 2)
            _exit(4);
        close(c);
        _exit(0);
    }
    struct sockaddr_un from;
    socklen_t fl = sizeof from;
    int a = accept(l, (struct sockaddr *)&from, &fl);
    CHECK(a >= 0, "%s: accept", what);
    CHECK(fl == sizeof(sa_family_t) && from.sun_family == AF_UNIX,
          "%s: accepted peer length %u, want unnamed", what, (unsigned)fl);
    char buf[4] = {0};
    CHECK(read(a, buf, sizeof buf) == 2 && memcmp(buf, "hi", 2) == 0, "%s: read", what);
    int status = 0;
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
          "%s: child status %#x", what, status);
    close(a);
    close(l);

    // Nothing listens on the name any more.
    int c = socket(AF_UNIX, SOCK_STREAM, 0);
    errno = 0;
    int r = connect(c, (struct sockaddr *)&sun, sl);
    CHECK(r == -1 && (errno == ECONNREFUSED || (is_path && errno == ENOENT)),
          "%s: connect after close gave %d", what, r);
    close(c);
}

int main(void)
{
#ifdef __wasm_exception_handling__
    printf("ok (no fork with exception handling)\n");
    return 0;
#else
    round_trip("path", PATH, sizeof PATH - 1, 1);
    CHECK(unlink(PATH) == 0, "unlink");
    round_trip("abstract", ABSTRACT, sizeof ABSTRACT - 1, 0);

    struct sockaddr_un sun;
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    socklen_t sl = make(&sun, "/tmp/no-such-listener.sock", 26);
    errno = 0;
    CHECK(connect(s, (struct sockaddr *)&sun, sl) == -1 && errno == ENOENT, "connect to a missing path");
    memset(sun.sun_path, 'a', sizeof sun.sun_path);
    errno = 0;
    CHECK(bind(s, (struct sockaddr *)&sun, sizeof sun) == -1 && errno == ENAMETOOLONG, "108-byte path");
    sl = make(&sun, PATH, sizeof PATH - 1);
    errno = 0;
    CHECK(sendto(s, "x", 1, 0, (struct sockaddr *)&sun, sl) == -1 && errno == EOPNOTSUPP, "sendto address");
    close(s);

    if (fails)
        return 1;
    printf("ok\n");
    return 0;
#endif
}
