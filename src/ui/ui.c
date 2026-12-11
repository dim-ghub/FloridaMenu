/* Draws the menu on the HUD movie the way the PS5 menu does (art_00132b51 and
 * its helpers, with the default theme and style 0). Runs from the HUD's
 * Advance hook (its own thread).
 *
 * Coordinates are the HUD stage's (3840 x 2160; 1080p shows it at half size).
 * The PS5 numbers, by address in menu_embedded.elf:
 *   0x19fb58 x 2804, 0x19fb60 y 367, 0x19fb50 width 805 (top right)
 *   0x19fb78 header 173, 0x19fc08 sub-bar 64, 0x19fb70 first row 604,
 *   0x19fb80 row 64, 0x19fb88 footer 75, 0x19fb90 corner 18, 0x19fbb8 padding 18,
 *   0x19fbc0 right edge of row content 3591, 0x19fb98 icon 46, 0x19fb48 scale 1.15
 *   theme (0x199b90, FUN_0014f4ae): fonts $font25 title, $font26 link, $font30 text;
 *   palette 0 colours, see colour[] below.
 * Panels are horizontal gradients drawn as 3-unit stripes (FUN_0015ce45); the
 * header palms and alligator, the footer palms, the toggles, chevrons and
 * list arrows are game textures (img://dictionary/texture) in Loaders.
 *
 * Not done like the PS5 yet: the blurred backdrop behind the rows (a
 * screen-grab texture the PS5 menu makes; here a dark translucent fill), the
 * inline icons in labels (hearts around the footer text, main menu icons).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "core/game.h"
#include "ui/gfx.h"
#include "core/log.h"
#include "ui/menu.h"
#include "ui/ui.h"

/* The geometry above for the default layout; layout_apply() recomputes it
 * from Settings > Layout the way the PS5's FUN_00154c28 does (style 0). */
static double X = 2804.0, Y = 367.0, W = 805.0, HEADER_H = 173.0, SUB_H = 64.0, ROWS_Y = 604.0, ROW_H = 64.0,
              FOOTER_H = 75.0, CORNER = 18.0, PAD = 18.0, RIGHT = 3591.0, ICON = 46.0, SCALE = 1.15;
static ui_layout lay = UI_LAYOUT_DEFAULT;

#define SIZE(v) ((int)((v) * SCALE + 0.5))
#define ROW_Y(i) ((i) * ROW_H + ROWS_Y)

/* Default theme, palette 0 (FUN_0014f4ae). Alpha in percent. */
static const uint32_t colour[0x27] = {
    0x1E5BFF, 0x0A1A5E, 0x1E5BFF, 0x0A1A5E, 0x1E5BFF, 0x0A1A5E, 0x1E5BFF, 0x0A1A5E, 0x1E5BFF, 0x0A1A5E,
    0x1E5BFF, 0x0A1A5E, 0xFFFFFF, 0xFFFFFF, 0x0A1A5E, 0x1E5BFF, 0x0A1A5E, 0x1E5BFF, 0xFFFFFF, 0xFFFFFF,
    0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x0A0A0A, 0x0A0A0A, 0x143AAE,
    0x969696, 0xEDEDF0, 0x20202C, 0x143AAE, 0x143AAE, 0x70707A, 0xE6E6E6, 0xFFFFFF, 0xFFFFFF,
};
enum {
    C_HEADER = 0,    /* 0 -> 1 */
    C_SUB = 2,       /* 2 -> 3 */
    C_FOOTER = 4,    /* 4 -> 5 */
    C_HIGHLIGHT = 6, /* 6 -> 7 */
    C_SECTION = 8,   /* 8 -> 9, the lines beside a section heading */
    C_ALLIGATOR = 0xe,
    C_PALMS = 0xf,
    C_FOOTER_LEFT = 0x10,
    C_FOOTER_RIGHT = 0x11,
    C_TOGGLE_ON = 0x22,
    C_TOGGLE_OFF = 0x23,
    C_ARROWS = 0x24,
};

#define FONT_TITLE "$font25"
#define FONT_LINK "$font26"
#define FONT_TEXT "$font30"

/* Textures (FUN_00155a7e's table at 0x19d318, FUN_00156554's at 0x19d340). */
enum { T_TOGGLE, T_CHEVRON, T_ALLIGATOR, T_PALMS, T_ARROW, T_COUNT };
static const struct {
    const char *url;
    double w, h; /* size the PS5 menu scales from */
} tex[T_COUNT] = {
    [T_TOGGLE] = {"img://8486224716504694811/-2089682202", 64, 32},
    [T_CHEVRON] = {"img://8486224716504694811/59257064", 32, 64},
    [T_ALLIGATOR] = {"img://-7516685272691561867/-1686559392", 2048, 1024},
    [T_PALMS] = {"img://-7516685272691561867/65683156", 2048, 1024},
    [T_ARROW] = {"img://8486224716504694811/-745006630", 1, 1},
};

typedef struct image {
    gfx_value loader;
    int tex;
    int ready; /* width seen > 0 */
} image;

