// posix_spawn reads no attributes from a null attr, and hands
// POSIX_SPAWN_SETPGROUP and POSIX_SPAWN_SETSID to the runtime
// (engine-only proc_spawn4): they reach the spawn instead of failing with
// ENOSYS, and the two together are EINVAL.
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

    short flags[] = {POSIX_SPAWN_SETPGROUP, POSIX_SPAWN_SETSID,
                     POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSID};
    for (int i = 0; i < 3; i++) {
        posix_spawnattr_t attr;
        posix_spawnattr_init(&attr);
        posix_spawnattr_setflags(&attr, flags[i]);
        r = posix_spawn(&pid, "/no/such/program", NULL, &attr, argv, envp);
        posix_spawnattr_destroy(&attr);
        int both = flags[i] == (POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSID);
        if (both ? r != EINVAL : (r == 0 || r == ENOSYS || r == EINVAL)) {
            printf("posix_spawn with flags %d: %d (%s)\n", flags[i], r, strerror(r));
            return 1;
        }
    }
    printf("ok\n");
    return 0;
}
