#ifdef __wasilibc_unmodified_upstream
#define _GNU_SOURCE
#include <sched.h>
#include <string.h>
#include "pthread_impl.h"
#include "syscall.h"

int sched_setaffinity(pid_t tid, size_t size, const cpu_set_t *set)
{
	return syscall(SYS_sched_setaffinity, tid, size, set);
}

int pthread_setaffinity_np(pthread_t td, size_t size, const cpu_set_t *set)
{
	return -__syscall(SYS_sched_setaffinity, td->tid, size, set);
}

static int do_getaffinity(pid_t tid, size_t size, cpu_set_t *set)
{
	long ret = __syscall(SYS_sched_getaffinity, tid, size, set);
	if (ret < 0) return ret;
	if (ret < size) memset((char *)set+ret, 0, size-ret);
	return 0;
}

int sched_getaffinity(pid_t tid, size_t size, cpu_set_t *set)
{
	return __syscall_ret(do_getaffinity(tid, size, set));
}

int pthread_getaffinity_np(pthread_t td, size_t size, cpu_set_t *set)
{
	return -do_getaffinity(td->tid, size, set);
}
#else
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <wasi/api.h>

/*
 * WASIX cannot pin a thread to CPUs. Every thread may run on all the CPUs
 * the host offers to the instance (thread_parallelism, the number that
 * sysconf(_SC_NPROCESSORS_ONLN) reports), so that is the mask every thread
 * has. A mask that keeps all of these CPUs asks for nothing new and is
 * accepted; a smaller mask cannot be honoured and fails with ENOSYS.
 */
static size_t online_cpus(void)
{
	__wasi_size_t n = 1;
	if (__wasi_thread_parallelism(&n) != 0 || n < 1)
		n = 1;
	return n;
}

static int get_mask(size_t size, cpu_set_t *set)
{
	size_t n = online_cpus();
	if (size * 8 < n)
		return EINVAL;
	memset(set, 0, size);
	for (size_t i = 0; i < n; i++)
		((unsigned char *)set)[i / 8] |= 1u << (i % 8);
	return 0;
}

static int set_mask(size_t size, const cpu_set_t *set)
{
	size_t n = online_cpus();
	for (size_t i = 0; i < n; i++)
		if (i / 8 >= size || !(((const unsigned char *)set)[i / 8] & (1u << (i % 8))))
			return ENOSYS;
	return 0;
}

int sched_getaffinity(pid_t tid, size_t size, cpu_set_t *set)
{
	int r = get_mask(size, set);
	if (r) {
		errno = r;
		return -1;
	}
	return 0;
}

int sched_setaffinity(pid_t tid, size_t size, const cpu_set_t *set)
{
	int r = set_mask(size, set);
	if (r) {
		errno = r;
		return -1;
	}
	return 0;
}

int pthread_getaffinity_np(pthread_t td, size_t size, cpu_set_t *set)
{
	return get_mask(size, set);
}

int pthread_setaffinity_np(pthread_t td, size_t size, const cpu_set_t *set)
{
	return set_mask(size, set);
}
#endif
