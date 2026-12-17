/* The Win32 subset Florida uses, for the native Linux build that PengVIn loads as a mod.
 * Florida's own code stays System V; only calls into the title (and title calls into us) use
 * the Win64 convention, through TITLE_ABI (core/platform.h). The implementations are in
 * platform/pengvin/win32.c. */
#pragma once
#ifndef FLORIDA_PENGVIN
#error "this windows.h is only for the PengVIn build"
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <pthread.h>
#include "core/platform.h"

/* --- MSVC spellings --- */
#define __declspec(x) __declspec_##x
#define __declspec_align(n) __attribute__((aligned(n)))
#define __declspec_thread __thread
#define __declspec_dllexport __attribute__((visibility("default")))
#define __declspec_noinline __attribute__((noinline))
#define __forceinline inline __attribute__((always_inline))
#define __fastcall __attribute__((ms_abi))
#define WINAPI
#define CALLBACK
#define APIENTRY
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

/* --- Types (Win64 sizes: LONG and DWORD are 32-bit) --- */
typedef int BOOL;
typedef uint8_t BYTE;
typedef uint8_t BOOLEAN;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef int64_t LONG64;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef uint64_t ULONG64;
typedef uint64_t DWORD64;
typedef uintptr_t ULONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef intptr_t LONG_PTR;
typedef size_t SIZE_T;
typedef unsigned int UINT;
typedef int INT;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef void *HANDLE;
typedef void *HMODULE;
typedef void *HINSTANCE;
typedef void *HWND;
typedef void *HRSRC;
typedef void *HGLOBAL;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef wchar_t *LPWSTR;
typedef const wchar_t *LPCWSTR;
typedef DWORD *LPDWORD;
typedef void *PVOID;

typedef union _LARGE_INTEGER {
    struct {
        DWORD LowPart;
        LONG HighPart;
    };
    LONGLONG QuadPart;
} LARGE_INTEGER;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct _SYSTEMTIME {
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME;

typedef struct _SYSTEM_INFO {
    DWORD dwPageSize;
    DWORD dwAllocationGranularity;
    DWORD dwNumberOfProcessors;
} SYSTEM_INFO;

typedef struct _MEMORY_BASIC_INFORMATION {
    PVOID BaseAddress;
    PVOID AllocationBase;
    DWORD AllocationProtect;
    SIZE_T RegionSize;
    DWORD State;
    DWORD Protect;
    DWORD Type;
} MEMORY_BASIC_INFORMATION;

typedef struct _WIN32_FIND_DATAW {
    DWORD dwFileAttributes;
    wchar_t cFileName[260];
} WIN32_FIND_DATAW;

/* Zero-initialised pthread_rwlock_t is PTHREAD_RWLOCK_INITIALIZER on glibc. */
typedef pthread_rwlock_t SRWLOCK;
#define SRWLOCK_INIT PTHREAD_RWLOCK_INITIALIZER

/* --- Structured exceptions: PV_TRY in core/platform.h fills these --- */
#define EXCEPTION_MAXIMUM_PARAMETERS 15
typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[EXCEPTION_MAXIMUM_PARAMETERS];
} EXCEPTION_RECORD;
typedef struct _EXCEPTION_POINTERS {
    EXCEPTION_RECORD *ExceptionRecord;
    void *ContextRecord;
} EXCEPTION_POINTERS;
#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005u
#define EXCEPTION_IN_PAGE_ERROR 0xC0000006u

/* PV_TRY { body } PV_EXCEPT(filter) { handler } PV_END
 * A fault (SIGSEGV/SIGBUS) in the body, in our code, libc or the title, jumps to the handler.
 * The filter is evaluated but the handler always runs (every filter here executes it).
 * As with any setjmp, a local changed in the body and read in the handler must be volatile. */
