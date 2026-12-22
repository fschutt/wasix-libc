// nanosleep, clock_nanosleep, sleep and usleep end with EINTR when a
// signal handler runs, as on Linux: nanosleep fills rem with the time left
// and sleep returns the seconds left. Other errors are reported as they
// are, not as ENOTSUP. The EINTR part needs an engine that ends a sleep
// after a handler (fschutt/wasmer #31).
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t handled;

static void on_usr1(int sig)
{
    (void)sig;
    handled++;
}

#ifndef __wasm_exception_handling__
// With exception handling, unistd.h declares no fork.

// A child that sends SIGUSR1 to the caller after 200 ms.
static int poke_soon(void)
{
    pid_t parent = getpid();
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        struct timespec ts = {.tv_sec = 0, .tv_nsec = 200000000};
        nanosleep(&ts, NULL);
        kill(parent, SIGUSR1);
        _exit(0);
    }
    return 0;
}

static int interrupted(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_usr1;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGUSR1, &sa, NULL) != 0)
        return 1;

    // nanosleep: -1 EINTR, rem holds the time left.
    struct timespec req = {.tv_sec = 1000, .tv_nsec = 0}, rem = {0, 0};
    if (poke_soon() != 0)
        return 1;
    errno = 0;
    int r = nanosleep(&req, &rem);
    if (r != -1 || errno != EINTR || handled != 1 || rem.tv_sec < 990 || rem.tv_sec > 1000) {
        printf("nanosleep: r %d errno %d handled %d rem %lld.%09ld\n", r, errno, (int)handled,
               (long long)rem.tv_sec, rem.tv_nsec);
        return 1;
    }

    // clock_nanosleep returns the error itself.
    if (poke_soon() != 0)
        return 1;
    r = clock_nanosleep(CLOCK_MONOTONIC, 0, &req, &rem);
    if (r != EINTR || handled != 2 || rem.tv_sec < 990) {
        printf("clock_nanosleep: r %d handled %d rem %lld\n", r, (int)handled, (long long)rem.tv_sec);
        return 1;
    }

    // sleep returns the seconds left.
    if (poke_soon() != 0)
        return 1;
    unsigned left = sleep(1000);
    if (left < 990 || left > 1000 || handled != 3) {
        printf("sleep: left %u handled %d\n", left, (int)handled);
        return 1;
    }

    // usleep: -1 EINTR.
    if (poke_soon() != 0)
        return 1;
    errno = 0;
    r = usleep(30000000);
    if (r != -1 || errno != EINTR || handled != 4) {
        printf("usleep: r %d errno %d handled %d\n", r, errno, (int)handled);
        return 1;
    }
    return 0;
}
#endif

int main(void)
{
    struct timespec bad = {.tv_sec = 0, .tv_nsec = 1000000000}, zero = {0, 0};
    errno = 0;
    if (nanosleep(&bad, NULL) != -1 || errno != EINVAL) {
        printf("nanosleep(tv_nsec 1e9): errno %d\n", errno);
        return 1;
    }
    if (clock_nanosleep(CLOCK_MONOTONIC, 0x40, &zero, NULL) != EINVAL) {
        printf("clock_nanosleep(bad flags) is not EINVAL\n");
        return 1;
    }
    if (nanosleep(&zero, NULL) != 0 || sleep(0) != 0) {
        printf("a sleep of 0: errno %d\n", errno);
        return 1;
    }
#ifndef __wasm_exception_handling__
    if (interrupted())
        return 1;
#endif
    printf("ok\n");
    return 0;
}
