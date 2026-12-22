#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "lock.h"

char *__wasilibc_cwd = "/";

#ifdef _REENTRANT
static volatile int lock[1];
void __wasilibc_cwd_lock(void) { LOCK(lock); }
void __wasilibc_cwd_unlock(void) { UNLOCK(lock); }
#else
#define __wasilibc_cwd_lock() (void)0
#define __wasilibc_cwd_unlock() (void)0
#endif

// The runtime writes the path and ends it with a zero only when the buffer
// has room for one, and it succeeds when there is none. So the buffer it
// sees is one byte shorter than the real one, and that byte becomes the end.
char *getcwd(char *buf, size_t size)
{
    if (buf != NULL) {
        if (size == 0) {
            errno = EINVAL;
            return NULL;
        }
        __wasi_pointersize_t len = size - 1;
        // One byte holds no path; the runtime takes 0 for a missing buffer.
        __wasi_errno_t error = len == 0 ? __WASI_ERRNO_RANGE
                                        : __wasi_getcwd((uint8_t *)buf, &len);
        if (error != 0) {
            errno = error;
            return NULL;
        }
        buf[len] = 0;
        return buf;
    }

    // No buffer: allocate what the path needs, whatever size says (as musl).
    // Another thread may change the directory between two calls.
    size_t room = 256;
    for (;;) {
        char *own = malloc(room + 1);
        if (own == NULL)
            return NULL;
        __wasi_pointersize_t len = room;
        __wasi_errno_t error = __wasi_getcwd((uint8_t *)own, &len);
        if (error == 0) {
            own[len] = 0;
            char *fit = realloc(own, len + 1);
            return fit != NULL ? fit : own;
        }
        free(own);
        if (error != __WASI_ERRNO_RANGE || len <= room) {
            errno = error;
            return NULL;
        }
        room = len;
    }
}

char *getcwd_legacy(char *buf, size_t size)
{
    __wasilibc_cwd_lock();
    if (!buf) {
        buf = strdup(__wasilibc_cwd);
        if (!buf) {
            errno = ENOMEM;
            __wasilibc_cwd_unlock();
            return NULL;
        }
    } else {
        size_t len = strlen(__wasilibc_cwd);
        if (size < len + 1) {
            errno = ERANGE;
            __wasilibc_cwd_unlock();
            return NULL;
        }
        strcpy(buf, __wasilibc_cwd);
    }
    __wasilibc_cwd_unlock();
    return buf;
}
