#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include "syscall.h"
#ifndef __wasilibc_unmodified_upstream
#include <sys/stat.h>
hidden int __chown_check(const struct stat *, uid_t, gid_t);
#endif

int fchown(int fd, uid_t uid, gid_t gid)
{
#ifdef __wasilibc_unmodified_upstream /* WASIX has real no ownership yet */
	int ret = __syscall(SYS_fchown, fd, uid, gid);
	if (ret != -EBADF || __syscall(SYS_fcntl, fd, F_GETFD) < 0)
		return __syscall_ret(ret);

	char buf[15+3*sizeof(int)];
	__procfdname(buf, fd);
#ifdef SYS_chown
	return syscall(SYS_chown, buf, uid, gid);
#else
	return syscall(SYS_fchownat, AT_FDCWD, buf, uid, gid, 0);
#endif
#else
	struct stat st;
	if (fstat(fd, &st) != 0)
		return -1;
	return __chown_check(&st, uid, gid);
#endif

}
