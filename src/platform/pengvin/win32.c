/* The Win32 and MSVC CRT calls Florida makes, on Linux, for the PengVIn mod build.
 * Wide strings are UTF-32 (Linux wchar_t); they only ever hold paths and file names. */

#include <windows.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <sched.h>
#include <stdlib.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "platform/pengvin/pengvin.h"

static __thread DWORD last_error;
DWORD GetLastError(void) { return last_error; }
void SetLastError(DWORD e) { last_error = e; }
static void set_errno_error(void) {
    last_error = errno == ENOENT ? ERROR_FILE_NOT_FOUND : errno == ENOTDIR ? ERROR_PATH_NOT_FOUND : ERROR_ACCESS_DENIED;
}

/* --- Strings --- */

static size_t utf8_put(uint32_t c, char *o) {
    if (c < 0x80) return o[0] = (char)c, 1;
    if (c < 0x800) return o[0] = (char)(0xc0 | c >> 6), o[1] = (char)(0x80 | (c & 0x3f)), 2;
    if (c < 0x10000)
        return o[0] = (char)(0xe0 | c >> 12), o[1] = (char)(0x80 | (c >> 6 & 0x3f)), o[2] = (char)(0x80 | (c & 0x3f)), 3;
    if (c < 0x110000)
        return o[0] = (char)(0xf0 | c >> 18), o[1] = (char)(0x80 | (c >> 12 & 0x3f)),
               o[2] = (char)(0x80 | (c >> 6 & 0x3f)), o[3] = (char)(0x80 | (c & 0x3f)), 4;
    return o[0] = '?', 1;
}

int WideCharToMultiByte(UINT cp, DWORD flags, const wchar_t *in, int n, char *out, int cap, const char *def,
                        BOOL *used) {
    (void)cp, (void)flags, (void)def;
    if (used) *used = 0;
    size_t len = n < 0 ? wcslen(in) + 1 : (size_t)n;
    int w = 0;
    for (size_t i = 0; i < len; i++) {
        char b[4];
        size_t k = utf8_put((uint32_t)in[i], b);
        if (cap) {
            if (w + (int)k > cap) return 0;
            memcpy(out + w, b, k);
        }
        w += (int)k;
    }
    return w;
}

int MultiByteToWideChar(UINT cp, DWORD flags, const char *in, int n, wchar_t *out, int cap) {
    (void)cp, (void)flags;
    size_t len = n < 0 ? strlen(in) + 1 : (size_t)n;
    const uint8_t *s = (const uint8_t *)in;
    int w = 0;
    for (size_t i = 0; i < len;) {
        uint32_t c = s[i];
        int k = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 1;
        if (k > 1 && i + (size_t)k <= len) {
            c &= 0x7fu >> k;
            for (int j = 1; j < k; j++) c = c << 6 | (s[i + j] & 0x3f);
        }
        i += (size_t)k;
        if (cap) {
            if (w >= cap) return 0;
            out[w] = (wchar_t)c;
        }
        w++;
    }
    return w;
}

char *pv_path_utf8(const wchar_t *in, char *out, size_t cap) {
    size_t w = 0;
    for (; *in && w + 4 < cap; in++) {
        uint32_t c = (uint32_t)*in;
        if (c == '\\') c = '/';
        w += utf8_put(c, out + w);
    }
    out[w] = 0;
    return out;
}

static int finish_truncate(int n, size_t size, size_t count) {
    /* MSVC: with _TRUNCATE, a result that did not fit is cut and -1 returned. */
    if (n < 0) return -1;
    size_t limit = count == _TRUNCATE ? size - 1 : (count < size - 1 ? count : size - 1);
    return (size_t)n > limit ? -1 : n;
}

int _vsnprintf_s(char *buf, size_t size, size_t count, const char *fmt, va_list ap) {
    if (!buf || !size) return -1;
    size_t limit = count == _TRUNCATE ? size : (count + 1 < size ? count + 1 : size);
    int n = vsnprintf(buf, limit, fmt, ap);
    return finish_truncate(n, size, count);
}

int _snprintf_s(char *buf, size_t size, size_t count, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = _vsnprintf_s(buf, size, count, fmt, ap);
    va_end(ap);
    return n;
}

int vsprintf_s(char *buf, size_t size, const char *fmt, va_list ap) {
    int n = vsnprintf(buf, size, fmt, ap);
    return n < 0 || (size_t)n >= size ? -1 : n;
}