static int built, failed;
static void *root;
static gfx_value stage, panel;
static gfx_value requests[T_COUNT];
static gfx_value rows_bg, rows_bg_g;
static gfx_value header, header_g, header_mask, header_mask_g;
static gfx_value art, art_mask, art_mask_g;
static gfx_value footer, footer_g, footer_mask, footer_mask_g;
static gfx_value highlight, highlight_g;
static gfx_value lines, lines_g;
static gfx_value scrollbar, scrollbar_g;
static gfx_value preview, preview_g, preview_name_tf, preview_info_tf;
/* Side panel texture (pages 0x07 / 0x09 / 0x0a, menu_set_preview_text). */
static gfx_value pvimg, pvimg_req;
static int pvimg_built, pvimg_ready, pvimg_have_req;
static char pvimg_url[64];
static gfx_value title_tf, link_tf, left_tf, page_tf, counter_tf, footer_tf;
static gfx_value label_tf[MENU_VISIBLE], value_tf[MENU_VISIBLE];
static image alligator, palms, footer_left, footer_right;
static image toggle_img[MENU_VISIBLE], chevron_img[MENU_VISIBLE], arrow_r[MENU_VISIBLE], arrow_l[MENU_VISIBLE];
static image *images[8 + 4 * MENU_VISIBLE];
static int image_count;
static unsigned have_version, frame;
static menu_view view;
static gfx_value esp_shape, esp_g, esp_tf[UI_ESP_LABELS];
static int esp_built;

/* ---- Scaleform helpers ---- */

static int is_object(const gfx_value *v) {
    unsigned t = v->type & 0x0f;
    return t == GFX_OBJECT || t == GFX_DISPLAY_OBJECT;
}

static void set_num(const gfx_value *o, const char *name, double n) {
    gfx_value v = gfx_number(n);
    gfx_set_member(root, o, name, &v);
}

static void set_bool(const gfx_value *o, const char *name, int b) {
    gfx_value v = gfx_bool(b);
    gfx_set_member(root, o, name, &v);
}

static double get_num(const gfx_value *o, const char *name) {
    gfx_value v;
    double out = 0;
    if (gfx_get_member(root, o, name, &v)) {
        switch (v.type & 0x0f) {
        case GFX_NUMBER:
            out = v.data.n;
            break;
        case GFX_INT:
            out = (double)(int32_t)v.data.i;
            break;
        case GFX_UINT:
            out = (double)v.data.u;
            break;
        }
    }
    gfx_release(&v);
    return out;
}

static int make(gfx_value *out, const char *cls, const gfx_value *args, unsigned nargs, const gfx_value *parent) {
    gfx_create_object(root, out, cls, args, nargs);
    if (!is_object(out)) {
        log_printf("ui: CreateObject(%s) gave type 0x%x", cls, out->type);
        return 0;
    }
    return !parent || gfx_invoke(root, parent, NULL, "addChild", out, 1);
}

static int make_shape(gfx_value *shape, gfx_value *g, const gfx_value *parent) {
    return make(shape, "flash.display.Shape", NULL, 0, parent) && gfx_get_member(root, shape, "graphics", g);
}

static void clear(const gfx_value *g) { gfx_invoke(root, g, NULL, "clear", NULL, 0); }

static void fill_rect(const gfx_value *g, uint32_t rgb, double alpha, double x, double y, double w, double h) {
    gfx_value fill[2] = {gfx_uint(rgb), gfx_number(alpha)};
    gfx_value r[4] = {gfx_number(x), gfx_number(y), gfx_number(w), gfx_number(h)};
    gfx_invoke(root, g, NULL, "beginFill", fill, 2);
    gfx_invoke(root, g, NULL, "drawRect", r, 4);
    gfx_invoke(root, g, NULL, "endFill", NULL, 0);
}

static void fill_round_rect(const gfx_value *g, uint32_t rgb, double x, double y, double w, double h, double r) {
    gfx_value fill[2] = {gfx_uint(rgb), gfx_number(1)};
    gfx_value a[6] = {gfx_number(x), gfx_number(y), gfx_number(w), gfx_number(h), gfx_number(2 * r),
                      gfx_number(2 * r)};
    gfx_invoke(root, g, NULL, "beginFill", fill, 2);
    gfx_invoke(root, g, NULL, "drawRoundRect", a, 6);
    gfx_invoke(root, g, NULL, "endFill", NULL, 0);
}

/* FUN_0015d08a: c0 at t = 0 to c1 at t = 1, per channel, rounded. */
static uint32_t blend(double t, uint32_t c0, uint32_t c1) {
    if (t > 1) t = 1;
    if (!(t > 0)) t = 0;
    uint32_t out = 0;
    for (int s = 0; s < 24; s += 8)
        out |= (uint32_t)((1 - t) * (c0 >> s & 0xff) + t * (c1 >> s & 0xff) + 0.5) << s;
    return out;
}

/* FUN_0015ce45: a left-to-right gradient from colour[c] (at t0) to colour[c+1]
 * (at t1), as stripes 3 units wide (12 for thin bars), each overlapping the
 * next by one unit. */
static void gradient(const gfx_value *g, int c, double x, double y, double w, double h, double t0, double t1) {
    uint32_t c0 = colour[c], c1 = colour[c + 1];
    if (c0 == c1) {
        fill_rect(g, c0, 1, x, y, w, h);
        return;
    }
    double step = h >= 14 ? 3 : 12;
    int n = (int)(w / step);
    double parts = n + 1;
    for (int i = 0; i <= n; i++) {
        uint32_t rgb = blend(((i + 0.5) * (t1 - t0)) / parts + t0, c0, c1);
        double x0 = x + i * w / parts, x1 = x + (i + 1) * w / parts + (i < n ? 1 : 0);
        fill_rect(g, rgb, 1, x0, y, x1 - x0, h);
    }
}

/* ---- text (FUN_0015d3e3 builds the html, FUN_0015d4bb places it) ---- */

static void put_escaped(char *out, size_t cap, const char *s) {
    size_t n = strlen(out);
    for (; *s && n + 6 < cap; s++) {
        const char *e = *s == '<' ? "&lt;" : *s == '>' ? "&gt;" : *s == '&' ? "&amp;" : NULL;
        if (e) {
            strcpy_s(out + n, cap - n, e);
            n += strlen(e);
        } else {
            out[n++] = *s;
            out[n] = 0;
        }
    }
}

