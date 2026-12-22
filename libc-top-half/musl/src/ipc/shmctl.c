#ifdef __wasilibc_unmodified_upstream
#include <sys/shm.h>
#include <endian.h>
#include "syscall.h"
#include "ipc.h"

#if __BYTE_ORDER != __BIG_ENDIAN
#undef SYSCALL_IPC_BROKEN_MODE
#endif

int shmctl(int id, int cmd, struct shmid_ds *buf)
{
#if IPC_TIME64
	struct shmid_ds out, *orig;
	if (cmd&IPC_TIME64) {
		out = (struct shmid_ds){0};
		orig = buf;
		buf = &out;
	}
#endif
#ifdef SYSCALL_IPC_BROKEN_MODE
	struct shmid_ds tmp;
	if (cmd == IPC_SET) {
		tmp = *buf;
		tmp.shm_perm.mode *= 0x10000U;
		buf = &tmp;
	}
#endif
#ifndef SYS_ipc
	int r = __syscall(SYS_shmctl, id, IPC_CMD(cmd), buf);
#else
	int r = __syscall(SYS_ipc, IPCOP_shmctl, id, IPC_CMD(cmd), 0, buf, 0);
#endif
#ifdef SYSCALL_IPC_BROKEN_MODE
	if (r >= 0) switch (cmd | IPC_TIME64) {
	case IPC_STAT:
	case SHM_STAT:
	case SHM_STAT_ANY:
		buf->shm_perm.mode >>= 16;
	}
#endif
#if IPC_TIME64
	if (r >= 0 && (cmd&IPC_TIME64)) {
		buf = orig;
		*buf = out;
		IPC_HILO(buf, shm_atime);
		IPC_HILO(buf, shm_dtime);
		IPC_HILO(buf, shm_ctime);
	}
#endif
	return __syscall_ret(r);
}
#else
#define _GNU_SOURCE
#include <errno.h>
#include <sys/shm.h>
#include <wasi/api.h>

int shmctl(int id, int cmd, struct shmid_ds *buf)
{
	__wasi_shmid_ds_t ds = {0};
	if (cmd == IPC_SET) {
		ds.uid = buf->shm_perm.uid;
		ds.gid = buf->shm_perm.gid;
		ds.mode = buf->shm_perm.mode;
	}
	__wasi_errno_t e = __wasi_shm_ctl(id, cmd, &ds);
	if (e) {
		errno = e;
		return -1;
	}
	if (cmd == IPC_STAT) *buf = (struct shmid_ds){
		.shm_perm = {
			.key = ds.key,
			.uid = ds.uid,
			.gid = ds.gid,
			.cuid = ds.cuid,
			.cgid = ds.cgid,
			.mode = ds.mode,
		},
		.shm_segsz = ds.segsz,
		.shm_atime = ds.atime,
		.shm_dtime = ds.dtime,
		.shm_ctime = ds.ctime,
		.shm_cpid = ds.cpid,
		.shm_lpid = ds.lpid,
		.shm_nattch = ds.nattch,
	};
	return 0;
}
#endif