int sprintf_s(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsprintf_s(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

/* MSVC's wide printf takes %s as a wide string and %S as narrow; glibc wants %ls and %s. */
int _snwprintf_s(wchar_t *buf, size_t size, size_t count, const wchar_t *fmt, ...) {
    if (!buf || !size) return -1;
    wchar_t f[512];
    size_t o = 0;
    for (const wchar_t *p = fmt; *p && o + 3 < 512; p++) {
        f[o++] = *p;
        if (*p != L'%') continue;
        p++;
        while (*p && wcschr(L"-+ #0123456789.*", *p) && o + 3 < 512) f[o++] = *p++;
        if (!*p) break;
        if (*p == L's' || *p == L'c') f[o++] = L'l', f[o++] = *p;
        else if (*p == L'S') f[o++] = L's';
        else if (*p == L'C') f[o++] = L'c';
        else f[o++] = *p;
    }
    f[o] = 0;
    size_t limit = count == _TRUNCATE ? size : (count + 1 < size ? count + 1 : size);
    va_list ap;
    va_start(ap, fmt);
    int n = vswprintf(buf, limit, f, ap);
    va_end(ap);
    if (n < 0) {
        /* glibc returns -1 when it does not fit; it has written a truncated, terminated string. */
        buf[limit - 1] = 0;
        return -1;
    }
    return finish_truncate(n, size, count);
}

int strcpy_s(char *dst, size_t size, const char *src) {
    if (!dst || !size) return EINVAL;
    size_t n = strlen(src);
    if (n >= size) return dst[0] = 0, ERANGE;
    memcpy(dst, src, n + 1);
    return 0;
}

int strncpy_s(char *dst, size_t size, const char *src, size_t count) {
    if (!dst || !size) return EINVAL;
    size_t n = strnlen(src, count == _TRUNCATE ? size - 1 : count);
    if (n >= size) n = size - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
    return 0;
}

int strcat_s(char *dst, size_t size, const char *src) {
    size_t d = strnlen(dst, size);
    return d >= size ? EINVAL : strcpy_s(dst + d, size - d, src);
}

int wcscpy_s(wchar_t *dst, size_t size, const wchar_t *src) {
    if (!dst || !size) return EINVAL;
    size_t n = wcslen(src);
    if (n >= size) return dst[0] = 0, ERANGE;
    wmemcpy(dst, src, n + 1);
    return 0;
}

int wcsncpy_s(wchar_t *dst, size_t size, const wchar_t *src, size_t count) {
    if (!dst || !size) return EINVAL;
    size_t n = wcsnlen(src, count == _TRUNCATE ? size - 1 : count);
    if (n >= size) n = size - 1;
    wmemcpy(dst, src, n);
    dst[n] = 0;
    return 0;
}

int wcscat_s(wchar_t *dst, size_t size, const wchar_t *src) {
    size_t d = wcsnlen(dst, size);
    return d >= size ? EINVAL : wcscpy_s(dst + d, size - d, src);
}

int strncat_s(char *dst, size_t size, const char *src, size_t count) {
    size_t d = strnlen(dst, size);
    return d >= size ? EINVAL : strncpy_s(dst + d, size - d, src, count);
}

static BOOL module_of(const void *addr, HMODULE *out) {
    Dl_info i;
    if (!dladdr(addr, &i)) return *out = NULL, FALSE;
    *out = i.dli_fbase;
    return TRUE;
}
BOOL GetModuleHandleExA(DWORD flags, const char *name, HMODULE *out) {
    (void)flags;
    return module_of(name, out);
}
BOOL GetModuleHandleExW(DWORD flags, const wchar_t *name, HMODULE *out) {
    (void)flags;
    return module_of(name, out);
}

DWORD GetModuleFileNameW(HMODULE m, wchar_t *out, DWORD n) {
    (void)m;
    if (!n) return 0;
    _snwprintf_s(out, n, _TRUNCATE, L"%sflorida.so", pv_data_dir_w());
    return (DWORD)wcslen(out);
}

int _wcsicmp(const wchar_t *a, const wchar_t *b) { return wcscasecmp(a, b); }
int _stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
int _strnicmp(const char *a, const char *b, size_t n) { return strncasecmp(a, b, n); }
unsigned long long _strtoui64(const char *s, char **end, int base) { return strtoull(s, end, base); }
long long _strtoi64(const char *s, char **end, int base) { return strtoll(s, end, base); }

int fopen_s(FILE **out, const char *path, const char *mode) {
    *out = fopen(path, mode);
    return *out ? 0 : errno;
}

FILE *_wfopen(const wchar_t *path, const wchar_t *mode) {
    char p[4 * MAX_PATH], m[16];
    pv_path_utf8(path, p, sizeof p);
    pv_path_utf8(mode, m, sizeof m);
    /* No text mode on Linux; "t" and "ccs=" are Windows-only. */
    char *comma = strchr(m, ',');
    if (comma) *comma = 0;
    char *t = strchr(m, 't');
    if (t) memmove(t, t + 1, strlen(t));
    return fopen(p, m);
}

int _wfopen_s(FILE **out, const wchar_t *path, const wchar_t *mode) {
    *out = _wfopen(path, mode);
    return *out ? 0 : errno;
}

/* --- Time, threads, process --- */

ULONGLONG GetTickCount64(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (ULONGLONG)t.tv_sec * 1000 + (ULONGLONG)t.tv_nsec / 1000000;
}
DWORD GetTickCount(void) { return (DWORD)GetTickCount64(); }

BOOL QueryPerformanceCounter(LARGE_INTEGER *out) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    out->QuadPart = (LONGLONG)t.tv_sec * 1000000000 + t.tv_nsec;
    return TRUE;
}
BOOL QueryPerformanceFrequency(LARGE_INTEGER *out) {
    out->QuadPart = 1000000000;
    return TRUE;
}

void GetLocalTime(SYSTEMTIME *out) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tm;
    localtime_r(&ts.tv_sec, &tm);
    out->wYear = (WORD)(tm.tm_year + 1900);
    out->wMonth = (WORD)(tm.tm_mon + 1);
    out->wDayOfWeek = (WORD)tm.tm_wday;
    out->wDay = (WORD)tm.tm_mday;
    out->wHour = (WORD)tm.tm_hour;
    out->wMinute = (WORD)tm.tm_min;
    out->wSecond = (WORD)tm.tm_sec;
    out->wMilliseconds = (WORD)(ts.tv_nsec / 1000000);
}

