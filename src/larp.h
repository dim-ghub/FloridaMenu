/* Running under larp, which has no mod API (larp.c). */
#pragma once
#include <stdint.h>

/* From DllMain: starts the thread that finds the title and starts the menu
 * when no VIctory calls victory_mod_init. */
void larp_attach(void);
/* victory_mod_init was called by VIctory: larp.c stays out of the way. */
void larp_victory_called(void);
/* The title's TLS index (its slot in gs:[0x58]); 0 under VIctory. */
uint32_t larp_title_tls_index(void);
