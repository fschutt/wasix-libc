#include <common/credentials.h>
#include <errno.h>
#include <unistd.h>

int setegid(gid_t gid) {
    if (gid == (gid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    return __wasilibc_credentials_set(-1, -1, -1, -1, gid, -1);
}
