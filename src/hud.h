#pragma once
#include <stdint.h>

/* Hooks Scaleform's MovieImpl::Advance (see hud.c). */
int hud_install(uintptr_t base);
