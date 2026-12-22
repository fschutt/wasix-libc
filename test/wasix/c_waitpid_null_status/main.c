// waitpid(pid, NULL, 0) writes no status (it wrote to address 0), and
// wait3/wait4 keep waitpid's errno (they turned every error into 1) and
// give a reaped child zeroed resource usage.
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    struct rusage ru;
    int st = 0;
    errno = 0;
    if (wait4(-1, &st, 0, &ru) != -1 || errno != ECHILD) {
        printf("wait4 without children: errno %d, want ECHILD\n", errno);
        return 1;
    }
#ifndef __wasm_exception_handling__
    // With exception handling, unistd.h declares no fork.
    // The word at address 0 is plain linear memory in wasm; read it through
    // a volatile pointer so the compiler keeps the loads.
    volatile uintptr_t zero_addr = 0;
    volatile int *word0 = (volatile int *)zero_addr;
    int before = *word0;

    pid_t pid = fork();
    if (pid == 0)
        _exit(7);
    if (pid < 0 || waitpid(pid, NULL, 0) != pid) {
        printf("waitpid(pid, NULL, 0): errno %d\n", errno);
        return 1;
    }
    if (*word0 != before) {
        printf("waitpid wrote the status to address 0: %#x, was %#x\n", *word0, before);
        return 1;
    }

    pid = fork();
    if (pid == 0)
        _exit(3);
    memset(&ru, 0xff, sizeof ru);
    if (pid < 0 || wait3(&st, 0, &ru) != pid || !WIFEXITED(st) || WEXITSTATUS(st) != 3) {
        printf("wait3: errno %d status %#x\n", errno, st);
        return 1;
    }
    if (ru.ru_utime.tv_sec != 0 || ru.ru_stime.tv_usec != 0 || ru.ru_maxrss != 0) {
        printf("wait3: rusage not zeroed\n");
        return 1;
    }
#endif
    printf("ok\n");
    return 0;
}
