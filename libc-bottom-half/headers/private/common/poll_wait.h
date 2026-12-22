#ifndef COMMON_POLL_WAIT_H
#define COMMON_POLL_WAIT_H

#include <poll.h>
#include <signal.h>
#include <wasi/api.h>

// No end to the wait.
#define POLL_WAIT_FOREVER UINT64_MAX

// The one wait behind poll, ppoll, select and pselect: like ppoll, with the
// timeout in nanoseconds.
__attribute__((__visibility__("hidden"))) int
__wasilibc_poll_wait(struct pollfd *fds, size_t nfds,
                     __wasi_timestamp_t timeout, const sigset_t *mask);

#endif