static int make_text(gfx_value *tf, const gfx_value *parent) {
    if (!make(tf, "flash.text.TextField", NULL, 0, parent)) return 0;
    set_bool(tf, "embedFonts", 1);
    set_bool(tf, "selectable", 0);
    return 1;
}

/* The text centred vertically in y..y+h, at x..x+w: the PS5's place_text. */
static void text(const gfx_value *tf, double x, double w, double y, double h, const char *align, const char *font,
                 int size, uint32_t rgb, const char *s) {
    char html[512];
    _snprintf_s(html, sizeof html, _TRUNCATE, "<p align=\"%s\"><font face=\"%s\" size=\"%d\" color=\"#%06X\">", align,
                font, size, rgb);
    put_escaped(html, sizeof html - 16, s);
    strcat_s(html, sizeof html, "</font></p>");
    set_num(tf, "x", x);
    set_num(tf, "width", w);
    gfx_value v = gfx_string(html);
    gfx_set_member(root, tf, "htmlText", &v);
    double used = h - 4, th = get_num(tf, "textHeight");
    if (th > 0 && th < h) used = th;
    set_num(tf, "y", (h - used) * 0.5 + y - 2);
    set_num(tf, "height", used + 4);
}

/* ---- images ---- */

static int make_image(image *im, int t, const gfx_value *parent) {
    im->tex = t;
    if (!make(&im->loader, "flash.display.Loader", NULL, 0, parent)) return 0;
    set_bool(&im->loader, "visible", 0);
    gfx_invoke(root, &im->loader, NULL, "load", &requests[t], 1);
    images[image_count++] = im;
    return 1;
}

/* ColorTransform(rm, gm, bm, am, ro, go, bo, ao). */
static void color_transform(const gfx_value *obj, const double m[8]) {
    gfx_value args[8], ct, tr;
    for (int i = 0; i < 8; i++) args[i] = gfx_number(m[i]);
    if (make(&ct, "flash.geom.ColorTransform", args, 8, NULL)) {
        if (gfx_get_member(root, obj, "transform", &tr)) gfx_set_member(root, &tr, "colorTransform", &ct);
        gfx_release(&tr);
    }
    gfx_release(&ct);
}

/* Multiplied by a colour (FUN_00155dbd, the icon groups). */
static void tint(image *im, uint32_t rgb) {
    double m[8] = {(rgb >> 16 & 0xff) / 255.0, (rgb >> 8 & 0xff) / 255.0, (rgb & 0xff) / 255.0, 1, 0, 0, 0, 0};
    color_transform(&im->loader, m);
}

/* A solid silhouette in a colour (the header and footer art). */
static void silhouette(image *im, uint32_t rgb) {
    double m[8] = {0, 0, 0, 1, rgb >> 16 & 0xff, rgb >> 8 & 0xff, rgb & 0xff, 0};
    color_transform(&im->loader, m);
}

/* FUN_00160978: at x, y scaled to w x h (negative w mirrors). */
static void place(image *im, double x, double y, double w, double h, int visible) {
    if (visible) {
        set_num(&im->loader, "x", x);
        set_num(&im->loader, "y", y);
        set_num(&im->loader, "scaleX", w / tex[im->tex].w);
        set_num(&im->loader, "scaleY", h / tex[im->tex].h);
    }
    set_bool(&im->loader, "visible", visible);
}

/* The PS5 menu reloads an image every 15 frames until it has a size (its
 * texture may not be streamed in yet). */
static void retry_images(void) {
    if (++frame % 30) return;
    int waiting = 0;
    for (int i = 0; i < image_count; i++) {
        image *im = images[i];
        if (im->ready) continue;
        if (get_num(&im->loader, "width") > 0) {
            im->ready = 1;
            log_printf("ui: %s loaded", tex[im->tex].url);
            for (int j = 0; j < image_count; j++)
                if (images[j]->tex == im->tex) images[j]->ready = 1;
            continue;
        }
        waiting++;
        gfx_invoke(root, &im->loader, NULL, "load", &requests[im->tex], 1);
    }
    if (waiting && frame % 600 == 0) log_printf("ui: %d images still loading", waiting);
}

/* ---- texture dictionaries ----
 * The header and footer art is in a dictionary the game doesn't keep loaded.
 * The PS5 menu asks the game to stream it in (native handler 0x6d193b0 with
 * the dictionary's hash, art_00132b51). On Xbox the game's own helper at
 * 0x45eaf0 does the same: it finds the TxdStore slot for a 64-bit hash, keeps
 * a streaming request in `req` and returns 1 with the dictionary in `out`
 * once it is in memory (0 while it streams; 1 with out NULL for an unknown
 * hash). Its first bytes are checked so another build doesn't get called. */
#define TXD_REQUEST_RVA 0x45eaf0
typedef uint8_t (*txd_request_fn)(uint64_t hash, int mode, uint32_t *index, uint32_t *req, void **out);
static const uint8_t txd_request_head[] = {0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x30};
static const uint64_t art_dicts[] = {0xf12c8d5e71c5119bull, 0x97af5e91d0cf2a75ull};
static uint32_t art_req[2] = {0x0fffffff, 0x0fffffff};
static void *art_txd[2];

static int txd_state; /* 0 unchecked, 1 ok, -1 off */
static int txd_ok(void) {
    if (!txd_state) {
        uint8_t *fn = (uint8_t *)(g_image_base + TXD_REQUEST_RVA);
        if (!g_image_base || memcmp(fn, txd_request_head, sizeof txd_request_head)) {
            log_printf("ui: txd request helper not at rva 0x%x in this build; header art stays off", TXD_REQUEST_RVA);
            txd_state = -1;
        } else {
            txd_state = 1;
        }
    }
    return txd_state > 0;
}

