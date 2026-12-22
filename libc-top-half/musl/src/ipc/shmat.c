#ifdef __wasilibc_unmodified_upstream
#include <sys/shm.h>
#include "syscall.h"
#include "ipc.h"

#ifndef SYS_ipc
void *shmat(int id, const void *addr, int flag)
{
	return (void *)syscall(SYS_shmat, id, addr, flag);
}
#else
void *shmat(int id, const void *addr, int flag)
{
	unsigned long ret;
	ret = syscall(SYS_ipc, IPCOP_shmat, id, flag, &addr, addr);
	return (ret > -(unsigned long)SHMLBA) ? (void *)ret : (void *)addr;
}
#endif
#else
#include <errno.h>
#include <stdint.h>
#include <sys/shm.h>
#include <wasi/api.h>

void *shmat(int id, const void *addr, int flag)
{
	uintptr_t at;
	__wasi_errno_t e = __wasi_shm_at(id, (uintptr_t)addr, flag, &at);
	if (e) {
		errno = e;
		return (void *)-1;
	}
	return (void *)at;
}
#endif
