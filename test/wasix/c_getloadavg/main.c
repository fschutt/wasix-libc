// getloadavg() reads /proc/loadavg when there is one and returns -1 when
// there is none.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    double a[3] = {-1, -1, -1};
    int r = getloadavg(a, 3);
    if (access("/proc/loadavg", R_OK) != 0) {
        if (r != -1) {
            printf("no /proc/loadavg, but getloadavg returned %d\n", r);
            return 1;
        }
        printf("ok, no load average\n");
        return 0;
    }
    if (r != 3 || a[0] != 0.5 || a[1] != 1.25 || a[2] != 2.0) {
        printf("getloadavg returned %d: %g %g %g\n", r, a[0], a[1], a[2]);
        return 1;
    }
    if (getloadavg(a, 1) != 1 || getloadavg(a, 0) != 0 || getloadavg(a, -1) != -1) {
        printf("wrong count for n = 1, 0 or -1\n");
        return 1;
    }
    printf("ok, %g %g %g\n", a[0], a[1], a[2]);
    return 0;
}
