/* The PV_TRY fault guard for the PengVIn build (after PengVIn's mods/kerosene/compat/runtime.cpp).
 *
 * PengVIn routes SIGSEGV/SIGBUS itself. We put a handler in front of it that takes a fault only
 * when this thread has an armed guard, the fault comes from the CPU, it is not a write fault
 * PengVIn's write watch may own, and the faulting instruction is in Florida, libc/libm/libgcc,
 * or the title image (code the guarded block called). Anything else goes on to PengVIn. */

#include <windows.h>
#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <signal.h>
#include <ucontext.h>
#include "core/log.h"
#include "platform/pengvin/pengvin.h"

static __thread pv_guard *volatile g_scope __attribute__((tls_model("initial-exec")));

typedef struct {
    uintptr_t lo, hi;
} range;
#define MAX_CODE 32
static range code[MAX_CODE];
static int code_n;
static uintptr_t title_lo, title_hi;
static struct sigaction previous[2]; /* SIGSEGV, SIGBUS */
static int installed;

void pv_guard_push(pv_guard *g) {
    g->prev = g_scope;
    g->popped = 0;
    g->rec.ExceptionCode = 0;
    g->rec.ExceptionFlags = 0;
    g->rec.ExceptionRecord = NULL;
    g->rec.ExceptionAddress = NULL;
    g->rec.NumberParameters = 0;
    g->ptrs.ExceptionRecord = &g->rec;
    g->ptrs.ContextRecord = NULL;
    g->armed = 1;
    g_scope = g;
}

static void pop(pv_guard *g) {
    if (g->popped) return;
    g->popped = 1;
    g->armed = 0;
    /* Guards nest and leave in order; a stale inner one (left by longjmp) is dropped too. */
    pv_guard *s = g_scope;
    while (s && s != g) s = s->prev;
    if (s) g_scope = g->prev;
}

void pv_guard_cleanup(pv_guard *g) { pop(g); }
void pv_guard_caught(pv_guard *g) { pop(g); }

__attribute__((noreturn, noinline, force_align_arg_pointer)) static void resume_guard(void) {
    siglongjmp(g_scope->jb, 1);
}

static int in_code(uintptr_t pc) {
    if (pc >= title_lo && pc < title_hi) return 1;
    for (int i = 0; i < code_n; i++)
        if (pc >= code[i].lo && pc < code[i].hi) return 1;
    return 0;
}

static int takes(int sig, const siginfo_t *info, const ucontext_t *uc) {
    if (info->si_code <= 0) return 0;
    int write = (uc->uc_mcontext.gregs[REG_ERR] & 2) != 0;
    if (write && ((sig == SIGSEGV && info->si_code == SEGV_ACCERR) || (sig == SIGBUS && info->si_code == BUS_ADRERR)))
        return 0;
    return in_code((uintptr_t)uc->uc_mcontext.gregs[REG_RIP]);
}

static void chain(int sig, siginfo_t *info, void *uc) {
    const struct sigaction *prev = &previous[sig == SIGBUS];
    if (prev->sa_flags & SA_SIGINFO) {
        if ((void *)prev->sa_sigaction != (void *)SIG_DFL && (void *)prev->sa_sigaction != (void *)SIG_IGN) {
            prev->sa_sigaction(sig, info, uc);
            return;
        }
    } else if (prev->sa_handler != SIG_DFL && prev->sa_handler != SIG_IGN) {
        prev->sa_handler(sig);
        return;
    }
    struct sigaction dfl = {0};
    dfl.sa_handler = SIG_DFL;
    sigaction(sig, &dfl, NULL);
    if (!info || info->si_code <= 0) raise(sig);
}

static void on_fault(int sig, siginfo_t *info, void *ucv) {
    int saved = errno;
    ucontext_t *uc = ucv;
    pv_guard *g = g_scope;
    if (g && g->armed && info && uc && takes(sig, info, uc)) {
        g->armed = 0;
        int write = (uc->uc_mcontext.gregs[REG_ERR] & 2) != 0;
        g->rec.ExceptionCode = sig == SIGBUS ? EXCEPTION_IN_PAGE_ERROR : EXCEPTION_ACCESS_VIOLATION;
        g->rec.ExceptionAddress = (void *)(uintptr_t)uc->uc_mcontext.gregs[REG_RIP];
        g->rec.NumberParameters = 2;
        g->rec.ExceptionInformation[0] = (ULONG_PTR)write;
        g->rec.ExceptionInformation[1] = (ULONG_PTR)info->si_addr;
        uc->uc_mcontext.gregs[REG_RIP] = (greg_t)(uintptr_t)&resume_guard;
        errno = saved;
        return;
    }
    chain(sig, info, ucv);
    errno = saved;
}

static int collect(struct dl_phdr_info *info, size_t size, void *self) {
    (void)size;
    const char *name = info->dlpi_name ? info->dlpi_name : "";
    int mine = 0;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        uintptr_t lo = info->dlpi_addr + ph->p_vaddr;
        if (ph->p_type == PT_LOAD && (uintptr_t)self >= lo && (uintptr_t)self < lo + ph->p_memsz) mine = 1;
    }
    int runtime = strstr(name, "/libc.so") || strstr(name, "/libm.so") || strstr(name, "/libgcc_s.so");
    if (!mine && !runtime) return 0;
    for (int i = 0; i < info->dlpi_phnum && code_n < MAX_CODE; i++) {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        if (ph->p_type == PT_LOAD && (ph->p_flags & PF_X)) {
            uintptr_t lo = info->dlpi_addr + ph->p_vaddr;
            code[code_n].lo = lo;
            code[code_n].hi = lo + ph->p_memsz;
            code_n++;
        }
    }
    return 0;
}

int pv_guard_install(uintptr_t title_base, size_t title_size) {
    if (installed) return 1;
    Dl_info self = {0};
    /* Pinned, so the handler never points into unmapped code. */
    if (!dladdr((void *)&pv_guard_install, &self) || !self.dli_fname ||
        !dlopen(self.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE)) {
        log_printf("fault guard: could not pin the library; faults in guarded code are fatal");
        return 0;
    }
    title_lo = title_base;
    title_hi = title_base + title_size;
    dl_iterate_phdr(collect, (void *)&pv_guard_install);
    const int sigs[2] = {SIGSEGV, SIGBUS};
    for (int i = 0; i < 2; i++) {
        struct sigaction prev = {0};
        if (sigaction(sigs[i], NULL, &prev)) continue;
        previous[i] = prev;
        struct sigaction act = {0};
        act.sa_sigaction = on_fault;
        act.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER | (prev.sa_flags & SA_RESTART);
        act.sa_mask = prev.sa_mask;
        if (sigaction(sigs[i], &act, NULL)) {
            log_printf("fault guard: could not install the signal handler; faults in guarded code are fatal");
            return 0;
        }
    }
    installed = 1;
    log_printf("fault guard: on (%d code ranges + title)", code_n);
    return 1;
}

/* For run_guarded-style checks without a PV_TRY block. */
int pv_guard_active(void) { return installed; }
