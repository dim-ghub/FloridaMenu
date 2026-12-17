/* PengVIn native mod glue: the host table and the pieces of the platform layer other units use. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "pengvin_mod.h"

/* Set by pengvin_mod_entry; stays valid until shutdown returns. */
extern const pengvin_host_api_t *g_pv;

/* platform/pengvin/guard.c */
int pv_guard_install(uintptr_t title_base, size_t title_size);

/* platform/pengvin/win32.c: <data dir>/ as a wide string, with a trailing '/'. */
const wchar_t *pv_data_dir_w(void);
const char *pv_data_dir(void);
