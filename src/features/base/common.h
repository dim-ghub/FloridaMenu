/* Shared types and cross-module helper declarations for standalone feature units. */
#ifndef FLORIDA_FEATURES_COMMON_H
#define FLORIDA_FEATURES_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include "core/natives.h"
#include "ui/menu.h"
#include "features/base/pages.h"

typedef struct vec3 {
    float x, y, z;
} vec3;

typedef struct {
    uintptr_t base;
    uint32_t stride, count;
    uint8_t pad[0x18];
    uintptr_t flags;
    uint32_t mask;
} ep_hdr;

typedef struct {
    uintptr_t at;
    uint32_t id;
    vec3 p;
} ep_ent;

/* Safe process memory read helper (defined in base/common.c). */
int mem_read(uintptr_t at, void *out, size_t n);

/* Core entity / player / vehicle helpers (defined in base/common.c). */
vec3 coords_of(nat_ref e);
void put_at(nat_ref e, vec3 p);
void set_velocity(nat_ref e, vec3 v3);
float entity_heading(nat_ref e);
int exists(nat_ref e);
int same(nat_ref a, nat_ref b);
nat_ref my_vehicle(nat_ref ped);
uint64_t model_of(nat_ref e);
int nearby(nat_ref ped, int vehicles, nat_ref *out, int cap);

/* Entity pool helpers (defined in world/world.c). */
int ep_header(ep_hdr *h);
int ep_slot(const ep_hdr *h, uint32_t i, uint32_t flag, int type, ep_ent *e);

#endif /* FLORIDA_FEATURES_COMMON_H */
