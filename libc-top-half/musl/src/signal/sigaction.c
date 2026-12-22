#include <signal.h>
#include <errno.h>
#include <string.h>
#include <sysexits.h>
#include "syscall.h"
#include "pthread_impl.h"
#include "libc.h"
#include "lock.h"
#include "ksigaction.h"
#include "sigmask.h"

static int unmask_done;
static unsigned long handler_set[_NSIG/(8*sizeof(long))];
#ifdef __wasilibc_unmodified_upstream
#else
static volatile int __eintr_callback_registered = 0;
static volatile struct k_sigaction __eintr_handler_callbacks[_NSIG];
volatile int __eintr_handler_lock[1];
/* Bumped under __eintr_handler_lock on every change of a disposition, so a
 * report to the runtime can tell whether it is still the latest. */
static unsigned __disposition_seq[_NSIG];

/* The runtime's view of a disposition (engine-only proc_sigaction): whether
 * a handler function is installed, and whether it has SA_RESTART. The
 * runtime decides with it whether a blocking call ends with EINTR. */
static uint32_t runtime_flags(const volatile struct k_sigaction *ksa) {
	if ((uintptr_t)ksa->handler <= 1UL) /* SIG_DFL or SIG_IGN */
		return 0;
	return __WASI_SIGACTION_HANDLER
		| ((ksa->flags & SA_RESTART) ? __WASI_SIGACTION_RESTART : 0);
}

/* Tells the runtime the current disposition of `sig`. The call is made
 * without the lock: the runtime may deliver a signal during any call, and
 * the handler may call sigaction itself. If the disposition changed while
 * the report was on its way, report again, so the last report always
 * matches the table. Returns a WASI errno. */
static __wasi_errno_t report_disposition(int sig) {
	for (;;) {
		LOCK(__eintr_handler_lock);
		uint32_t flags = runtime_flags(&__eintr_handler_callbacks[sig]);
		unsigned seq = __disposition_seq[sig];
		UNLOCK(__eintr_handler_lock);
		__wasi_errno_t err = __wasi_proc_sigaction((__wasi_signal_t)sig, flags);
		if (err != 0)
			return err;
		LOCK(__eintr_handler_lock);
		int current = __disposition_seq[sig] == seq;
		UNLOCK(__eintr_handler_lock);
		if (current)
			return 0;
	}
}
#endif

void __get_handler_set(sigset_t *set)
{
	memcpy(set, handler_set, sizeof handler_set);
}

#ifdef __wasilibc_unmodified_upstream
_Noreturn
static void core_handler(int sig) {
    fprintf(stderr, "Program recieved fatal signal: %s\n", strsignal(sig));
    abort();
}

_Noreturn
static void terminate_handler(int sig) {
    fprintf(stderr, "Program recieved termination signal: %s\n", strsignal(sig));
    abort();
}

_Noreturn
static void stop_handler(int sig) {
    fprintf(stderr, "Program recieved stop signal: %s\n", strsignal(sig));
    abort();
}
#else
/* The default action of a terminating signal: the process ends by `sig`, so
 * the parent's waitpid sees WIFSIGNALED with WTERMSIG == sig. In a vfork
 * child proc_exit_signal ends the child and returns in the parent, as
 * proc_exit2 does in _Exit. It fails only for a value that is no signal. */
_Noreturn
static void exit_by_signal(int sig) {
	for (;;) {
		if (__wasi_proc_exit_signal((__wasi_signal_t)sig) != 0)
			_Exit(128 + sig);
#ifdef __wasm_exception_handling__
		extern _Noreturn void __vfork_restore();
		__vfork_restore();
#endif
		__builtin_unreachable();
	}
}

_Noreturn
static void core_handler(int sig) {
	exit_by_signal(sig);
}

_Noreturn
static void terminate_handler(int sig) {
	exit_by_signal(sig);
}

/* WASIX cannot stop a process; a stop signal ends it instead. */
_Noreturn
static void stop_handler(int sig) {
	exit_by_signal(sig);
}
#endif

static void continue_handler(int sig) {
    // do nothing
}

