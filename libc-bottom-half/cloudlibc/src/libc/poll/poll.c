// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#define _GNU_SOURCE
#include <common/poll_wait.h>
#include <common/time.h>
#include <wasi/api.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>

// From musl's src/include/signal.h: waiting with another signal mask.
struct __sig_mask_wait { sigset_t old; unsigned caught; };
__attribute__((__visibility__("hidden"))) void
__sig_mask_enter(struct __sig_mask_wait *, const sigset_t *mask);
__attribute__((__visibility__("hidden"))) int
__sig_mask_ran(const struct __sig_mask_wait *);
__attribute__((__visibility__("hidden"))) void
__sig_mask_leave(const struct __sig_mask_wait *);

// How long one wait lasts at most when something has to be looked at again.
#define SLICE 50000000

// What the runtime is asked about a descriptor, and why.
enum {
  ASK_READ,  // POLLIN was asked for
  ASK_WRITE, // POLLOUT was asked for
  ASK_QUIET, // neither: only the end or an error of the descriptor counts
};

static __wasi_timestamp_t now(void) {
  __wasi_timestamp_t t;
  return __wasi_clock_time_get(__WASI_CLOCKID_MONOTONIC, 1, &t) == 0 ? t : 0;
}

// Adds what one event says to the revents of its descriptor.
static void report(struct pollfd *pollfd, int why, const __wasi_event_t *event) {
  bool hangup = (event->fd_readwrite.flags &
                 __WASI_EVENTRWFLAGS_FD_READWRITE_HANGUP) != 0;
  if (event->error == __WASI_ERRNO_BADF)
    pollfd->revents |= POLLNVAL; // Invalid file descriptor.
  else if (event->error == __WASI_ERRNO_PIPE)
    pollfd->revents |= POLLHUP; // Hangup on write side of pipe.
  else if (event->error != 0)
    pollfd->revents |= POLLERR; // Another error occurred.
  else {
    // Data can be read or written.
    if (why == ASK_READ)
      pollfd->revents |= POLLRDNORM;
    else if (why == ASK_WRITE)
      pollfd->revents |= POLLWRNORM;
    if (hangup)
      pollfd->revents |= POLLHUP;
  }
}

// One question to the runtime. `checked`: look at each descriptor first,
// because the runtime refuses the whole call for one that is not open or
// may not be read or written. `quiet`: also ask about the descriptors that
// want neither. Returns the number of descriptors with an answer or an
// errno below 0; *woken tells that a quiet descriptor was ready, which is
// no answer.
static int ask(struct pollfd *fds, size_t nfds, __wasi_timestamp_t timeout,
               bool checked, bool quiet, bool *woken) {
  __wasi_subscription_t subscriptions[2 * nfds + 1];
  size_t nsubscriptions = 0;
  bool answered = false;
  *woken = false;

  for (size_t i = 0; i < nfds; ++i) {
    struct pollfd *pollfd = &fds[i];
    pollfd->revents = 0;
    if (pollfd->fd < 0)
      continue;
    bool asks_read = (pollfd->events & POLLRDNORM) != 0;
    bool asks_write = (pollfd->events & POLLWRNORM) != 0;
    bool is_quiet = !asks_read && !asks_write;
    if (checked || is_quiet) {
      __wasi_fdstat_t stat;
      __wasi_errno_t error = __wasi_fd_fdstat_get(pollfd->fd, &stat);
      if (error != 0) {
        pollfd->revents = error == __WASI_ERRNO_BADF ? POLLNVAL : POLLERR;
        answered = true;
        continue;
      }
      bool can_read = (stat.fs_rights_base & __WASI_RIGHTS_FD_READ) != 0;
      bool can_write = (stat.fs_rights_base & __WASI_RIGHTS_FD_WRITE) != 0;
      if (is_quiet) {
        if (!quiet)
          continue;
        asks_read = can_read;
        asks_write = !can_read && can_write;
      } else {
        // The reading end is never writable, the writing end never readable.
        asks_read = asks_read && can_read;
        asks_write = asks_write && can_write;
      }
    }
    if (asks_read)
      subscriptions[nsubscriptions++] = (__wasi_subscription_t){
          .userdata = (uint64_t)i << 2 | (is_quiet ? ASK_QUIET : ASK_READ),
          .u.tag = __WASI_EVENTTYPE_FD_READ,
          .u.u.fd_read.file_descriptor = pollfd->fd,
      };
    if (asks_write)
      subscriptions[nsubscriptions++] = (__wasi_subscription_t){
          .userdata = (uint64_t)i << 2 | (is_quiet ? ASK_QUIET : ASK_WRITE),
          .u.tag = __WASI_EVENTTYPE_FD_WRITE,
          .u.u.fd_write.file_descriptor = pollfd->fd,
      };
  }

  // The runtime wants at least one subscription, so a wait without an end
  // and without a descriptor gets a clock as well. A timeout of 0 was an
  // endless wait in older runtimes; 1 means at once in all of them.
  if (answered)
    timeout = 0;
  if (timeout != POLL_WAIT_FOREVER || nsubscriptions == 0)
    subscriptions[nsubscriptions++] = (__wasi_subscription_t){
        .userdata = UINT64_MAX,
        .u.tag = __WASI_EVENTTYPE_CLOCK,
        .u.u.clock.id = __WASI_CLOCKID_MONOTONIC,
        .u.u.clock.timeout = timeout == POLL_WAIT_FOREVER
                                 ? 3600 * (__wasi_timestamp_t)NSEC_PER_SEC
                                 : (timeout != 0 ? timeout : 1),
    };

  __wasi_size_t nevents = 0;
  __wasi_event_t events[nsubscriptions];
  __wasi_errno_t error =
      __wasi_poll_oneoff(subscriptions, events, nsubscriptions, &nevents);
  if (error != 0)
    return -(int)error;

  for (size_t i = 0; i < nevents; ++i) {
    const __wasi_event_t *event = &events[i];
    if (event->type != __WASI_EVENTTYPE_FD_READ &&
        event->type != __WASI_EVENTTYPE_FD_WRITE)
      continue;
    int why = event->userdata & 3;
    if (why == ASK_QUIET)
      *woken = true;
    report(&fds[event->userdata >> 2], why, event);
  }

  int answers = 0;
  for (size_t i = 0; i < nfds; ++i) {
    // POLLHUP contradicts with POLLWRNORM.
    if ((fds[i].revents & POLLHUP) != 0)
      fds[i].revents &= ~POLLWRNORM;
    if (fds[i].revents != 0)
      ++answers;
  }
  return answers;
}

