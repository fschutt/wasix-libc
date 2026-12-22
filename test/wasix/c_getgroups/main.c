// getgroups links and reports no supplementary groups; a negative count
// is EINVAL.
#include <errno.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    gid_t g[4];
    if (getgroups(0, NULL) != 0 || getgroups(4, g) != 0) {
        printf("getgroups: errno %d\n", errno);
        return 1;
    }
    errno = 0;
    if (getgroups(-1, g) != -1 || errno != EINVAL) {
        printf("getgroups(-1): errno %d\n", errno);
        return 1;
    }
    printf("ok\n");
    return 0;
}