#ifdef __wasilibc_unmodified_upstream
typedef void (*sighandler_t)(int);
static const sighandler_t default_handlers[_NSIG] = {
    // Default behavior: "core".
    [SIGABRT] = core_handler,
    [SIGBUS] = core_handler,
    [SIGFPE] = core_handler,
    [SIGILL] = core_handler,
#if SIGIOT != SIGABRT
    [SIGIOT] = core_handler,
#endif
    [SIGQUIT] = core_handler,
    [SIGSEGV] = core_handler,
    [SIGSYS] = core_handler,
    [SIGTRAP] = core_handler,
    [SIGXCPU] = core_handler,
    [SIGXFSZ] = core_handler,
#if defined(SIGUNUSED) && SIGUNUSED != SIGSYS
    [SIGUNUSED] = core_handler,
#endif

    // Default behavior: ignore.
    [SIGCHLD] = SIG_IGN,
#if defined(SIGCLD) && SIGCLD != SIGCHLD
    [SIGCLD] = SIG_IGN,
#endif
    [SIGURG] = SIG_IGN,
    [SIGWINCH] = SIG_IGN,

    // Default behavior: "continue".
    [SIGCONT] = continue_handler,

    // Default behavior: "stop".
    [SIGSTOP] = stop_handler,
    [SIGTSTP] = stop_handler,
    [SIGTTIN] = stop_handler,
    [SIGTTOU] = stop_handler,

    // Default behavior: "terminate".
    [SIGHUP] = terminate_handler,
    [SIGINT] = terminate_handler,
    [SIGKILL] = terminate_handler,
    [SIGUSR1] = terminate_handler,
    [SIGUSR2] = terminate_handler,
    [SIGPIPE] = terminate_handler,
    [SIGALRM] = terminate_handler,
    [SIGTERM] = terminate_handler,
    [SIGSTKFLT] = terminate_handler,
    [SIGVTALRM] = terminate_handler,
    [SIGPROF] = terminate_handler,
    [SIGIO] = terminate_handler,
#if SIGPOLL != SIGIO
    [SIGPOLL] = terminate_handler,
#endif
    [SIGPWR] = terminate_handler,
};
#else
typedef void (*sighandler_t)(int);
static sighandler_t default_handler = NULL;

/* Signals whose default action is to ignore them. */
static int default_ignores(int sig) {
	switch (sig) {
		case SIGCHLD:
#if defined(SIGCLD) && SIGCLD != SIGCHLD
		case SIGCLD:
#endif
		case SIGURG:
		case SIGWINCH:
			return 1;
	}
	return 0;
}

static void __default_handler(int sig) {
	switch (sig) {
		// Default behavior: "core".
		case SIGABRT:
		case SIGBUS:
		case SIGFPE:
		case SIGILL:
	#if SIGIOT != SIGABRT
		case SIGIOT:
	#endif
		case SIGQUIT:
		case SIGSEGV:
		case SIGSYS:
		case SIGTRAP:
		case SIGXCPU:
		case SIGXFSZ:
	#if defined(SIGUNUSED) && SIGUNUSED != SIGSYS
		case SIGUNUSED:
	#endif
			core_handler(sig);
			break;

		// Default behavior: ignore.
		case SIGCHLD:
#if defined(SIGCLD) && SIGCLD != SIGCHLD
		case SIGCLD:
#endif
		case SIGURG:
		case SIGWINCH:
			/* SIG_IGN is the value 1, not a function: nothing to call. */
			break;

		// Default behavior: "continue".
		case SIGCONT:
			continue_handler(sig);
			break;

		// Default behavior: "stop".
		case SIGSTOP:
		case SIGTSTP:
		case SIGTTIN:
		case SIGTTOU:
			stop_handler(sig);
			break;

		// Default behavior: "terminate".
		case SIGHUP:
		case SIGINT:
		case SIGKILL:
		case SIGUSR1:
		case SIGUSR2:
		case SIGPIPE:
		case SIGALRM:
		case SIGTERM:
		case SIGSTKFLT:
		case SIGVTALRM:
		case SIGPROF:
		case SIGIO:
#if SIGPOLL != SIGIO
		case SIGPOLL:
#endif
		case SIGPWR:
			terminate_handler(sig);
			break;
	}
}
#endif

static sighandler_t handlers[_NSIG];

volatile int __eintr_valid_flag;

#ifdef __wasilibc_unmodified_upstream
#else
/* Runs one delivery of `sig`, with the handler's mask installed for the
 * duration per POSIX: sa_mask, plus `sig` itself unless SA_NODEFER.
 * Returns 1 when a handler function ran, 0 for SIG_IGN and for a default
 * action that did not end the process. */
