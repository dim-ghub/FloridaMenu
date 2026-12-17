/* World door lock/unlock control (standalone feature module). */
#ifndef FLORIDA_FEATURES_DOORS_H
#define FLORIDA_FEATURES_DOORS_H

#include <stddef.h>
#include "core/natives.h"
#include "ui/menu.h"

int doors_event(nat_ref ped, const menu_event *e, char *note, size_t n);
void doors_tick(nat_ref ped, unsigned ticks);

#endif /* FLORIDA_FEATURES_DOORS_H */
