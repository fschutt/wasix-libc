// Engine-only (fd_flock, fd_lock_range): flock locks belong to the open
// file description, fcntl record locks to the process, lockf maps to the
// record locks. Two opens of one file conflict under flock even in one
// process; record locks conflict only across processes.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

#define PATH "/work/lockfile"

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            printf("line %d: %s failed: errno %d\n", __LINE__, #cond, errno);   \
            return 1;                                                           \
        }                                                                       \
    } while (0)

#define EXPECT(call, err)                                                       \
    do {                                                                        \
        errno = 0;                                                              \
        if ((call) != -1 || errno != (err)) {                                   \
            printf("line %d: %s: errno %d, want %d\n", __LINE__, #call, errno, err); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static int lk(int fd, int cmd, short type, off_t start, off_t len)
{
    struct flock fl = {.l_type = type, .l_whence = SEEK_SET, .l_start = start, .l_len = len};
    return fcntl(fd, cmd, &fl);
}

static int flock_cases(void)
{
    int a = open(PATH, O_RDWR | O_CREAT, 0644);
    int b = open(PATH, O_RDWR);
    int r = open(PATH, O_RDONLY);
    int p[2];
    CHECK(a >= 0 && b >= 0 && r >= 0 && pipe(p) == 0);

    CHECK(flock(a, LOCK_EX) == 0);
    EXPECT(flock(b, LOCK_EX | LOCK_NB), EWOULDBLOCK);
    EXPECT(flock(b, LOCK_SH | LOCK_NB), EWOULDBLOCK);
    // A dup shares the open file description, and so the lock.
    int d = dup(a);
    CHECK(d >= 0 && flock(d, LOCK_EX | LOCK_NB) == 0);
    CHECK(close(d) == 0);
    EXPECT(flock(b, LOCK_EX | LOCK_NB), EWOULDBLOCK);
    CHECK(flock(a, LOCK_UN) == 0);

    // Shared locks, also on a read-only fd.
    CHECK(flock(b, LOCK_SH | LOCK_NB) == 0);
    CHECK(flock(r, LOCK_SH | LOCK_NB) == 0);
    EXPECT(flock(a, LOCK_EX | LOCK_NB), EWOULDBLOCK);
    // The last close of a description drops its lock.
    CHECK(close(b) == 0 && close(r) == 0);
    CHECK(flock(a, LOCK_EX | LOCK_NB) == 0);
    CHECK(flock(a, LOCK_UN) == 0);

    EXPECT(flock(a, 99), EINVAL);
    EXPECT(flock(a, LOCK_SH | LOCK_EX), EINVAL);
    EXPECT(flock(-1, LOCK_EX), EBADF);
    // A pipe has no file to lock.
    EXPECT(flock(p[0], LOCK_EX), EINVAL);
    CHECK(close(a) == 0 && close(p[0]) == 0 && close(p[1]) == 0);
    return 0;
}

static int record_cases(void)
{
    int a = open(PATH, O_RDWR);
    int b = open(PATH, O_RDWR);
    int r = open(PATH, O_RDONLY);
    int p[2];
    CHECK(a >= 0 && b >= 0 && r >= 0 && pipe(p) == 0);

    // The own locks never conflict, through any fd.
    CHECK(lk(a, F_SETLK, F_WRLCK, 0, 10) == 0);
    CHECK(lk(b, F_SETLK, F_WRLCK, 5, 10) == 0);
    struct flock fl = {.l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 100};
    CHECK(fcntl(b, F_GETLK, &fl) == 0 && fl.l_type == F_UNLCK);
    CHECK(lseek(a, 0, SEEK_SET) == 0 && lockf(a, F_TEST, 10) == 0);
    CHECK(lockf(a, F_TLOCK, 10) == 0 && lockf(a, F_ULOCK, 10) == 0);

    EXPECT(lk(r, F_SETLK, F_WRLCK, 0, 1), EBADF);
    EXPECT(lk(a, F_SETLK, 7, 0, 1), EINVAL);
    EXPECT(lk(a, F_SETLK, F_WRLCK, -5, 1), EINVAL);
    EXPECT(lk(a, F_OFD_SETLK, F_WRLCK, 0, 1), EINVAL);
    EXPECT(lk(a, F_OFD_GETLK, F_WRLCK, 0, 1), EINVAL);
    EXPECT(lk(p[1], F_SETLK, F_WRLCK, 0, 1), EINVAL);
    EXPECT(lk(-1, F_SETLK, F_WRLCK, 0, 1), EBADF);
    EXPECT(lockf(a, 99, 1), EINVAL);
    CHECK(lk(a, F_SETLK, F_UNLCK, 0, 0) == 0);
    CHECK(close(a) == 0 && close(b) == 0 && close(r) == 0);
    CHECK(close(p[0]) == 0 && close(p[1]) == 0);
    return 0;
}

#ifndef __wasm_exception_handling__
// With exception handling, unistd.h declares no fork.

// The child's side: it sees the parent's locks, then waits in F_SETLKW.
static int child(int b, int ready)
{
    int c = open(PATH, O_RDWR);
    CHECK(c >= 0);
    struct flock fl = {.l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 5, .l_len = 1};
    CHECK(fcntl(c, F_GETLK, &fl) == 0);
    CHECK(fl.l_type == F_WRLCK && fl.l_whence == SEEK_SET && fl.l_start == 0 && fl.l_len == 10);
    CHECK(fl.l_pid == getppid());
    EXPECT(lk(c, F_SETLK, F_RDLCK, 5, 1), EAGAIN);
    CHECK(lk(c, F_SETLK, F_RDLCK, 20, 5) == 0);
    EXPECT(lk(c, F_SETLK, F_WRLCK, 25, 1), EAGAIN);
    CHECK(lk(c, F_SETLK, F_WRLCK, 40, 10) == 0);
    // The parent closed another fd of the file: its lock on 60 is gone.
    CHECK(lk(c, F_SETLK, F_WRLCK, 60, 10) == 0);

    CHECK(lseek(c, 0, SEEK_SET) == 0);
    EXPECT(lockf(c, F_TEST, 10), EACCES);
    EXPECT(lockf(c, F_TLOCK, 10), EAGAIN);
    CHECK(lseek(c, 40, SEEK_SET) == 0 && lockf(c, F_TEST, 10) == 0);

    // The inherited fd shares the parent's flock; a new open does not.
    CHECK(flock(b, LOCK_EX | LOCK_NB) == 0);
    EXPECT(flock(c, LOCK_EX | LOCK_NB), EWOULDBLOCK);

    CHECK(write(ready, "r", 1) == 1);
    CHECK(lk(c, F_SETLKW, F_WRLCK, 0, 10) == 0);
    CHECK(write(ready, "g", 1) == 1);
    return 0;
}

static int two_process_cases(void)
{
    int a = open(PATH, O_RDWR);
    int b = open(PATH, O_RDWR);
    int p[2];
    CHECK(a >= 0 && b >= 0 && pipe(p) == 0);
    CHECK(lk(a, F_SETLK, F_WRLCK, 0, 10) == 0);
    CHECK(lk(a, F_SETLK, F_RDLCK, 20, 10) == 0);
    CHECK(flock(b, LOCK_EX) == 0);
    // Closing any fd of the file drops all of the process's record locks,
    // so the lock on 60 goes again; take the others once more after it.
    CHECK(lk(a, F_SETLK, F_WRLCK, 60, 10) == 0);
    int t = open(PATH, O_RDONLY);
    CHECK(t >= 0 && close(t) == 0);
    CHECK(lk(a, F_SETLK, F_WRLCK, 0, 10) == 0);
    CHECK(lk(a, F_SETLK, F_RDLCK, 20, 10) == 0);

    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        close(p[0]);
        _exit(child(b, p[1]));
    }
    CHECK(close(p[1]) == 0);
    char ch = 0;
    CHECK(read(p[0], &ch, 1) == 1 && ch == 'r');
    // The child waits for the range 0..10 while the parent holds it.
    struct pollfd pfd = {.fd = p[0], .events = POLLIN};
    CHECK(poll(&pfd, 1, 300) == 0);
    CHECK(lk(a, F_SETLK, F_UNLCK, 0, 10) == 0);
    CHECK(read(p[0], &ch, 1) == 1 && ch == 'g');
    int status = 0;
    CHECK(waitpid(pid, &status, 0) == pid);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        printf("child: status %d\n", status);
        return 1;
    }
    // The child's locks died with it.
    struct flock fl = {.l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 0};
    CHECK(fcntl(a, F_GETLK, &fl) == 0 && fl.l_type == F_UNLCK);
    CHECK(flock(b, LOCK_UN) == 0);
    CHECK(close(a) == 0 && close(b) == 0 && close(p[0]) == 0);
    return 0;
}
#endif

int main(void)
{
    if (flock_cases() || record_cases())
        return 1;
#ifndef __wasm_exception_handling__
    if (two_process_cases())
        return 1;
#endif
    printf("ok\n");
    return 0;
}
