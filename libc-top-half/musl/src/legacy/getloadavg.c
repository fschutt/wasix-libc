#ifdef __wasilibc_unmodified_upstream
#define _GNU_SOURCE
#include <stdlib.h>
#include <sys/sysinfo.h>

int getloadavg(double *a, int n)
{
	struct sysinfo si;
	if (n <= 0) return n ? -1 : 0;
	sysinfo(&si);
	if (n > 3) n = 3;
	for (int i=0; i<n; i++)
		a[i] = 1.0/(1<<SI_LOAD_SHIFT) * si.loads[i];
	return n;
}
#else
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

/*
 * WASIX has no sysinfo(). Read /proc/loadavg if the runtime provides one;
 * otherwise the load average cannot be obtained, and getloadavg returns -1
 * as it does on other systems in that case.
 */
int getloadavg(double *a, int n)
{
	char buf[128], *p, *end;
	ssize_t len;
	int fd, i;

	if (n <= 0) return n ? -1 : 0;
	fd = open("/proc/loadavg", O_RDONLY | O_CLOEXEC);
	if (fd < 0) return -1;
	len = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (len <= 0) return -1;
	buf[len] = 0;
	if (n > 3) n = 3;
	for (i = 0, p = buf; i < n; i++, p = end) {
		a[i] = strtod(p, &end);
		if (end == p) return i ? i : -1;
	}
	return n;
}
#endif
