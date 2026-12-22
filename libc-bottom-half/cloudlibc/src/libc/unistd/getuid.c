#include <common/credentials.h>
#include <unistd.h>

uid_t getuid(void) {
    return __wasilibc_credentials()->uid;
}
