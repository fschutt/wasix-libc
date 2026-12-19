// Engine-only (fd_chmod, fd_filestat_get2, path_filestat_get2,
// proc_credentials_get): stat reports the permission bits, owner and group
// the host file system keeps, and chmod, fchmod and fchmodat change the
// bits. Run with a host directory mounted at /work.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int perm_is(const char *what, int r, const struct stat *st, mode_t type, mode_t perm)
{
    if (r != 0) {
        printf("%s: %s\n", what, strerror(errno));
        return 1;
    }
    if ((st->st_mode & S_IFMT) != type || (st->st_mode & 07777) != perm) {
        printf("%s: st_mode %o, want %o\n", what, (unsigned)st->st_mode, (unsigned)(type | perm));
        return 1;
    }
    return 0;
}

int main(void)
{
    struct stat st;
    int fd = open("/work/t", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        printf("open: %s\n", strerror(errno));
        return 1;
    }
    if (fchmod(fd, 0750) != 0) {
        printf("fchmod: %s\n", strerror(errno));
        return 1;
    }
    if (perm_is("fstat after fchmod", fstat(fd, &st), &st, S_IFREG, 0750))
        return 1;
    close(fd);
    if (perm_is("stat after fchmod", stat("/work/t", &st), &st, S_IFREG, 0750))
        return 1;
    // A file this process created is its own: the runtime shows a host file
    // owned by the engine's user as the instance's user.
    if (st.st_uid != geteuid() || st.st_gid != getegid()) {
        printf("stat owner %u:%u, want %u:%u\n", (unsigned)st.st_uid,
               (unsigned)st.st_gid, (unsigned)geteuid(), (unsigned)getegid());
        return 1;
    }

    if (chmod("/work/t", 0640) != 0) {
        printf("chmod: %s\n", strerror(errno));
        return 1;
    }
    if (perm_is("stat after chmod", stat("/work/t", &st), &st, S_IFREG, 0640))
        return 1;

    int dir = open("/work", O_RDONLY | O_DIRECTORY);
    if (dir < 0) {
        printf("open dir: %s\n", strerror(errno));
        return 1;
    }
    if (fchmodat(dir, "t", 0604, 0) != 0) {
        printf("fchmodat: %s\n", strerror(errno));
        return 1;
    }
    if (perm_is("fstatat after fchmodat", fstatat(dir, "t", &st, 0), &st, S_IFREG, 0604))
        return 1;

    // fd_chmod needs no rights: a read-only descriptor will do.
    fd = open("/work/t", O_RDONLY);
    if (fd < 0 || fchmod(fd, 0600) != 0) {
        printf("fchmod read-only fd: %s\n", strerror(errno));
        return 1;
    }
    close(fd);
    if (perm_is("stat after read-only fchmod", stat("/work/t", &st), &st, S_IFREG, 0600))
        return 1;

    // A file the owner may neither read nor write still changes, and its
    // mode 0 is reported as 0.
    if (chmod("/work/t", 0) != 0) {
        printf("chmod 0: %s\n", strerror(errno));
        return 1;
    }
    if (perm_is("stat after chmod 0", stat("/work/t", &st), &st, S_IFREG, 0))
        return 1;
    if (chmod("/work/t", 0644) != 0) {
        printf("chmod back from 0: %s\n", strerror(errno));
        return 1;
    }

    errno = 0;
    if (chmod("/work/missing", 0600) != -1 || errno != ENOENT) {
        printf("chmod(missing): r != -1 or errno %d, want ENOENT\n", errno);
        return 1;
    }

    // Directories change too.
    if (mkdir("/work/d", 0755) != 0 || chmod("/work/d", 0700) != 0) {
        printf("mkdir/chmod dir: %s\n", strerror(errno));
        return 1;
    }
    if (perm_is("stat after chmod dir", stat("/work/d", &st), &st, S_IFDIR, 0700))
        return 1;
    printf("ok\n");
    return 0;
}
