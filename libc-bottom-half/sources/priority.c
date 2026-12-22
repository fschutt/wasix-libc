// getpriority, setpriority and nice. WASIX has no scheduling priority, so
// the nice value of the process is kept here: it starts at 0, it may be
// raised (lower priority), and lowering it (higher priority) needs a
// privilege the program does not have: EACCES from setpriority, EPERM from
// nice, as on Linux for an unprivileged process.

#include <errno.h>
#include <sys/resource.h>
#include <unistd.h>

static int nice_value;

static int clamp(int prio) {
    if (prio < PRIO_MIN)
        return PRIO_MIN;
    if (prio > PRIO_MAX - 1)
        return PRIO_MAX - 1;
    return prio;
}

// Only this process (who 0 or its pid), its group and its user (who 0) are
// known.
static int check_target(int which, id_t who) {
    switch (which) {
        case PRIO_PROCESS:
            if (who == 0 || who == (id_t)getpid())
                return 0;
            break;
        case PRIO_PGRP:
        case PRIO_USER:
            if (who == 0)
                return 0;
            break;
        default:
            errno = EINVAL;
            return -1;
    }
    errno = ESRCH;
    return -1;
}

int getpriority(int which, id_t who) {
    if (check_target(which, who) != 0)
        return -1;
    return nice_value;
}

int setpriority(int which, id_t who, int prio) {
    if (check_target(which, who) != 0)
        return -1;
    prio = clamp(prio);
    if (prio < nice_value) {
        errno = EACCES;
        return -1;
    }
    nice_value = prio;
    return 0;
}

int nice(int inc) {
    int prio = clamp(inc < PRIO_MIN - PRIO_MAX ? PRIO_MIN :
                     inc > PRIO_MAX - PRIO_MIN ? PRIO_MAX : nice_value + inc);
    if (prio < nice_value) {
        errno = EPERM;
        return -1;
    }
    nice_value = prio;
    return prio;
}
