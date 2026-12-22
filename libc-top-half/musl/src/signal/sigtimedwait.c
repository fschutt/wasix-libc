#include <signal.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <string.h>
#include <wasi/api.h>
#include "pthread_impl.h"
#include "sigmask.h"
#endif

#define IS32BIT(x) !((x)+0x80000000ULL>>32)
#define CLAMP(x) (int)(IS32BIT(x) ? (x) : 0x7fffffffU+((0ULL+(x))>>63))

#ifdef __wasilibc_unmodified_upstream
static int do_sigtimedwait(const sigset_t *restrict mask, siginfo_t *restrict si, const struct timespec *restrict ts)
{
#ifdef SYS_rt_sigtimedwait_time64
	time_t s = ts ? ts->tv_sec : 0;
	long ns = ts ? ts->tv_nsec : 0;
	int r = -ENOSYS;
	if (SYS_rt_sigtimedwait == SYS_rt_sigtimedwait_time64 || !IS32BIT(s))
		r = __syscall_cp(SYS_rt_sigtimedwait_time64, mask, si,
			ts ? ((long long[]){s, ns}) : 0, _NSIG/8);
	if (SYS_rt_sigtimedwait == SYS_rt_sigtimedwait_time64 || r!=-ENOSYS)
		return r;
	return __syscall_cp(SYS_rt_sigtimedwait, mask, si,
		ts ? ((long[]){CLAMP(s), ns}) : 0, _NSIG/8);;
#else
	return __syscall_cp(SYS_rt_sigtimedwait, mask, si, ts, _NSIG/8);
#endif
}
#endif

#ifdef __wasilibc_unmodified_upstream
int sigtimedwait(const sigset_t *restrict mask, siginfo_t *restrict si, const struct timespec *restrict timeout)
{
	int ret;
	do ret = do_sigtimedwait(mask, si, timeout);
	while (ret==-EINTR);
	return __syscall_ret(ret);
}
#else
int sigtimedwait(const sigset_t *restrict mask, siginfo_t *restrict si, const struct timespec *restrict timeout)
{
	pthread_t self = __pthread_self();
	__wasi_timestamp_t now, end = 0;

	if (timeout) {
		if (timeout->tv_sec < 0 || timeout->tv_nsec < 0 || timeout->tv_nsec >= 1000000000L) {
			errno = EINVAL;
			return -1;
		}
		if (__wasi_clock_time_get(__WASI_CLOCKID_MONOTONIC, 1, &now)) now = 0;
		if (__builtin_mul_overflow((unsigned long long)timeout->tv_sec, 1000000000ULL, &end) ||
		    __builtin_add_overflow(end, now + timeout->tv_nsec, &end))
			end = -1ULL;
	}
	/* The signals of `mask` are blocked, so the runtime's callback puts
	 * them into the pending set. It runs at calls of the runtime, and a
	 * blocked signal ends no wait: look, sleep a little, look again. */
	for (;;) {
		(void)__wasi_sched_yield();
		for (int sig = 1; sig < _NSIG; sig++) {
			if (sig-32U < 3 || !__sigset_test(mask, sig) || !__sigset_test(&self->sigpending, sig))
				continue;
			__sigset_del(&self->sigpending, sig);
			if (si) {
				memset(si, 0, sizeof *si);
				si->si_signo = sig;
				si->si_code = SI_USER;
			}
			return sig;
		}
		unsigned long long slice = 5000000;
		if (timeout) {
			if (__wasi_clock_time_get(__WASI_CLOCKID_MONOTONIC, 1, &now)) now = end;
			if (now >= end) {
				errno = EAGAIN;
				return -1;
			}
			if (end - now < slice) slice = end - now;
		}
		(void)__sig_sleep_slice(slice);
	}
}
#endif
