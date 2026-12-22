// sched_getaffinity() reports the CPUs that sysconf(_SC_NPROCESSORS_ONLN)
// counts; sched_setaffinity() accepts that mask and refuses a smaller one.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    cpu_set_t set;
    if (sched_getaffinity(0, sizeof set, &set) != 0) {
        printf("sched_getaffinity: %s\n", strerror(errno));
        return 1;
    }
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 1 || CPU_COUNT(&set) != n) {
        printf("CPU_COUNT %d, sysconf %ld\n", CPU_COUNT(&set), n);
        return 1;
    }
    for (long i = 0; i < n; i++) {
        if (!CPU_ISSET(i, &set)) {
            printf("CPU %ld missing from the mask\n", i);
            return 1;
        }
    }
    cpu_set_t other;
    if (pthread_getaffinity_np(pthread_self(), sizeof other, &other) != 0 ||
        !CPU_EQUAL(&set, &other)) {
        printf("pthread_getaffinity_np differs\n");
        return 1;
    }
    if (sched_setaffinity(0, sizeof set, &set) != 0) {
        printf("sched_setaffinity(full mask): %s\n", strerror(errno));
        return 1;
    }
    if (n > 1) {
        CPU_ZERO(&other);
        CPU_SET(0, &other);
        if (sched_setaffinity(0, sizeof other, &other) != -1 || errno != ENOSYS) {
            printf("sched_setaffinity(one CPU) did not fail with ENOSYS\n");
            return 1;
        }
    }
    printf("ok, %ld CPUs\n", n);
    return 0;
}
