// Copyright (c) 2015 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <time.h>
#include <unistd.h>

unsigned int sleep(unsigned int seconds) {
  struct timespec ts = {.tv_sec = seconds, .tv_nsec = 0};
  struct timespec left = ts;
  if (clock_nanosleep(CLOCK_REALTIME, 0, &ts, &left) != 0)
    return left.tv_sec; // the seconds left, as musl's sleep
  return 0;
}
