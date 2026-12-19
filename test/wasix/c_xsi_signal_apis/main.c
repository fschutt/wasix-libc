// The XSI signal calls are declared again (upstream wasix-org/wasix-libc
// #133) and behave as on Linux: sigignore ignores, sighold blocks until
// sigrelse, sigset installs a handler and returns the old one.
#define _XOPEN_SOURCE 700
#include <signal.h>
#include <stdio.h>

static volatile sig_atomic_t got;

static void on_usr2(int sig)
{
    (void)sig;
    got++;
}

int main(void)
{
    if (sigignore(SIGUSR1) != 0 || raise(SIGUSR1) != 0) {
        printf("sigignore/raise SIGUSR1 failed\n");
        return 1;
    }
    if (sigset(SIGUSR2, on_usr2) == SIG_ERR) {
        printf("sigset failed\n");
        return 1;
    }
    if (sighold(SIGUSR2) != 0 || raise(SIGUSR2) != 0) {
        printf("sighold/raise SIGUSR2 failed\n");
        return 1;
    }
    if (got != 0) {
        printf("SIGUSR2 ran while held\n");
        return 1;
    }
    if (sigrelse(SIGUSR2) != 0) {
        printf("sigrelse failed\n");
        return 1;
    }
    if (got != 1) {
        printf("SIGUSR2 ran %d times after sigrelse, want 1\n", (int)got);
        return 1;
    }
    if (siginterrupt(SIGUSR2, 1) != 0) {
        printf("siginterrupt failed\n");
        return 1;
    }
    printf("ok\n");
    return 0;
}
