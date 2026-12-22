#if defined(_REENTRANT)
#include <stdatomic.h>
extern void __wasi_init_tp(void);
#endif
extern void __wasm_call_ctors(void);

// A marker for the runtime: signal delivery in this libc never calls SIG_IGN
// or a null default handler, so the runtime may deliver signals such as
// SIGCHLD that the program never asked for. Defined in the startup file so
// that every program carries it.
__attribute__((export_name("__wasix_signal_defaults_safe")))
int __wasix_signal_defaults_safe(void) {
    return 1;
}

__attribute__((export_name("_initialize")))
void _initialize(void) {
#if defined(_REENTRANT)
    static volatile atomic_int initialized = 0;
    int expected = 0;
    if (!atomic_compare_exchange_strong(&initialized, &expected, 1)) {
        __builtin_trap();
    }

    __wasi_init_tp();
#else
    static volatile int initialized = 0;
    if (initialized != 0) {
        __builtin_trap();
    }
    initialized = 1;
#endif

    // The linker synthesizes this to call constructors.
    __wasm_call_ctors();
}