int __wasilibc_poll_wait(struct pollfd *fds, size_t nfds,
                         __wasi_timestamp_t timeout, const sigset_t *mask) {
  struct __sig_mask_wait wait;
  if (mask != NULL)
    __sig_mask_enter(&wait, mask);

  // The usual call is one question. More are needed when the runtime
  // refuses a descriptor, for a wait with a signal mask (a handler may run
  // between the change of the mask and the start of the wait), and for a
  // descriptor that wants neither to read nor to write but is ready: it is
  // left out for a slice, so that this wait does not spin.
  __wasi_timestamp_t end = POLL_WAIT_FOREVER;
  if (timeout != POLL_WAIT_FOREVER && timeout != 0 &&
      __builtin_add_overflow(now(), timeout, &end))
    end = POLL_WAIT_FOREVER;
  bool checked = false, quiet = true, woken;
  int result;
  for (;;) {
    if (mask != NULL && __sig_mask_ran(&wait)) {
      result = -__WASI_ERRNO_INTR;
      break;
    }
    __wasi_timestamp_t left = timeout;
    if (timeout != 0 && end != POLL_WAIT_FOREVER) {
      __wasi_timestamp_t t = now();
      left = t < end ? end - t : 0;
    }
    bool last = left == 0;
    if (left > SLICE && (mask != NULL || !quiet))
      left = SLICE;
    result = ask(fds, nfds, left, checked, quiet, &woken);
    if (!checked &&
        (result == -__WASI_ERRNO_BADF || result == -__WASI_ERRNO_ACCES)) {
      checked = true;
      continue;
    }
    if (result != 0 || last)
      break;
    quiet = !woken;
  }

  if (mask != NULL)
    __sig_mask_leave(&wait);
  if (result < 0) {
    errno = -result;
    return -1;
  }
  return result;
}

int poll(struct pollfd *fds, nfds_t nfds, int timeout) {
  return __wasilibc_poll_wait(fds, nfds,
                              timeout < 0
                                  ? POLL_WAIT_FOREVER
                                  : (__wasi_timestamp_t)timeout * 1000000,
                              NULL);
}

int ppoll(struct pollfd *fds, nfds_t nfds, const struct timespec *timeout,
          const sigset_t *mask) {
  __wasi_timestamp_t wait = POLL_WAIT_FOREVER;
  if (timeout != NULL) {
    if (timeout->tv_sec < 0 || timeout->tv_nsec < 0 ||
        timeout->tv_nsec >= NSEC_PER_SEC) {
      errno = EINVAL;
      return -1;
    }
    if (!timespec_to_timestamp_exact(timeout, &wait))
      wait = POLL_WAIT_FOREVER;
  }
  return __wasilibc_poll_wait(fds, nfds, wait, mask);
}
