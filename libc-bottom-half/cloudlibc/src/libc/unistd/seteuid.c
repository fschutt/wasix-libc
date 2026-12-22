#include <common/credentials.h>
#include <errno.h>
#include <unistd.h>

int seteuid(uid_t uid) {
    if (uid == (uid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    return __wasilibc_credentials_set(-1, uid, -1, -1, -1, -1);
}
