// Copyright (c) 2015-2017 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#ifndef SYS_STAT_STAT_IMPL_H
#define SYS_STAT_STAT_IMPL_H

#include <common/time.h>

#include <sys/stat.h>

#include <assert.h>
#include <wasi/api.h>
#include <stdbool.h>

static_assert(S_ISBLK(S_IFBLK), "Value mismatch");
static_assert(S_ISCHR(S_IFCHR), "Value mismatch");
static_assert(S_ISDIR(S_IFDIR), "Value mismatch");
static_assert(S_ISFIFO(S_IFIFO), "Value mismatch");
static_assert(S_ISLNK(S_IFLNK), "Value mismatch");
static_assert(S_ISREG(S_IFREG), "Value mismatch");
static_assert(S_ISSOCK(S_IFSOCK), "Value mismatch");

static inline void to_public_stat(const __wasi_filestat_t *in,
                                  struct stat *out) {
  // Ensure that we don't truncate any values.
  static_assert(sizeof(in->dev) == sizeof(out->st_dev), "Size mismatch");
  static_assert(sizeof(in->ino) == sizeof(out->st_ino), "Size mismatch");
  /*
   * The non-standard __st_filetype field appears to only be used for shared
   * memory, which we don't currently support.
   */
  /* nlink_t is 64-bit on wasm32, following the x32 ABI. */
  static_assert(sizeof(in->nlink) <= sizeof(out->st_nlink), "Size shortfall");
  static_assert(sizeof(in->size) == sizeof(out->st_size), "Size mismatch");

  *out = (struct stat){
      .st_dev = in->dev,
      .st_ino = in->ino,
      .st_nlink = in->nlink,
      .st_size = in->size,
      .st_blksize = 4096,
      .st_atim = timestamp_to_timespec(in->atim),
      .st_mtim = timestamp_to_timespec(in->mtim),
      .st_ctim = timestamp_to_timespec(in->ctim),
  };

  // The runtime counts no blocks. A file takes what its size needs on a disk
  // with blocks of 4 KiB, in units of 512 bytes; with holes in it, less.
  // With 0 here `du` said 0 of every file, and a check of a size passed.
  if (in->filetype == __WASI_FILETYPE_REGULAR_FILE ||
      in->filetype == __WASI_FILETYPE_DIRECTORY)
    out->st_blocks = (in->size / 4096 + (in->size % 4096 != 0)) * 8;

  // Convert file type to legacy types encoded in st_mode. The filestat
  // carries no permission bits, so report the usual defaults for each type
  // instead of 0: programs that compare or copy modes (SQLite, Node's
  // fs.stat, cp -p, package managers) would otherwise see every file as
  // inaccessible and try to repair it.
  switch (in->filetype) {
    case __WASI_FILETYPE_BLOCK_DEVICE:
      out->st_mode |= S_IFBLK | 0660;
      break;
    case __WASI_FILETYPE_CHARACTER_DEVICE:
      out->st_mode |= S_IFCHR | 0666;
      break;
    case __WASI_FILETYPE_DIRECTORY:
      out->st_mode |= S_IFDIR | 0755;
      break;
    case __WASI_FILETYPE_REGULAR_FILE:
      out->st_mode |= S_IFREG | 0644;
      break;
    case __WASI_FILETYPE_SOCKET_DGRAM:
    case __WASI_FILETYPE_SOCKET_STREAM:
    case __WASI_FILETYPE_SOCKET_SEQPACKET:
    case __WASI_FILETYPE_SOCKET_RAW:
      out->st_mode |= S_IFSOCK | 0755;
      break;
    case __WASI_FILETYPE_SYMBOLIC_LINK:
      out->st_mode |= S_IFLNK | 0777;
      break;
  }
}

static inline bool utimens_get_timestamps(const struct timespec *times,
                                          __wasi_timestamp_t *st_atim,
                                          __wasi_timestamp_t *st_mtim,
                                          __wasi_fstflags_t *flags) {
  if (times == NULL) {
    // Update both timestamps.
    *flags = __WASI_FSTFLAGS_ATIM_NOW | __WASI_FSTFLAGS_MTIM_NOW;
  } else {
    // Set individual timestamps.
    *flags = 0;
    switch (times[0].tv_nsec) {
      case UTIME_NOW:
        *flags |= __WASI_FSTFLAGS_ATIM_NOW;
        break;
      case UTIME_OMIT:
        break;
      default:
        *flags |= __WASI_FSTFLAGS_ATIM;
        if (!timespec_to_timestamp_exact(&times[0], st_atim))
          return false;
        break;
    }

    switch (times[1].tv_nsec) {
      case UTIME_NOW:
        *flags |= __WASI_FSTFLAGS_MTIM_NOW;
        break;
      case UTIME_OMIT:
        break;
      default:
        *flags |= __WASI_FSTFLAGS_MTIM;
        if (!timespec_to_timestamp_exact(&times[1], st_mtim))
          return false;
        break;
    }
  }
  return true;
}

// Like to_public_stat, plus what the runtime reported through
// fd_filestat_get2/path_filestat_get2: the permission bits, the owner and
// the group. A field whose valid bit is clear keeps the default of
// to_public_stat.
static inline void to_public_stat_ext(const __wasi_filestat_t *in,
                                      const __wasi_filestat2_ext_t *ext,
                                      struct stat *out) {
  to_public_stat(in, out);
  // WASI has no file type for a pipe, so the runtime puts the type into the
  // mode, with Linux's value 0010000. S_IFIFO is another number here.
  if (ext->valid & __WASI_FILESTAT2_VALID_MODE) {
    if ((ext->mode & 0170000) == 0010000)
      out->st_mode = S_IFIFO;
    out->st_mode = (out->st_mode & S_IFMT) | (ext->mode & 07777);
  }
  // A file without a mode comes from a package, and packages keep none, not
  // even for their programs. It counts as executable, as Linux shows every
  // file of a FAT disk: stat and access(X_OK) agree, and a shell or a
  // configure script finds the programs.
  else if (S_ISREG(out->st_mode))
    out->st_mode = S_IFREG | 0755;
  if (ext->valid & __WASI_FILESTAT2_VALID_UID)
    out->st_uid = ext->uid;
  if (ext->valid & __WASI_FILESTAT2_VALID_GID)
    out->st_gid = ext->gid;
}

#endif
