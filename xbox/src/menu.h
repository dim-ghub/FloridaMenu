/* The menu's pages, rows and cursor (see menu.c).
 *
 * Input changes it on VIctory's input thread (input.c); the HUD's Advance hook
 * draws it (ui.c) from a copy taken with menu_view_get(). Rows marked live act on
 * the game through features.c; the rest only change what they show.
 */
#pragma once
#include <stddef.h>

#define MENU_VISIBLE 18 /* rows on screen at once (PS5: 0x19fbf8) */

enum menu_key {
    KEY_TOGGLE, /* the open combo */
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_SELECT,
    KEY_BACK,
};

/* Row kinds, drawn like the PS5 menu's row types: a submenu gets a chevron,
 * a toggle a switch, a list its value between arrows, a section a centred
 * heading between two lines (not selectable), a slider its number between
 * arrows, an info row its text on the right. */
enum row_kind { ROW_SUB, ROW_TOGGLE, ROW_ACTION, ROW_LIST, ROW_SECTION, ROW_SLIDER, ROW_INFO };

typedef struct menu_view_row {
    int kind;
    int on; /* ROW_TOGGLE */
    char label[64];
    char value[48]; /* ROW_LIST / ROW_SLIDER / ROW_INFO: the text on the right */
} menu_view_row;

typedef struct menu_view {
    unsigned version; /* changes whenever anything below does */
    int open;
    char title[64];   /* page name, centre of the sub-bar */
    char counter[16]; /* "3/8", right of the sub-bar */
    char status[64];  /* note after an action, empty for none */
    int count;        /* rows in view */
    int cursor;       /* index into rows, -1 for none */
    int total, first; /* rows on the page, and the page row shown first (the scrollbar) */
    menu_view_row rows[MENU_VISIBLE];
    /* Side panel beside the menu (PS5 FUN_00158106): on pages registered with
     * menu_set_preview_page, while a row is highlighted. */
    int preview;               /* 0 none, else the menu_set_preview_page value */
    char preview_name[64];     /* the highlighted row */
    char preview_info[64];     /* the page title */
    /* A game texture for the middle box (menu_set_preview_text): its img://
     * url, dictionary (to stream it in) and size; empty url for none. */
    char preview_url[64];
    unsigned long long preview_dict;
    int preview_w, preview_h;
} menu_view;
/* Shows the side panel on `page` (1: vehicle / weapon lists, a 2:1 box under
 * the name as on PS5 pages 0x27 and 0x30; 2: a square box, the PS5's texture
 * browsers 0x07 / 0x09 / 0x0a), 0 removes it. */
void menu_set_preview_page(int page, int kind);
/* The panel shows only for rows whose value `has` accepts (PS5 FUN_00158106:
 * on 0x27 / 0x30 only when the item has a picture). Called under the menu
 * lock: it must not call back into menu_*. NULL: every row. */
typedef int (*menu_preview_fn)(int value);
void menu_set_preview_check(int page, menu_preview_fn has);
/* For features.c (side panel pictures): when the menu is open on a preview
 * page, that page and the values of the rows at cursor - 1, cursor and
 * cursor + 1 (-1 where there is no such row); returns 0 otherwise. */
int menu_preview_rows(int *page, int values[3]);

void menu_key(enum menu_key k);
int menu_is_open(void);
/* Copies the menu out if it changed since `version`; returns 0 when not. */
int menu_view_get(menu_view *out, unsigned version);

/* For features.c, which runs rows on the game's script thread. Pages and rows
 * are numbered as in menu_pages.h; menu_row finds a row by its label. */
typedef struct menu_event {
    int page, row;
    int value;     /* the row's value after the change */
    char text[48]; /* a text row's typed text (menu_set_text_row), else empty */
} menu_event;

/* Text entry (the PS5 menu's on-screen keyboard rows, "Type ..."): selecting
 * a text row starts typing into it; input.c hands the typed characters to
 * menu_text_input ('\b' rubs out, '\r' confirms, 27 cancels). Confirming
 * queues the row's event with the text. */
void menu_set_text_row(int page, int row);
int menu_typing(void);
void menu_text_input(int c);