void GetSystemTimeAsFileTime(FILETIME *out) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint64_t v = ((uint64_t)ts.tv_sec + 11644473600ull) * 10000000ull + (uint64_t)ts.tv_nsec / 100;
    out->dwLowDateTime = (DWORD)v;
    out->dwHighDateTime = (DWORD)(v >> 32);
}

void Sleep(DWORD ms) {
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000};
    while (nanosleep(&t, &t) && errno == EINTR) {
    }
}

BOOL SwitchToThread(void) { return sched_yield() == 0; }

enum { H_FILE = 1, H_THREAD, H_FIND };
typedef struct pv_handle {
    int kind;
    int fd;
    pthread_t thread;
    DIR *dir;
    char dir_path[4 * MAX_PATH];
    char pattern[256];
} pv_handle;

typedef struct {
    LPTHREAD_START_ROUTINE fn;
    void *arg;
} thread_start;

static void *thread_main(void *p) {
    thread_start s = *(thread_start *)p;
    free(p);
    s.fn(s.arg);
    return NULL;
}

HANDLE CreateThread(void *attrs, SIZE_T stack, LPTHREAD_START_ROUTINE fn, void *arg, DWORD flags, DWORD *tid) {
    (void)attrs, (void)flags;
    pv_handle *h = calloc(1, sizeof *h);
    thread_start *s = malloc(sizeof *s);
    if (!h || !s) return free(h), free(s), NULL;
    s->fn = fn;
    s->arg = arg;
    pthread_attr_t a;
    pthread_attr_init(&a);
    if (stack) pthread_attr_setstacksize(&a, stack < 65536 ? 65536 : stack);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    int rc = pthread_create(&h->thread, &a, thread_main, s);
    pthread_attr_destroy(&a);
    if (rc) return free(h), free(s), NULL;
    h->kind = H_THREAD;
    if (tid) *tid = 0;
    return h;
}

BOOL CloseHandle(HANDLE handle) {
    pv_handle *h = handle;
    if (!h || handle == INVALID_HANDLE_VALUE) return FALSE;
    if (h->kind == H_FILE) close(h->fd);
    free(h);
    return TRUE;
}

