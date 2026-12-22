#ifndef COMMON_CREATE_MODE_H
#define COMMON_CREATE_MODE_H

#include <sys/types.h>

// `mode` less the umask: the permission bits a call that creates a file
// or directory hands to the runtime (path_open3, path_create_directory2;
// engine-only), which applies them only when it creates.
__attribute__((__visibility__("hidden"))) mode_t
__wasilibc_create_mode(mode_t mode);

// Like __wasilibc_nocwd_openat_nomode, with the mode of a file that
// O_CREAT creates.
__attribute__((__visibility__("hidden"))) int
__wasilibc_nocwd_openat_mode(int fd, const char *path, int oflag, mode_t mode);

// Like __wasilibc_nocwd_mkdirat_nomode, with the mode of the directory.
__attribute__((__visibility__("hidden"))) int
__wasilibc_nocwd_mkdirat_mode(int fd, const char *path, mode_t mode);

#endif