static int dispatch_signal(int sig) {
	int ran = 0;
	LOCK(__eintr_handler_lock);
	struct k_sigaction ksa = __eintr_handler_callbacks[sig];
	if (ksa.handler != SIG_DFL && ksa.handler != SIG_IGN && (ksa.flags & SA_RESETHAND)) {
		/* POSIX resets the disposition to SIG_DFL on entry to a handler
		 * installed with SA_RESETHAND, so a signal re-raised from inside
		 * the handler takes the default action instead of re-entering the
		 * handler and recursing until the stack is exhausted. */
		struct k_sigaction reset;
		memset(&reset, 0, sizeof reset);
		__eintr_handler_callbacks[sig] = reset;
		__disposition_seq[sig]++;
		UNLOCK(__eintr_handler_lock);
		/* The handler below still runs; the runtime takes the flags of
		 * the delivery as they were when it called us. */
		(void)report_disposition(sig);
	} else {
		UNLOCK(__eintr_handler_lock);
	}

	pthread_t self = __pthread_self();
	sigset_t saved = self->sigmask;

	if (ksa.handler == SIG_IGN) {
		/* Ignored. SIG_IGN is the value 1, not a function: calling it
		 * would be an indirect call through table slot 1. */
	} else if (ksa.handler != SIG_DFL) {
		self->sigcaught++;
		__sigset_or(&self->sigmask, ksa.mask);
		if (!(ksa.flags & SA_NODEFER)) {
			__sigset_add(&self->sigmask, sig);
		}

		if (ksa.flags & SA_SIGINFO) {
			/* A handler installed through `sa_sigaction` takes three
			 * arguments. On wasm the argument count is part of the
			 * function type, so calling it through the one-argument
			 * `sa_handler` signature traps with "indirect call type
			 * mismatch" instead of silently ignoring the extra
			 * arguments the way native ABIs do. Dispatch through a
			 * matching signature instead.
			 *
			 * The signal is delivered by the host rather than raised
			 * from a faulting instruction, so there is no machine
			 * context to hand over; `ucontext` is null and `siginfo_t`
			 * carries just the fields the host can attest to. */
			union {
				void (*plain)(int);
				void (*with_info)(int, siginfo_t *, void *);
			} dispatch = { .plain = ksa.handler };
			siginfo_t si;
			memset(&si, 0, sizeof si);
			si.si_signo = sig;
			si.si_code = SI_USER;
			dispatch.with_info(sig, &si, NULL);
		} else {
			ksa.handler(sig);
		}
		ran = 1;
	} else if (!default_ignores(sig)) {
		/* The default actions are not interruptible. sigfillset() covers
		 * every application signal and deliberately leaves the libc
		 * internal ones (SIGTIMER/SIGCANCEL/SIGSYNCCALL) alone. */
		sigset_t all;
		sigfillset(&all);
		__sigset_or(&self->sigmask, &all);
		/* default_handler is set by the first sigaction call. A signal can
		 * come before any (a fork child registers the callback on its
		 * own), so fall back to the POSIX defaults instead of calling
		 * through a null pointer. */
		sighandler_t action = default_handler ? default_handler : __default_handler;
		action(sig);
	}

	self->sigmask = saved;
	return ran;
}

void __sig_deliver_pending(void) {
	pthread_t self = __pthread_self();
	for (;;) {
		int sig = 0;
		for (int i = 1; i < _NSIG; i++) {
			if (i-32U < 3) {
				continue;
			}
			if (__sigset_test(&self->sigpending, i) &&
			    !__sigset_test(&self->sigmask, i)) {
				sig = i;
				break;
			}
		}
		if (!sig) {
			return;
		}
		__sigset_del(&self->sigpending, sig);
		/* Iterative, not recursive: a handler that re-raises its own signal
		 * has that delivery deferred and picked up by the next turn of this
		 * loop, so the handler runs again sequentially rather than nesting. */
		dispatch_signal(sig);
	}
}

void __sig_register_callback(void) {
	/* Unconditional, unlike the a_cas() guards elsewhere: the host tracks the
	 * registration per instance while __eintr_callback_registered is ordinary
	 * memory, so after a fork the child looks registered but the host has no
	 * callback for it and silently eats every signal. */
	a_store(&__eintr_callback_registered, 1);
	__wasi_callback_signal("__wasm_signal");
}

/* setitimer's re-arm for a first expiry that differs from the interval.
 * Weak: a program that never calls setitimer does not link it. */
weak hidden void __wasix_itimer_alarm(void);

/* The runtime's signal callback, in the reporting form (sigaction-abi.txt
 * 3a): returns 1 when a handler ran for `sig`, so the runtime ends a
 * blocking call with EINTR only then, and 0 when the signal is blocked
 * (only marked pending), ignored, or its default action did not end the
 * process. */