DWORD GetCurrentThreadId(void) { return (DWORD)gettid(); }
DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }
BOOL SetThreadPriority(HANDLE t, int prio) {
    (void)t, (void)prio;
    return TRUE;
}

DWORD GetEnvironmentVariableA(const char *name, char *buf, DWORD size) {
    const char *v = getenv(name);
    if (!v) {
        if (size) buf[0] = 0;
        return 0;
    }
    size_t n = strlen(v);
    if (n >= size) return (DWORD)(n + 1);
    memcpy(buf, v, n + 1);
    return (DWORD)n;
}

void OutputDebugStringA(const char *s) { (void)s; }

void GetSystemInfo(SYSTEM_INFO *out) {
    out->dwPageSize = 4096;
    out->dwAllocationGranularity = 65536;
    out->dwNumberOfProcessors = (DWORD)sysconf(_SC_NPROCESSORS_ONLN);
}

/* --- Memory --- */

HANDLE GetProcessHeap(void) { return (HANDLE)1; }
void *HeapAlloc(HANDLE heap, DWORD flags, SIZE_T n) {
    (void)heap;
    return flags & HEAP_ZERO_MEMORY ? calloc(1, n ? n : 1) : malloc(n ? n : 1);
}
void *HeapReAlloc(HANDLE heap, DWORD flags, void *p, SIZE_T n) {
    (void)heap, (void)flags;
    return realloc(p, n);
}
BOOL HeapFree(HANDLE heap, DWORD flags, void *p) {
    (void)heap, (void)flags;
    free(p);
    return TRUE;
}

static int prot_of(DWORD p) {
    switch (p & 0xff) {
    case PAGE_NOACCESS: return PROT_NONE;
    case PAGE_READONLY: return PROT_READ;
    case PAGE_READWRITE:
    case PAGE_WRITECOPY: return PROT_READ | PROT_WRITE;
    case PAGE_EXECUTE: return PROT_EXEC;
    case PAGE_EXECUTE_READ: return PROT_READ | PROT_EXEC;
    default: return PROT_READ | PROT_WRITE | PROT_EXEC;
    }
}

static DWORD page_of(const char perms[4]) {
    int r = perms[0] == 'r', w = perms[1] == 'w', x = perms[2] == 'x';
    if (x) return w ? PAGE_EXECUTE_READWRITE : r ? PAGE_EXECUTE_READ : PAGE_EXECUTE;
    if (w) return PAGE_READWRITE;
    return r ? PAGE_READONLY : PAGE_NOACCESS;
}

void *VirtualAlloc(void *at, SIZE_T n, DWORD type, DWORD protect) {
    if (!(type & (MEM_COMMIT | MEM_RESERVE))) return NULL;
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    if (at) flags |= MAP_FIXED_NOREPLACE;
    void *p = mmap(at, n, prot_of(protect), flags, -1, 0);
    if (p == MAP_FAILED) return NULL;
    if (at && p != at) {
        munmap(p, n);
        return NULL;
    }
    return p;
}

/* Allocations are not tracked; MEM_RELEASE frees one 64 KiB granule, which is what Florida asks for. */
BOOL VirtualFree(void *p, SIZE_T n, DWORD type) {
    if (!p) return FALSE;
    return munmap(p, type & MEM_RELEASE ? (n ? n : 65536) : n) == 0;
}

/* /proc/self/maps, read whole; refreshed when older than a second or the address is unknown. */
typedef struct {
    uintptr_t lo, hi;
    char perms[4];
} map_row;
static map_row *maps;
static size_t maps_n;
static ULONGLONG maps_at;
static SRWLOCK maps_lock = SRWLOCK_INIT;

static void maps_read(void) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    size_t cap = maps_n > 1024 ? maps_n + 1024 : 4096, n = 0;
    map_row *rows = malloc(cap * sizeof *rows);
    char line[512];
    while (rows && fgets(line, sizeof line, f)) {
        unsigned long lo, hi;
        char perms[5];
        if (sscanf(line, "%lx-%lx %4s", &lo, &hi, perms) != 3) continue;
        if (n == cap) {
            map_row *r = realloc(rows, (cap *= 2) * sizeof *rows);
            if (!r) break;
            rows = r;
        }
        rows[n].lo = lo;
        rows[n].hi = hi;
        memcpy(rows[n].perms, perms, 4);
        n++;
    }
    fclose(f);
    free(maps);
    maps = rows;
    maps_n = rows ? n : 0;
    maps_at = GetTickCount64();
}

