// getpriority, setpriority and nice: the nice value starts at 0, may be
// raised, and lowering it fails (EACCES from setpriority, EPERM from nice).
#include <errno.h>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

#define EXPECT(what, cond)                         \
    do {                                           \
        if (!(cond)) {                             \
            printf("%s: errno %d\n", what, errno); \
            return 1;                              \
        }                                          \
    } while (0)

int main(void)
{
    errno = 0;
    EXPECT("getpriority starts at 0", getpriority(PRIO_PROCESS, 0) == 0 && errno == 0);
    EXPECT("getpriority of own pid", getpriority(PRIO_PROCESS, getpid()) == 0);
    EXPECT("setpriority to the current value", setpriority(PRIO_PROCESS, 0, 0) == 0);
    errno = 0;
    EXPECT("setpriority -1 is EACCES", setpriority(PRIO_PROCESS, 0, -1) == -1 && errno == EACCES);
    EXPECT("setpriority 5", setpriority(PRIO_PROCESS, 0, 5) == 0);
    EXPECT("getpriority after setpriority 5", getpriority(PRIO_PROCESS, 0) == 5);
    errno = 0;
    EXPECT("setpriority 4 is EACCES", setpriority(PRIO_PROCESS, 0, 4) == -1 && errno == EACCES);
    EXPECT("nice(0) is 5", nice(0) == 5);
    EXPECT("nice(1) is 6", nice(1) == 6);
    errno = 0;
    EXPECT("nice(-1) is EPERM", nice(-1) == -1 && errno == EPERM);
    EXPECT("nice(100) clamps to 19", nice(100) == PRIO_MAX - 1);
    EXPECT("getpriority after nice", getpriority(PRIO_PROCESS, 0) == PRIO_MAX - 1);
    errno = 0;
    EXPECT("getpriority bad which is EINVAL", getpriority(99, 0) == -1 && errno == EINVAL);
    errno = 0;
    EXPECT("another process is ESRCH", getpriority(PRIO_PROCESS, getpid() + 1000) == -1 && errno == ESRCH);
    printf("ok\n");
    return 0;
}
