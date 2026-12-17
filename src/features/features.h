#pragma once
#include <stdint.h>

/* Verifies natives and hooks the script thread; rows stay inert on failure. */
void features_install(uintptr_t base);
/* One script tick; under PengVIn the host's tick callback calls it. */
void features_frame(void);
