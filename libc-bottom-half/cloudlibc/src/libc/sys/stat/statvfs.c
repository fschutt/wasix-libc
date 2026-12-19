// WASIX has no call that reports file system statistics. statvfs and
// fstatvfs check the path or descriptor as stat and fstat do, then report
// what Linux reports for a pseudo file system: 4096-byte blocks, 0 blocks
// and 0 inodes (no size is known, so none is claimed), names of up to
// NAME_MAX bytes, and the device of the file as the file system id.
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

static void fill(struct statvfs *buf, const struct stat *st)
{
    memset(buf, 0, sizeof *buf);
    buf->f_bsize = buf->f_frsize = 4096;
    buf->f_fsid = st->st_dev;
    buf->f_namemax = NAME_MAX;
}

int statvfs(const char *restrict path, struct statvfs *restrict buf)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return -1;
    fill(buf, &st);
    return 0;
}

int fstatvfs(int fd, struct statvfs *buf)
{
    struct stat st;
    if (fstat(fd, &st) != 0)
        return -1;
    fill(buf, &st);
    return 0;
}