__attribute__((export_name("__wasm_signal")))
int __wasm_signal(int sig) {
	if (sig-32U < 3 || sig-1U >= _NSIG-1) {
		return 0;
	}

	if (sig == SIGALRM && __wasix_itimer_alarm) {
		__wasix_itimer_alarm();
	}

	pthread_t self = __pthread_self();
	if (__sigset_test(&self->sigmask, sig)) {
		/* Blocked: hold it until something unblocks it. Standard signals do
		 * not queue, so a repeat while blocked collapses into this one. */
		__sigset_add(&self->sigpending, sig);
		return 0;
	}

	int ran = dispatch_signal(sig);
	__sig_deliver_pending();
	return ran;
}
#endif

int __libc_sigaction(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old)
{
	struct k_sigaction ksa, ksa_old;
	if (sa) {
		if ((uintptr_t)sa->sa_handler > 1UL) {
			a_or_l(handler_set+(sig-1)/(8*sizeof(long)),
				1UL<<(sig-1)%(8*sizeof(long)));

			/* If pthread_create has not yet been called,
			 * implementation-internal signals might not
			 * yet have been unblocked. They must be
			 * unblocked before any signal handler is
			 * installed, so that an application cannot
			 * receive an illegal sigset_t (with them
			 * blocked) as part of the ucontext_t passed
			 * to the signal handler. */
			if (!libc.threaded && !unmask_done) {
#ifdef __wasilibc_unmodified_upstream
				__syscall(SYS_rt_sigprocmask, SIG_UNBLOCK,
					SIGPT_SET, 0, _NSIG/8);
#endif
				unmask_done = 1;
			}

			if (!(sa->sa_flags & SA_RESTART)) {
				a_store(&__eintr_valid_flag, 1);
			}
		}
		ksa.handler = sa->sa_handler;
		ksa.flags = sa->sa_flags | SA_RESTORER;
		ksa.restorer = (sa->sa_flags & SA_SIGINFO) ? __restore_rt : __restore;
		memcpy(&ksa.mask, &sa->sa_mask, _NSIG/8);
	}
#ifdef __wasilibc_unmodified_upstream
	int r = __syscall(SYS_rt_sigaction, sig, sa?&ksa:0, old?&ksa_old:0, _NSIG/8);
#else
	if (a_cas(&__eintr_callback_registered, 0, 1) == 0) {
		__wasi_callback_signal("__wasm_signal");
	}
	int r = 0;
	if (sig-32U < 3 || sig-1U >= _NSIG-1) {
		r = -EINVAL;
	} else if (sa && (sig == SIGKILL || sig == SIGSTOP)) {
		/* As Linux: their disposition cannot be changed. */
		r = -EINVAL;
	} else {
		LOCK(__eintr_handler_lock);
		ksa_old = __eintr_handler_callbacks[sig];
		unsigned seq = __disposition_seq[sig];
		if (sa) {
			__eintr_handler_callbacks[sig] = ksa;
			seq = ++__disposition_seq[sig];
		}
		UNLOCK(__eintr_handler_lock);
		if (sa) {
			__wasi_errno_t err = report_disposition(sig);
			if (err != 0) {
				/* The runtime refused it: keep the old disposition,
				 * unless another call changed it meanwhile. */
				LOCK(__eintr_handler_lock);
				if (__disposition_seq[sig] == seq) {
					__eintr_handler_callbacks[sig] = ksa_old;
					__disposition_seq[sig]++;
				}
				UNLOCK(__eintr_handler_lock);
				(void)report_disposition(sig);
				r = -(int)err;
			}
		}
	}
#endif
	if (old && !r) {
		old->sa_handler = ksa_old.handler;
		old->sa_flags = ksa_old.flags;
		memcpy(&old->sa_mask, &ksa_old.mask, _NSIG/8);
	}
	return __syscall_ret(r);
}

