// statfs and fstatfs copy the runtime's file system statistics (path_statfs,
// fd_statfs, through statvfs.c's helpers) into struct statfs.
#include <string.h>
#include <sys/statfs.h>
#include <wasi/api.h>

__attribute__((__visibility__("hidden")))
int __wasix_statfs_path(const char *path, __wasi_fsstat_t *out);
__attribute__((__visibility__("hidden")))
int __wasix_statfs_fd(int fd, __wasi_fsstat_t *out);

static void fill(struct statfs *buf, const __wasi_fsstat_t *s)
{
    memset(buf, 0, sizeof *buf);
    buf->f_type = s->fs_type;
    buf->f_bsize = s->bsize;
    buf->f_frsize = s->frsize;
    buf->f_blocks = s->blocks;
    buf->f_bfree = s->bfree;
    buf->f_bavail = s->bavail;
    buf->f_files = s->files;
    buf->f_ffree = s->ffree;
    // As Linux splits its 64-bit fsid: low word first.
    buf->f_fsid.__val[0] = (int)(uint32_t)s->fsid;
    buf->f_fsid.__val[1] = (int)(uint32_t)(s->fsid >> 32);
    buf->f_namelen = s->namemax;
    buf->f_flags = s->flags;
}

int statfs(const char *path, struct statfs *buf) {
    __wasi_fsstat_t s;
    if (__wasix_statfs_path(path, &s) != 0)
        return -1;
    fill(buf, &s);
    return 0;
}

int fstatfs(int fd, struct statfs *buf) {
    __wasi_fsstat_t s;
    if (__wasix_statfs_fd(fd, &s) != 0)
        return -1;
    fill(buf, &s);
    return 0;
}
