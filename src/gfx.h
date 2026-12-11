/* Scaleform GFx 4 (AS3) as the game builds it, called through the game's own
 * functions. Addresses and layouts: docs/DEV_NOTES.md.
 *
 * Every call takes the AS3 MovieRoot ("root" below; MovieImpl+0x18) and must
 * run on the thread advancing that movie (from the Advance hook).
 */
#pragma once
#include <stdint.h>
#include <stddef.h>

/* GFx::Value, 0x30 bytes. */
typedef struct gfx_value {
    uint64_t link[2]; /* the game initializes these to all ones */
    void *iface;      /* Value::ObjectInterface */
    uint32_t type;    /* GFX_* | GFX_MANAGED */
    uint32_t pad;
    union {
        double n;
        int64_t i;
        uint32_t u;
        uint8_t b;
        const char *s;
        void *p;
    } data;
    uint64_t aux;
} gfx_value;

enum {
    GFX_UNDEFINED = 0,
    GFX_NULL = 1,
    GFX_BOOL = 2,
    GFX_INT = 3,
    GFX_UINT = 4,
    GFX_NUMBER = 5,
    GFX_STRING = 6,
    GFX_OBJECT = 8,
    GFX_ARRAY = 9,
    GFX_DISPLAY_OBJECT = 10,
    GFX_MANAGED = 0x40,
};

void gfx_init(uintptr_t image_base);

gfx_value gfx_undefined(void);
gfx_value gfx_number(double n);
gfx_value gfx_uint(uint32_t u);
gfx_value gfx_bool(int b);
gfx_value gfx_string(const char *s);

int gfx_get_variable(void *root, gfx_value *out, const char *path);
void gfx_create_object(void *root, gfx_value *out, const char *class_name, const gfx_value *args, unsigned nargs);
int gfx_get_member(void *root, const gfx_value *obj, const char *name, gfx_value *out);
int gfx_set_member(void *root, const gfx_value *obj, const char *name, const gfx_value *v);
int gfx_invoke(void *root, const gfx_value *obj, gfx_value *result, const char *method, const gfx_value *args,
               size_t nargs);
void gfx_release(gfx_value *v);

/* The movie's AS3 root (MovieImpl+0x18). */
static inline void *gfx_movie_root(void *movie) { return *(void **)((uint8_t *)movie + 0x18); }
