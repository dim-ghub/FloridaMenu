#pragma once
void log_open(const wchar_t *dll_dir);
void log_printf(const char *fmt, ...);
/* The DLL's folder, with a trailing separator. */
const wchar_t *log_dir(void);
