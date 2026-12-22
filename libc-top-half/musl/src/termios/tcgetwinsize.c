#include <termios.h>
#include <unistd.h>
#ifdef __wasilibc_unmodified_upstream
#include <sys/ioctl.h>
#include "syscall.h"
#else
#include <errno.h>
#include <wasi/api.h>
#include <string.h>
#endif

int tcgetwinsize(int fd, struct winsize *wsz)
{
#ifdef __wasilibc_unmodified_upstream
	return syscall(SYS_ioctl, fd, TIOCGWINSZ, wsz);
#else
	/* ENOTTY for a file or a pipe, EBADF for no descriptor. */
	if (!isatty(fd))
		return -1;
	__wasi_tty_t tty;
	int r = __wasi_tty_get(&tty);
	if (r != 0) {
		errno = r;
		return -1;
	}

	memset(wsz, 0, sizeof(struct winsize));
	wsz->ws_col = tty.cols;
	wsz->ws_row = tty.rows;
	wsz->ws_xpixel = tty.width;
	wsz->ws_ypixel = tty.height;
	return 0;
#endif
}
