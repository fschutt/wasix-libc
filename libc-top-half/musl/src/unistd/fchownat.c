#include <unistd.h>
#include <errno.h>
#include "syscall.h"
#ifndef __wasilibc_unmodified_upstream
#include <fcntl.h>
#include <sys/stat.h>

/* The runtime has no call that gives a file another owner. What changes
 * nothing succeeds, with Linux's rule for who may ask: -1 for both by
 * anyone, the ids the file has by its owner or uid 0. Everything else is
 * EPERM, as for a user who is not root. */
hidden int __chown_check(const struct stat *st, uid_t uid, gid_t gid)
{
	if (uid == (uid_t)-1 && gid == (gid_t)-1)
		return 0;
	uid_t me = geteuid();
	if ((me == 0 || me == st->st_uid) &&
	    (uid == (uid_t)-1 || uid == st->st_uid) &&
	    (gid == (gid_t)-1 || gid == st->st_gid))
		return 0;
	errno = EPERM;
	return -1;
}
#endif

int fchownat(int fd, const char *path, uid_t uid, gid_t gid, int flag)
{
#ifdef __wasilibc_unmodified_upstream /* WASIX has real no ownership yet */
	return syscall(SYS_fchownat, fd, path, uid, gid, flag);
#else
	if (flag & ~AT_SYMLINK_NOFOLLOW) {
		errno = EINVAL;
		return -1;
	}
	struct stat st;
	if (fstatat(fd, path, &st, flag) != 0)
		return -1;
	return __chown_check(&st, uid, gid);
#endif
}
