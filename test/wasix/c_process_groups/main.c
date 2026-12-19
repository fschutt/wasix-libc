// Engine-only (proc_setsid, proc_getsid, proc_getpgid, proc_setpgid, and
// proc_signal to a group): sessions and process groups as on Linux. A
// child leads a new session, its child stays in it, and kill(-pgid)
// reaches both while the caller lives.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails(const char *what, int r, int want_errno)
{
    if (r != -1 || errno != want_errno) {
        printf("%s: r %d errno %d, want -1 errno %d\n", what, r, errno, want_errno);
        return 1;
    }
    return 0;
}

#ifndef __wasm_exception_handling__
static void idle(void)
{
    for (;;)
        sleep(1);
}
#endif

int main(void)
{
    pid_t me = getpid();
    // The first process leads its group and session.
    if (getpgrp() != me || getpgid(0) != me || getsid(0) != me || getsid(me) != me) {
        printf("start: pid %d pgrp %d sid %d\n", me, getpgrp(), getsid(0));
        return 1;
    }
    errno = 0;
    if (fails("setsid as a group leader", setsid(), EPERM) ||
        fails("getpgid(no such pid)", getpgid(999999), ESRCH) ||
        fails("getsid(no such pid)", getsid(999999), ESRCH) ||
        fails("setpgid(no such pid)", setpgid(999999, 0), ESRCH) ||
        fails("setpgid(0, -1)", setpgid(0, -1), EINVAL) ||
        fails("killpg(no such group)", killpg(999999, 0), ESRCH))
        return 1;
    if (kill(0, 0) != 0 || killpg(getpgrp(), 0) != 0) {
        printf("kill to the own group: %s\n", strerror(errno));
        return 1;
    }

#ifndef __wasm_exception_handling__
    // With exception handling, unistd.h declares no fork.
    // setpgid from the parent, before the child execs; setpgrp in a child.
    pid_t c = fork();
    if (c == 0) {
        idle();
    }
    if (setpgid(c, c) != 0 || getpgid(c) != c || getsid(c) != me) {
        printf("setpgid(child): %s, pgid %d sid %d\n", strerror(errno), getpgid(c), getsid(c));
        return 1;
    }
    kill(c, SIGKILL);
    waitpid(c, NULL, 0);
    c = fork();
    if (c == 0) {
        _exit(setpgrp() == 0 && getpgrp() == getpid() && getsid(0) == me ? 0 : 1);
    }
    int st;
    if (waitpid(c, &st, 0) != c || !WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        printf("setpgrp in a child: status %x\n", st);
        return 1;
    }

    // A new session with two members; each holds the pipe's write end, so
    // its read end sees EOF once both are gone.
    int ready[2], alive[2];
    if (pipe(ready) != 0 || pipe(alive) != 0) {
        printf("pipe: %s\n", strerror(errno));
        return 1;
    }
    c = fork();
    if (c == 0) {
        close(ready[0]);
        close(alive[0]);
        pid_t sid = setsid();
        if (sid != getpid() || getpgrp() != sid || getsid(0) != sid)
            _exit(2);
        pid_t g = fork();
        if (g == 0) {
            if (getpgrp() != sid || getsid(0) != sid)
                _exit(3);
            write(ready[1], "g", 1);
            idle();
        }
        write(ready[1], "c", 1);
        idle();
    }
    close(ready[1]);
    close(alive[1]);
    char buf[2];
    if (read(ready[0], buf, 1) != 1 || read(ready[0], buf + 1, 1) != 1) {
        waitpid(c, &st, 0);
        printf("the new session did not start: child status %x\n", st);
        return 1;
    }
    if (getpgid(c) != c || getsid(c) != c) {
        printf("child: pgid %d sid %d, want %d\n", getpgid(c), getsid(c), c);
        return 1;
    }
    if (kill(-c, SIGTERM) != 0) {
        printf("kill(-pgid): %s\n", strerror(errno));
        return 1;
    }
    if (waitpid(c, &st, 0) != c || !WIFSIGNALED(st) || WTERMSIG(st) != SIGTERM) {
        printf("child after kill(-pgid): status %x\n", st);
        return 1;
    }
    if (read(alive[0], buf, 1) != 0) {
        printf("the grandchild lives on after kill(-pgid)\n");
        return 1;
    }
#endif
    printf("ok\n");
    return 0;
}
