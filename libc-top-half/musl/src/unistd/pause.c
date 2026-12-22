#include <unistd.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <signal.h>
#endif

int pause(void)
{
#ifdef __wasilibc_unmodified_upstream
#ifdef SYS_pause
	return syscall_cp(SYS_pause);
#else
	return syscall_cp(SYS_ppoll, 0, 0, 0, 0);
#endif
#else
	sigset_t mask;
	pthread_sigmask(SIG_SETMASK, 0, &mask);
	return sigsuspend(&mask);
#endif
}
