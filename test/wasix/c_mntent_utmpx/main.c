// The mount table functions parse a mount table file; the login records
// are empty, as in musl.
#define _GNU_SOURCE
#include <errno.h>
#include <mntent.h>
#include <stdio.h>
#include <string.h>
#include <utmpx.h>

int main(void)
{
    FILE *w = fopen("/work/mtab", "w");
    if (!w) {
        printf("fopen: %s\n", strerror(errno));
        return 1;
    }
    fputs("proc /proc proc rw,nosuid 0 0\n/dev/sda1 / ext4 rw,relatime 1 2\n", w);
    fclose(w);

    FILE *f = setmntent("/work/mtab", "r");
    if (!f) {
        printf("setmntent: %s\n", strerror(errno));
        return 1;
    }
    struct mntent *m = getmntent(f);
    if (!m || strcmp(m->mnt_dir, "/proc") || strcmp(m->mnt_type, "proc") || !hasmntopt(m, "nosuid")) {
        printf("first entry wrong\n");
        return 1;
    }
    struct mntent ent;
    char buf[256];
    m = getmntent_r(f, &ent, buf, sizeof buf);
    if (!m || strcmp(m->mnt_fsname, "/dev/sda1") || m->mnt_freq != 1 || m->mnt_passno != 2) {
        printf("second entry wrong\n");
        return 1;
    }
    if (getmntent(f) != NULL) {
        printf("a third entry\n");
        return 1;
    }
    endmntent(f);
    if (setmntent("/work/missing", "r") != NULL || errno != ENOENT) {
        printf("setmntent on a missing file: errno %d\n", errno);
        return 1;
    }

    setutxent();
    if (getutxent() != NULL) {
        printf("getutxent returned a record\n");
        return 1;
    }
    endutxent();
    printf("ok\n");
    return 0;
}
