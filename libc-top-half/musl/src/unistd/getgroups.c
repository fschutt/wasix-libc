#include <unistd.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <errno.h>
#include <wasi/api.h>
#endif

int getgroups(int count, gid_t list[])
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_getgroups, count, list);
#else
	// The supplementary groups, held by the runtime (engine-only).
	_Static_assert(sizeof(gid_t) == sizeof(uint32_t), "gid_t is 32 bits");
	if (count < 0) {
		errno = EINVAL;
		return -1;
	}
	uint32_t n = 0;
	__wasi_errno_t error = __wasi_proc_groups_get((uint32_t *)list, count, &n);
	if (error != 0) {
		errno = error;
		return -1;
	}
	return n;
#endif
}