/* The side panel texture's dictionary, streamed in the same way while its
 * page is on screen (the PS5 texture browsers read the game's loaded
 * dictionaries). */
static uint64_t pv_dict;
static uint32_t pv_req = 0x0fffffff;
static void *pv_txd;
static void request_preview_dict(uint64_t dict) {
    if (dict != pv_dict) pv_dict = dict, pv_req = 0x0fffffff, pv_txd = NULL;
    if (!dict || pv_txd || !txd_ok()) return;
    uint32_t index = 0x3fffff;
    uint8_t done = ((txd_request_fn)(g_image_base + TXD_REQUEST_RVA))(dict, 0, &index, &pv_req, &pv_txd);
    if (done) log_printf("ui: preview dictionary %016llx %s (slot 0x%x)", (unsigned long long)dict,
                         pv_txd ? "streamed in" : "not found", index);
    if (done && !pv_txd) pv_txd = (void *)1;
}

static void request_art(void) {
    if (!txd_ok()) return;
    uint8_t *fn = (uint8_t *)(g_image_base + TXD_REQUEST_RVA);
    for (int i = 0; i < 2; i++) {
        if (art_txd[i]) continue;
        uint32_t index = 0x3fffff;
        uint8_t done = ((txd_request_fn)fn)(art_dicts[i], 0, &index, &art_req[i], &art_txd[i]);
        if (done) log_printf("ui: dictionary %016llx %s (slot 0x%x)", (unsigned long long)art_dicts[i],
                             art_txd[i] ? "streamed in" : "not found", index);
        if (done && !art_txd[i]) art_txd[i] = (void *)1; /* unknown hash: stop asking */
    }
}

/* ---- layout (Settings > Layout) ---- */

static SRWLOCK lay_lock = SRWLOCK_INIT;
static ui_layout lay_in = UI_LAYOUT_DEFAULT;
static unsigned lay_version, lay_drawn;
static double SCROLL_GAP = 16, SCROLL_W = 14;

static double rnd(double v) { return (double)(int)(v + 0.5); }

/* FUN_00154c28 for style 0 (byte table 0x19d1d0: footer 65, padding 16, the
 * sub-bar as tall as a row): sizes are the settings times scale / 100,
 * rounded; the icon is 40 (row / 56 x 40 under 56); the panel sits at the
 * anchor (right edge 3609, centred, left edge 231) plus the offset, kept on
 * the 3840 x 2160 stage between 192 and 3648 and from y 108; the rows on
 * screen are what fits above 2052, at most "Max visible options" and 18. */
static int layout_rows(const ui_layout *l, double *y) {
    double s = l->scale / 100.0, top = rnd(s * l->header) + rnd(s * l->row) + (l->footer ? rnd(s * 65) : 0);
    double row = rnd(s * l->row), want = l->voff + 367.0;
    double y0 = want > 108 ? want : 108;
    int n = row > 0 ? (int)((2052 - y0 - top) / row) : 1;
    if (n > l->max_rows) n = l->max_rows;
    if (n < 1) n = 1;
    if (n > MENU_VISIBLE) n = MENU_VISIBLE;
    double yy = 2052 - (top + n * row);
    if (yy > want) yy = want;
    if (yy < 108) yy = 108;
    if (y) *y = yy;
    return n;
}

static void layout_apply(const ui_layout *l) {
    double s = l->scale / 100.0;
    SCALE = s;
    W = rnd(s * l->width);
    HEADER_H = rnd(s * l->header);
    ROW_H = rnd(s * l->row);
    SUB_H = ROW_H;
    CORNER = rnd(s * l->corner);
    FOOTER_H = l->footer ? rnd(s * 65) : 0;
    PAD = rnd(s * 16);
    ICON = rnd(s * (l->row < 56 ? l->row / 56.0 * 40 : 40));
    SCROLL_GAP = rnd(s * 14);
    SCROLL_W = rnd(s * 12);
    layout_rows(l, &Y);
    double base = l->anchor == 2 ? 231 : l->anchor == 1 ? rnd((3840 - W) * 0.5) : 3609 - W;
    X = base + l->hoff;
    if (X + W > 3648) X = 3648 - W;
    if (X < 192) X = 192;
    ROWS_Y = Y + HEADER_H + SUB_H;
    RIGHT = X + W - PAD;
}

void ui_layout_set(const ui_layout *l) {
    AcquireSRWLockExclusive(&lay_lock);
    lay_in = *l;
    lay_version++;
    ReleaseSRWLockExclusive(&lay_lock);
    menu_set_visible(layout_rows(l, NULL));
}

/* Settings > Title font (PS5 page 0x02: "$font<n>", 7..30) and Layout >
 * Animations (PS5 0x92000008a4: the panel eases in over 15 frames, cubic,
 * menu_0014bad2.c ~1305 / 0x170978; drawn here as a fade-in on opening). */
static volatile LONG title_font = 25, open_anim = 1;
void ui_set_title_font(int n) {
    if (n < 0 || n > 99) return;
    InterlockedExchange(&title_font, n);
    AcquireSRWLockExclusive(&lay_lock);
    lay_version++; /* redraws the chrome */
    ReleaseSRWLockExclusive(&lay_lock);
}
int ui_title_font(void) { return (int)title_font; }
void ui_set_open_anim(int on) { InterlockedExchange(&open_anim, !!on); }
int ui_open_anim(void) { return (int)open_anim; }

/* Everything drawn once per layout: header, sub-bar and their masks, the
 * header and footer art, the highlight bar, the footer, the fixed text. */
