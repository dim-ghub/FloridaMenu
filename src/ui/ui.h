#pragma once
#include <stdint.h>
/* Call from the HUD movie's Advance hook after the original Advance. */
void ui_frame(void *movie);

/* Menu layout settings (scaled by scale / 100 into 3840x2160 HUD stage units). */
typedef struct ui_layout {
    int scale, width, max_rows, header, row, corner;
    int anchor; /* 0 right, 1 centre, 2 left */
    int hoff, voff;
    int header_images, link, footer, scrollbar, version;
} ui_layout;
#define UI_LAYOUT_DEFAULT {115, 700, 18, 150, 56, 16, 0, 0, 0, 1, 1, 1, 1, 1}
void ui_layout_set(const ui_layout *l);
/* Header title "$font<n>" (default 25). */
void ui_set_title_font(int n);
int ui_title_font(void);
void ui_set_open_anim(int on);
int ui_open_anim(void);

/* Last drawn preview box in HUD stage units (3840x2160); returns 0 when hidden. */
int ui_preview_box(double *x, double *y, double *w, double *h);

/* ESP overlay primitives in normalized screen space (0..1 from top-left). */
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
void ui_esp_set(const ui_esp *e); /* NULL or empty clears overlay */