#include <setjmp.h>
typedef struct pv_guard {
    sigjmp_buf jb;
    struct pv_guard *prev;
    volatile int armed;
    int popped;
    EXCEPTION_RECORD rec;
    EXCEPTION_POINTERS ptrs;
} pv_guard;
void pv_guard_push(pv_guard *g);
void pv_guard_cleanup(pv_guard *g);
void pv_guard_caught(pv_guard *g);
#define PV_TRY                                                                                                    \
    {                                                                                                             \
        pv_guard _pvg __attribute__((cleanup(pv_guard_cleanup)));                                                 \
        pv_guard_push(&_pvg);                                                                                     \
        if (sigsetjmp(_pvg.jb, 0) == 0)
#define PV_EXCEPT(filter) else if ((pv_guard_caught(&_pvg), (filter)) || 1)
#define PV_END }
#define GetExceptionInformation() (&_pvg.ptrs)
#define GetExceptionCode() (_pvg.rec.ExceptionCode)

/* --- PE image structures (read from the title image) --- */
#define IMAGE_DOS_SIGNATURE 0x5A4D
#define IMAGE_NT_SIGNATURE 0x00004550
#define IMAGE_NUMBEROF_DIRECTORY_ENTRIES 16
#define IMAGE_DIRECTORY_ENTRY_EXPORT 0
#define IMAGE_DIRECTORY_ENTRY_IMPORT 1
#define IMAGE_DIRECTORY_ENTRY_EXCEPTION 3
#define IMAGE_DIRECTORY_ENTRY_TLS 9
#define IMAGE_SCN_MEM_EXECUTE 0x20000000u
typedef struct _IMAGE_DOS_HEADER {
    WORD e_magic, e_cblp, e_cp, e_crlc, e_cparhdr, e_minalloc, e_maxalloc, e_ss, e_sp, e_csum, e_ip, e_cs, e_lfarlc,
        e_ovno, e_res[4], e_oemid, e_oeminfo, e_res2[10];
    LONG e_lfanew;
} IMAGE_DOS_HEADER;
typedef struct _IMAGE_FILE_HEADER {
    WORD Machine;
    WORD NumberOfSections;
    DWORD TimeDateStamp;
    DWORD PointerToSymbolTable;
    DWORD NumberOfSymbols;
    WORD SizeOfOptionalHeader;
    WORD Characteristics;
} IMAGE_FILE_HEADER;
typedef struct _IMAGE_DATA_DIRECTORY {
    DWORD VirtualAddress;
    DWORD Size;
} IMAGE_DATA_DIRECTORY;
typedef struct _IMAGE_OPTIONAL_HEADER64 {
    WORD Magic;
    BYTE MajorLinkerVersion, MinorLinkerVersion;
    DWORD SizeOfCode, SizeOfInitializedData, SizeOfUninitializedData, AddressOfEntryPoint, BaseOfCode;
    ULONGLONG ImageBase;
    DWORD SectionAlignment, FileAlignment;
    WORD MajorOperatingSystemVersion, MinorOperatingSystemVersion, MajorImageVersion, MinorImageVersion,
        MajorSubsystemVersion, MinorSubsystemVersion;
    DWORD Win32VersionValue, SizeOfImage, SizeOfHeaders, CheckSum;
    WORD Subsystem, DllCharacteristics;
    ULONGLONG SizeOfStackReserve, SizeOfStackCommit, SizeOfHeapReserve, SizeOfHeapCommit;
    DWORD LoaderFlags, NumberOfRvaAndSizes;
    IMAGE_DATA_DIRECTORY DataDirectory[IMAGE_NUMBEROF_DIRECTORY_ENTRIES];
} IMAGE_OPTIONAL_HEADER64;
typedef struct _IMAGE_NT_HEADERS64 {
    DWORD Signature;
    IMAGE_FILE_HEADER FileHeader;
    IMAGE_OPTIONAL_HEADER64 OptionalHeader;
} IMAGE_NT_HEADERS64;
typedef struct _IMAGE_SECTION_HEADER {
    BYTE Name[8];
    union {
        DWORD PhysicalAddress;
        DWORD VirtualSize;
    } Misc;
    DWORD VirtualAddress, SizeOfRawData, PointerToRawData, PointerToRelocations, PointerToLinenumbers;
    WORD NumberOfRelocations, NumberOfLinenumbers;
    DWORD Characteristics;
} IMAGE_SECTION_HEADER;
#define IMAGE_FIRST_SECTION(nt)                                                                                   \
    ((IMAGE_SECTION_HEADER *)((uintptr_t)(nt) + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) +                  \
                              (nt)->FileHeader.SizeOfOptionalHeader))