static void draw_chrome(void) {
    clear(&header_g);
    gradient(&header_g, C_HEADER, X, Y, W, HEADER_H + 1, 0, 1);
    gradient(&header_g, C_SUB, X, Y + HEADER_H, W, SUB_H, 0, 1);
    clear(&header_mask_g);
    fill_round_rect(&header_mask_g, 0xffffff, X, Y, W, HEADER_H + SUB_H + CORNER, CORNER);
    clear(&art_mask_g);
    fill_round_rect(&art_mask_g, 0xffffff, X, Y, W, HEADER_H + CORNER, CORNER);
    double s = HEADER_H / 1024;
    place(&alligator, X, Y, 2048 * s, 1024 * s, 1);
    place(&palms, X + W - 2048 * s, Y, 2048 * s, 1024 * s, 1);
    set_bool(&art, "visible", lay.header_images);
    clear(&highlight_g);
    gradient(&highlight_g, C_HIGHLIGHT, 0, 0, W, ROW_H, 0, 1);
    clear(&footer_g);
    clear(&footer_mask_g);
    if (FOOTER_H > 0) {
        gradient(&footer_g, C_FOOTER, 0, 0, W, FOOTER_H, 0, 1);
        fill_round_rect(&footer_mask_g, 0xffffff, 0, -CORNER, W, CORNER + FOOTER_H, CORNER);
        place(&footer_right, W - 2 * FOOTER_H, 0, 2 * FOOTER_H, FOOTER_H, 1);
        place(&footer_left, 2 * FOOTER_H, 0, -2 * FOOTER_H, FOOTER_H, 1);
    }
    set_bool(&footer, "visible", FOOTER_H > 0);
    set_bool(&footer_tf, "visible", FOOTER_H > 0);
    /* Fixed text: logo, link, version. */
    char tfont[16];
    _snprintf_s(tfont, sizeof tfont, _TRUNCATE, "$font%d", (int)title_font);
    text(&title_tf, X, W, Y, HEADER_H, "center", tfont, (int)(84 * HEADER_H / 150 + 0.5), 0xffffff, "Leonida");
    text(&link_tf, X, W, HEADER_H * 0.64 + Y, HEADER_H * 0.26, "center", FONT_LINK, (int)(36 * HEADER_H / 150 + 0.5),
         0xffffff, "https://goodfeelings.cc");
    set_bool(&link_tf, "visible", lay.link);
    text(&left_tf, X + PAD, W - 2 * PAD, Y + HEADER_H, SUB_H, "left", FONT_TEXT, SIZE(34), 0xffffff, "v0.5b");
    set_bool(&left_tf, "visible", lay.version);
}

/* Takes a changed layout (HUD thread): recomputes and redraws the panel. */
static int layout_take(void) {
    AcquireSRWLockShared(&lay_lock);
    int changed = lay_version != lay_drawn;
    if (changed) {
        lay_drawn = lay_version;
        lay = lay_in;
    }
    ReleaseSRWLockShared(&lay_lock);
    if (!changed) return 0;
    layout_apply(&lay);
    draw_chrome();
    return 1;
}

/* ---- building ---- */

static int build(void) {
    if (!gfx_get_variable(root, &stage, "root") || !is_object(&stage)) {
        log_printf("ui: no root display object");
        return 0;
    }
    for (int t = 0; t < T_COUNT; t++) {
        gfx_value url = gfx_string(tex[t].url);
        if (!make(&requests[t], "flash.net.URLRequest", &url, 1, NULL)) return 0;
    }
    /* ESP layer first, so the menu draws over it. */
    esp_built = make_shape(&esp_shape, &esp_g, &stage);
    for (int i = 0; esp_built && i < UI_ESP_LABELS; i++) {
        esp_built = make_text(&esp_tf[i], &stage);
        if (esp_built) set_bool(&esp_tf[i], "visible", 0);
    }
    if (!esp_built) log_printf("ui: no ESP layer");
    if (!make(&panel, "flash.display.Sprite", NULL, 0, &stage)) return 0;
    set_bool(&panel, "visible", 0);

    /* Rows backdrop (the PS5 draws a blurred screen grab here). */
    if (!make_shape(&rows_bg, &rows_bg_g, &panel)) return 0;

    /* Header and sub-bar, rounded at the top (FUN_0015e3f2 mask 0). */
    if (!make(&header, "flash.display.Sprite", NULL, 0, &panel) || !make_shape(&header_mask, &header_mask_g, &panel))
        return 0;
    {
        gfx_value shape;
        int ok = make_shape(&shape, &header_g, &header);
        gfx_release(&shape);
        if (!ok) return 0;
    }
    gfx_set_member(root, &header, "mask", &header_mask);

    /* Header art: alligator left, palms right, as silhouettes (icons 0x43, 0x44). */
    if (!make(&art, "flash.display.Sprite", NULL, 0, &panel) || !make_shape(&art_mask, &art_mask_g, &panel)) return 0;
    gfx_set_member(root, &art, "mask", &art_mask);
    if (!make_image(&alligator, T_ALLIGATOR, &art) || !make_image(&palms, T_PALMS, &art)) return 0;
    silhouette(&alligator, colour[C_ALLIGATOR]);
    silhouette(&palms, colour[C_PALMS]);

    /* Highlight bar, lines beside section headings, the scrollbar. */
    if (!make_shape(&highlight, &highlight_g, &panel)) return 0;
    if (!make_shape(&lines, &lines_g, &panel)) return 0;
    if (!make_shape(&scrollbar, &scrollbar_g, &panel)) return 0;
    /* Side panel (PS5 0x9200002180 .. 0x9200002240): boxes, name, detail. */
    if (!make_shape(&preview, &preview_g, &panel) || !make_text(&preview_name_tf, &panel) ||
        !make_text(&preview_info_tf, &panel))
        return 0;
    pvimg_built = make(&pvimg, "flash.display.Loader", NULL, 0, &panel);
    if (pvimg_built) set_bool(&pvimg, "visible", 0);

    /* Footer: gradient and palms, rounded at the bottom (masks 2 and 4). */
    if (!make(&footer, "flash.display.Sprite", NULL, 0, &panel) || !make_shape(&footer_mask, &footer_mask_g, &panel))
        return 0;
    {
        gfx_value shape;
        int ok = make_shape(&shape, &footer_g, &footer);
        gfx_release(&shape);
        if (!ok) return 0;
    }
    gfx_set_member(root, &footer, "mask", &footer_mask);
    if (!make_image(&footer_right, T_PALMS, &footer) || !make_image(&footer_left, T_PALMS, &footer)) return 0;
    silhouette(&footer_right, colour[C_FOOTER_RIGHT]);
    silhouette(&footer_left, colour[C_FOOTER_LEFT]);

    /* Row images and text. */
    for (int i = 0; i < MENU_VISIBLE; i++) {
        if (!make_image(&toggle_img[i], T_TOGGLE, &panel) || !make_image(&chevron_img[i], T_CHEVRON, &panel) ||
            !make_image(&arrow_r[i], T_ARROW, &panel) || !make_image(&arrow_l[i], T_ARROW, &panel))
            return 0;
        tint(&chevron_img[i], colour[0x25]);
        tint(&arrow_r[i], colour[C_ARROWS]);
        tint(&arrow_l[i], colour[C_ARROWS]);
        if (!make_text(&label_tf[i], &panel) || !make_text(&value_tf[i], &panel)) return 0;
    }
    if (!make_text(&title_tf, &panel) || !make_text(&link_tf, &panel) || !make_text(&left_tf, &panel) ||
        !make_text(&page_tf, &panel) || !make_text(&counter_tf, &panel) || !make_text(&footer_tf, &panel))
        return 0;

    draw_chrome();
    log_printf("ui: built the menu panel (%d images)", image_count);
    return 1;
}

