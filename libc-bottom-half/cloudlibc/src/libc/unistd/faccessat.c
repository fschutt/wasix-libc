// Copyright (c) 2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <wasi/api.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

// The runtime checks the owner, group and mode against the real ids (or
// the effective ones with AT_EACCESS) and the supplementary groups, as
// Linux's faccessat (engine-only path_access).
int __wasilibc_nocwd_faccessat(int fd, const char *path, int amode, int flag) {
  // Validate function parameters.
  if ((amode & ~(F_OK | R_OK | W_OK | X_OK)) != 0 ||
      (flag & ~(AT_EACCESS | AT_SYMLINK_NOFOLLOW)) != 0) {
    errno = EINVAL;
    return -1;
  }

  __wasi_lookupflags_t lookup_flags = 0;
  if ((flag & AT_SYMLINK_NOFOLLOW) == 0)
    lookup_flags |= __WASI_LOOKUPFLAGS_SYMLINK_FOLLOW;
  __wasi_errno_t error = __wasi_path_access(
      fd, lookup_flags, path, (uint32_t)amode, (flag & AT_EACCESS) ? 1 : 0);
  if (error != 0) {
    errno = error;
    return -1;
  }
  return 0;
}