static int maps_find(uintptr_t a, MEMORY_BASIC_INFORMATION *out) {
    size_t lo = 0, hi = maps_n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (maps[mid].hi <= a) lo = mid + 1;
        else hi = mid;
    }
    uintptr_t page = a & ~(uintptr_t)4095;
    memset(out, 0, sizeof *out);
    out->BaseAddress = (void *)page;
    if (lo < maps_n && maps[lo].lo <= a) {
        out->AllocationBase = (void *)maps[lo].lo;
        out->RegionSize = maps[lo].hi - page;
        out->State = MEM_COMMIT;
        out->Protect = page_of(maps[lo].perms);
        out->AllocationProtect = out->Protect;
        out->Type = MEM_PRIVATE;
        return 1;
    }
    out->State = MEM_FREE;
    out->Protect = PAGE_NOACCESS;
    out->RegionSize = (lo < maps_n ? maps[lo].lo : (uintptr_t)0x800000000000ull) - page;
    return 0;
}

SIZE_T VirtualQuery(const void *p, MEMORY_BASIC_INFORMATION *out, SIZE_T n) {
    if (n < sizeof *out || (uintptr_t)p >= 0x800000000000ull) return 0;
    AcquireSRWLockExclusive(&maps_lock);
    if (!maps || GetTickCount64() - maps_at > 1000) maps_read();
    if (!maps_find((uintptr_t)p, out) && GetTickCount64() - maps_at > 50) {
        maps_read();
        maps_find((uintptr_t)p, out);
    }
    ReleaseSRWLockExclusive(&maps_lock);
    return maps ? sizeof *out : 0;
}

BOOL VirtualProtect(void *p, SIZE_T n, DWORD protect, DWORD *old) {
    MEMORY_BASIC_INFORMATION mi;
    if (old) *old = VirtualQuery(p, &mi, sizeof mi) && mi.State == MEM_COMMIT ? mi.Protect : PAGE_EXECUTE_READ;
    uintptr_t lo = (uintptr_t)p & ~(uintptr_t)4095, hi = ((uintptr_t)p + n + 4095) & ~(uintptr_t)4095;
    if (mprotect((void *)lo, hi - lo, prot_of(protect))) return FALSE;
    AcquireSRWLockExclusive(&maps_lock);
    maps_at = 0; /* permissions changed */
    ReleaseSRWLockExclusive(&maps_lock);
    return TRUE;
}

BOOL ReadProcessMemory(HANDLE proc, const void *at, void *out, SIZE_T n, SIZE_T *got) {
    (void)proc;
    BOOL ok = g_pv && g_pv->memory.read((uintptr_t)at, out, n);
    if (got) *got = ok ? n : 0;
    return ok;
}

BOOL WriteProcessMemory(HANDLE proc, void *at, const void *in, SIZE_T n, SIZE_T *put) {
    (void)proc;
    BOOL ok = g_pv && g_pv->memory.write((uintptr_t)at, in, n);
    if (put) *put = ok ? n : 0;
    return ok;
}

BOOL FlushInstructionCache(HANDLE proc, const void *p, SIZE_T n) {
    (void)proc;
    __builtin___clear_cache((char *)p, (char *)p + n);
    return TRUE;
}

/* --- Input --- */

short GetAsyncKeyState(int vk) {
    if (!g_pv || vk <= 0 || vk > 255) return 0;
    return g_pv->input.is_key_down((uint8_t)vk) ? (short)0x8000 : 0;
}

HWND GetForegroundWindow(void) { return g_pv && g_pv->input.window_focused() ? (HWND)1 : NULL; }
DWORD GetWindowThreadProcessId(HWND w, DWORD *pid) {
    if (pid) *pid = w ? (DWORD)getpid() : 0;
    return w ? (DWORD)getpid() : 0;
}

/* --- Files --- */