/* ---- per change ---- */

/* Side panel beside the menu (PS5 FUN_00158106 + preview_chrome_0015f5b8,
 * geometry from FUN_00154c28): 520 x scale wide, outside the scrollbar
 * (left of the panel, right of it when anchored left), from the panel's top:
 *   - a row-tall box with the sub-bar gradient and the highlighted name,
 *   - a box of theme colour 0x1b at 95% alpha, half as tall as wide on the
 *     vehicle and weapon lists; the item's picture goes over it, drawn by
 *     the script thread with a game draw native (features.c, preview_frame),
 *     from the box published here (ui_preview_box),
 *   - a 65 x scale box with the footer gradient and the page title. */
static SRWLOCK box_lock = SRWLOCK_INIT;
static double box[4];
static int box_on;

int ui_preview_box(double *x, double *y, double *w, double *h) {
    AcquireSRWLockShared(&box_lock);
    int on = box_on;
    *x = box[0], *y = box[1], *w = box[2], *h = box[3];
    ReleaseSRWLockShared(&box_lock);
    return on;
}

static void set_box(int on, double x, double y, double w, double h) {
    AcquireSRWLockExclusive(&box_lock);
    box_on = on;
    box[0] = x, box[1] = y, box[2] = w, box[3] = h;
    ReleaseSRWLockExclusive(&box_lock);
}

/* The highlighted texture in the middle box, fitted keeping its shape
 * (img://dictionary/texture through a Loader, as the header art). */
static double pvimg_box[4];
static void pvimg_show(void) {
    int w = view.preview_w, h = view.preview_h;
    int on = pvimg_ready && view.open && view.preview && view.preview_url[0] && w > 0 && h > 0;
    if (on) {
        double bw = pvimg_box[2], bh = pvimg_box[3], s = bw / w < bh / h ? bw / w : bh / h;
        set_num(&pvimg, "x", pvimg_box[0] + (bw - w * s) * 0.5);
        set_num(&pvimg, "y", pvimg_box[1] + (bh - h * s) * 0.5);
        set_num(&pvimg, "scaleX", s);
        set_num(&pvimg, "scaleY", s);
    }
    set_bool(&pvimg, "visible", on);
}

static void pvimg_place(double x, double y, double w, double h) {
    if (!pvimg_built) return;
    pvimg_box[0] = x, pvimg_box[1] = y, pvimg_box[2] = w, pvimg_box[3] = h;
    if (strcmp(pvimg_url, view.preview_url)) {
        strcpy_s(pvimg_url, sizeof pvimg_url, view.preview_url);
        pvimg_ready = 0;
        if (pvimg_have_req) gfx_release(&pvimg_req);
        pvimg_have_req = 0;
        if (pvimg_url[0]) {
            gfx_value url = gfx_string(pvimg_url);
            pvimg_have_req = make(&pvimg_req, "flash.net.URLRequest", &url, 1, NULL);
            if (pvimg_have_req) gfx_invoke(root, &pvimg, NULL, "load", &pvimg_req, 1);
        }
    }
    pvimg_show();
}

/* Every 15 frames: shown once it has a size, else asked again (the
 * dictionary may still be streaming in). */
static void pvimg_tick(void) {
    if (!pvimg_built || frame % 15) return;
    if (!view.open || !view.preview || !pvimg_url[0]) return;
    request_preview_dict(view.preview_dict);
    if (pvimg_ready) return;
    if (get_num(&pvimg, "width") > 0) {
        pvimg_ready = 1;
        log_printf("ui: preview %s loaded", pvimg_url);
        pvimg_show();
    } else if (pvimg_have_req) {
        gfx_invoke(root, &pvimg, NULL, "load", &pvimg_req, 1);
    }
}

