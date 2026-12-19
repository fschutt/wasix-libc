#include <unistd.h>
#include <errno.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#endif

#ifdef __wasilibc_unmodified_upstream
#else
// The terminal's foreground process group, as tcsetpgrp set it.
int __wasilibc_pgrp = 0;
#endif

pid_t getpgrp(void)
{
#ifdef __wasilibc_unmodified_upstream
	return __syscall(SYS_getpgid, 0);
#else
	return getpgid(0);
#endif
}
