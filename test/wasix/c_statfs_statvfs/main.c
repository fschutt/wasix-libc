// ENGINE: needs fd_statfs and path_statfs (fschutt/wasmer feat/wasix-fs-statfs).
// statvfs, fstatvfs, statfs and fstatfs report the runtime's file system
// statistics: real block counts for a mapped host directory, tmpfs for /tmp,
// ST_RDONLY for /proc. A bad path or descriptor is reported as such. The
// mount table at _PATH_MOUNTED (/proc/self/mounts) lists "/" and "/tmp"
// (type tmpfs).
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <paths.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/vfs.h>
#include <unistd.h>

#define TMPFS_MAGIC 0x01021994

static int fails;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            printf("line %d: %s (errno %d)\n", __LINE__, #cond, errno); \
            fails++;                                                    \
        }                                                               \
    } while (0)

int main(void)
{
    struct statvfs v, fv;
    struct statfs s, fs;
    int fd = open("/work/f", O_RDWR | O_CREAT, 0644);
    CHECK(fd >= 0);

    // A mapped host directory: the host's numbers.
    CHECK(statvfs("/work", &v) == 0);
    CHECK(v.f_blocks > 0 && v.f_bfree <= v.f_blocks && v.f_bavail <= v.f_blocks);
    CHECK(v.f_bsize > 0 && v.f_frsize > 0 && v.f_namemax > 0);
    CHECK(v.f_favail == v.f_ffree);
    CHECK(!(v.f_flag & ST_RDONLY));
    CHECK(fstatvfs(fd, &fv) == 0);
    CHECK(fv.f_fsid == v.f_fsid && fv.f_blocks == v.f_blocks && fv.f_frsize == v.f_frsize);

    CHECK(statfs("/work", &s) == 0);
    CHECK(s.f_type != 0 && s.f_blocks == v.f_blocks && s.f_bsize == v.f_bsize);
    CHECK(s.f_frsize == v.f_frsize && (unsigned long)s.f_namelen == v.f_namemax);
    CHECK((unsigned long)(unsigned)s.f_fsid.__val[0] == (v.f_fsid & 0xffffffffUL));
    CHECK(fstatfs(fd, &fs) == 0);
    CHECK(fs.f_type == s.f_type && fs.f_blocks == s.f_blocks);
    CHECK(memcmp(&fs.f_fsid, &s.f_fsid, sizeof s.f_fsid) == 0);

    // A relative path goes through the current directory.
    CHECK(chdir("/work") == 0);
    CHECK(statvfs(".", &fv) == 0 && fv.f_fsid == v.f_fsid);

    // /tmp is the runtime's tmpfs; /proc is read-only.
    CHECK(statfs("/tmp", &s) == 0 && s.f_type == TMPFS_MAGIC);
    CHECK(statvfs("/proc", &v) == 0 && (v.f_flag & ST_RDONLY));

    errno = 0;
    CHECK(statvfs("/work/missing", &v) == -1 && errno == ENOENT);
    errno = 0;
    CHECK(fstatvfs(-1, &v) == -1 && errno == EBADF);
    errno = 0;
    CHECK(statfs("/work/missing", &s) == -1 && errno == ENOENT);
    errno = 0;
    CHECK(fstatfs(-1, &s) == -1 && errno == EBADF);

    // The mount table lists the root and /tmp.
    FILE *m = fopen(_PATH_MOUNTED, "r");
    CHECK(m != NULL);
    int root = 0, tmp = 0;
    char line[512], dev[128], dir[256], type[64];
    while (m && fgets(line, sizeof line, m)) {
        if (sscanf(line, "%127s %255s %63s", dev, dir, type) != 3)
            continue;
        if (strcmp(dir, "/") == 0)
            root = 1;
        if (strcmp(dir, "/tmp") == 0 && strcmp(type, "tmpfs") == 0)
            tmp = 1;
    }
    if (m)
        fclose(m);
    CHECK(root);
    CHECK(tmp);

    close(fd);
    if (fails)
        return 1;
    printf("ok\n");
    return 0;
}