static void draw_preview(void) {
    clear(&preview_g);
    int on = view.open && view.preview;
    set_bool(&preview_name_tf, "visible", on);
    set_bool(&preview_info_tf, "visible", on);
    if (!on) {
        set_box(0, 0, 0, 0, 0);
        if (pvimg_built) set_bool(&pvimg, "visible", 0);
        return;
    }
    /* the middle box: half as tall as wide on 0x27 / 0x30, square on the
     * texture browsers (FUN_00158106: local_38 = width, x 0.5 on the lists) */
    double pw = rnd(SCALE * 520), info_h = rnd(SCALE * 65), mid_h = view.preview == 2 ? pw : rnd(pw * 0.5);
    double px = lay.anchor == 2 ? X + W + SCROLL_GAP + SCROLL_W + PAD : X - SCROLL_GAP - SCROLL_W - PAD - pw;
    double y0 = Y, y1 = Y + ROW_H, y2 = y1 + mid_h;
    set_box(1, px, y1, pw, view.preview == 2 ? pw : pw * 0.5); /* the PS5 picture uses the unrounded half width */
    pvimg_place(px, y1, pw, mid_h);
    gradient(&preview_g, C_SUB, px, y0, pw, ROW_H, 0, 1);
    fill_rect(&preview_g, colour[0x1b], 0.95, px, y1, pw, mid_h);
    gradient(&preview_g, C_FOOTER, px, y2, pw, info_h, 0, 1);
    text(&preview_name_tf, px + PAD, pw - 2 * PAD, y0, ROW_H, "center", FONT_TEXT, SIZE(34), colour[0x14],
         view.preview_name);
    text(&preview_info_tf, px + PAD, pw - 2 * PAD, y2, info_h, "center", FONT_TEXT, SIZE(34), colour[0x16],
         view.preview_info);
}

static void redraw(void) {
    set_bool(&panel, "visible", view.open);
    if (!view.open) {
        set_box(0, 0, 0, 0, 0);
        if (pvimg_built) set_bool(&pvimg, "visible", 0);
        return;
    }
    int n = view.count;
    double bottom = ROW_Y(n);

    clear(&rows_bg_g);
    fill_rect(&rows_bg_g, 0x0a0a0a, 0.6, X, ROWS_Y, W, bottom - ROWS_Y);

    text(&page_tf, X, W, Y + HEADER_H, SUB_H, "center", FONT_TEXT, SIZE(34), 0xffffff, view.title);
    text(&counter_tf, X + PAD, W - 2 * PAD, Y + HEADER_H, SUB_H, "right", FONT_TEXT, SIZE(34), 0xffffff,
         view.counter);

    set_bool(&highlight, "visible", view.cursor >= 0 && view.cursor < n);
    set_num(&highlight, "x", X);
    set_num(&highlight, "y", ROW_Y(view.cursor));

    clear(&lines_g);
    for (int i = 0; i < MENU_VISIBLE; i++) {
        const menu_view_row *r = &view.rows[i];
        int on = i < n;
        double top = ROW_Y(i), mid = top + ROW_H / 2;
        set_bool(&label_tf[i], "visible", on);
        int arrows = r->kind == ROW_LIST || r->kind == ROW_SLIDER;
        int typed = r->kind == ROW_ACTION && r->value[0]; /* text entry in progress */
        set_bool(&value_tf[i], "visible", on && (arrows || r->kind == ROW_INFO || typed));
        place(&toggle_img[i], RIGHT - ICON * 1.2, mid - ICON * 0.3, ICON * 1.2, ICON * 0.6, on && r->kind == ROW_TOGGLE);
        place(&chevron_img[i], RIGHT - ICON * 0.5, mid - ICON * 0.5, ICON * 0.5, ICON, on && r->kind == ROW_SUB);
        double a = 0.75 * 0.922; /* list arrows: 0x19fbf0 x 0.922 */
        place(&arrow_r[i], RIGHT + a * -32 + 0.75 * -30, mid + a * -32, a, a, on && arrows);
        place(&arrow_l[i], RIGHT + 0.75 * -105.5, mid + a * -32, -a, a, on && arrows);
        if (!on) continue;
        if (r->kind == ROW_SECTION) {
            text(&label_tf[i], X, W, top, ROW_H, "center", FONT_TEXT, SIZE(32), colour[0x1a], r->label);
            double tw = get_num(&label_tf[i], "textWidth"), centre = X + W / 2, gap = SIZE(18);
            double ly = mid - SIZE(4) * 0.5, left = X + PAD;
            gradient(&lines_g, C_SECTION, left, ly, centre - tw / 2 - gap - left, SIZE(4), 0, 1);
            gradient(&lines_g, C_SECTION, centre + tw / 2 + gap, ly, RIGHT - (centre + tw / 2 + gap), SIZE(4), 1, 0);
            continue;
        }
        uint32_t fg = colour[i == view.cursor ? 0x19 : 0x17];
        text(&label_tf[i], X + PAD, W - 2 * PAD, top, ROW_H, "left", FONT_TEXT, SIZE(34), fg, r->label);
        if (r->kind == ROW_TOGGLE) {
            int c = r->on ? C_TOGGLE_ON : C_TOGGLE_OFF;
            tint(&toggle_img[i], colour[c]);
        } else if (arrows || r->kind == ROW_INFO || typed) {
            double right = arrows ? RIGHT + 0.75 * -212 : RIGHT;
            text(&value_tf[i], X + PAD, right - (X + PAD), top, ROW_H, "right", FONT_TEXT, SIZE(34),
                 colour[i == view.cursor ? 0x19 : 0x18], r->value);
        }
    }

    set_num(&footer, "x", X);
    set_num(&footer, "y", bottom);
    set_num(&footer_mask, "x", X);
    set_num(&footer_mask, "y", bottom);
    if (FOOTER_H > 0)
        text(&footer_tf, X, W, bottom, FOOTER_H, "center", FONT_TEXT, SIZE(34), colour[0x16],
             view.status[0] ? view.status : "Made By AlexZero | Ported by DiM");

    /* Scrollbar (PS5 menu_0015cc38.c ~1499, Layout's "Scrollbar"): beside the
     * rows, outside the panel (left of it, right when anchored left), when
     * the page has more rows than fit. */
    clear(&scrollbar_g);
    if (lay.scrollbar && n > 0 && view.total > n) {
        double sx = lay.anchor == 2 ? X + W + SCROLL_GAP : X - SCROLL_GAP - SCROLL_W, h = bottom - ROWS_Y;
        double th = h * n / view.total, ty = ROWS_Y + h * view.first / view.total;
        if (th < SCROLL_W) th = SCROLL_W;
        if (ty + th > bottom) ty = bottom - th;
        fill_rect(&scrollbar_g, 0x0a0a0a, 0.6, sx, ROWS_Y, SCROLL_W, h);
        fill_rect(&scrollbar_g, colour[C_HIGHLIGHT], 1, sx, ty, SCROLL_W, th);
    }
    draw_preview();
}

