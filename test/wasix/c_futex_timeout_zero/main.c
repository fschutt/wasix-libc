// A futex wait with a timeout of 0 polls: it returns ETIMEDOUT at once
// instead of waiting forever (upstream wasix-org/wasix-libc#80). A
// watchdog thread ends the test if a wait hangs.
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <wasi/libc.h>

static void *watchdog(void *arg)
{
    (void)arg;
    sleep(10);
    printf("a wait hung\n");
    _exit(2);
}

int main(void)
{
    pthread_t t;
    if (pthread_create(&t, NULL, watchdog, NULL) != 0) {
        printf("pthread_create failed\n");
        return 1;
    }

    volatile int word = 5;
    int r = __wasilibc_futex_wait_wasix(&word, 0, 5, 0);
    if (r != -ETIMEDOUT) {
        printf("futex wait with timeout 0: %d, want %d\n", r, -ETIMEDOUT);
        return 1;
    }

    // A short sem_timedwait still times out.
    sem_t sem;
    sem_init(&sem, 0, 0);
    struct timespec at;
    clock_gettime(CLOCK_REALTIME, &at);
    at.tv_nsec += 20 * 1000 * 1000;
    if (at.tv_nsec >= 1000000000) {
        at.tv_sec++;
        at.tv_nsec -= 1000000000;
    }
    errno = 0;
    if (sem_timedwait(&sem, &at) != -1 || errno != ETIMEDOUT) {
        printf("sem_timedwait: errno %d, want ETIMEDOUT\n", errno);
        return 1;
    }
    printf("ok\n");
    return 0;
}
