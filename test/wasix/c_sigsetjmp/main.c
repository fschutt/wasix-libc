// sigsetjmp/siglongjmp and _setjmp/_longjmp are declared and jump back into
// the calling function, with and without wasm exception handling.
#define _GNU_SOURCE
#include <setjmp.h>
#include <stdio.h>

static sigjmp_buf senv;
static jmp_buf env;
static volatile int calls;

static void deep_siglongjmp(int depth)
{
    if (depth == 0)
        siglongjmp(senv, 7);
    deep_siglongjmp(depth - 1);
}

static void deep_longjmp(void)
{
    _longjmp(env, 3);
}

int main(void)
{
    int r = sigsetjmp(senv, 1);
    if (r == 0) {
        calls++;
        deep_siglongjmp(5);
        printf("siglongjmp returned\n");
        return 1;
    }
    if (r != 7 || calls != 1) {
        printf("sigsetjmp returned %d after %d calls\n", r, calls);
        return 1;
    }
    r = _setjmp(env);
    if (r == 0) {
        calls++;
        deep_longjmp();
        printf("_longjmp returned\n");
        return 1;
    }
    if (r != 3 || calls != 2) {
        printf("_setjmp returned %d after %d calls\n", r, calls);
        return 1;
    }
    printf("ok\n");
    return 0;
}
