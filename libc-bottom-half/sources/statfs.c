// WASIX has no call that reports file system statistics. statfs and fstatfs
// take the values of statvfs and fstatvfs (a pseudo file system: no blocks
// and no inodes), with the file system type 0x57415358 ("WASX"); a bad path
// or descriptor is reported as such.
#include <string.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>

#define WASIX_FS_MAGIC 0x57415358

static void from_statvfs(struct statfs *buf, const struct statvfs *v)
{
    memset(buf, 0, sizeof *buf);
    buf->f_type = WASIX_FS_MAGIC;
    buf->f_bsize = v->f_bsize;
    buf->f_frsize = v->f_frsize;
    buf->f_blocks = v->f_blocks;
    buf->f_bfree = v->f_bfree;
    buf->f_bavail = v->f_bavail;
    buf->f_files = v->f_files;
    buf->f_ffree = v->f_ffree;
    buf->f_fsid.__val[0] = (int)v->f_fsid;
    buf->f_namelen = v->f_namemax;
    buf->f_flags = v->f_flag;
}

int statfs(const char *path, struct statfs *buf) {
    struct statvfs v;
    if (statvfs(path, &v) != 0)
        return -1;
    from_statvfs(buf, &v);
    return 0;
}

int fstatfs(int fd, struct statfs *buf) {
    struct statvfs v;
    if (fstatvfs(fd, &v) != 0)
        return -1;
    from_statvfs(buf, &v);
    return 0;
}
