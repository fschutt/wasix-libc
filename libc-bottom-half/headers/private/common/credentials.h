#ifndef COMMON_CREDENTIALS_H
#define COMMON_CREDENTIALS_H

#include <sys/types.h>
#include <wasi/api.h>

// The user and group ids of the process (real, effective, saved), as the
// runtime reports them through proc_credentials_get (engine-only). Read
// on first use and again after each change.
__attribute__((__visibility__("hidden"))) const __wasi_credentials_t *
__wasilibc_credentials(void);

// Changes the ids through proc_credentials_set; (uid_t)-1 and (gid_t)-1
// leave an id as it is. The runtime applies Linux's setresgid and
// setresuid rules. Returns 0, or -1 with errno set.
__attribute__((__visibility__("hidden"))) int
__wasilibc_credentials_set(uid_t ruid, uid_t euid, uid_t suid, gid_t rgid,
                           gid_t egid, gid_t sgid);

#endif
