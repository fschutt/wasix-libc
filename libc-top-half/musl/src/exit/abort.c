#include <stdlib.h>
#include <signal.h>
#ifdef __wasilibc_unmodified_upstream
#include "syscall.h"
#else
#include <wasi/api.h>
hidden int __libc_sigaction(int, const struct sigaction *, struct sigaction *);
#endif
#include "pthread_impl.h"
#include "atomic.h"
#include "lock.h"
#include "ksigaction.h"

_Noreturn void abort(void)
{
	raise(SIGABRT);

	/* If there was a SIGABRT handler installed and it returned, or if
	 * SIGABRT was blocked or ignored, take an AS-safe lock to prevent
	 * sigaction from installing a new SIGABRT handler, uninstall any
	 * handler that may be present, and re-raise the signal to generate
	 * the default action of abnormal termination. */
	__block_all_sigs(0);
	LOCK(__abort_lock);
#ifdef __wasilibc_unmodified_upstream
	__syscall(SYS_rt_sigaction, SIGABRT,
		&(struct k_sigaction){.handler = SIG_DFL}, 0, _NSIG/8);
	__syscall(SYS_tkill, __pthread_self()->tid, SIGABRT);
	__syscall(SYS_rt_sigprocmask, SIG_UNBLOCK,
		&(long[_NSIG/(8*sizeof(long))]){1UL<<(SIGABRT-1)}, 0, _NSIG/8);
#else
	/* SIGABRT was caught and the handler returned, or it is ignored or
	 * blocked: its disposition goes back to SIG_DFL (no later delivery can
	 * reach a handler) and the process ends by SIGABRT. */
	__libc_sigaction(SIGABRT, &(struct sigaction){.sa_handler = SIG_DFL}, 0);
	for (;;) {
		if (__wasi_proc_exit_signal(__WASI_SIGNAL_ABRT) != 0)
			break;
#ifdef __wasm_exception_handling__
		extern _Noreturn void __vfork_restore();
		__vfork_restore();
#endif
		__builtin_unreachable();
	}
	__builtin_trap();
#endif

	/* Beyond this point should be unreachable. */
	a_crash();
	raise(SIGKILL);
	_Exit(127);
}
