#include <unistd.h>
#include <termios.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include <sys/ioctl.h>
#endif

#ifdef __wasilibc_unmodified_upstream
#else
extern int __wasilibc_pgrp;
#endif

int tcsetpgrp(int fd, pid_t pgrp)
{
#ifdef __wasilibc_unmodified_upstream
	int pgrp_int = pgrp;
	return ioctl(fd, TIOCSPGRP, &pgrp_int);
#else
	/* The runtime knows no controlling terminal: the group is kept for
	 * tcgetpgrp only, and only for a descriptor that is a terminal. */
	if (!isatty(fd))
		return -1;
	if (pgrp < 0) {
		errno = EINVAL;
		return -1;
	}
	__wasilibc_pgrp = pgrp;
	return 0;
#endif
}
