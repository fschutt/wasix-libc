#include <signal.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <errno.h>
#include <wasi/api.h>
#endif

int kill(pid_t pid, int sig)
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_kill, pid, sig);
#else
	/* The runtime takes one byte: 256 would arrive as 0, 257 as SIGHUP. */
	if (sig < 0 || sig >= _NSIG) {
		errno = EINVAL;
		return -1;
	}
	int r = __wasi_proc_signal(pid, (__wasi_signal_t)sig);
	if (r != 0) {
		errno = r;
		return -1;
	}
	return 0;
#endif
}