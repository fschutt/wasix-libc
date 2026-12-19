// The user and group ids of the process. The runtime keeps them and
// checks file ownership against them; the libc keeps a copy so that
// getuid and friends cost no call, and re-reads it after each change.

#include <common/credentials.h>
#include <errno.h>
#include <unistd.h>
#include <wasi/api.h>

static __wasi_credentials_t ids;

// 0: not read yet, 1: being read, 2: read.
static int ids_state;

static void read_ids(void) {
  __wasi_credentials_t c;
  // Without an answer the ids stay 0, as before the runtime had the call.
  if (__wasi_proc_credentials_get(&c) != 0)
    c = (__wasi_credentials_t){0};
  ids = c;
}

const __wasi_credentials_t *__wasilibc_credentials(void) {
  if (__atomic_load_n(&ids_state, __ATOMIC_ACQUIRE) == 2)
    return &ids;
  int expected = 0;
  if (__atomic_compare_exchange_n(&ids_state, &expected, 1, 0,
                                  __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
    read_ids();
    __atomic_store_n(&ids_state, 2, __ATOMIC_RELEASE);
    return &ids;
  }
  // Another thread is reading them; that takes one call.
  while (__atomic_load_n(&ids_state, __ATOMIC_ACQUIRE) != 2)
    ;
  return &ids;
}

int __wasilibc_credentials_set(uid_t ruid, uid_t euid, uid_t suid, gid_t rgid,
                               gid_t egid, gid_t sgid) {
  __wasilibc_credentials();
  __wasi_errno_t error =
      __wasi_proc_credentials_set(ruid, euid, suid, rgid, egid, sgid);
  if (error != 0) {
    errno = error;
    return -1;
  }
  read_ids();
  return 0;
}

int setresuid(uid_t ruid, uid_t euid, uid_t suid) {
  return __wasilibc_credentials_set(ruid, euid, suid, -1, -1, -1);
}

int setresgid(gid_t rgid, gid_t egid, gid_t sgid) {
  return __wasilibc_credentials_set(-1, -1, -1, rgid, egid, sgid);
}

int getresuid(uid_t *ruid, uid_t *euid, uid_t *suid) {
  const __wasi_credentials_t *c = __wasilibc_credentials();
  *ruid = c->uid;
  *euid = c->euid;
  *suid = c->suid;
  return 0;
}

int getresgid(gid_t *rgid, gid_t *egid, gid_t *sgid) {
  const __wasi_credentials_t *c = __wasilibc_credentials();
  *rgid = c->gid;
  *egid = c->egid;
  *sgid = c->sgid;
  return 0;
}

// As on Linux: without privilege the real id may only become the real or
// the effective one. If the real id is set, or the effective one changes
// to something other than the real id, the saved id follows the new
// effective id.
int setreuid(uid_t ruid, uid_t euid) {
  const __wasi_credentials_t *c = __wasilibc_credentials();
  if (c->euid != 0 && ruid != (uid_t)-1 && ruid != c->uid &&
      ruid != c->euid) {
    errno = EPERM;
    return -1;
  }
  uid_t suid = -1;
  if (ruid != (uid_t)-1 || (euid != (uid_t)-1 && euid != c->uid))
    suid = euid != (uid_t)-1 ? euid : c->euid;
  return __wasilibc_credentials_set(ruid, euid, suid, -1, -1, -1);
}

int setregid(gid_t rgid, gid_t egid) {
  const __wasi_credentials_t *c = __wasilibc_credentials();
  if (c->euid != 0 && rgid != (gid_t)-1 && rgid != c->gid &&
      rgid != c->egid) {
    errno = EPERM;
    return -1;
  }
  gid_t sgid = -1;
  if (rgid != (gid_t)-1 || (egid != (gid_t)-1 && egid != c->gid))
    sgid = egid != (gid_t)-1 ? egid : c->egid;
  return __wasilibc_credentials_set(-1, -1, -1, rgid, egid, sgid);
}
