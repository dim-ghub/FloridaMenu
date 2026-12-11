/* Sampling profiler, for finding game code at run time (the script VM and
 * its native calls have no strings left in the Xbox exe).
 *
 * Writing a number N into leonida_prof.txt next to the DLL samples every
 * thread of the process for N seconds (default 10): each round suspends a
 * thread, reads its RIP and RSP, copies the top of its stack, resumes it.
 * Results go to leonida_prof.bin next to the DLL, one record per sample:
 *   u32 thread id, u32 rip rva (0 outside the image), u32 count,
 *   count x u32 stack values that are rvas inside the image's code range.
 * Nothing that could take a lock (allocation, logging) runs while a thread
 * is suspended.
 */
#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/log.h"
#include "debug/prof.h"

#define STACK_COPY 2048
#define MAX_RET 48
#define BUF_BYTES (96u << 20)
#define MAX_THREADS 512

static uintptr_t base, code_lo, code_hi;

static int in_code(uint64_t v) { return v >= code_lo && v < code_hi; }

static int list_threads(DWORD *out, int cap) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    THREADENTRY32 te;
    memset(&te, 0, sizeof te);
    te.dwSize = sizeof te;
    DWORD pid = GetCurrentProcessId(), self = GetCurrentThreadId();
    int n = 0;
    if (Thread32First(snap, &te)) do {
            if (te.th32OwnerProcessID == pid && te.th32ThreadID != self && n < cap) out[n++] = te.th32ThreadID;
            te.dwSize = sizeof te;
        } while (Thread32Next(snap, &te));
    CloseHandle(snap);
    return n;
}

static void run(int seconds) {
    uint8_t *buf = VirtualAlloc(NULL, BUF_BYTES, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!buf) {
        log_printf("prof: no buffer");
        return;
    }
    static DWORD ids[MAX_THREADS];
    static HANDLE hs[MAX_THREADS];
    int n = list_threads(ids, MAX_THREADS), open = 0;
    for (int i = 0; i < n; i++) {
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, ids[i]);
        if (h) {
            ids[open] = ids[i];
            hs[open++] = h;
        }
    }
    /* Keep the busiest threads: CPU time over one second. */
    static ULONGLONG cpu0[MAX_THREADS];
    for (int i = 0; i < open; i++) {
        FILETIME a, b, k, u;
        cpu0[i] = GetThreadTimes(hs[i], &a, &b, &k, &u) ? ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime) : 0;
    }
    Sleep(1000);
    int busy = 0;
    for (int i = 0; i < open; i++) {
        FILETIME a, b, k, u;
        ULONGLONG t = GetThreadTimes(hs[i], &a, &b, &k, &u) ? ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime) : 0;
        ULONGLONG ms = (t - cpu0[i]) / 10000;
        if (ms >= 20) {
            WCHAR *desc = NULL;
            char name[64] = "?";
            typedef HRESULT(WINAPI * gtd_fn)(HANDLE, PWSTR *);
            gtd_fn gtd = (gtd_fn)(void *)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "GetThreadDescription");
            if (gtd && SUCCEEDED(gtd(hs[i], &desc)) && desc) {
                WideCharToMultiByte(CP_UTF8, 0, desc, -1, name, sizeof name, NULL, NULL);
                LocalFree(desc);
            }
            typedef LONG(WINAPI * qit_fn)(HANDLE, int, PVOID, ULONG, PULONG);
            qit_fn qit = (qit_fn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
            ULONG_PTR start = 0;
            if (qit) qit(hs[i], 9 /* ThreadQuerySetWin32StartAddress */, &start, sizeof start, NULL);
            log_printf("prof: thread %lu \"%s\" start %s0x%llx used %llu ms of user time in 1 s", ids[i], name,
                       start >= base && start < base + 0x10000000 ? "rva " : "", (unsigned long long)(start >= base && start < base + 0x10000000 ? start - base : start), ms);
            ids[busy] = ids[i];
            HANDLE h = hs[busy];
            hs[busy++] = hs[i];
            hs[i] = h;
        }
    }
    for (int i = busy; i < open; i++) CloseHandle(hs[i]);
    open = busy;
    log_printf("prof: sampling %d threads for %d s", open, seconds);
    static uint64_t stack[STACK_COPY / 8];
    size_t used = 0;
    unsigned samples = 0;
    ULONGLONG end = GetTickCount64() + (ULONGLONG)seconds * 1000;
    while (GetTickCount64() < end && used + 16 + MAX_RET * 4 < BUF_BYTES) {
        for (int i = 0; i < open && used + 16 + MAX_RET * 4 < BUF_BYTES; i++) {
            CONTEXT c;
            memset(&c, 0, sizeof c);
            c.ContextFlags = CONTEXT_CONTROL;
            if (SuspendThread(hs[i]) == (DWORD)-1) continue;
            int ok = GetThreadContext(hs[i], &c);
            size_t got = 0;
            if (ok) {
                MEMORY_BASIC_INFORMATION mi;
                if (VirtualQuery((void *)c.Rsp, &mi, sizeof mi) && mi.State == MEM_COMMIT) {
                    size_t room = (uintptr_t)mi.BaseAddress + mi.RegionSize - c.Rsp;
                    got = room < STACK_COPY ? room : STACK_COPY;
                    memcpy(stack, (void *)c.Rsp, got);
                }
            }
            ResumeThread(hs[i]);
            if (!ok) continue;
            uint32_t *rec = (uint32_t *)(buf + used), cnt = 0;
            rec[0] = ids[i];
            rec[1] = in_code(c.Rip) ? (uint32_t)(c.Rip - base) : 0;
            for (size_t k = 0; k < got / 8 && cnt < MAX_RET; k++)
                if (in_code(stack[k])) rec[3 + cnt++] = (uint32_t)(stack[k] - base);
            rec[2] = cnt;
            used += 12 + cnt * 4;
            samples++;
        }
        SwitchToThread();
    }
    for (int i = 0; i < open; i++) CloseHandle(hs[i]);
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida_prof.bin", log_dir());
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD wrote = 0;
    if (f != INVALID_HANDLE_VALUE) {
        WriteFile(f, buf, (DWORD)used, &wrote, NULL);
        CloseHandle(f);
    }
    VirtualFree(buf, 0, MEM_RELEASE);
    log_printf("prof: %u samples, %u bytes written", samples, (unsigned)wrote);
}

static DWORD WINAPI watch(LPVOID unused) {
    (void)unused;
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida_prof.txt", log_dir());
    for (;;) {
        Sleep(500);
        HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) continue;
        char b[16] = {0};
        DWORD n = 0;
        ReadFile(f, b, sizeof b - 1, &n, NULL);
        CloseHandle(f);
        DeleteFileW(path);
        int s = atoi(b);
        run(s > 0 && s <= 60 ? s : 10);
    }
}

void prof_start(uintptr_t image, size_t size) {
    base = image;
    /* .text: from the PE header */
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)image;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(image + dos->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    code_lo = image;
    code_hi = image + size;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!memcmp(s[i].Name, ".text", 6)) {
            code_lo = image + s[i].VirtualAddress;
            code_hi = code_lo + s[i].Misc.VirtualSize;
        }
    CreateThread(NULL, 0, watch, NULL, 0, NULL);
}