int menu_row(int page, const char *label); /* -1 when not there */
/* A page built at run time from row definitions (kinds as in menu_pages.h). */
typedef struct menu_rowdef {
    const char *label;
    int kind, live;
    int page;                   /* ROW_SUB */
    const char *const *options; /* ROW_LIST */
    int min, max, step, value;
    int arg;                    /* ROW_SUB into a filled page */
} menu_rowdef;
void menu_set_page_rows(int page, const char *title, const menu_rowdef *defs, int count);
int menu_parent_of(int page); /* the page under `page` on the menu stack, -1 when not open */
int menu_current_page(void); /* the page on screen, -1 when the menu is closed */
int menu_page_arg(int page); /* the arg the page was last opened with (ROW_SUB arg) */
int menu_row_target(int page, int row);    /* a sub-menu row's page, else -1 */
void menu_mark_live(int page, int row);
void menu_set_page_todo(int page, const char *label); /* one non-live row */   /* actions on it no longer say "not ported yet" */
int menu_get(int page, int row);
void menu_set(int page, int row, int value);
/* A row's start value (kept by sliders, not saved as a change). */
void menu_set_default(int page, int row, int value);
/* Rows on screen at once, 1..MENU_VISIBLE (Settings > Layout). */
void menu_set_visible(int n);
int menu_get_visible(void);
void menu_set_info(int page, int row, const char *text);
int menu_get_info(int page, int row, char *out, size_t n); /* the info text; 1 if the row exists */
void menu_note(const char *text); /* the footer note */
/* Populates a runtime-filled page (NULL in menu_pages.h) with live rows. */
void menu_set_page_actions(int page, const char *const *labels, int count);
void menu_set_page_subs(int page, const char *const *labels, const int *targets, int count);
/* Submenu rows that all open `target`, each passing its index to target's fill. */
void menu_set_page_subs_arg(int page, const char *const *labels, int target, int count);
/* Fills `page` each time it is opened, from the opening row's arg: returns the
 * row count and sets the title (NULL keeps it), labels and base. Its rows are
 * live actions whose event value is base + row. Runs under the menu lock: it
 * must not call back into menu_*. */
typedef int (*menu_fill_fn)(int arg, const char **title, const char *const **labels, int *base);
void menu_set_fill(int page, menu_fill_fn fn);
/* For a filled page: row `row` of the page filled with `arg` opens a page
 * (returned, -1 for a plain action) with *sub_arg. Same lock rules. */
typedef int (*menu_fill_sub_fn)(int arg, int row, int *sub_arg);
void menu_set_fill_subs(int page, menu_fill_sub_fn fn);
/* Fills `page` again if it's the page on screen (its data changed). */
void menu_refill(int page);
/* The arg a static submenu row passes to its page's fill (default 0). */
void menu_set_row_arg(int page, int row, int arg);
/* The next row change (toggle, list, slider) or picked action, oldest first. */
int menu_take_event(menu_event *e);
/* Saved settings (leonida_settings.txt): load once, then take the rows to
 * turn back on as events; flush writes the file when something changed. */
void menu_settings_load(const wchar_t *path);
int menu_take_restored(menu_event *e);
void menu_settings_flush(void);
void menu_no_save(int page, int row); /* row -1: the whole page; for rows that mirror the game */
/* Settings > Save settings now: writes the file at once (to `path` if
 * nothing was loaded) and keeps saving there. */
void menu_settings_save_now(const wchar_t *path);
/* Settings > Disable all mods: live toggles off, live lists whose first
 * option is "Off..." / "Game..." back to it, except pages with skip[page]
 * set; the changes go to out[] (returns how many). */
int menu_disable_all(const unsigned char *skip, menu_event *out, int max);

/* Side panel text and texture for a page (PS5 FUN_00158106 on 0x07 / 0x09 /
 * 0x0a): for the highlighted row's value, the detail line (replacing the
 * page title), and optionally an img:// texture with its dictionary and
 * size. Called under the menu lock: it must not call back into menu_*. */
typedef void (*menu_preview_text_fn)(int value, char *info, size_t n, char *url, size_t un,
                                     unsigned long long *dict, int *w, int *h);
void menu_set_preview_text(int page, menu_preview_text_fn fn);

/* Settings > Language file (PS5 lang_tr, menu 0x132a8f; the table the
 * loader's helper builds from language.json, loader 0x110e00..0x1114b0):
 * every label, list value, info text, page title and note is shown through
 * the loaded table. Loads `path` (UTF-8 JSON object, English -> translation);
 * returns the texts loaded (>= 0) or the PS5's error code (-2 no file, -0x1b
 * too big, -0x56 not JSON, -5 read error) and writes the Language row's text
 * to status. menu_lang_off: English again ("off: English"). */
int menu_lang_load(const wchar_t *path, char *status, size_t n);
void menu_lang_off(char *status, size_t n);
/* lang_tr: the translation or english. Takes no lock: call it from the
 * thread that loads the file (the script tick) or a preview callback. */
const char *menu_lang_tr(const char *english);

/* Menu sounds (PS5 FUN_001391a1 with its table 0x1896b0): the menu queues a
 * sound index on navigation (0 open, 1 close, 2 up / down, 3 select, 4 back,
 * 5 a value changed, 6 refused); the script tick takes and plays them. -1
 * when none is queued. Pages set silent queue nothing on a selected action
 * (their action plays its own sound, as the PS5 Sounds page's command 2). */
int menu_take_sound(void);
void menu_set_page_silent(int page);
