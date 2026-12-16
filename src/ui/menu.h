/* Menu state model: mutated on input thread, snapshotted via menu_view_get() for HUD rendering. */
#pragma once
#include <stddef.h>

#define MENU_VISIBLE 18

enum menu_key {
    KEY_TOGGLE,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_SELECT,
    KEY_BACK,
};

enum row_kind { ROW_SUB, ROW_TOGGLE, ROW_ACTION, ROW_LIST, ROW_SECTION, ROW_SLIDER, ROW_INFO };

typedef struct menu_view_row {
    int kind;
    int on;
    char label[64];
    char value[48];
} menu_view_row;

typedef struct menu_view {
    unsigned version;
    int open;
    char title[64];
    char counter[16];
    char status[64];
    int count;
    int cursor;
    int total, first;
    menu_view_row rows[MENU_VISIBLE];
    /* Side preview panel (preview: 0 none, 1 2:1 box, 2 square box). */
    int preview;
    char preview_name[64];
    char preview_info[64];
    char preview_url[64];
    unsigned long long preview_dict;
    int preview_w, preview_h;
} menu_view;
/* Enable side preview panel on page (0 off, 1 2:1 box, 2 square box). */
void menu_set_preview_page(int page, int kind);
/* Filter which rows show a preview (NULL = all). Called under menu lock; must not call menu_*. */
typedef int (*menu_preview_fn)(int value);
void menu_set_preview_check(int page, menu_preview_fn has);
/* Returns 1 on a preview page with cursor-1/cursor/cursor+1 values (-1 if absent). */
int menu_preview_rows(int *page, int values[3]);

void menu_key(enum menu_key k);
int menu_is_open(void);
/* Copies view if version changed; returns 0 if unchanged. */
int menu_view_get(menu_view *out, unsigned version);

typedef struct menu_event {
    int page, row;
    int value;
    char text[48];
} menu_event;

/* Text entry: '\b' backspace, '\r' confirm (queues event), 27 cancel. */
void menu_set_text_row(int page, int row);
/* Action list: Left/Right picks option without firing; Select fires current option without advancing. */
void menu_set_action_list(int page, int row);
int menu_typing(void);
void menu_text_input(int c);

int menu_row(int page, const char *label);
typedef struct menu_rowdef {
    const char *label;
    int kind, live;
    int page;
    const char *const *options;
    int min, max, step, value;
    int arg;
} menu_rowdef;
void menu_set_page_rows(int page, const char *title, const menu_rowdef *defs, int count);
int menu_parent_of(int page); /* page below `page` on the stack, or -1 */
int menu_current_page(void);
int menu_page_arg(int page);
int menu_row_target(int page, int row);
void menu_mark_live(int page, int row);
int menu_get(int page, int row);
void menu_set(int page, int row, int value);
/* Sets start value (prevents sliders from defaulting to min on first open). */
void menu_set_default(int page, int row, int value);
void menu_set_visible(int n);
int menu_get_visible(void);
void menu_set_info(int page, int row, const char *text);
int menu_get_info(int page, int row, char *out, size_t n);
void menu_note(const char *text);
void menu_set_page_actions(int page, const char *const *labels, int count);
void menu_set_page_subs(int page, const char *const *labels, const int *targets, int count);
/* Submenu rows opening target with each row's index as arg. */
void menu_set_page_subs_arg(int page, const char *const *labels, int target, int count);
/* Dynamic page fill on open; event value is base + row. Called under menu lock; must not call menu_*. */
typedef int (*menu_fill_fn)(int arg, const char **title, const char *const **labels, int *base);
void menu_set_fill(int page, menu_fill_fn fn);
/* Return subpage for filled row (-1 for action) and *sub_arg. Called under menu lock. */
typedef int (*menu_fill_sub_fn)(int arg, int row, int *sub_arg);
void menu_set_fill_subs(int page, menu_fill_sub_fn fn);
void menu_refill(int page);
void menu_set_row_arg(int page, int row, int arg);
int menu_take_event(menu_event *e);
void menu_settings_load(const wchar_t *path);
int menu_take_restored(menu_event *e);
void menu_settings_flush(void);
void menu_no_save(int page, int row); /* row == -1 excludes the whole page */
void menu_settings_save_now(const wchar_t *path);
/* Resets live toggles and "Off..."/"Game..." lists (except skip[page]), returning events in out[]. */
int menu_disable_all(const unsigned char *skip, menu_event *out, int max);

/* Customizes preview info text and optional img:// texture. Called under menu lock; must not call menu_*. */
typedef void (*menu_preview_text_fn)(int value, char *info, size_t n, char *url, size_t un,
                                     unsigned long long *dict, int *w, int *h);
void menu_set_preview_text(int page, menu_preview_text_fn fn);

/* Load UTF-8 JSON translation table; returns entry count or negative error (-2/-5/-0x1b/-0x56). */
int menu_lang_load(const wchar_t *path, char *status, size_t n);
void menu_lang_off(char *status, size_t n);
/* Unlocked: call only from the script tick thread or inside a preview callback. */
const char *menu_lang_tr(const char *english);

/* Queued nav sounds: 0 open, 1 close, 2 move, 3 select, 4 back, 5 change, 6 refused (-1 none). */
int menu_take_sound(void);
void menu_set_page_silent(int page);
