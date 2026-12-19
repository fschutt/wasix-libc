#include <unistd.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <errno.h>
#endif

int getgroups(int count, gid_t list[])
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_getgroups, count, list);
#else
	// WASIX has no supplementary groups.
	if (count < 0) {
		errno = EINVAL;
		return -1;
	}
	return 0;
#endif
}