static HANDLE open_path(const char *p, DWORD access, DWORD disposition) {
    int flags = O_CLOEXEC;
    int rd = (access & GENERIC_READ) != 0, wr = (access & (GENERIC_WRITE | FILE_APPEND_DATA)) != 0;
    flags |= rd && wr ? O_RDWR : wr ? O_WRONLY : O_RDONLY;
    if (access & FILE_APPEND_DATA && !(access & GENERIC_WRITE)) flags |= O_APPEND;
    switch (disposition) {
    case CREATE_NEW: flags |= O_CREAT | O_EXCL; break;
    case CREATE_ALWAYS: flags |= O_CREAT | O_TRUNC; break;
    case OPEN_ALWAYS: flags |= O_CREAT; break;
    case TRUNCATE_EXISTING: flags |= O_TRUNC; break;
    default: break;
    }
    int fd = open(p, flags, 0644);
    if (fd < 0) {
        set_errno_error();
        return INVALID_HANDLE_VALUE;
    }
    pv_handle *h = calloc(1, sizeof *h);
    if (!h) return close(fd), INVALID_HANDLE_VALUE;
    h->kind = H_FILE;
    h->fd = fd;
    return h;
}

HANDLE CreateFileW(const wchar_t *path, DWORD access, DWORD share, void *sec, DWORD disposition, DWORD flags,
                   HANDLE tmpl) {
    (void)share, (void)sec, (void)flags, (void)tmpl;
    char p[4 * MAX_PATH];
    return open_path(pv_path_utf8(path, p, sizeof p), access, disposition);
}

HANDLE CreateFileA(const char *path, DWORD access, DWORD share, void *sec, DWORD disposition, DWORD flags,
                   HANDLE tmpl) {
    (void)share, (void)sec, (void)flags, (void)tmpl;
    char p[4 * MAX_PATH];
    size_t i = 0;
    for (; path[i] && i + 1 < sizeof p; i++) p[i] = path[i] == '\\' ? '/' : path[i];
    p[i] = 0;
    return open_path(p, access, disposition);
}

static int fd_of(HANDLE f) {
    pv_handle *h = f;
    return h && f != INVALID_HANDLE_VALUE && h->kind == H_FILE ? h->fd : -1;
}

BOOL ReadFile(HANDLE f, void *buf, DWORD n, DWORD *got, void *ov) {
    (void)ov;
    ssize_t r;
    do r = read(fd_of(f), buf, n);
    while (r < 0 && errno == EINTR);
    if (got) *got = r > 0 ? (DWORD)r : 0;
    return r >= 0;
}

BOOL WriteFile(HANDLE f, const void *buf, DWORD n, DWORD *put, void *ov) {
    (void)ov;
    size_t done = 0;
    while (done < n) {
        ssize_t r = write(fd_of(f), (const char *)buf + done, n - done);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        done += (size_t)r;
    }
    if (put) *put = (DWORD)done;
    return done == n;
}

DWORD GetFileSize(HANDLE f, DWORD *high) {
    struct stat st;
    if (fstat(fd_of(f), &st)) return INVALID_FILE_SIZE;
    if (high) *high = (DWORD)((uint64_t)st.st_size >> 32);
    return (DWORD)st.st_size;
}

BOOL GetFileSizeEx(HANDLE f, LARGE_INTEGER *out) {
    struct stat st;
    if (fstat(fd_of(f), &st)) return FALSE;
    out->QuadPart = st.st_size;
    return TRUE;
}

BOOL SetFilePointerEx(HANDLE f, LARGE_INTEGER to, LARGE_INTEGER *now, DWORD how) {
    off_t r = lseek(fd_of(f), to.QuadPart, how == FILE_END ? SEEK_END : how == FILE_CURRENT ? SEEK_CUR : SEEK_SET);
    if (r < 0) return FALSE;
    if (now) now->QuadPart = r;
    return TRUE;
}

BOOL FlushFileBuffers(HANDLE f) { return fsync(fd_of(f)) == 0; }

BOOL DeleteFileW(const wchar_t *path) {
    char p[4 * MAX_PATH];
    if (unlink(pv_path_utf8(path, p, sizeof p))) return set_errno_error(), FALSE;
    return TRUE;
}

BOOL MoveFileExW(const wchar_t *from, const wchar_t *to, DWORD flags) {
    char a[4 * MAX_PATH], b[4 * MAX_PATH];
    pv_path_utf8(from, a, sizeof a);
    pv_path_utf8(to, b, sizeof b);
    if (!(flags & MOVEFILE_REPLACE_EXISTING) && access(b, F_OK) == 0) return SetLastError(ERROR_ACCESS_DENIED), FALSE;
    if (rename(a, b)) return set_errno_error(), FALSE;
    return TRUE;
}

