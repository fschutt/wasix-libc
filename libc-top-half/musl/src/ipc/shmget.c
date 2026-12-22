#ifdef __wasilibc_unmodified_upstream
#include <sys/shm.h>
#include <stdint.h>
#include "syscall.h"
#include "ipc.h"

int shmget(key_t key, size_t size, int flag)
{
	if (size > PTRDIFF_MAX) size = SIZE_MAX;
#ifndef SYS_ipc
	return syscall(SYS_shmget, key, size, flag);
#else
	return syscall(SYS_ipc, IPCOP_shmget, key, size, flag);
#endif
}
#else
#include <errno.h>
#include <stdint.h>
#include <sys/shm.h>
#include <wasi/api.h>

int shmget(key_t key, size_t size, int flag)
{
	int32_t id;
	__wasi_errno_t e = __wasi_shm_get(key, size, flag, &id);
	if (e) {
		errno = e;
		return -1;
	}
	return id;
}
#endif
