// Engine-only (proc_sigaction): the runtime knows each disposition, so a
// blocking call ends with EINTR as on Linux. A pipe read ends with EINTR
// after a handler without SA_RESTART and goes on with SA_RESTART; poll
// ends with EINTR after any handler; an ignored or blocked signal
// interrupts nothing.
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t handled;

static void on_alarm(int sig)
{
    (void)sig;
    handled++;
}

static int fails(const char *what, int r, int want_errno)
{
    if (r != -1 || errno != want_errno) {
        printf("%s: r %d errno %d, want -1 errno %d\n", what, r, errno, want_errno);
        return 1;
    }
    return 0;
}

#ifndef __wasm_exception_handling__
// With exception handling, unistd.h declares no fork.

enum mode { READ_NO_RESTART, READ_RESTART, READ_BLOCKED, POLL_RESTART, POLL_IGNORED };

static int install(enum mode m)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = m == POLL_IGNORED ? SIG_IGN : on_alarm;
    sa.sa_flags = (m == READ_RESTART || m == POLL_RESTART) ? SA_RESTART : 0;
    if (sigaction(SIGALRM, &sa, NULL) != 0)
        return -1;
    if (m == READ_BLOCKED) {
        sigset_t set;
        sigemptyset(&set);
        sigaddset(&set, SIGALRM);
        return sigprocmask(SIG_BLOCK, &set, NULL);
    }
    return 0;
}

// The child: blocks on the empty pipe `data` and reports how it ended.
// Exit 0 when the end is the expected one.
static int child(enum mode m, int data, int ready)
{
    if (install(m) != 0)
        return 10;
    if (write(ready, "r", 1) != 1)
        return 11;
    char c = 0;
    switch (m) {
    case READ_NO_RESTART: {
        ssize_t n = read(data, &c, 1);
        if (n != -1 || errno != EINTR || handled == 0) {
            printf("read without SA_RESTART: n %zd errno %d handled %d\n", n, errno, (int)handled);
            return 12;
        }
        return 0;
    }
    case READ_RESTART: {
        ssize_t n = read(data, &c, 1);
        if (n != 1 || c != 'x' || handled == 0) {
            printf("read with SA_RESTART: n %zd errno %d handled %d\n", n, errno, (int)handled);
            return 13;
        }
        return 0;
    }
    case READ_BLOCKED: {
        // A blocked signal stays pending and ends no call (no SA_RESTART).
        ssize_t n = read(data, &c, 1);
        if (n != 1 || c != 'x' || handled != 0) {
            printf("read with SIGALRM blocked: n %zd errno %d handled %d\n", n, errno, (int)handled);
            return 17;
        }
        return 0;
    }
    case POLL_RESTART:
    case POLL_IGNORED: {
        struct pollfd p = {.fd = data, .events = POLLIN};
        int n = poll(&p, 1, -1);
        if (m == POLL_RESTART && (n != -1 || errno != EINTR || handled == 0)) {
            printf("poll after a SA_RESTART handler: n %d errno %d handled %d\n", n, errno, (int)handled);
            return 14;
        }
        if (m == POLL_IGNORED && (n != 1 || !(p.revents & POLLIN))) {
            printf("poll with SIGALRM ignored: n %d errno %d revents %d\n", n, errno, p.revents);
            return 15;
        }
        return 0;
    }
    }
    return 16;
}

static void nap_ms(long ms)
{
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000};
    nanosleep(&ts, NULL);
}

// The parent: SIGALRM to the child every 100 ms. In the restart and ignore
// cases, after three signals it writes a byte, which ends the wait.
static int run(enum mode m, const char *name)
{
    int data[2], ready[2];
    if (pipe(data) != 0 || pipe(ready) != 0)
        return 1;
    pid_t pid = fork();
    if (pid < 0)
        return 1;
    if (pid == 0) {
        close(data[1]);
        close(ready[0]);
        _exit(child(m, data[0], ready[1]));
    }
    close(data[0]);
    close(ready[1]);
    char c;
    if (read(ready[0], &c, 1) != 1) {
        printf("%s: the child did not start\n", name);
        return 1;
    }
    int status = 0;
    for (int i = 0; i < 50; i++) {
        nap_ms(100);
        if (waitpid(pid, &status, WNOHANG) == pid)
            goto ended;
        kill(pid, SIGALRM);
        if (i == 3 && (m == READ_RESTART || m == READ_BLOCKED || m == POLL_IGNORED) && write(data[1], "x", 1) != 1)
            return 1;
    }
    printf("%s: the child is still blocked after 5 s\n", name);
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return 1;
ended:
    close(data[1]);
    close(ready[0]);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        printf("%s: child status %d\n", name, status);
        return 1;
    }
    return 0;
}
#endif

int main(void)
{
    struct sigaction sa, old;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_alarm;
    // As Linux: SIGKILL and SIGSTOP keep their disposition.
    errno = 0;
    if (fails("sigaction(SIGKILL)", sigaction(SIGKILL, &sa, NULL), EINVAL) ||
        fails("sigaction(SIGSTOP)", sigaction(SIGSTOP, &sa, NULL), EINVAL) ||
        fails("sigaction(0)", sigaction(0, &sa, NULL), EINVAL) ||
        fails("sigaction(65)", sigaction(65, &sa, NULL), EINVAL))
        return 1;
    if (sigaction(SIGKILL, NULL, &old) != 0 || old.sa_handler != SIG_DFL) {
        printf("query SIGKILL: %s\n", strerror(errno));
        return 1;
    }
    if (signal(SIGUSR1, on_alarm) == SIG_ERR || signal(SIGUSR1, SIG_DFL) != on_alarm) {
        printf("signal(SIGUSR1): %s\n", strerror(errno));
        return 1;
    }
#ifndef __wasm_exception_handling__
    if (run(READ_NO_RESTART, "read, no SA_RESTART") || run(READ_RESTART, "read, SA_RESTART") ||
        run(READ_BLOCKED, "read, SIGALRM blocked") ||
        run(POLL_RESTART, "poll, SA_RESTART") || run(POLL_IGNORED, "poll, SIG_IGN"))
        return 1;
#endif
    printf("ok\n");
    return 0;
}
