#include <common/credentials.h>
#include <unistd.h>

uid_t geteuid(void) {
    return __wasilibc_credentials()->euid;
}
