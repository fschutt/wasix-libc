#include <unistd.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <wasi/api.h>
#endif

pid_t getpgid(pid_t pid)
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_getpgid, pid);
#else
	__wasi_pid_t pgid;
	__wasi_errno_t error = __wasi_proc_getpgid(pid, &pgid);
	if (error != 0) {
		errno = error;
		return -1;
	}
	return pgid;
#endif
}
