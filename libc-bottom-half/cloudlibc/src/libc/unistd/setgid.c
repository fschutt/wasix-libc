#include <common/credentials.h>
#include <errno.h>
#include <unistd.h>

int setgid(gid_t gid) {
    // As on Linux: uid 0 sets the real, effective and saved id; anyone
    // else only the effective one, to its real or saved id.
    if (gid == (gid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    if (__wasilibc_credentials()->euid == 0)
        return __wasilibc_credentials_set(-1, -1, -1, gid, gid, gid);
    return __wasilibc_credentials_set(-1, -1, -1, -1, gid, -1);
}
