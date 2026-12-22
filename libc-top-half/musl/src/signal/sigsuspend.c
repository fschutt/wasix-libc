#include <signal.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#endif

int sigsuspend(const sigset_t *mask)
{
#ifdef __wasilibc_unmodified_upstream
	return syscall_cp(SYS_rt_sigsuspend, mask, _NSIG/8);
#else
	struct __sig_mask_wait wait;
	__sig_mask_enter(&wait, mask);
	while (!__sig_mask_ran(&wait))
		(void)__sig_sleep_slice(__SIG_WAIT_SLICE);
	__sig_mask_leave(&wait);
	errno = EINTR;
	return -1;
#endif
}
