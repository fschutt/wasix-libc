// Copyright (c) 2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <common/credentials.h>
#include <wasi/api.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

// Linux's rule: uid 0 may read and write everything and needs one x bit
// for a file (none for a directory). For anyone else the first class that
// matches decides: the owner, the group, the others. The runtime keeps no
// supplementary groups (getgroups gives none), so only the gid counts.
static int mode_allows(const __wasi_filestat_t *file,
                       const __wasi_filestat2_ext_t *ext, uint32_t uid,
                       uint32_t gid, int amode) {
  if (uid == 0)
    return (amode & X_OK) == 0 || (ext->mode & 0111) != 0 ||
           file->filetype == __WASI_FILETYPE_DIRECTORY;
  uint32_t bits = ext->mode;
  if (uid == ext->uid)
    bits >>= 6;
  else if (gid == ext->gid)
    bits >>= 3;
  return ((bits & 4) != 0 || (amode & R_OK) == 0) &&
         ((bits & 2) != 0 || (amode & W_OK) == 0) &&
         ((bits & 1) != 0 || (amode & X_OK) == 0);
}

int __wasilibc_nocwd_faccessat(int fd, const char *path, int amode, int flag) {
  // Validate function parameters.
  if ((amode & ~(F_OK | R_OK | W_OK | X_OK)) != 0 ||
      (flag & ~(AT_EACCESS | AT_SYMLINK_NOFOLLOW)) != 0) {
    errno = EINVAL;
    return -1;
  }

  // Check for target file existence, and obtain the mode and the owner.
  __wasi_lookupflags_t lookup_flags = 0;
  if ((flag & AT_SYMLINK_NOFOLLOW) == 0)
    lookup_flags |= __WASI_LOOKUPFLAGS_SYMLINK_FOLLOW;
  __wasi_filestat_t file;
  __wasi_filestat2_ext_t ext = {0};
  __wasi_errno_t error =
      __wasi_path_filestat_get2(fd, lookup_flags, path, &file, &ext);
  if (error != 0) {
    errno = error;
    return -1;
  }
  if (amode == F_OK)
    return 0;

  // Nothing can be written on a read-only mount, whatever the mode says.
  if ((amode & W_OK) != 0) {
    __wasi_fsstat_t fs;
    if (__wasi_path_statfs(fd, lookup_flags, path, &fs) == 0 &&
        (fs.flags & ST_RDONLY) != 0) {
      errno = EROFS;
      return -1;
    }
  }

  // Test whether the requested access rights are present on the
  // directory file descriptor.
  if ((amode & (R_OK | W_OK)) != 0) {
    __wasi_fdstat_t directory;
    error = __wasi_fd_fdstat_get(fd, &directory);
    if (error != 0) {
      errno = error;
      return -1;
    }

    __wasi_rights_t min = 0;
    if ((amode & R_OK) != 0)
      min |= file.filetype == __WASI_FILETYPE_DIRECTORY
                 ? __WASI_RIGHTS_FD_READDIR
                 : __WASI_RIGHTS_FD_READ;
    if ((amode & W_OK) != 0)
      min |= __WASI_RIGHTS_FD_WRITE;

    if ((min & directory.fs_rights_inheriting) != min) {
      errno = EACCES;
      return -1;
    }
  }

  // A file without a mode (a file of a package) says nothing about who may
  // use it; it passes, or no command of a package could be found by access.
  if ((ext.valid & __WASI_FILESTAT2_VALID_MODE) != 0) {
    const __wasi_credentials_t *ids = __wasilibc_credentials();
    int effective = (flag & AT_EACCESS) != 0;
    if (!mode_allows(&file, &ext, effective ? ids->euid : ids->uid,
                     effective ? ids->egid : ids->gid, amode)) {
      errno = EACCES;
      return -1;
    }
  }
  return 0;
}
