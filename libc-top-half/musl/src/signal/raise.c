#include <signal.h>
#include <errno.h>
#include <stdint.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <wasi/api.h>
#endif
#include "pthread_impl.h"

int raise(int sig)
{
	sigset_t set;
#ifdef __wasilibc_unmodified_upstream
	__block_app_sigs(&set);
#endif
#ifdef __wasilibc_unmodified_upstream
	int ret = syscall(SYS_tkill, __pthread_self()->tid, sig);
#else
	if (sig < 0 || sig >= _NSIG) {
		errno = EINVAL;
		return -1;
	}
	int ret = __wasi_thread_signal(__pthread_self()->tid, (__wasi_signal_t)sig);
	if (ret != 0) {
		errno = ret;
		ret = -1;
	}
#endif
#ifdef __wasilibc_unmodified_upstream
	__restore_sigs(&set);
#endif
	return ret;
}