#ifdef __wasilibc_unmodified_upstream
int __sigaction(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old)
{
	unsigned long set[_NSIG/(8*sizeof(long))];

	if (sig-32U < 3 || sig-1U >= _NSIG-1) {
		errno = EINVAL;
		return -1;
	}

	/* Doing anything with the disposition of SIGABRT requires a lock,
	 * so that it cannot be changed while abort is terminating the
	 * process and so any change made by abort can't be observed. */
	if (sig == SIGABRT) {
		__block_all_sigs(&set);
		LOCK(__abort_lock);
	}
	int r = __libc_sigaction(sig, sa, old);
	if (sig == SIGABRT) {
		UNLOCK(__abort_lock);
		__restore_sigs(&set);
	}
	return r;
}
#else
static int __sigaction_inner(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old)
{
	unsigned long set[_NSIG/(8*sizeof(long))];

	if (sig-32U < 3 || sig-1U >= _NSIG-1) {
		errno = EINVAL;
		return -1;
	}

	/* Doing anything with the disposition of SIGABRT requires a lock,
	 * so that it cannot be changed while abort is terminating the
	 * process and so any change made by abort can't be observed. */
	if (sig == SIGABRT) {
		__block_all_sigs(&set);
		LOCK(__abort_lock);
	}
	int r = __libc_sigaction(sig, sa, old);
	if (sig == SIGABRT) {
		UNLOCK(__abort_lock);
		__restore_sigs(&set);
	}
	return r;
}

int __sigaction(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old)
{
	if (default_handler == NULL) default_handler = &__default_handler;
	return __sigaction_inner(sig, sa, old);
}
#endif

weak_alias(__sigaction, sigaction);

#ifdef __wasilibc_unmodified_upstream
#else
/* Currently, core_handler cannot be compiled in a rust program.
 * To keep that out of the compilation, the rust libc does not
 * use __sigaction above (which references __default_handler),
 * instead using this function to pass in a default handler of
 * its own. */
int __sigaction_external_default(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old, sighandler_t _default_handler)
{
	if (default_handler == NULL) default_handler = _default_handler;
	return __sigaction_inner(sig, sa, old);
}

weak_alias(__sigaction_external_default, sigaction_external_default);

__attribute__((export_name("__wasm_sigaction")))
int __wasm_sigaction(int sig, int action) {
	void (*a)(int);

	/* Their disposition is fixed; sigaction refuses them. */
	if (sig == SIGKILL || sig == SIGSTOP)
		return 0;

	switch (action) {
		case __WASI_DISPOSITION_DEFAULT:
			a = SIG_DFL;
			break;
		case __WASI_DISPOSITION_IGNORE:
			a = SIG_IGN;
			break;
		default:
			return -1;
	}

	struct sigaction sa = { .sa_handler = a, .sa_flags = SA_RESTART };
	if (__sigaction(sig, &sa, NULL) < 0) {
		return -1;
	}

	return 0;
}

void __wasi_init_signals() {
    __wasi_errno_t err;

    __wasi_size_t signal_count;
    err = __wasi_proc_signals_sizes_get(&signal_count);
    if (err != __WASI_ERRNO_SUCCESS) {
        _Exit(EX_OSERR);
    }
	
	__wasi_signal_disposition_t *sig_dispositions = calloc(signal_count, sizeof(__wasi_signal_disposition_t));
    if (sig_dispositions == NULL) {
        _Exit(EX_SOFTWARE);
    }

    err = __wasi_proc_signals_get((uint8_t *)sig_dispositions);
    if (err != __WASI_ERRNO_SUCCESS) {
        free(sig_dispositions);
        _Exit(EX_OSERR);
    }

	/* Straight into the table, before any call that could deliver a signal:
	 * one that was sent while this program started waits in the runtime. */
	LOCK(__eintr_handler_lock);
	for (int i = 0; i < signal_count; ++i) {
		int sig = sig_dispositions[i].sig;
		if (sig-32U < 3 || sig-1U >= _NSIG-1 || sig == SIGKILL || sig == SIGSTOP)
			continue;
		/* A constructor may have set a handler by now: that one counts. */
		if (sig_dispositions[i].disp == __WASI_DISPOSITION_IGNORE
		    && __eintr_handler_callbacks[sig].handler == SIG_DFL) {
			__eintr_handler_callbacks[sig].handler = SIG_IGN;
			__disposition_seq[sig]++;
		}
	}
	UNLOCK(__eintr_handler_lock);

	free(sig_dispositions);

	/* The callback first. The runtime drops the signals of an instance that
	 * has none as soon as the program makes a call that delivers signals, so
	 * a SIGTERM sent while this program started was lost when anything came
	 * before it. Registered at startup, not at the first sigaction. */
	__sig_register_callback();

	/* Until a process makes its first proc_sigaction call, the runtime
	 * takes every signal as one with a restarting handler; from then on an
	 * unreported signal has none. Make that first call now (SIGHUP, with
	 * the disposition it has), so a default or ignored signal interrupts no
	 * call; later only changes are reported. */
	if (report_disposition(SIGHUP) != 0)
		_Exit(EX_OSERR);
}
#endif