BOOL CopyFileW(const wchar_t *from, const wchar_t *to, BOOL fail_if_exists) {
    char a[4 * MAX_PATH], b[4 * MAX_PATH];
    pv_path_utf8(from, a, sizeof a);
    pv_path_utf8(to, b, sizeof b);
    int in = open(a, O_RDONLY | O_CLOEXEC);
    if (in < 0) return set_errno_error(), FALSE;
    int out = open(b, O_WRONLY | O_CREAT | O_CLOEXEC | (fail_if_exists ? O_EXCL : O_TRUNC), 0644);
    if (out < 0) return close(in), set_errno_error(), FALSE;
    char buf[65536];
    ssize_t r;
    BOOL ok = TRUE;
    while ((r = read(in, buf, sizeof buf)) > 0)
        if (write(out, buf, (size_t)r) != r) {
            ok = FALSE;
            break;
        }
    if (r < 0) ok = FALSE;
    close(in);
    close(out);
    return ok;
}

BOOL CreateDirectoryW(const wchar_t *path, void *sec) {
    (void)sec;
    char p[4 * MAX_PATH];
    if (mkdir(pv_path_utf8(path, p, sizeof p), 0755)) return set_errno_error(), FALSE;
    return TRUE;
}

DWORD GetFileAttributesW(const wchar_t *path) {
    char p[4 * MAX_PATH];
    struct stat st;
    if (stat(pv_path_utf8(path, p, sizeof p), &st)) return set_errno_error(), INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

DWORD GetTempPathW(DWORD n, wchar_t *out) {
    const char *t = getenv("TMPDIR");
    if (!t || !*t) t = "/tmp";
    wchar_t w[MAX_PATH];
    int k = MultiByteToWideChar(CP_UTF8, 0, t, -1, w, MAX_PATH - 1);
    if (k <= 0) return 0;
    size_t len = wcslen(w);
    if (len && w[len - 1] != L'/') w[len++] = L'/', w[len] = 0;
    if (len + 1 > n) return (DWORD)(len + 1);
    wmemcpy(out, w, len + 1);
    return (DWORD)len;
}

static BOOL find_next(pv_handle *h, WIN32_FIND_DATAW *out) {
    struct dirent *e;
    while ((e = readdir(h->dir))) {
        if (fnmatch(h->pattern, e->d_name, FNM_CASEFOLD)) continue;
        MultiByteToWideChar(CP_UTF8, 0, e->d_name, -1, out->cFileName, 260);
        out->cFileName[259] = 0;
        char full[8 * MAX_PATH];
        snprintf(full, sizeof full, "%s/%s", h->dir_path, e->d_name);
        struct stat st;
        out->dwFileAttributes = !stat(full, &st) && S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
        return TRUE;
    }
    return FALSE;
}

HANDLE FindFirstFileW(const wchar_t *pattern, WIN32_FIND_DATAW *out) {
    char p[4 * MAX_PATH];
    pv_path_utf8(pattern, p, sizeof p);
    char *slash = strrchr(p, '/');
    pv_handle *h = calloc(1, sizeof *h);
    if (!h) return INVALID_HANDLE_VALUE;
    if (slash) {
        *slash = 0;
        snprintf(h->dir_path, sizeof h->dir_path, "%s", *p ? p : "/");
        snprintf(h->pattern, sizeof h->pattern, "%s", slash + 1);
    } else {
        snprintf(h->dir_path, sizeof h->dir_path, ".");
        snprintf(h->pattern, sizeof h->pattern, "%s", p);
    }
    h->kind = H_FIND;
    h->dir = opendir(h->dir_path);
    if (!h->dir || !find_next(h, out)) {
        if (h->dir) closedir(h->dir);
        free(h);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return h;
}

BOOL FindNextFileW(HANDLE f, WIN32_FIND_DATAW *out) {
    pv_handle *h = f;
    return h && h->kind == H_FIND && find_next(h, out);
}

BOOL FindClose(HANDLE f) {
    pv_handle *h = f;
    if (!h || h->kind != H_FIND) return FALSE;
    closedir(h->dir);
    free(h);
    return TRUE;
}
