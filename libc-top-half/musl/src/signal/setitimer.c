#include <sys/time.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <wasi/api.h>
#include <stdint.h>
#include <string.h>
#include "libc.h"
#endif

#define IS32BIT(x) !((x)+0x80000000ULL>>32)

#ifndef __wasilibc_unmodified_upstream
/* ITIMER_REAL on WASIX. The runtime's proc_raise_interval raises SIGALRM
 * once after a time or every time; an itimerval whose first expiry differs
 * from its interval is a one-shot at it_value that is re-armed with the
 * interval when it fires (__wasix_itimer_alarm, called on each SIGALRM
 * arrival). The state here gives getitimer and `old` their values.
 * ITIMER_VIRTUAL and ITIMER_PROF need CPU-time clocks the runtime does not
 * have: EINVAL. */
static struct {
	int armed;          /* a timer is set */
	int periodic;       /* the runtime repeats it every `interval` */
	uint64_t start;     /* monotonic ns when the current phase began */
	uint64_t value;     /* ns from `start` to the next expiry (one-shot phase) */
	uint64_t interval;  /* ns between expiries after the first; 0 = none */
} itimer;

static uint64_t now_ns(void)
{
	__wasi_timestamp_t t = 0;
	(void)__wasi_clock_time_get(__WASI_CLOCKID_MONOTONIC, 1, &t);
	return t;
}

/* Saturates at INT64_MAX ns (292 years; the import passes an i64): such a
 * timer stays armed but never fires. */
static uint64_t tv_ns(const struct timeval *tv)
{
	if ((uint64_t)tv->tv_sec >= (uint64_t)INT64_MAX / 1000000000ULL)
		return (uint64_t)INT64_MAX;
	return (uint64_t)tv->tv_sec * 1000000000ULL + (uint64_t)tv->tv_usec * 1000ULL;
}

static void ns_tv(uint64_t ns, struct timeval *tv)
{
	/* Round up: a timer that has not fired yet never reports 0. */
	uint64_t us = (ns + 999) / 1000;
	tv->tv_sec = us / 1000000;
	tv->tv_usec = us % 1000000;
}

static void current(struct itimerval *cur)
{
	memset(cur, 0, sizeof *cur);
	if (!itimer.armed)
		return;
	uint64_t now = now_ns(), left;
	if (itimer.periodic) {
		uint64_t elapsed = now - itimer.start;
		left = itimer.interval - elapsed % itimer.interval;
	} else {
		uint64_t due = itimer.start + itimer.value;
		left = due > now ? due - now : 1;
	}
	ns_tv(left, &cur->it_value);
	ns_tv(itimer.interval, &cur->it_interval);
}

hidden int __wasix_getitimer(int which, struct itimerval *cur)
{
	if (which != ITIMER_REAL) {
		errno = EINVAL;
		return -1;
	}
	current(cur);
	return 0;
}

static int arm(uint64_t ns, int repeat)
{
	int r = __wasi_proc_raise_interval((__wasi_signal_t)__WASI_SIGNAL_ALRM, ns,
		repeat ? __WASI_BOOL_TRUE : __WASI_BOOL_FALSE);
	if (r != 0) {
		errno = r;
		return -1;
	}
	return 0;
}

hidden int __wasix_setitimer(int which, const struct itimerval *new, struct itimerval *old)
{
	if (which != ITIMER_REAL || new == NULL ||
	    new->it_value.tv_sec < 0 || new->it_value.tv_usec < 0 || new->it_value.tv_usec >= 1000000 ||
	    new->it_interval.tv_sec < 0 || new->it_interval.tv_usec < 0 || new->it_interval.tv_usec >= 1000000) {
		errno = EINVAL;
		return -1;
	}
	struct itimerval prev;
	current(&prev);
	uint64_t value = tv_ns(&new->it_value), interval = tv_ns(&new->it_interval);
	if (value == 0) {
		/* Disarm. An interval of 0 cancels in the runtime. */
		if (arm(0, 0) != 0)
			return -1;
		itimer.armed = 0;
	} else {
		int periodic = interval != 0 && interval == value;
		if (arm(value, periodic) != 0)
			return -1;
		itimer.armed = 1;
		itimer.periodic = periodic;
		itimer.start = now_ns();
		itimer.value = value;
		itimer.interval = interval;
	}
	if (old)
		*old = prev;
	return 0;
}

/* Called for every SIGALRM that arrives, before it is delivered. A
 * SIGALRM sent by raise or kill before the one-shot is due is not the
 * timer's and changes nothing. */
hidden void __wasix_itimer_alarm(void)
{
	if (!itimer.armed || itimer.periodic)
		return;
	uint64_t due = itimer.start + itimer.value;
	if (now_ns() + 1000000ULL < due)
		return;
	if (itimer.interval == 0) {
		itimer.armed = 0;
		return;
	}
	if (arm(itimer.interval, 1) == 0) {
		itimer.periodic = 1;
		itimer.start = now_ns();
	} else {
		itimer.armed = 0;
	}
}
#endif

int setitimer(int which, const struct itimerval *restrict new, struct itimerval *restrict old)
{
#ifdef __wasilibc_unmodified_upstream
	if (sizeof(time_t) > sizeof(long)) {
		time_t is = new->it_interval.tv_sec, vs = new->it_value.tv_sec;
		long ius = new->it_interval.tv_usec, vus = new->it_value.tv_usec;
		if (!IS32BIT(is) || !IS32BIT(vs))
			return __syscall_ret(-ENOTSUP);
		long old32[4];
		int r = __syscall(SYS_setitimer, which,
			((long[]){is, ius, vs, vus}), old32);
		if (!r && old) {
			old->it_interval.tv_sec = old32[0];
			old->it_interval.tv_usec = old32[1];
			old->it_value.tv_sec = old32[2];
			old->it_value.tv_usec = old32[3];
		}
		return __syscall_ret(r);
	}
	return syscall(SYS_setitimer, which, new, old);
#else
	return __wasix_setitimer(which, new, old);
#endif
}
