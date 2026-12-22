// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <common/create_mode.h>
#include <sys/stat.h>

#include <wasi/api.h>
#include <errno.h>
#include <string.h>

int __wasilibc_nocwd_mkdirat_nomode(int fd, const char *path) {
  return __wasilibc_nocwd_mkdirat_mode(fd, path, 0777);
}

// The runtime gives the new directory this mode (engine-only
// path_create_directory2).
int __wasilibc_nocwd_mkdirat_mode(int fd, const char *path, mode_t mode) {
  __wasi_errno_t error = __wasi_path_create_directory2(
      fd, path, __wasilibc_create_mode(mode) & 01777);
  if (error != 0) {
    errno = error;
    return -1;
  }
  return 0;
}
