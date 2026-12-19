// statvfs, fstatvfs, statfs and fstatfs report a pseudo file system for a
// file that exists (4096-byte blocks, 0 blocks and 0 inodes, NAME_MAX, the
// type 0x57415358 for statfs) and report a bad path or descriptor as such.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/vfs.h>
#include <unistd.h>

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            printf("line %d: %s (errno %d)\n", __LINE__, #cond, errno); \
            return 1;                                                   \
        }                                                               \
    } while (0)

int main(void)
{
    struct statvfs v, fv;
    struct statfs s, fs;
    struct stat st;
    int fd = open("/work/f", O_RDWR | O_CREAT, 0644);
    CHECK(fd >= 0);
    CHECK(fstat(fd, &st) == 0);

    CHECK(statvfs("/work", &v) == 0);
    CHECK(v.f_bsize == 4096 && v.f_frsize == 4096);
    CHECK(v.f_blocks == 0 && v.f_bfree == 0 && v.f_bavail == 0);
    CHECK(v.f_files == 0 && v.f_ffree == 0 && v.f_favail == 0);
    CHECK(v.f_namemax == NAME_MAX);
    CHECK(fstatvfs(fd, &fv) == 0);
    CHECK(fv.f_bsize == 4096 && fv.f_fsid == (unsigned long)st.st_dev);

    CHECK(statfs("/work", &s) == 0);
    CHECK(s.f_type == 0x57415358);
    CHECK(s.f_bsize == 4096 && s.f_frsize == 4096 && s.f_namelen == NAME_MAX);
    CHECK(s.f_blocks == 0 && s.f_bfree == 0 && s.f_bavail == 0 && s.f_files == 0 && s.f_ffree == 0);
    CHECK(fstatfs(fd, &fs) == 0);
    CHECK(fs.f_type == 0x57415358 && fs.f_fsid.__val[0] == (int)st.st_dev);

    errno = 0;
    CHECK(statvfs("/work/missing", &v) == -1 && errno == ENOENT);
    errno = 0;
    CHECK(fstatvfs(-1, &v) == -1 && errno == EBADF);
    errno = 0;
    CHECK(statfs("/work/missing", &s) == -1 && errno == ENOENT);
    errno = 0;
    CHECK(fstatfs(-1, &s) == -1 && errno == EBADF);

    close(fd);
    printf("ok\n");
    return 0;
}
