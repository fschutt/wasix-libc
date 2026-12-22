// ENGINE: needs proc_exit_signal (fschutt/wasmer fix/wasix-exit-signal-status).
// A child that a signal's default action ends reaches the parent's waitpid as
// WIFSIGNALED with that signal:
// - SIGTERM sent to a child that installed a handler for another signal;
// - SIGQUIT raised (default action: core);
// - abort() with SIGABRT at its default, with a SIGABRT handler that returns
//   (the handler runs first), and with SIGABRT ignored.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int ready[2];

static void on_signal(int sig)
{
    if (sig == SIGABRT)
        (void)write(ready[1], "h", 1);
}

static void handle(int sig, void (*handler)(int))
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sigaction(sig, &sa, NULL);
}

enum mode { TERM_SENT, QUIT_RAISED, ABORT_DEFAULT, ABORT_HANDLED, ABORT_IGNORED };

static _Noreturn void child(enum mode m)
{
    switch (m) {
    case TERM_SENT:
        handle(SIGUSR1, on_signal);
        (void)write(ready[1], "r", 1);
        for (;;)
            sleep(1);
    case QUIT_RAISED:
        raise(SIGQUIT);
        break;
    case ABORT_DEFAULT:
        abort();
    case ABORT_HANDLED:
        handle(SIGABRT, on_signal);
        abort();
    case ABORT_IGNORED:
        handle(SIGABRT, SIG_IGN);
        abort();
    }
    _exit(99);
}

static int run(const char *what, enum mode m, int want_sig, char want_byte)
{
    if (pipe(ready) != 0) {
        printf("%s: pipe: %s\n", what, strerror(errno));
        return 1;
    }
    pid_t pid = fork();
    if (pid < 0) {
        printf("%s: fork: %s\n", what, strerror(errno));
        return 1;
    }
    if (pid == 0) {
        close(ready[0]);
        child(m);
    }
    close(ready[1]);
    int bad = 0;
    char c = 0;
    if (want_byte) {
        if (read(ready[0], &c, 1) != 1 || c != want_byte) {
            printf("%s: want '%c' from the child, got '%c'\n", what, want_byte, c);
            bad = 1;
        }
    }
    if (m == TERM_SENT && kill(pid, SIGTERM) != 0) {
        printf("%s: kill: %s\n", what, strerror(errno));
        return 1;
    }
    int status = 0;
    if (waitpid(pid, &status, 0) != pid) {
        printf("%s: waitpid: %s\n", what, strerror(errno));
        return 1;
    }
    close(ready[0]);
    if (!WIFSIGNALED(status) || WTERMSIG(status) != want_sig) {
        printf("%s: status %#x: signaled %d, signal %d, exit %d; want signal %d\n", what,
               status, WIFSIGNALED(status), WIFSIGNALED(status) ? WTERMSIG(status) : 0,
               WIFEXITED(status) ? WEXITSTATUS(status) : -1, want_sig);
        bad = 1;
    }
    return bad;
}

int main(void)
{
#ifdef __wasm_exception_handling__
    printf("ok (no fork with exception handling)\n");
    return 0;
#else
    int bad = 0;
    bad |= run("SIGTERM to a child with a SIGUSR1 handler", TERM_SENT, SIGTERM, 'r');
    bad |= run("raise(SIGQUIT)", QUIT_RAISED, SIGQUIT, 0);
    bad |= run("abort()", ABORT_DEFAULT, SIGABRT, 0);
    bad |= run("abort() with a SIGABRT handler that returns", ABORT_HANDLED, SIGABRT, 'h');
    bad |= run("abort() with SIGABRT ignored", ABORT_IGNORED, SIGABRT, 0);
    if (bad)
        return 1;
    printf("ok\n");
    return 0;
#endif
}
