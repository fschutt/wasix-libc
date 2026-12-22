// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <common/clock.h>
#include <common/time.h>

#include <assert.h>
#include <wasi/api.h>
#include <errno.h>
#include <time.h>

int clock_nanosleep(clockid_t clock_id, int flags, const struct timespec *rqtp,
                    struct timespec *rmtp) {
  if ((flags & ~TIMER_ABSTIME) != 0)
    return EINVAL;

  // An absolute time becomes the time left on its own clock: the runtime
  // compared every absolute time with the monotonic clock, so a sleep until a
  // time of CLOCK_REALTIME lasted for decades. The clock may be set back
  // meanwhile, so look again at the end.
  if ((flags & TIMER_ABSTIME) != 0) {
    __wasi_timestamp_t end, now;
    if (!timespec_to_timestamp_exact(rqtp, &end))
      return EINVAL;
    for (;;) {
      __wasi_errno_t error = __wasi_clock_time_get(clock_id, 1, &now);
      if (error != 0)
        return error;
      if (now >= end)
        return 0;
      struct timespec left = timestamp_to_timespec(end - now);
      int r = clock_nanosleep(clock_id, 0, &left, NULL);
      if (r != 0)
        return r;
    }
  }

  // Prepare polling subscription.
  __wasi_subscription_t sub = {
      .u.tag = __WASI_EVENTTYPE_CLOCK,
      .u.u.clock.id = clock_id,
  };
  if (!timespec_to_timestamp_exact(rqtp, &sub.u.u.clock.timeout))
    return EINVAL;

  // a zero timeout is an infinite wait, while 1 is used to
  // wait 0 seconds
  if (sub.u.u.clock.timeout == 0)
    sub.u.u.clock.timeout = 1;

  // For a relative sleep, note when it ends, so that an interrupted sleep
  // can report the time left in rmtp.
  __wasi_timestamp_t deadline = 0;
  int have_deadline = 0;
  if (rmtp != NULL) {
    __wasi_timestamp_t now;
    if (__wasi_clock_time_get(clock_id, 1, &now) == 0 &&
        !__builtin_add_overflow(now, sub.u.u.clock.timeout, &deadline))
      have_deadline = 1;
  }

  // Block until polling event is triggered.
  __wasi_size_t nevents;
  __wasi_event_t ev;
  __wasi_errno_t error = __wasi_poll_oneoff(&sub, &ev, 1, &nevents);
  if (error == 0)
    error = ev.error;
  if (error == 0)
    return 0;

  // A signal handler ran (EINTR), or the clock cannot be slept on. As on
  // Linux, a relative sleep that was interrupted reports the time left.
  if (error == EINTR && rmtp != NULL) {
    __wasi_timestamp_t now, left = sub.u.u.clock.timeout;
    if (have_deadline && __wasi_clock_time_get(clock_id, 1, &now) == 0)
      left = now < deadline ? deadline - now : 0;
    *rmtp = timestamp_to_timespec(left);
  }
  return error;
}

weak_alias(clock_nanosleep, __clock_nanosleep);
