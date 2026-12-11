#include <string.h>
#include "ui/gfx.h"
#include "core/game.h"
#include "core/log.h"

/* PS5 addresses: the menu's names for these (from the original PS5 menu). */
typedef uint8_t (*get_variable_fn)(void *root, gfx_value *out, const char *path);                 /* 0x91df110 */
typedef void (*create_object_fn)(void *root, gfx_value *out, const char *cls, const gfx_value *args,
                                 unsigned nargs);                                                     /* 0x214f9b0 */
typedef uint8_t (*get_member_fn)(void *root, void *data, const char *name, gfx_value *out);         /* 0x2149810 */
typedef uint8_t (*set_member_fn)(void *root, void *data, const char *name, const gfx_value *v);     /* 0x214c170 */
typedef uint8_t (*invoke_fn)(void *root, void *data, gfx_value *result, const char *name, const gfx_value *args,
                             size_t nargs);                                                           /* 0x21516d0 */
/* Scaleform::GFx::Value::ObjectInterface::ObjectRelease(Value *val, void *data).
 * Managed GFx::Values are linked into MovieImpl's intrusive doubly-linked list
 * via val->link[0..1]; every stack-allocated managed Value MUST be released
 * before its stack frame returns, or Scaleform will later unlink/link through
 * the stale stack address and corrupt worker thread stacks. */
#define RVA_OBJECT_RELEASE 0x00eaec00u
typedef void (*object_release_fn)(gfx_value *val, void *data);
static const uint8_t object_release_head[14] = {
    0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0xb8, 0x8f, 0x00, 0x00, 0x00, 0x23, 0x41, 0x18,
};

static get_variable_fn g_get_variable;
static create_object_fn g_create_object;
static get_member_fn g_get_member;
static set_member_fn g_set_member;
static invoke_fn g_invoke;
static object_release_fn g_object_release;

void gfx_init(uintptr_t image_base) {
    g_get_variable = GAME_CALL(get_variable_fn, 0x91df110);
    g_create_object = GAME_CALL(create_object_fn, 0x214f9b0);
    g_get_member = GAME_CALL(get_member_fn, 0x2149810);
    g_set_member = GAME_CALL(set_member_fn, 0x214c170);
    g_invoke = GAME_CALL(invoke_fn, 0x21516d0);
    if (image_base && memcmp((const void *)(image_base + RVA_OBJECT_RELEASE), object_release_head,
                             sizeof object_release_head) == 0) {
        g_object_release = (object_release_fn)(image_base + RVA_OBJECT_RELEASE);
    } else {
        log_printf("gfx: ObjectRelease not at rva 0x%x in this build", RVA_OBJECT_RELEASE);
    }
}

static gfx_value blank(uint32_t type) {
    gfx_value v;
    memset(&v, 0, sizeof v);
    v.link[0] = v.link[1] = ~0ull;
    v.type = type;
    return v;
}

gfx_value gfx_undefined(void) { return blank(GFX_UNDEFINED); }

gfx_value gfx_number(double n) {
    gfx_value v = blank(GFX_NUMBER);
    v.data.n = n;
    return v;
}

gfx_value gfx_uint(uint32_t u) {
    gfx_value v = blank(GFX_UINT);
    v.data.u = u;
    return v;
}

gfx_value gfx_bool(int b) {
    gfx_value v = blank(GFX_BOOL);
    v.data.b = (uint8_t)(b != 0);
    return v;
}

gfx_value gfx_string(const char *s) {
    gfx_value v = blank(GFX_STRING);
    v.data.s = s;
    return v;
}

int gfx_get_variable(void *root, gfx_value *out, const char *path) {
    *out = blank(GFX_UNDEFINED);
    return g_get_variable && g_get_variable(root, out, path);
}

void gfx_create_object(void *root, gfx_value *out, const char *class_name, const gfx_value *args, unsigned nargs) {
    *out = blank(GFX_UNDEFINED);
    if (g_create_object) g_create_object(root, out, class_name, args, nargs);
}

int gfx_get_member(void *root, const gfx_value *obj, const char *name, gfx_value *out) {
    *out = blank(GFX_UNDEFINED);
    return g_get_member && g_get_member(root, obj->data.p, name, out);
}

int gfx_set_member(void *root, const gfx_value *obj, const char *name, const gfx_value *v) {
    return g_set_member && g_set_member(root, obj->data.p, name, v);
}

int gfx_invoke(void *root, const gfx_value *obj, gfx_value *result, const char *method, const gfx_value *args,
               size_t nargs) {
    if (result) *result = blank(GFX_UNDEFINED);
    return g_invoke && g_invoke(root, obj->data.p, result, method, args, nargs);
}

void gfx_release(gfx_value *v) {
    if (!v) return;
    if ((v->type & GFX_MANAGED) && v->iface && g_object_release && v->link[0] && v->link[0] != ~0ull && v->link[1] &&
        v->link[1] != ~0ull) {
        g_object_release(v, v->data.p);
    }
    *v = blank(GFX_UNDEFINED);
}
