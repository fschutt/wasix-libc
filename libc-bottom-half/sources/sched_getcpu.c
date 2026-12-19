// WASIX does not tell a thread which CPU it runs on.
#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>

int sched_getcpu(void) {
    errno = ENOSYS;
    return -1;
}
