// Engine-only (path_open3, path_create_directory2, *_filestat_get2): a file or directory a call
// creates gets the mode it asked for, less the umask; an existing file
// keeps its mode. Run with a host directory mounted at /work; /tmp is the
// instance's own file system.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int perm_is(const char *what, const char *path, mode_t type, mode_t perm)
{
    struct stat st;
    if (stat(path, &st) != 0) {
        printf("%s: stat %s: %s\n", what, path, strerror(errno));
        return 1;
    }
    if ((st.st_mode & S_IFMT) != type || (st.st_mode & 07777) != perm) {
        printf("%s: %s st_mode %o, want %o\n", what, path, (unsigned)st.st_mode,
               (unsigned)(type | perm));
        return 1;
    }
    return 0;
}

static int run(const char *dir)
{
    char f[64], d[64], g[64], t[64];
    snprintf(f, sizeof f, "%s/f", dir);
    snprintf(d, sizeof d, "%s/d", dir);
    snprintf(g, sizeof g, "%s/g", dir);
    snprintf(t, sizeof t, "%s/tmpXXXXXX", dir);

    umask(027);
    int fd = open(f, O_WRONLY | O_CREAT, 0666);
    if (fd < 0) {
        printf("open %s: %s\n", f, strerror(errno));
        return 1;
    }
    close(fd);
    if (perm_is("open O_CREAT", f, S_IFREG, 0640))
        return 1;

    // An existing file keeps its mode, with or without O_TRUNC.
    fd = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        printf("reopen %s: %s\n", f, strerror(errno));
        return 1;
    }
    close(fd);
    if (perm_is("open O_CREAT on an existing file", f, S_IFREG, 0640))
        return 1;

    errno = 0;
    if (open(f, O_WRONLY | O_CREAT | O_EXCL, 0600) != -1 || errno != EEXIST) {
        printf("O_EXCL on %s: errno %d, want EEXIST\n", f, errno);
        return 1;
    }

    if (mkdir(d, 0777) != 0) {
        printf("mkdir %s: %s\n", d, strerror(errno));
        return 1;
    }
    if (perm_is("mkdir", d, S_IFDIR, 0750))
        return 1;

    errno = 0;
    if (open(d, O_RDONLY | O_CREAT, 0600) != -1 || errno != EISDIR) {
        printf("O_CREAT on directory %s: errno %d, want EISDIR\n", d, errno);
        return 1;
    }

    // openat with a directory descriptor and a relative path.
    int dfd = open(d, O_RDONLY | O_DIRECTORY);
    if (dfd < 0 || (fd = openat(dfd, "x", O_RDWR | O_CREAT | O_EXCL, 0604)) < 0) {
        printf("openat in %s: %s\n", d, strerror(errno));
        return 1;
    }
    close(fd);
    if (mkdirat(dfd, "y", 0700) != 0) {
        printf("mkdirat in %s: %s\n", d, strerror(errno));
        return 1;
    }
    close(dfd);
    char x[80], y[80];
    snprintf(x, sizeof x, "%s/x", d);
    snprintf(y, sizeof y, "%s/y", d);
    if (perm_is("openat", x, S_IFREG, 0604) || perm_is("mkdirat", y, S_IFDIR, 0700))
        return 1;

    umask(022);
    FILE *fp = fopen(g, "w");
    if (!fp) {
        printf("fopen %s: %s\n", g, strerror(errno));
        return 1;
    }
    fclose(fp);
    if (perm_is("fopen", g, S_IFREG, 0644))
        return 1;

    fd = mkstemp(t);
    if (fd < 0) {
        printf("mkstemp in %s: %s\n", dir, strerror(errno));
        return 1;
    }
    close(fd);
    if (perm_is("mkstemp", t, S_IFREG, 0600))
        return 1;
    return 0;
}

int main(void)
{
    // The umask starts at 022, as on Linux.
    mode_t old = umask(0);
    if (old != 022 || umask(old) != 0) {
        printf("umask: started at %o, want 22\n", (unsigned)old);
        return 1;
    }
    if (run("/work") || run("/tmp"))
        return 1;
    printf("ok\n");
    return 0;
}
