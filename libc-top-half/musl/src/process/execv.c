#include <unistd.h>
#include <string.h>

#ifdef __wasilibc_unmodified_upstream
extern char **__environ;
#endif

int execv(const char *path, char *const argv[])
{
#ifndef __wasilibc_unmodified_upstream
// The environment as it is now: with a null list the engine takes the one that
// the process started with. The header goes inside the function body.
#include "wasi/libc-environ-compat.h"
#endif
	return execve(path, argv, __environ);
}