/* ---- ESP ---- */

static SRWLOCK esp_lock = SRWLOCK_INIT;
static ui_esp esp_in, esp_draw;
static unsigned esp_version, esp_drawn;

void ui_esp_set(const ui_esp *e) {
    AcquireSRWLockExclusive(&esp_lock);
    if (e) memcpy(&esp_in, e, sizeof esp_in);
    else esp_in.lines = esp_in.circles = esp_in.labels = 0;
    esp_version++;
    ReleaseSRWLockExclusive(&esp_lock);
}

#define STAGE_W 3840.0
#define STAGE_H 2160.0

static void esp_redraw(void) {
    AcquireSRWLockShared(&esp_lock);
    if (esp_version == esp_drawn) {
        ReleaseSRWLockShared(&esp_lock);
        return;
    }
    esp_drawn = esp_version;
    memcpy(&esp_draw, &esp_in, sizeof esp_draw);
    ReleaseSRWLockShared(&esp_lock);

    const ui_esp *e = &esp_draw;
    clear(&esp_g);
    double th = e->thickness * (STAGE_W / 1920.0);
    uint32_t cur = 0xffffffff;
    for (int i = 0; i < e->lines && i < UI_ESP_LINES; i++) {
        if (e->line[i].rgb != cur) {
            cur = e->line[i].rgb;
            gfx_value ls[3] = {gfx_number(th), gfx_uint(cur), gfx_number(1)};
            gfx_invoke(root, &esp_g, NULL, "lineStyle", ls, 3);
        }
        gfx_value a[2] = {gfx_number(e->line[i].x0 * STAGE_W), gfx_number(e->line[i].y0 * STAGE_H)};
        gfx_value b[2] = {gfx_number(e->line[i].x1 * STAGE_W), gfx_number(e->line[i].y1 * STAGE_H)};
        gfx_invoke(root, &esp_g, NULL, "moveTo", a, 2);
        gfx_invoke(root, &esp_g, NULL, "lineTo", b, 2);
    }
    for (int i = 0; i < e->circles && i < UI_ESP_CIRCLES; i++) {
        if (e->circle[i].rgb != cur) {
            cur = e->circle[i].rgb;
            gfx_value ls[3] = {gfx_number(th), gfx_uint(cur), gfx_number(1)};
            gfx_invoke(root, &esp_g, NULL, "lineStyle", ls, 3);
        }
        gfx_value a[3] = {gfx_number(e->circle[i].x * STAGE_W), gfx_number(e->circle[i].y * STAGE_H),
                          gfx_number(e->circle[i].r * STAGE_H)};
        gfx_invoke(root, &esp_g, NULL, "drawCircle", a, 3);
    }
    for (int i = 0; i < UI_ESP_LABELS; i++) {
        int on = i < e->labels;
        if (on) {
            double x = e->label[i].x * STAGE_W, y = e->label[i].y * STAGE_H;
            text(&esp_tf[i], x - 400, 800, y - 40, 40, "center", FONT_TEXT, 30, 0xffffff, e->label[i].text);
        }
        set_bool(&esp_tf[i], "visible", on);
    }
}

void ui_frame(void *movie) {
    if (failed) return;
    root = gfx_movie_root(movie);
    if (!built) {
        if (!build()) {
            failed = 1;
            log_printf("ui: could not build the panel; menu drawing is off");
            return;
        }
        built = 1;
    }
    if (frame % 15 == 0) request_art();
    pvimg_tick();
    retry_images();
    if (esp_built) esp_redraw();
    int relaid = layout_take();
    if (menu_view_get(&view, have_version) || relaid) {
        have_version = view.version;
        redraw();
    }
    /* Layout > Animations: fade in over 15 frames after opening */
    static int anim_t = 15, shown;
    if (view.open && !shown) anim_t = open_anim ? 0 : 15;
    if (view.open && !shown && !open_anim) set_num(&panel, "alpha", 1.0);
    shown = view.open;
    if (view.open && anim_t < 15) {
        anim_t++;
        double f = 1.0 - anim_t / 15.0;
        set_num(&panel, "alpha", 1.0 - f * f * f);
    }
}
