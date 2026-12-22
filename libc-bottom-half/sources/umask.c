#include <common/create_mode.h>
#include <sys/stat.h>
#include <wasi/api_wasix.h>

// The runtime takes the mode of a new file from the call that creates it.
// The umask belongs to the process, which the runtime holds: a program that
// is started has the one of the program before. It is asked for once.
#define UNKNOWN (~(mode_t)0)
static mode_t mask = UNKNOWN;

mode_t umask(mode_t mode) {
  uint32_t old = 022;
  if (__wasi_proc_umask(mode & 0777, &old) != __WASI_ERRNO_SUCCESS)
    old = 022;
  __atomic_store_n(&mask, mode & 0777, __ATOMIC_RELAXED);
  return old;
}

mode_t __wasilibc_create_mode(mode_t mode) {
  mode_t now = __atomic_load_n(&mask, __ATOMIC_RELAXED);
  if (now == UNKNOWN) {
    uint32_t old = 022;
    // a number above 0777 only asks
    if (__wasi_proc_umask(UNKNOWN, &old) != __WASI_ERRNO_SUCCESS)
      old = 022;
    now = old;
    __atomic_store_n(&mask, now, __ATOMIC_RELAXED);
  }
  return mode & 07777 & ~now;
}
