#include <common/create_mode.h>
#include <sys/stat.h>

// The runtime takes the mode of a new file from the call that creates it;
// the umask is the process's own, as on Linux.
static mode_t mask = 022;

mode_t umask(mode_t mode) {
  return __atomic_exchange_n(&mask, mode & 0777, __ATOMIC_RELAXED);
}

mode_t __wasilibc_create_mode(mode_t mode) {
  return mode & 07777 & ~__atomic_load_n(&mask, __ATOMIC_RELAXED);
}
