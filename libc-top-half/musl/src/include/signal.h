#ifndef SIGNAL_H
#define SIGNAL_H

#include "../../include/signal.h"

hidden int __sigaction(int, const struct sigaction *, struct sigaction *);

hidden void __block_all_sigs(void *);
hidden void __block_app_sigs(void *);
hidden void __restore_sigs(void *);

hidden void __get_handler_set(sigset_t *);

/* Dispatches signals that are pending on the calling thread and no longer
 * blocked. WASIX delivers signals only at syscall boundaries, so whoever
 * unblocks a signal has to flush it: nothing will interrupt us to do it. */
hidden void __sig_deliver_pending(void);

/* Waiting with another signal mask (sigsuspend, pselect, ppoll,
 * epoll_pwait). __sig_mask_enter installs `mask` and runs the handlers of
 * the signals that it unblocks; __sig_mask_ran tells whether a handler ran
 * since then; __sig_mask_leave puts the old mask back. A handler can run
 * between the last look and the start of the wait, so a wait for a signal
 * lasts at most __SIG_WAIT_SLICE nanoseconds before the next look. */
struct __sig_mask_wait { sigset_t old; unsigned caught; };
hidden void __sig_mask_enter(struct __sig_mask_wait *, const sigset_t *mask);
hidden int __sig_mask_ran(const struct __sig_mask_wait *);
hidden void __sig_mask_leave(const struct __sig_mask_wait *);
hidden int __sig_sleep_slice(unsigned long long nanoseconds);
#define __SIG_WAIT_SLICE 50000000ULL

/* (Re-)registers the guest signal callback with the host. Needed after fork:
 * the host's registration is per instance and does not survive it. */
hidden void __sig_register_callback(void);

#endif
