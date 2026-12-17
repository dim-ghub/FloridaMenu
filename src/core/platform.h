/* What differs between the Windows DLL (larp, VIctory) and the native PengVIn mod.
 * Included in every unit by the build (/FI or -include). */
#pragma once
#include <stdint.h>

#ifdef FLORIDA_PENGVIN
/* Calls into the title, and our functions the title calls, use the Win64 convention. */
#define TITLE_ABI __attribute__((ms_abi))
/* PV_TRY / PV_EXCEPT / PV_END are in platform/pengvin/include/windows.h. */
#else
#define TITLE_ABI
#define PV_TRY __try
#define PV_EXCEPT(filter) __except (filter)
#define PV_END
#endif

/* The title's TLS block for this thread (gs:[0x58][title index]), or 0. */
uintptr_t plat_title_tls_block(void);
