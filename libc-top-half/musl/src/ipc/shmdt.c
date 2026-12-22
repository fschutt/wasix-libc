#ifdef __wasilibc_unmodified_upstream
#include <sys/shm.h>
#include "syscall.h"
#include "ipc.h"

int shmdt(const void *addr)
{
#ifndef SYS_ipc
	return syscall(SYS_shmdt, addr);
#else
	return syscall(SYS_ipc, IPCOP_shmdt, 0, 0, 0, addr);
#endif
}
#else
#include <errno.h>
#include <stdint.h>
#include <sys/shm.h>
#include <wasi/api.h>

int shmdt(const void *addr)
{
	__wasi_errno_t e = __wasi_shm_dt((uintptr_t)addr);
	if (e) {
		errno = e;
		return -1;
	}
	return 0;
}
#endif
