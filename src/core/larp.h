#pragma once
#include <stdint.h>

/* Starts the larp fallback thread from DllMain. */
void larp_attach(void);
/* Disables the larp fallback when VIctory calls victory_mod_init. */
void larp_victory_called(void);
/* The title's TLS index (its slot in gs:[0x58]); 0 under VIctory, ~0u if unknown under larp. */
uint32_t larp_title_tls_index(void);
