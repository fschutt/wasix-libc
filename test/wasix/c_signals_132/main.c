// The cases of upstream wasix-org/wasix-libc#132's c_signals test: an
// SA_SIGINFO handler gets the signal number in siginfo, SA_RESETHAND
// runs the handler once and then the default action, and a default
// SIGTERM ends the process. Here a default action ends the child by the
// signal (WIFSIGNALED), as on Linux, where #132 expected exit 128+sig.
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t handled;

static void siginfo_handler(int sig, siginfo_t *info, void *context)
{
    (void)context;
    if (sig == SIGUSR1 && info != NULL && info->si_signo == SIGUSR1)
        handled++;
}

static int install_siginfo_handler(int flags)
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_sigaction = siginfo_handler;
    action.sa_flags = SA_SIGINFO | flags;
    sigemptyset(&action.sa_mask);
    return sigaction(SIGUSR1, &action, NULL);
}

#ifndef __wasm_exception_handling__
// Runs `child` in a child process; it must end by `sig`. (With exception
// handling, unistd.h declares no fork.)
static int ends_by(const char *what, void (*child)(void), int sig)
{
    pid_t pid = fork();
    if (pid < 0) {
        printf("%s: fork failed\n", what);
        return 1;
    }
    if (pid == 0) {
        child();
        _exit(100);
    }
    int st;
    if (waitpid(pid, &st, 0) != pid || !WIFSIGNALED(st) || WTERMSIG(st) != sig) {
        printf("%s: status %x, want killed by signal %d\n", what, st, sig);
        return 1;
    }
    return 0;
}

static void reset_child(void)
{
    if (install_siginfo_handler(SA_RESETHAND) != 0 || raise(SIGUSR1) != 0 || handled != 1)
        _exit(101);
    raise(SIGUSR1);
}

static void terminate_child(void)
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = SIG_DFL;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGTERM, &action, NULL) != 0)
        _exit(102);
    raise(SIGTERM);
}
#endif

int main(void)
{
    if (install_siginfo_handler(0) != 0 || raise(SIGUSR1) != 0 || handled != 1) {
        printf("SA_SIGINFO: handled %d, want 1\n", (int)handled);
        return 1;
    }
#ifndef __wasm_exception_handling__
    signal(SIGUSR1, SIG_DFL);
    handled = 0;
    if (ends_by("SA_RESETHAND", reset_child, SIGUSR1) ||
        ends_by("default SIGTERM", terminate_child, SIGTERM))
        return 1;
#endif
    printf("ok\n");
    return 0;
}
