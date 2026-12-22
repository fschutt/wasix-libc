#include <signal.h>
#include <wasi/api.h>
#include "pthread_impl.h"

/* The parts of a wait with another signal mask; see src/include/signal.h. */

void __sig_mask_enter(struct __sig_mask_wait *w, const sigset_t *mask)
{
	pthread_t self = __pthread_self();
	w->old = self->sigmask;
	w->caught = self->sigcaught;
	pthread_sigmask(SIG_SETMASK, mask, 0);
}

int __sig_mask_ran(const struct __sig_mask_wait *w)
{
	return __pthread_self()->sigcaught != w->caught;
}

void __sig_mask_leave(const struct __sig_mask_wait *w)
{
	pthread_sigmask(SIG_SETMASK, &w->old, 0);
}

/* Sleeps; signals that arrive are delivered. Returns the WASI errno. */
int __sig_sleep_slice(unsigned long long nanoseconds)
{
	__wasi_subscription_t sub = {
		.u.tag = __WASI_EVENTTYPE_CLOCK,
		.u.u.clock.id = __WASI_CLOCKID_MONOTONIC,
		.u.u.clock.timeout = nanoseconds ? nanoseconds : 1,
	};
	__wasi_event_t event;
	__wasi_size_t count;
	return __wasi_poll_oneoff(&sub, &event, 1, &count);
}