typedef struct _RUNTIME_FUNCTION {
    DWORD BeginAddress;
    DWORD EndAddress;
    DWORD UnwindData;
} RUNTIME_FUNCTION;

/* --- Constants --- */
#define MAX_PATH 260
#define _TRUNCATE ((size_t)-1)
#define INFINITE 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_APPEND_DATA 0x0004
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_COPY_ALLOWED 2
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define CP_UTF8 65001
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define MEM_FREE 0x10000
#define MEM_PRIVATE 0x20000
#define MEM_IMAGE 0x1000000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE 0x10
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_EXECUTE_WRITECOPY 0x80
#define PAGE_GUARD 0x100
#define PAGE_NOCACHE 0x200
#define PAGE_WRITECOMBINE 0x400
#define THREAD_PRIORITY_BELOW_NORMAL (-1)

#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_NUMPAD0 0x60
#define VK_NUMPAD1 0x61
#define VK_NUMPAD2 0x62
#define VK_NUMPAD3 0x63
#define VK_NUMPAD4 0x64
#define VK_NUMPAD5 0x65
#define VK_NUMPAD6 0x66
#define VK_NUMPAD7 0x67
#define VK_NUMPAD8 0x68
#define VK_NUMPAD9 0x69
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL 0x6E
#define VK_DIVIDE 0x6F
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5
#define VK_OEM_1 0xBA
#define VK_OEM_PLUS 0xBB
#define VK_OEM_COMMA 0xBC
#define VK_OEM_MINUS 0xBD
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_2 0xBF
#define VK_OEM_3 0xC0
#define VK_OEM_4 0xDB
#define VK_OEM_5 0xDC
#define VK_OEM_6 0xDD
#define VK_OEM_7 0xDE

