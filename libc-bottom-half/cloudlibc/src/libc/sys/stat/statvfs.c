// statvfs and fstatvfs copy the runtime's file system statistics
// (path_statfs, fd_statfs) into struct statvfs. statfs and fstatfs use the
// same two calls through __wasix_statfs_path and __wasix_statfs_fd.
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <wasi/api.h>
#include <wasi/libc-find-relpath.h>

__attribute__((__visibility__("hidden")))
int __wasix_statfs_path(const char *path, __wasi_fsstat_t *out)
{
    const char *abs;
    char *relative = NULL;
    size_t relative_len = 0;
    int dirfd = __wasilibc_find_relpath_alloc(path, &abs, &relative, &relative_len, 1);
    if (dirfd == -1) {
        // No preopen holds the path: as stat does.
        free(relative);
        errno = ENOENT;
        return -1;
    }
    __wasi_errno_t error =
        __wasi_path_statfs(dirfd, __WASI_LOOKUPFLAGS_SYMLINK_FOLLOW, relative, out);
    free(relative);
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}

__attribute__((__visibility__("hidden")))
int __wasix_statfs_fd(int fd, __wasi_fsstat_t *out)
{
    __wasi_errno_t error = __wasi_fd_statfs(fd, out);
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}

static void fill(struct statvfs *buf, const __wasi_fsstat_t *s)
{
    memset(buf, 0, sizeof *buf);
    buf->f_bsize = s->bsize;
    buf->f_frsize = s->frsize;
    buf->f_blocks = s->blocks;
    buf->f_bfree = s->bfree;
    buf->f_bavail = s->bavail;
    buf->f_files = s->files;
    buf->f_ffree = s->ffree;
    buf->f_favail = s->ffree;
    buf->f_fsid = s->fsid;
    buf->f_flag = s->flags;
    buf->f_namemax = s->namemax;
}

int statvfs(const char *restrict path, struct statvfs *restrict buf)
{
    __wasi_fsstat_t s;
    if (__wasix_statfs_path(path, &s) != 0)
        return -1;
    fill(buf, &s);
    return 0;
}

int fstatvfs(int fd, struct statvfs *buf)
{
    __wasi_fsstat_t s;
    if (__wasix_statfs_fd(fd, &s) != 0)
        return -1;
    fill(buf, &s);
    return 0;
}
