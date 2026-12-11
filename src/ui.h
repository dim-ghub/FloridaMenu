#pragma once
#include <stdint.h>
/* Builds the menu panel on first call, then redraws it when the menu changed.
 * Call from the HUD movie's Advance hook, after the original Advance. */
void ui_frame(void *movie);

/* Settings > Layout (PS5 page 0x3c; its block at 0x9200000864, defaults at
 * 0x199980): sizes in the PS5's units, scaled by scale / 100 into HUD stage
 * units. The panel redraws on the HUD thread; the rows on screen go to
 * menu_set_visible. */
typedef struct ui_layout {
    int scale, width, max_rows, header, row, corner;
    int anchor; /* 0 right, 1 centre, 2 left */
    int hoff, voff;
    int header_images, link, footer, scrollbar, version;
} ui_layout;
#define UI_LAYOUT_DEFAULT {115, 700, 18, 150, 56, 16, 0, 0, 0, 1, 1, 1, 1, 1}
void ui_layout_set(const ui_layout *l);
/* Settings > Title font: the header title's "$font<n>" (default 25). */
void ui_set_title_font(int n);
int ui_title_font(void);
/* Layout > Animations: fade the panel in on opening (default on). */
void ui_set_open_anim(int on);
int ui_open_anim(void);

/* The side panel's middle box as last drawn (HUD stage units, 3840 x 2160):
 * left, top, width, height. Returns 0 while the panel is hidden. For the
 * picture the script thread draws into it (features.c, PS5 native
 * 0x8D4DB9B0A2CE7065). */
int ui_preview_box(double *x, double *y, double *w, double *h);

/* ESP overlay (Misc > ESP). The script thread builds a frame of lines,
 * circles and labels in screen space (0..1, 0..1 from the top left) and
 * hands it over; the HUD thread draws the latest one. */
#define UI_ESP_LINES 1024
#define UI_ESP_CIRCLES 48
#define UI_ESP_LABELS 32
typedef struct ui_esp {
    int lines, circles, labels;
    float thickness; /* px at 1080p */
    struct { float x0, y0, x1, y1; uint32_t rgb; } line[UI_ESP_LINES];
    struct { float x, y, r; uint32_t rgb; } circle[UI_ESP_CIRCLES];
    struct { float x, y; char text[40]; } label[UI_ESP_LABELS];
} ui_esp;
void ui_esp_set(const ui_esp *e); /* NULL or an empty frame clears it */
