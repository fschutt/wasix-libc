#include <common/credentials.h>
#include <unistd.h>

gid_t getgid(void) {
    return __wasilibc_credentials()->gid;
}
