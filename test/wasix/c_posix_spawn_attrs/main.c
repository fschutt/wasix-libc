// posix_spawn reads no attributes from a null attr, and refuses
// POSIX_SPAWN_SETPGROUP and POSIX_SPAWN_SETSID, which the runtime cannot
// do, instead of starting the child without them.
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char *argv[] = {"missing", NULL};
    char *envp[] = {NULL};
    pid_t pid;

    int r = posix_spawn(&pid, "/no/such/program", NULL, NULL, argv, envp);
    if (r == 0) {
        printf("posix_spawn of a missing program succeeded\n");
        return 1;
    }

    short flags[] = {POSIX_SPAWN_SETPGROUP, POSIX_SPAWN_SETSID};
    for (int i = 0; i < 2; i++) {
        posix_spawnattr_t attr;
        posix_spawnattr_init(&attr);
        posix_spawnattr_setflags(&attr, flags[i]);
        r = posix_spawn(&pid, "/no/such/program", NULL, &attr, argv, envp);
        posix_spawnattr_destroy(&attr);
        if (r != ENOSYS) {
            printf("posix_spawn with flags %d: %d (%s), want ENOSYS\n", flags[i], r, strerror(r));
            return 1;
        }
    }
    printf("ok\n");
    return 0;
}
