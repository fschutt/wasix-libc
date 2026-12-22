#include <unistd.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <wasi/api.h>
#endif

pid_t getsid(pid_t pid)
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_getsid, pid);
#else
	__wasi_pid_t sid;
	__wasi_errno_t error = __wasi_proc_getsid(pid, &sid);
	if (error != 0) {
		errno = error;
		return -1;
	}
	return sid;
#endif
}
