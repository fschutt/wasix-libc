#include <common/credentials.h>
#include <unistd.h>

gid_t getegid(void) {
    return __wasilibc_credentials()->egid;
}
