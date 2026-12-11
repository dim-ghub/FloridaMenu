#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "core/log.h"

static HANDLE g_log = INVALID_HANDLE_VALUE;
static SRWLOCK g_lock = SRWLOCK_INIT;
static wchar_t g_dir[MAX_PATH];

const wchar_t *log_dir(void) { return g_dir; }

void log_open(const wchar_t *dll_dir) {
    wchar_t path[MAX_PATH];
    wcsncpy_s(g_dir, MAX_PATH, dll_dir, _TRUNCATE);
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida.log", dll_dir);
    /* Real play (not a test run, which sets LEONIDA_SETTINGS=0) keeps the
     * last five logs, leonida.1.log newest, for looking into crashes. */
    char env[8] = "";
    GetEnvironmentVariableA("LEONIDA_SETTINGS", env, sizeof env);
    if (strcmp(env, "0") != 0) {
        wchar_t from[MAX_PATH], to[MAX_PATH];
        for (int i = 4; i >= 1; i--) {
            _snwprintf_s(from, MAX_PATH, _TRUNCATE, L"%sleonida.%d.log", dll_dir, i);
            _snwprintf_s(to, MAX_PATH, _TRUNCATE, L"%sleonida.%d.log", dll_dir, i + 1);
            MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING);
        }
        _snwprintf_s(to, MAX_PATH, _TRUNCATE, L"%sleonida.1.log", dll_dir);
        MoveFileExW(path, to, MOVEFILE_REPLACE_EXISTING);
    }
    g_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
}

void log_printf(const char *fmt, ...) {
    char line[1024];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = _snprintf_s(line, sizeof line, _TRUNCATE, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute,
                        t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    int m = _vsnprintf_s(line + n, sizeof line - n - 1, _TRUNCATE, fmt, ap);
    va_end(ap);
    n = m < 0 ? (int)strlen(line) : n + m;
    line[n++] = '\n';
    AcquireSRWLockExclusive(&g_lock);
    if (g_log != INVALID_HANDLE_VALUE) {
        DWORD w;
        WriteFile(g_log, line, n, &w, NULL);
    }
    ReleaseSRWLockExclusive(&g_lock);
    line[n - 1] = 0;
    OutputDebugStringA(line);
}
