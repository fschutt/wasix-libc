// IFTODT takes a whole st_mode: the permission bits must not turn a known
// file type into DT_UNKNOWN (coreutils ls then never opened directories).
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>

static int check(const char *what, mode_t type, int dt)
{
    static const mode_t perms[] = { 0, 0644, 0755, 0777, 04755, 01777 };
    for (unsigned i = 0; i < sizeof perms / sizeof perms[0]; i++) {
        int got = IFTODT(type | perms[i]);
        if (got != dt) {
            printf("IFTODT(%s|%o) = %d, want %d\n", what, (unsigned)perms[i], got, dt);
            return 1;
        }
    }
    if (DTTOIF(dt) != (int)type) {
        printf("DTTOIF(%d) = %o, want %o\n", dt, (unsigned)DTTOIF(dt), (unsigned)type);
        return 1;
    }
    return 0;
}

int main(void)
{
    if (check("S_IFDIR", S_IFDIR, DT_DIR) || check("S_IFREG", S_IFREG, DT_REG) ||
        check("S_IFLNK", S_IFLNK, DT_LNK) || check("S_IFCHR", S_IFCHR, DT_CHR) ||
        check("S_IFBLK", S_IFBLK, DT_BLK) || check("S_IFIFO", S_IFIFO, DT_FIFO) ||
        check("S_IFSOCK", S_IFSOCK, DT_SOCK))
        return 1;
    printf("ok\n");
    return 0;
}
