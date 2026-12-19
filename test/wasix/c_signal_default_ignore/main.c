// Signal delivery never calls SIG_IGN or a null default handler:
// - a signal before any sigaction call takes the POSIX default (CHLD, URG
//   and WINCH: ignore) instead of calling a null pointer, which trapped with
//   "uninitialized element", for example in a fork child;
// - SIG_IGN (the value 1) is not called as a function;
// - the default action of CHLD, URG and WINCH does not call SIG_IGN.
// __wasi_init_signals registers the callback at startup in every program, so
// a plain program reaches the null-default path too. With the argument
// "term", a SIGTERM before any sigaction call must still terminate the
// program (test.sh checks the exit status).
// __wasm_signal is libc's entry point for the host's signal callback; calling
// it directly delivers a signal without depending on host timing.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

void __wasm_signal(int sig);

static volatile sig_atomic_t got_usr2;

static void on_usr2(int sig)
{
    (void)sig;
    got_usr2++;
}

static void deliver_ignored_defaults(void)
{
    __wasm_signal(SIGCHLD);
    __wasm_signal(SIGURG);
    __wasm_signal(SIGWINCH);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "term") == 0) {
        // The default action of SIGTERM terminates, also before any
        // sigaction call.
        raise(SIGTERM);
        __wasm_signal(SIGTERM);
        printf("survived SIGTERM\n");
        return 0;
    }

    // 1. A plain program, before any sigaction call: through the host and
    //    directly.
    raise(SIGCHLD);
    raise(SIGURG);
    deliver_ignored_defaults();

#ifndef __wasm_exception_handling__
    // 2. A fork child that gets signals before any sigaction call, and the
    //    parent's SIGCHLD when it exits. (With exception handling, unistd.h
    //    declares no fork.)
    pid_t pid = fork();
    if (pid == 0) {
        raise(SIGCHLD);
        raise(SIGWINCH);
        deliver_ignored_defaults();
        _exit(0);
    }
    if (pid > 0) {
        int status = 0;
        if (waitpid(pid, &status, 0) != pid) {
            printf("waitpid: %s\n", strerror(errno));
            return 1;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            printf("child: status %#x, want exit 0\n", status);
            return 1;
        }
    } else if (errno != ENOSYS && errno != ENOTSUP) {
        printf("fork: %s\n", strerror(errno));
        return 1;
    }
#endif

    // 3. SIG_IGN is not called.
    if (signal(SIGUSR1, SIG_IGN) == SIG_ERR) {
        printf("signal(SIGUSR1, SIG_IGN): %s\n", strerror(errno));
        return 1;
    }
    __wasm_signal(SIGUSR1);
    raise(SIGUSR1);

    // 4. After a sigaction call (default_handler set), SIG_DFL for the
    //    ignored-by-default signals still does nothing.
    signal(SIGCHLD, SIG_DFL);
    signal(SIGWINCH, SIG_DFL);
    deliver_ignored_defaults();

    // 5. A real handler still runs.
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_usr2;
    if (sigaction(SIGUSR2, &sa, NULL) != 0) {
        printf("sigaction(SIGUSR2): %s\n", strerror(errno));
        return 1;
    }
    __wasm_signal(SIGUSR2);
    if (got_usr2 != 1) {
        printf("SIGUSR2 handler ran %d times, want 1\n", (int)got_usr2);
        return 1;
    }
    printf("ok\n");
    return 0;
}
