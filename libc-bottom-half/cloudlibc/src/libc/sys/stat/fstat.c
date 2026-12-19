// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <sys/stat.h>

#include <wasi/api.h>
#include <errno.h>

#include "stat_impl.h"

int fstat(int fildes, struct stat *buf) {
  __wasi_filestat_t internal_stat;
  __wasi_filestat2_ext_t ext = {0};
  __wasi_errno_t error = __wasi_fd_filestat_get2(fildes, &internal_stat, &ext);
  if (error != 0) {
    errno = error;
    return -1;
  }
  to_public_stat_ext(&internal_stat, &ext, buf);
  return 0;
}
