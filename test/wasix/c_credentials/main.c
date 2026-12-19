// Engine-only (proc_credentials_get, proc_credentials_set): getuid and
// friends report the runtime's ids, the set*id calls change them in the
// runtime with Linux's rules, and a file belongs to the effective ids of
// the process that created it. test.sh runs it as the default user and
// as root.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails(const char *what, int r, int want_errno)
{
    if (want_errno == 0 && r != 0) {
        printf("%s: %s\n", what, strerror(errno));
        return 1;
    }
    if (want_errno != 0 && (r != -1 || errno != want_errno)) {
        printf("%s: r %d errno %d, want -1 errno %d\n", what, r, errno, want_errno);
        return 1;
    }
    return 0;
}

static int ids_are(const char *what, uid_t r, uid_t e, uid_t s, gid_t rg, gid_t eg, gid_t sg)
{
    uid_t a, b, c;
    gid_t x, y, z;
    getresuid(&a, &b, &c);
    getresgid(&x, &y, &z);
    if (a != r || b != e || c != s || x != rg || y != eg || z != sg ||
        getuid() != r || geteuid() != e || getgid() != rg || getegid() != eg) {
        printf("%s: ids %u %u %u / %u %u %u, want %u %u %u / %u %u %u\n", what,
               (unsigned)a, (unsigned)b, (unsigned)c, (unsigned)x, (unsigned)y, (unsigned)z,
               (unsigned)r, (unsigned)e, (unsigned)s, (unsigned)rg, (unsigned)eg, (unsigned)sg);
        return 1;
    }
    return 0;
}

// A new file in the instance's own file system belongs to the effective ids.
static int new_file_owner_is(const char *path, uid_t uid, gid_t gid)
{
    struct stat st;
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0 || fstat(fd, &st) != 0) {
        printf("create %s: %s\n", path, strerror(errno));
        return 1;
    }
    close(fd);
    if (st.st_uid != uid || st.st_gid != gid) {
        printf("%s owner %u:%u, want %u:%u\n", path, (unsigned)st.st_uid,
               (unsigned)st.st_gid, (unsigned)uid, (unsigned)gid);
        return 1;
    }
    return 0;
}

int main(void)
{
    uid_t uid = getuid();
    gid_t gid = getgid();
    printf("ids %u:%u\n", (unsigned)uid, (unsigned)gid);
    if (ids_are("start", uid, uid, uid, gid, gid, gid) ||
        new_file_owner_is("/tmp/c_credentials_0", uid, gid))
        return 1;

    errno = 0;
    if (fails("setuid(-1)", setuid((uid_t)-1), EINVAL) ||
        fails("seteuid(-1)", seteuid((uid_t)-1), EINVAL) ||
        fails("setgid(-1)", setgid((gid_t)-1), EINVAL) ||
        fails("setegid(-1)", setegid((gid_t)-1), EINVAL))
        return 1;

    // Setting the ids one already has always works.
    if (fails("setuid(own)", setuid(uid), 0) || fails("seteuid(own)", seteuid(uid), 0) ||
        fails("setgid(own)", setgid(gid), 0) || fails("setegid(own)", setegid(gid), 0) ||
        fails("setresuid(-1 x3)", setresuid(-1, -1, -1), 0) ||
        fails("setreuid(-1, own)", setreuid(-1, uid), 0) ||
        ids_are("after own ids", uid, uid, uid, gid, gid, gid))
        return 1;

    if (uid != 0) {
        // Anyone else's ids are refused, and nothing changes.
        if (fails("setuid(other)", setuid(uid + 1), EPERM) ||
            fails("seteuid(other)", seteuid(uid + 1), EPERM) ||
            fails("setgid(other)", setgid(gid + 1), EPERM) ||
            fails("setegid(other)", setegid(gid + 1), EPERM) ||
            fails("setresuid(other)", setresuid(-1, -1, uid + 1), EPERM) ||
            fails("setreuid(other)", setreuid(uid + 1, -1), EPERM) ||
            ids_are("after refused calls", uid, uid, uid, gid, gid, gid))
            return 1;
        printf("ok\n");
        return 0;
    }

    // A directory anyone may create in, for the files made after a drop
    // (the runtime may check the directory's permission bits).
    umask(0);
    if (mkdir("/tmp/c_credentials_d", 0777) != 0) {
        printf("mkdir: %s\n", strerror(errno));
        return 1;
    }

    // Root: the effective ids change alone, the saved ones keep the way back.
    if (fails("setegid(4321)", setegid(4321), 0) ||
        fails("seteuid(1234)", seteuid(1234), 0) ||
        ids_are("after seteuid", 0, 1234, 0, 0, 4321, 0) ||
        new_file_owner_is("/tmp/c_credentials_d/1", 1234, 4321))
        return 1;
    // Not root now: another id is refused, the saved one is not.
    if (fails("seteuid(999) as 1234", seteuid(999), EPERM) ||
        fails("seteuid(0) back", seteuid(0), 0) ||
        fails("setegid(0) back", setegid(0), 0) ||
        ids_are("back to root", 0, 0, 0, 0, 0, 0))
        return 1;
    // The drop of a server: groups first, then the user; no way back.
    if (fails("setgid(4321)", setgid(4321), 0) ||
        fails("setuid(1234)", setuid(1234), 0) ||
        ids_are("after the drop", 1234, 1234, 1234, 4321, 4321, 4321) ||
        fails("setuid(0) after the drop", setuid(0), EPERM) ||
        fails("seteuid(0) after the drop", seteuid(0), EPERM) ||
        fails("setgid(0) after the drop", setgid(0), EPERM) ||
        new_file_owner_is("/tmp/c_credentials_d/2", 1234, 4321))
        return 1;
    printf("ok\n");
    return 0;
}
