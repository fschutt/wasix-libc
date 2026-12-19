// ENGINE: needs a runtime that reports a signal exit (ExitSignal) and lets
// libc withdraw its signal callback (callback_signal with an empty name).
// A child that installed a handler for another signal and gets SIGTERM ends
// by SIGTERM: the parent's waitpid sees WIFSIGNALED and WTERMSIG == SIGTERM,
// not SIGABRT from libc's old default action.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void on_usr1(int sig)
{
    (void)sig;
}

int main(void)
{
#ifdef __wasm_exception_handling__
    printf("ok (no fork with exception handling)\n");
    return 0;
#else
    int ready[2];
    if (pipe(ready) != 0) {
        printf("pipe: %s\n", strerror(errno));
        return 1;
    }
    pid_t pid = fork();
    if (pid < 0) {
        printf("fork: %s\n", strerror(errno));
        return 1;
    }
    if (pid == 0) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_handler = on_usr1;
        sigaction(SIGUSR1, &sa, NULL);
        (void)write(ready[1], "r", 1);
        for (;;)
            sleep(1);
    }
    char c;
    if (read(ready[0], &c, 1) != 1) {
        printf("read: %s\n", strerror(errno));
        return 1;
    }
    if (kill(pid, SIGTERM) != 0) {
        printf("kill: %s\n", strerror(errno));
        return 1;
    }
    int status = 0;
    if (waitpid(pid, &status, 0) != pid) {
        printf("waitpid: %s\n", strerror(errno));
        return 1;
    }
    if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGTERM) {
        printf("status %#x: signaled %d, signal %d, want SIGTERM (%d)\n", status,
               WIFSIGNALED(status), WIFSIGNALED(status) ? WTERMSIG(status) : 0, SIGTERM);
        return 1;
    }
    printf("ok\n");
    return 0;
#endif
}
