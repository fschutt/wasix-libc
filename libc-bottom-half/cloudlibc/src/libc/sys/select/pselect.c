// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <common/poll_wait.h>
#include <common/time.h>

#include <sys/select.h>

#include <wasi/api.h>
#include <errno.h>
#include <poll.h>

int pselect(int nfds, fd_set *restrict readfds, fd_set *restrict writefds,
            fd_set *restrict errorfds, const struct timespec *restrict timeout,
            const sigset_t *sigmask) {
  __wasi_timestamp_t wait = POLL_WAIT_FOREVER;
  // Negative file descriptor upperbound, or no time at all.
  if (nfds < 0 ||
      (timeout != NULL && (timeout->tv_sec < 0 || timeout->tv_nsec < 0 ||
                           timeout->tv_nsec >= NSEC_PER_SEC))) {
    errno = EINVAL;
    return -1;
  }
  if (timeout != NULL && !timespec_to_timestamp_exact(timeout, &wait))
    wait = POLL_WAIT_FOREVER;

  // Replace NULL pointers by the empty set.
  fd_set empty;
  FD_ZERO(&empty);
  if (readfds == NULL)
    readfds = &empty;
  if (writefds == NULL)
    writefds = &empty;

  // An exceptional condition is out-of-band data of a TCP socket (POLLPRI).
  // The runtime has none, so no descriptor of this set ever becomes ready;
  // it only has to be open.
  if (errorfds != NULL) {
    for (size_t i = 0; i < errorfds->__nfds; ++i) {
      __wasi_fdstat_t stat;
      if (errorfds->__fds[i] < nfds &&
          __wasi_fd_fdstat_get(errorfds->__fds[i], &stat) ==
              __WASI_ERRNO_BADF) {
        errno = EBADF;
        return -1;
      }
    }
  }

  struct pollfd fds[readfds->__nfds + writefds->__nfds + 1];
  size_t count = 0;
  for (size_t i = 0; i < readfds->__nfds; ++i)
    if (readfds->__fds[i] < nfds)
      fds[count++] = (struct pollfd){.fd = readfds->__fds[i], .events = POLLIN};
  size_t reads = count;
  for (size_t i = 0; i < writefds->__nfds; ++i)
    if (writefds->__fds[i] < nfds)
      fds[count++] = (struct pollfd){.fd = writefds->__fds[i], .events = POLLOUT};

  int result = __wasilibc_poll_wait(fds, count, wait, sigmask);
  if (result < 0)
    return -1;

  // Test for EBADF.
  for (size_t i = 0; i < count; ++i) {
    if ((fds[i].revents & POLLNVAL) != 0) {
      errno = EBADF;
      return -1;
    }
  }

  // Clear and set entries in the result sets. The end of a pipe and an error
  // count as ready: the read or write that follows tells about them.
  FD_ZERO(readfds);
  FD_ZERO(writefds);
  if (errorfds != NULL)
    FD_ZERO(errorfds);
  for (size_t i = 0; i < count; ++i)
    if (fds[i].revents != 0)
      FD_SET(fds[i].fd, i < reads ? readfds : writefds);
  return readfds->__nfds + writefds->__nfds;
}
