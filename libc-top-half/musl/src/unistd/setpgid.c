#include <unistd.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <wasi/api.h>
#endif

int setpgid(pid_t pid, pid_t pgid)
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_setpgid, pid, pgid);
#else
	__wasi_errno_t error = __wasi_proc_setpgid(pid, pgid);
	if (error != 0) {
		errno = error;
		return -1;
	}
	return 0;
#endif
}