/* --- Interlocked (compiler builtins, sequentially consistent like the Win32 calls) --- */
static inline LONG InterlockedExchange(volatile LONG *p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline LONG64 InterlockedExchange64(volatile LONG64 *p, LONG64 v) {
    return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST);
}
static inline LONG InterlockedCompareExchange(volatile LONG *p, LONG v, LONG cmp) {
    __atomic_compare_exchange_n(p, &cmp, v, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}
static inline void *InterlockedCompareExchangePointer(void *volatile *p, void *v, void *cmp) {
    __atomic_compare_exchange_n(p, &cmp, v, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}
static inline void *InterlockedExchangePointer(void *volatile *p, void *v) {
    return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST);
}
static inline LONG InterlockedIncrement(volatile LONG *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedDecrement(volatile LONG *p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedExchangeAdd(volatile LONG *p, LONG v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedOr(volatile LONG *p, LONG v) { return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedAnd(volatile LONG *p, LONG v) { return __atomic_fetch_and(p, v, __ATOMIC_SEQ_CST); }
#define MemoryBarrier() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define YieldProcessor() __builtin_ia32_pause()
#define _ReadWriteBarrier() __atomic_signal_fence(__ATOMIC_SEQ_CST)


/* --- Locks --- */
static inline void InitializeSRWLock(SRWLOCK *l) { pthread_rwlock_init(l, NULL); }
static inline void AcquireSRWLockExclusive(SRWLOCK *l) { pthread_rwlock_wrlock(l); }
static inline void ReleaseSRWLockExclusive(SRWLOCK *l) { pthread_rwlock_unlock(l); }
static inline void AcquireSRWLockShared(SRWLOCK *l) { pthread_rwlock_rdlock(l); }
static inline void ReleaseSRWLockShared(SRWLOCK *l) { pthread_rwlock_unlock(l); }
static inline BOOL TryAcquireSRWLockExclusive(SRWLOCK *l) { return pthread_rwlock_trywrlock(l) == 0; }

/* --- Time, threads, process --- */
ULONGLONG GetTickCount64(void);
DWORD GetTickCount(void);
BOOL QueryPerformanceCounter(LARGE_INTEGER *out);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *out);
void GetLocalTime(SYSTEMTIME *out);
void GetSystemTimeAsFileTime(FILETIME *out);
void Sleep(DWORD ms);
BOOL SwitchToThread(void);
typedef DWORD (*LPTHREAD_START_ROUTINE)(void *);
HANDLE CreateThread(void *attrs, SIZE_T stack, LPTHREAD_START_ROUTINE fn, void *arg, DWORD flags, DWORD *tid);
BOOL CloseHandle(HANDLE h);
DWORD GetCurrentThreadId(void);
DWORD GetCurrentProcessId(void);
#define GetCurrentProcess() ((HANDLE)(intptr_t)-1)
#define GetCurrentThread() ((HANDLE)(intptr_t)-2)
BOOL SetThreadPriority(HANDLE t, int prio);
DWORD GetLastError(void);
void SetLastError(DWORD e);
DWORD GetEnvironmentVariableA(const char *name, char *buf, DWORD size);
void OutputDebugStringA(const char *s);
void GetSystemInfo(SYSTEM_INFO *out);

/* --- Memory --- */
HANDLE GetProcessHeap(void);
void *HeapAlloc(HANDLE heap, DWORD flags, SIZE_T n);
void *HeapReAlloc(HANDLE heap, DWORD flags, void *p, SIZE_T n);
BOOL HeapFree(HANDLE heap, DWORD flags, void *p);
#define HEAP_ZERO_MEMORY 0x8
void *VirtualAlloc(void *at, SIZE_T n, DWORD type, DWORD protect);
BOOL VirtualFree(void *p, SIZE_T n, DWORD type);
BOOL VirtualProtect(void *p, SIZE_T n, DWORD protect, DWORD *old);
SIZE_T VirtualQuery(const void *p, MEMORY_BASIC_INFORMATION *out, SIZE_T n);
BOOL ReadProcessMemory(HANDLE proc, const void *at, void *out, SIZE_T n, SIZE_T *got);
BOOL WriteProcessMemory(HANDLE proc, void *at, const void *in, SIZE_T n, SIZE_T *put);
BOOL FlushInstructionCache(HANDLE proc, const void *p, SIZE_T n);

/* --- Input --- */
short GetAsyncKeyState(int vk);
HWND GetForegroundWindow(void);
DWORD GetWindowThreadProcessId(HWND w, DWORD *pid);

/* --- Files (wide paths are UTF-32 here; '\\' is taken as '/') --- */
HANDLE CreateFileW(const wchar_t *path, DWORD access, DWORD share, void *sec, DWORD disposition, DWORD flags,
                   HANDLE tmpl);
HANDLE CreateFileA(const char *path, DWORD access, DWORD share, void *sec, DWORD disposition, DWORD flags,
                   HANDLE tmpl);
BOOL ReadFile(HANDLE f, void *buf, DWORD n, DWORD *got, void *ov);
BOOL WriteFile(HANDLE f, const void *buf, DWORD n, DWORD *put, void *ov);
DWORD GetFileSize(HANDLE f, DWORD *high);
BOOL GetFileSizeEx(HANDLE f, LARGE_INTEGER *out);
BOOL SetFilePointerEx(HANDLE f, LARGE_INTEGER to, LARGE_INTEGER *now, DWORD how);
BOOL FlushFileBuffers(HANDLE f);
BOOL DeleteFileW(const wchar_t *path);
BOOL MoveFileExW(const wchar_t *from, const wchar_t *to, DWORD flags);
BOOL CopyFileW(const wchar_t *from, const wchar_t *to, BOOL fail_if_exists);
BOOL CreateDirectoryW(const wchar_t *path, void *sec);
DWORD GetFileAttributesW(const wchar_t *path);
DWORD GetTempPathW(DWORD n, wchar_t *out);
HANDLE FindFirstFileW(const wchar_t *pattern, WIN32_FIND_DATAW *out);
BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW *out);
BOOL FindClose(HANDLE h);
int WideCharToMultiByte(UINT cp, DWORD flags, const wchar_t *in, int n, char *out, int cap, const char *def,
                        BOOL *used);
int MultiByteToWideChar(UINT cp, DWORD flags, const char *in, int n, wchar_t *out, int cap);

/* --- MSVC CRT --- */
int _snprintf_s(char *buf, size_t size, size_t count, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
int _vsnprintf_s(char *buf, size_t size, size_t count, const char *fmt, va_list ap);
int sprintf_s(char *buf, size_t size, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int vsprintf_s(char *buf, size_t size, const char *fmt, va_list ap);
int _snwprintf_s(wchar_t *buf, size_t size, size_t count, const wchar_t *fmt, ...);
int strcpy_s(char *dst, size_t size, const char *src);
int strncpy_s(char *dst, size_t size, const char *src, size_t count);
int strcat_s(char *dst, size_t size, const char *src);
int wcscpy_s(wchar_t *dst, size_t size, const wchar_t *src);
int wcsncpy_s(wchar_t *dst, size_t size, const wchar_t *src, size_t count);
int wcscat_s(wchar_t *dst, size_t size, const wchar_t *src);
int _wcsicmp(const wchar_t *a, const wchar_t *b);
int _stricmp(const char *a, const char *b);
int _strnicmp(const char *a, const char *b, size_t n);
unsigned long long _strtoui64(const char *s, char **end, int base);
long long _strtoi64(const char *s, char **end, int base);
int _wfopen_s(FILE **out, const wchar_t *path, const wchar_t *mode);
FILE *_wfopen(const wchar_t *path, const wchar_t *mode);
int fopen_s(FILE **out, const char *path, const char *mode);
int strncat_s(char *dst, size_t size, const char *src, size_t count);
#define strtok_s strtok_r
/* Florida's sscanf_s calls pass sizes after %s/%c buffers only in anim.c, which has its own path. */
#define sscanf_s sscanf
#define GET_MODULE_HANDLE_EX_FLAG_PIN 1
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
/* Florida's own module: the base of this library (dladdr). */
BOOL GetModuleHandleExA(DWORD flags, const char *name, HMODULE *out);
BOOL GetModuleHandleExW(DWORD flags, const wchar_t *name, HMODULE *out);
/* Florida's files live in the mod's data folder: this names <data dir>/florida.so. */
DWORD GetModuleFileNameW(HMODULE m, wchar_t *out, DWORD n);
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#define _stricmp_l(a, b, l) _stricmp(a, b)
#define _byteswap_ulong(x) __builtin_bswap32(x)
#define _byteswap_uint64(x) __builtin_bswap64(x)
#define _rotl(x, n) ((uint32_t)(((uint32_t)(x) << ((n) & 31)) | ((uint32_t)(x) >> ((32 - ((n) & 31)) & 31))))
#define _rotr(x, n) ((uint32_t)(((uint32_t)(x) >> ((n) & 31)) | ((uint32_t)(x) << ((32 - ((n) & 31)) & 31))))
#define __debugbreak() __builtin_trap()

/* UTF-32 wide path to a UTF-8 POSIX path ('\\' becomes '/'). Returns out. */
char *pv_path_utf8(const wchar_t *in, char *out, size_t cap);
