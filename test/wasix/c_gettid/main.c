// gettid() gives each thread its own positive id, the same on every call.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

static void *thread(void *arg)
{
    pid_t *out = arg;
    out[0] = gettid();
    out[1] = gettid();
    return NULL;
}

int main(void)
{
    pid_t main_tid = gettid();
    pid_t a[2], b[2];
    pthread_t ta, tb;
    if (main_tid <= 0 || gettid() != main_tid) {
        printf("main thread: gettid %d\n", (int)main_tid);
        return 1;
    }
    if (pthread_create(&ta, NULL, thread, a) || pthread_create(&tb, NULL, thread, b)) {
        printf("pthread_create failed\n");
        return 1;
    }
    pthread_join(ta, NULL);
    pthread_join(tb, NULL);
    if (a[0] <= 0 || b[0] <= 0 || a[0] != a[1] || b[0] != b[1] ||
        a[0] == b[0] || a[0] == main_tid || b[0] == main_tid) {
        printf("ids: main %d, a %d/%d, b %d/%d\n", (int)main_tid, (int)a[0], (int)a[1], (int)b[0], (int)b[1]);
        return 1;
    }
    printf("ok\n");
    return 0;
}
