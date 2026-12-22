// ITIMER_REAL: alarm(n) is a one-shot that returns the seconds left on the
// previous alarm; setitimer fires first after it_value, then every
// it_interval; `old` and getitimer report the timer; ITIMER_VIRTUAL and
// ITIMER_PROF give EINVAL. Needs a runtime that reads the interval in
// nanoseconds and honours repeat=false (fschutt/wasmer
// fix/wasix-itimer-delivery).

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define MAX_HITS 16

static volatile sig_atomic_t hits;
static long long hit_ns[MAX_HITS];

static long long now_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void on_alarm(int sig) {
  (void)sig;
  if (hits < MAX_HITS)
    hit_ns[hits] = now_ns();
  hits++;
}

// Sleeps `ms` in total; a signal ends a nanosleep early with EINTR.
static void sleep_ms(long ms) {
  long long end = now_ns() + ms * 1000000LL;
  for (;;) {
    long long left = end - now_ns();
    if (left <= 0)
      return;
    struct timespec ts = {left / 1000000000LL, left % 1000000000LL};
    nanosleep(&ts, NULL);
  }
}

static int failures;
#define CHECK(cond, ...)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAIL line %d: ", __LINE__);                                     \
      printf(__VA_ARGS__);                                                     \
      printf("\n");                                                            \
      failures++;                                                              \
    }                                                                          \
  } while (0)

static long long tv_us(struct timeval tv) {
  return (long long)tv.tv_sec * 1000000LL + tv.tv_usec;
}

static void errors(void) {
  struct itimerval it = {{0, 0}, {1, 0}}, cur;
  errno = 0;
  CHECK(setitimer(ITIMER_VIRTUAL, &it, NULL) == -1 && errno == EINVAL,
        "setitimer(VIRTUAL) errno %d", errno);
  errno = 0;
  CHECK(setitimer(ITIMER_PROF, &it, NULL) == -1 && errno == EINVAL,
        "setitimer(PROF) errno %d", errno);
  errno = 0;
  CHECK(getitimer(ITIMER_VIRTUAL, &cur) == -1 && errno == EINVAL,
        "getitimer(VIRTUAL) errno %d", errno);
  struct itimerval bad = {{0, 0}, {0, 1000000}};
  errno = 0;
  CHECK(setitimer(ITIMER_REAL, &bad, NULL) == -1 && errno == EINVAL,
        "tv_usec 1000000 errno %d", errno);
  struct itimerval neg = {{0, 0}, {-1, 0}};
  errno = 0;
  CHECK(setitimer(ITIMER_REAL, &neg, NULL) == -1 && errno == EINVAL,
        "tv_sec -1 errno %d", errno);
  memset(&cur, 0xff, sizeof cur);
  CHECK(getitimer(ITIMER_REAL, &cur) == 0 && tv_us(cur.it_value) == 0 &&
            tv_us(cur.it_interval) == 0,
        "unarmed getitimer %lld/%lld", tv_us(cur.it_value),
        tv_us(cur.it_interval));
}

static void alarm_once(void) {
  hits = 0;
  long long start = now_ns();
  CHECK(alarm(1) == 0, "first alarm returned nonzero");
  sleep_ms(2500);
  CHECK(hits == 1, "alarm(1): %d alarms in 2.5 s", (int)hits);
  if (hits >= 1) {
    long long ms = (hit_ns[0] - start) / 1000000;
    CHECK(ms >= 990 && ms < 1500, "alarm(1) fired after %lld ms", ms);
  }
  struct itimerval cur;
  CHECK(getitimer(ITIMER_REAL, &cur) == 0 && tv_us(cur.it_value) == 0,
        "after the alarm getitimer value %lld", tv_us(cur.it_value));

  // The previous alarm's seconds, rounded up; 0 cancels.
  CHECK(alarm(5) == 0, "alarm(5) after expiry returned nonzero");
  unsigned left = alarm(0);
  CHECK(left == 5, "alarm(0) returned %u, not 5", left);
  hits = 0;
  sleep_ms(200);
  CHECK(hits == 0, "a cancelled alarm fired");
}

static void value_then_interval(void) {
  hits = 0;
  struct itimerval it = {{0, 100000}, {0, 500000}}, cur, old;
  long long start = now_ns();
  CHECK(setitimer(ITIMER_REAL, &it, NULL) == 0, "setitimer errno %d", errno);
  CHECK(getitimer(ITIMER_REAL, &cur) == 0, "getitimer errno %d", errno);
  CHECK(tv_us(cur.it_value) > 400000 && tv_us(cur.it_value) <= 500000,
        "armed value %lld us", tv_us(cur.it_value));
  CHECK(tv_us(cur.it_interval) == 100000, "armed interval %lld us",
        tv_us(cur.it_interval));

  sleep_ms(950);
  int n = hits;
  CHECK(n >= 3, "%d alarms in 950 ms (500 then every 100)", n);
  if (n >= 2) {
    long long first = (hit_ns[0] - start) / 1000000;
    long long gap = (hit_ns[1] - hit_ns[0]) / 1000000;
    CHECK(first >= 490 && first < 700, "first alarm after %lld ms", first);
    CHECK(gap >= 90 && gap < 300, "second alarm %lld ms after the first", gap);
  }

  struct itimerval off;
  memset(&off, 0, sizeof off);
  CHECK(setitimer(ITIMER_REAL, &off, &old) == 0, "disarm errno %d", errno);
  CHECK(tv_us(old.it_interval) == 100000, "old interval %lld us",
        tv_us(old.it_interval));
  CHECK(tv_us(old.it_value) > 0 && tv_us(old.it_value) <= 100000,
        "old value %lld us", tv_us(old.it_value));
  hits = 0;
  sleep_ms(300);
  CHECK(hits == 0, "%d alarms after disarm", (int)hits);
}

static void raise_is_not_the_timer(void) {
  hits = 0;
  struct itimerval it = {{0, 0}, {0, 400000}}, cur;
  CHECK(setitimer(ITIMER_REAL, &it, NULL) == 0, "setitimer errno %d", errno);
  raise(SIGALRM);
  CHECK(hits == 1, "raise gave %d alarms", (int)hits);
  CHECK(getitimer(ITIMER_REAL, &cur) == 0 && tv_us(cur.it_value) > 0,
        "raise disarmed the timer (value %lld)", tv_us(cur.it_value));
  sleep_ms(800);
  CHECK(hits == 2, "%d alarms, want raise + one expiry", (int)hits);
  CHECK(getitimer(ITIMER_REAL, &cur) == 0 && tv_us(cur.it_value) == 0,
        "one-shot still armed (value %lld)", tv_us(cur.it_value));
}

int main(void) {
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = on_alarm;
  if (sigaction(SIGALRM, &sa, NULL) != 0) {
    printf("sigaction: %s\n", strerror(errno));
    return EXIT_FAILURE;
  }
  errors();
  alarm_once();
  value_then_interval();
  raise_is_not_the_timer();
  if (failures) {
    printf("%d failures\n", failures);
    return EXIT_FAILURE;
  }
  printf("itimer ok\n");
  return EXIT_SUCCESS;
}
