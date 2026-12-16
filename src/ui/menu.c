#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/log.h"
#include "ui/menu.h"

typedef struct row {
    const char *label;
    int kind;
    int page;
    const char *const *options;
    const char *info;
    int min, max, step;
    int value;
    int live;
    char text[48];
    int arg;
    int set;    /* value explicitly set; do not reset slider to min */
    int nosave;
    int textin;      /* selecting starts text entry */
    int action_list; /* ROW_LIST: Left/Right changes value only; Select fires current value */
} row;

typedef struct page {
    const char *title;
    row *rows; /* NULL = populated dynamically */
    int count;
} page;

#include "data/menu_pages.h"

enum { P_MAIN = 0 };

static row placeholder = {"Empty", ROW_INFO, 0, NULL, "", 0, 0, 0, 0};

static const page *page_at(int pg) {
    static page empty;
    const page *p = &pages[pg];
    if (p->rows) return p;
    empty.title = p->title ? p->title : "?";
    empty.rows = &placeholder;
    empty.count = 1;
    return &empty;
}

#define DEPTH 8
static SRWLOCK lock = SRWLOCK_INIT;
static int open_;
static int depth;
static int stack[DEPTH];
static int cursors[DEPTH];
static int stack_args[DEPTH];
static int scroll;
static unsigned version = 1;
static char status[64];
static int sliders_set;
static struct {
    int on, page;
    row *r;
    char buf[48];
    int len;
} typing;

static int visible = MENU_VISIBLE;

static void fix_scroll(int count, int cursor) {
    if (cursor - 1 < scroll) scroll = cursor - 1; /* keep section heading above cursor visible */
    if (cursor >= scroll + visible) scroll = cursor - visible + 1;
    if (scroll > count - visible) scroll = count - visible;
    if (scroll < 0) scroll = 0;
}

static int list_len(const char *const *o) {
    int n = 0;
    while (o && o[n]) n++;
    return n;
}

static int step(const page *p, int cur, int dir) {
    for (int i = 0; i < p->count; i++) {
        cur = (cur + dir + p->count) % p->count;
        if (p->rows[cur].kind != ROW_SECTION) return cur;
    }
    return cur;
}

static menu_fill_fn fills[PAGE_COUNT];
static menu_fill_sub_fn fill_subs[PAGE_COUNT];
static unsigned char preview_pages[PAGE_COUNT];
static menu_preview_fn preview_checks[PAGE_COUNT];
static menu_preview_text_fn preview_texts[PAGE_COUNT];
static const char *tr(const char *english);
static void copy_utf8(char *dst, size_t cap, const char *src);
static row *filled[PAGE_COUNT];

static void fill(int pg, int arg) {
    const char *title = NULL;
    const char *const *labels = NULL;
    int base = 0;
    int count = fills[pg](arg, &title, &labels, &base);
    if (count <= 0 || !labels) return;
    row *arr = (row *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)count * sizeof(row));
    if (!arr) return;
    for (int i = 0; i < count; i++) {
        arr[i].label = labels[i];
        arr[i].kind = ROW_ACTION;
        arr[i].live = 1;
        arr[i].value = base + i;
        int sub_arg = 0, to = fill_subs[pg] ? fill_subs[pg](arg, i, &sub_arg) : -1;
        if (to >= 0 && to < PAGE_COUNT) arr[i].kind = ROW_SUB, arr[i].page = to, arr[i].arg = sub_arg;
    }
    if (filled[pg]) HeapFree(GetProcessHeap(), 0, filled[pg]);
    filled[pg] = arr;
    pages[pg].rows = arr;
    pages[pg].count = count;
    if (title) pages[pg].title = title;
}

static int page_args[PAGE_COUNT];

static void enter(int pg, int arg) {
    if (pg >= 0 && pg < PAGE_COUNT) page_args[pg] = arg;
    if (pg >= 0 && pg < PAGE_COUNT && fills[pg]) fill(pg, arg);
    const page *p = page_at(pg);
    stack_args[depth] = arg;
    stack[depth] = pg;
    cursors[depth] = step(p, p->count - 1, 1);
    depth++;
    scroll = 0;
}

#define EVENTS 32
static menu_event events[EVENTS];
static unsigned ev_head, ev_tail;

static volatile LONG settings_dirty;

static void push_event(int pg, const row *r) {
    if (r->live && r->kind != ROW_ACTION) InterlockedExchange(&settings_dirty, 1);
    if (!r->live || ev_tail - ev_head >= EVENTS) return;
    menu_event *e = &events[ev_tail++ % EVENTS];
    e->page = pg;
    e->row = (int)(r - pages[pg].rows);
    e->value = r->value;
    e->text[0] = 0;
    if (typing.r == r) strncpy_s(e->text, sizeof e->text, typing.buf, _TRUNCATE);
}

static int sounds[4], n_sounds;
static unsigned char silent_pages[PAGE_COUNT];
static void sound(int idx) {
    if (n_sounds < 4) sounds[n_sounds++] = idx;
}

int menu_take_sound(void) {
    AcquireSRWLockExclusive(&lock);
    int out = -1;
    if (n_sounds) {
        out = sounds[0];
        for (int i = 1; i < n_sounds; i++) sounds[i - 1] = sounds[i];
        n_sounds--;
    }
    ReleaseSRWLockExclusive(&lock);
    return out;
}

void menu_set_page_silent(int pg) {
    if (pg >= 0 && pg < PAGE_COUNT) silent_pages[pg] = 1;
}

static void slide(row *r, int dir) {
    int v = r->value + dir * r->step;
    if (v > r->max) v = r->min;
    if (v < r->min) v = r->max;
    r->value = v;
}

static void key_locked(enum menu_key k) {
    if (!sliders_set) {
        sliders_set = 1;
        for (int pg = 0; pg < PAGE_COUNT; pg++)
            for (int i = 0; pages[pg].rows && i < pages[pg].count; i++)
                if (pages[pg].rows[i].kind == ROW_SLIDER && !pages[pg].rows[i].set)
                    pages[pg].rows[i].value = pages[pg].rows[i].min;
    }
    if (k == KEY_TOGGLE) {
        typing.on = 0;
        open_ = !open_;
        sound(open_ ? 0 : 1);
        if (open_ && depth == 0) enter(P_MAIN, 0);
        status[0] = 0;
        log_printf("menu: %s", open_ ? "open" : "closed");
        return;
    }
    if (!open_) return;
    const page *p = page_at(stack[depth - 1]);
    int *cur = &cursors[depth - 1];
    row *r = &p->rows[*cur];
    status[0] = 0;
    switch (k) {
    case KEY_UP:
        *cur = step(p, *cur, -1);
        sound(2);
        break;
    case KEY_DOWN:
        *cur = step(p, *cur, 1);
        sound(2);
        break;
    case KEY_LEFT:
    case KEY_RIGHT: {
        int dir = k == KEY_RIGHT ? 1 : -1;
        if (r->kind == ROW_LIST) {
            int n = list_len(r->options);
            if (n) r->value = (r->value + dir + n) % n;
        } else if (r->kind == ROW_SLIDER) {
            slide(r, dir);
        } else if (r->kind == ROW_TOGGLE) {
            r->value = !r->value;
        }
        if (r->kind == ROW_LIST || r->kind == ROW_SLIDER || r->kind == ROW_TOGGLE) {
            if (!r->action_list) push_event(stack[depth - 1], r);
            sound(5);
        }
        break;
    }
    case KEY_SELECT:
        if (r->kind == ROW_SUB && depth < DEPTH) {
            enter(r->page, r->arg);
            sound(3);
        } else if (r->kind == ROW_TOGGLE) {
            r->value = !r->value;
            push_event(stack[depth - 1], r);
            sound(5);
        } else if (r->kind == ROW_LIST) {
            if (r->action_list) {
                push_event(stack[depth - 1], r);
                sound(3);
            } else {
                int n = list_len(r->options);
                if (n) r->value = (r->value + 1) % n;
                push_event(stack[depth - 1], r);
                sound(5);
            }
        } else if (r->kind == ROW_SLIDER) {
            push_event(stack[depth - 1], r);
        } else if (r->kind == ROW_ACTION && r->textin && r->live) {
            typing.on = 1, typing.page = stack[depth - 1], typing.r = r, typing.len = 0, typing.buf[0] = 0;
            sound(3);
        } else if (r->kind == ROW_ACTION) {
            if (r->live) {
                push_event(stack[depth - 1], r);
                if (!silent_pages[stack[depth - 1]]) sound(3);
            } else {
                _snprintf_s(status, sizeof status, _TRUNCATE, "%s: unavailable", r->label);
                sound(6);
            }
        }
        log_printf("menu: select \"%s\" on \"%s\"", r->label, p->title);
        break;
    case KEY_BACK:
        if (depth > 1) {
            depth--;
            scroll = 0;
            sound(4);
            {
                /* Re-fill recursive dynamic pages with their parent's arg. */
                int pg = stack[depth - 1];
                page_args[pg] = stack_args[depth - 1];
                if (fills[pg]) {
                    fill(pg, stack_args[depth - 1]);
                    if (cursors[depth - 1] >= pages[pg].count) cursors[depth - 1] = pages[pg].count ? pages[pg].count - 1 : 0;
                }
            }
        } else {
            open_ = 0;
            sound(1);
            log_printf("menu: closed");
        }
        break;
    default:
        break;
    }
    p = page_at(stack[depth - 1]);
    fix_scroll(p->count, cursors[depth - 1]);
}

void menu_set_text_row(int pg, int i) {
    AcquireSRWLockExclusive(&lock);
    if (pg >= 0 && pg < PAGE_COUNT && pages[pg].rows && i >= 0 && i < pages[pg].count)
        pages[pg].rows[i].textin = pages[pg].rows[i].live = 1;
    ReleaseSRWLockExclusive(&lock);
}

int menu_typing(void) { return *(volatile int *)&typing.on && *(volatile int *)&open_; }

void menu_text_input(int c) {
    AcquireSRWLockExclusive(&lock);
    if (typing.on) {
        if (c == '\b') {
            if (typing.len) typing.buf[--typing.len] = 0;
        } else if (c == 27) {
            typing.on = 0;
            typing.r = NULL;
        } else if (c == '\r') {
            typing.on = 0;
            log_printf("menu: typed \"%s\" into \"%s\"", typing.buf, typing.r->label);
            if (typing.len) push_event(typing.page, typing.r);
            typing.r = NULL;
        } else if (c >= 0x20 && c < 0x7f && typing.len < (int)sizeof typing.buf - 1) {
            typing.buf[typing.len++] = (char)c;
            typing.buf[typing.len] = 0;
        }
        version++;
    }
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_fill_subs(int pg, menu_fill_sub_fn fn) {
    if (pg >= 0 && pg < PAGE_COUNT) fill_subs[pg] = fn;
}

void menu_set_preview_page(int pg, int kind) {
    if (pg < 0 || pg >= PAGE_COUNT) return;
    AcquireSRWLockExclusive(&lock);
    preview_pages[pg] = (unsigned char)kind;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_preview_check(int pg, menu_preview_fn has) {
    if (pg < 0 || pg >= PAGE_COUNT) return;
    AcquireSRWLockExclusive(&lock);
    preview_checks[pg] = has;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_preview_text(int pg, menu_preview_text_fn fn) {
    if (pg < 0 || pg >= PAGE_COUNT) return;
    AcquireSRWLockExclusive(&lock);
    preview_texts[pg] = fn;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

int menu_preview_rows(int *page_out, int values[3]) {
    AcquireSRWLockShared(&lock);
    int pg = open_ && depth ? stack[depth - 1] : -1, ok = 0;
    if (pg >= 0 && pg < PAGE_COUNT && preview_pages[pg]) {
        const page *p = page_at(pg);
        int cur = cursors[depth - 1];
        for (int k = 0; k < 3; k++) {
            int i = cur - 1 + k;
            values[k] = i >= 0 && i < p->count && p->rows[i].kind != ROW_SECTION ? p->rows[i].value : -1;
        }
        *page_out = pg;
        ok = 1;
    }
    ReleaseSRWLockShared(&lock);
    return ok;
}

void menu_refill(int pg) {
    AcquireSRWLockExclusive(&lock);
    if (open_ && depth > 0 && stack[depth - 1] == pg && pg >= 0 && pg < PAGE_COUNT && fills[pg]) {
        fill(pg, stack_args[depth - 1]);
        int *cur = &cursors[depth - 1];
        if (*cur >= pages[pg].count) *cur = pages[pg].count ? pages[pg].count - 1 : 0;
        fix_scroll(pages[pg].count, *cur);
        version++;
    }
    ReleaseSRWLockExclusive(&lock);
}

void menu_key(enum menu_key k) {
    AcquireSRWLockExclusive(&lock);
    key_locked(k);
    version++;
    ReleaseSRWLockExclusive(&lock);
}

int menu_is_open(void) { return *(volatile int *)&open_; }

int menu_view_get(menu_view *v, unsigned have) {
    AcquireSRWLockShared(&lock);
    if (have == version) {
        ReleaseSRWLockShared(&lock);
        return 0;
    }
    memset(v, 0, sizeof *v);
    v->version = version;
    v->open = open_;
    v->cursor = -1;
    if (depth > 0) {
        const page *p = page_at(stack[depth - 1]);
        int cur = cursors[depth - 1];
        copy_utf8(v->title, sizeof v->title, tr(p->title));
        copy_utf8(v->status, sizeof v->status, tr(status));
        if (typing.on) copy_utf8(v->status, sizeof v->status, tr("Type, then Enter (Esc cancels)"));
        int selectable = 0, index = 0;
        for (int i = 0; i < p->count; i++)
            if (p->rows[i].kind != ROW_SECTION) {
                selectable++;
                if (i <= cur) index++;
            }
        _snprintf_s(v->counter, sizeof v->counter, _TRUNCATE, "%d/%d", index, selectable);
        v->total = p->count;
        v->first = scroll;
        for (int i = 0; i < visible && scroll + i < p->count; i++) {
            const row *r = &p->rows[scroll + i];
            menu_view_row *o = &v->rows[i];
            o->kind = r->kind;
            o->on = r->kind == ROW_TOGGLE && r->value;
            copy_utf8(o->label, sizeof o->label, tr(r->label));
            if (r->kind == ROW_LIST && list_len(r->options))
                copy_utf8(o->value, sizeof o->value, tr(r->options[r->value]));
            else if (r->kind == ROW_SLIDER)
                _snprintf_s(o->value, sizeof o->value, _TRUNCATE, "%d", r->value);
            else if (r->kind == ROW_INFO && r->text[0])
                copy_utf8(o->value, sizeof o->value, tr(r->text));
            else if (r->kind == ROW_INFO && r->info)
                copy_utf8(o->value, sizeof o->value, tr(r->info));
            if (typing.on && typing.r == r) _snprintf_s(o->value, sizeof o->value, _TRUNCATE, "%s_", typing.buf);
            v->count++;
        }
        v->cursor = cur - scroll;
        int pg = stack[depth - 1];
        if (pg >= 0 && pg < PAGE_COUNT && preview_pages[pg] && cur >= 0 && cur < p->count &&
            p->rows[cur].kind != ROW_SECTION && p->rows[cur].label && p->rows[cur].label[0] &&
            (!preview_checks[pg] || preview_checks[pg](p->rows[cur].value))) {
            v->preview = preview_pages[pg];
            strncpy_s(v->preview_name, sizeof v->preview_name, p->rows[cur].label, _TRUNCATE);
            copy_utf8(v->preview_info, sizeof v->preview_info, tr(p->title ? p->title : ""));
            if (preview_texts[pg])
                preview_texts[pg](p->rows[cur].value, v->preview_info, sizeof v->preview_info, v->preview_url,
                                  sizeof v->preview_url, &v->preview_dict, &v->preview_w, &v->preview_h);
        }
    }
    ReleaseSRWLockShared(&lock);
    return 1;
}

int menu_row(int pg, const char *label) {
    if (pg < 0 || pg >= PAGE_COUNT || !pages[pg].rows) return -1;
    for (int i = 0; i < pages[pg].count; i++)
        if (!strcmp(pages[pg].rows[i].label, label)) return i;
    return -1;
}

static row *row_at(int pg, int i) {
    if (pg < 0 || pg >= PAGE_COUNT || !pages[pg].rows || i < 0 || i >= pages[pg].count) return NULL;
    return &pages[pg].rows[i];
}

void menu_mark_live(int pg, int i) {
    AcquireSRWLockExclusive(&lock);
    row *r = row_at(pg, i);
    if (r) r->live = 1;
    ReleaseSRWLockExclusive(&lock);
}

int menu_get(int pg, int i) {
    AcquireSRWLockShared(&lock);
    row *r = row_at(pg, i);
    int v = r ? r->value : 0;
    ReleaseSRWLockShared(&lock);
    return v;
}

void menu_set(int pg, int i, int value) {
    AcquireSRWLockExclusive(&lock);
    row *r = row_at(pg, i);
    if (r && r->value != value) {
        r->value = value;
        version++;
        if (r->live && (r->kind == ROW_TOGGLE || r->kind == ROW_SLIDER || r->kind == ROW_LIST))
            InterlockedExchange(&settings_dirty, 1);
    }
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_default(int pg, int i, int value) {
    AcquireSRWLockExclusive(&lock);
    row *r = row_at(pg, i);
    if (r) {
        r->value = value;
        r->set = 1;
        version++;
    }
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_action_list(int pg, int i) {
    AcquireSRWLockExclusive(&lock);
    row *r = row_at(pg, i);
    if (r) {
        r->action_list = 1;
        r->nosave = 1;
    }
    ReleaseSRWLockExclusive(&lock);
}

int menu_get_visible(void) { return *(volatile int *)&visible; }

void menu_set_visible(int n) {
    if (n < 1) n = 1;
    if (n > MENU_VISIBLE) n = MENU_VISIBLE;
    AcquireSRWLockExclusive(&lock);
    if (visible != n) {
        visible = n;
        if (depth > 0) fix_scroll(page_at(stack[depth - 1])->count, cursors[depth - 1]);
        version++;
    }
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_info(int pg, int i, const char *text) {
    AcquireSRWLockExclusive(&lock);
    row *r = row_at(pg, i);
    if (r && strcmp(r->text, text)) {
        strncpy_s(r->text, sizeof r->text, text, _TRUNCATE);
        version++;
    }
    ReleaseSRWLockExclusive(&lock);
}

int menu_get_info(int pg, int i, char *out, size_t n) {
    AcquireSRWLockShared(&lock);
    const row *r = row_at(pg, i);
    if (n) out[0] = 0;
    if (r && n) strncpy_s(out, n, r->text, _TRUNCATE);
    ReleaseSRWLockShared(&lock);
    return r != NULL;
}

void menu_note(const char *text) {
    AcquireSRWLockExclusive(&lock);
    strncpy_s(status, sizeof status, text, _TRUNCATE);
    version++;
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_page_actions(int pg, const char *const *labels, int count) {
    if (pg < 0 || pg >= PAGE_COUNT || !labels || count <= 0) return;
    row *arr = (row *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)count * sizeof(row));
    if (!arr) return;
    for (int i = 0; i < count; i++) {
        arr[i].label = labels[i];
        arr[i].kind = ROW_ACTION;
        arr[i].live = 1;
    }
    AcquireSRWLockExclusive(&lock);
    pages[pg].rows = arr;
    pages[pg].count = count;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_page_subs(int pg, const char *const *labels, const int *targets, int count) {
    if (pg < 0 || pg >= PAGE_COUNT || !labels || !targets || count <= 0) return;
    row *arr = (row *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)count * sizeof(row));
    if (!arr) return;
    for (int i = 0; i < count; i++) {
        arr[i].label = labels[i];
        arr[i].kind = ROW_SUB;
        arr[i].page = targets[i];
        arr[i].live = 1;
    }
    AcquireSRWLockExclusive(&lock);
    pages[pg].rows = arr;
    pages[pg].count = count;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_page_subs_arg(int pg, const char *const *labels, int target, int count) {
    if (pg < 0 || pg >= PAGE_COUNT || !labels || count <= 0) return;
    row *arr = (row *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)count * sizeof(row));
    if (!arr) return;
    for (int i = 0; i < count; i++) {
        arr[i].label = labels[i];
        arr[i].kind = ROW_SUB;
        arr[i].page = target;
        arr[i].arg = i;
        arr[i].live = 1;
    }
    AcquireSRWLockExclusive(&lock);
    pages[pg].rows = arr;
    pages[pg].count = count;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

int menu_parent_of(int pg) {
    AcquireSRWLockShared(&lock);
    int out = -1;
    for (int d = 1; d < depth; d++)
        if (stack[d] == pg) out = stack[d - 1];
    ReleaseSRWLockShared(&lock);
    return out;
}

int menu_current_page(void) {
    AcquireSRWLockShared(&lock);
    int pg = open_ && depth ? stack[depth - 1] : -1;
    ReleaseSRWLockShared(&lock);
    return pg;
}

int menu_page_arg(int pg) { return pg >= 0 && pg < PAGE_COUNT ? page_args[pg] : 0; }

void menu_set_page_rows(int pg, const char *title, const menu_rowdef *defs, int count) {
    if (pg < 0 || pg >= PAGE_COUNT || !defs || count <= 0) return;
    row *arr = (row *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)count * sizeof(row));
    if (!arr) return;
    for (int i = 0; i < count; i++) {
        arr[i].label = defs[i].label;
        arr[i].kind = defs[i].kind;
        arr[i].page = defs[i].page;
        arr[i].options = defs[i].options;
        arr[i].min = defs[i].min;
        arr[i].max = defs[i].max;
        arr[i].step = defs[i].step ? defs[i].step : 1;
        arr[i].value = defs[i].value;
        arr[i].live = defs[i].live;
        arr[i].arg = defs[i].arg;
        arr[i].set = 1;
    }
    AcquireSRWLockExclusive(&lock);
    pages[pg].rows = arr;
    pages[pg].count = count;
    if (title) pages[pg].title = title;
    for (int d = 0; d < depth; d++)
        if (stack[d] == pg && cursors[d] >= count) cursors[d] = count - 1;
    version++;
    ReleaseSRWLockExclusive(&lock);
}

int menu_row_target(int pg, int i) {
    AcquireSRWLockShared(&lock);
    row *r = row_at(pg, i);
    int t = r && r->kind == ROW_SUB ? r->page : -1;
    ReleaseSRWLockShared(&lock);
    return t;
}

void menu_set_row_arg(int pg, int i, int arg) {
    AcquireSRWLockExclusive(&lock);
    row *r = row_at(pg, i);
    if (r) r->arg = arg;
    ReleaseSRWLockExclusive(&lock);
}

void menu_set_fill(int pg, menu_fill_fn fn) {
    if (pg < 0 || pg >= PAGE_COUNT) return;
    AcquireSRWLockExclusive(&lock);
    fills[pg] = fn;
    ReleaseSRWLockExclusive(&lock);
}

int menu_take_event(menu_event *e) {
    AcquireSRWLockExclusive(&lock);
    int got = ev_head != ev_tail;
    if (got) *e = events[ev_head++ % EVENTS];
    ReleaseSRWLockExclusive(&lock);
    return got;
}

/* Saved settings: "page\trow\tvalue\tlabel" per line. */
static wchar_t settings_path[MAX_PATH];
static int settings_on;
#define RESTORED 512
static menu_event restored[RESTORED];
static int n_restored, restored_at;
static char kept_lines[8192]; /* unmatched saved lines preserved verbatim on flush */
static size_t kept_len;

static int saved_kind(const row *r) {
    return r->live && !r->nosave && (r->kind == ROW_TOGGLE || r->kind == ROW_SLIDER || r->kind == ROW_LIST);
}

static row *find_saved(int pg, int i, const char *label) {
    row *r = row_at(pg, i);
    if (r && r->label && !strcmp(r->label, label)) return r;
    if (pg < 0 || pg >= PAGE_COUNT || !pages[pg].rows) return NULL;
    for (int k = 0; k < pages[pg].count; k++)
        if (pages[pg].rows[k].label && !strcmp(pages[pg].rows[k].label, label)) return &pages[pg].rows[k];
    return NULL;
}

void menu_settings_load(const wchar_t *path) {
    wcsncpy_s(settings_path, MAX_PATH, path, _TRUNCATE);
    settings_on = 1;
    kept_len = 0; /* reset so reloads don't duplicate unmatched lines */
    FILE *f = NULL;
    if (_wfopen_s(&f, path, L"r") || !f) {
        log_printf("menu: no saved settings yet");
        return;
    }
    char line[256];
    int got = 0;
    AcquireSRWLockExclusive(&lock);
    while (fgets(line, sizeof line, f)) {
        int pg, i, v, off = 0;
        if (sscanf_s(line, "%d\t%d\t%d\t%n", &pg, &i, &v, &off) != 3 || !off) continue;
        char *label = line + off;
        label[strcspn(label, "\r\n")] = 0;
        row *r = find_saved(pg, i, label);
        if (r && !saved_kind(r)) continue;
        if (!r) {
            int w = _snprintf_s(kept_lines + kept_len, sizeof kept_lines - kept_len, _TRUNCATE, "%d\t%d\t%d\t%s\n", pg,
                                i, v, label);
            if (w > 0) kept_len += (size_t)w;
            continue;
        }
        if (r->kind == ROW_TOGGLE) v = !!v;
        else if (r->kind == ROW_SLIDER) v = v < r->min ? r->min : v > r->max ? r->max : v;
        else {
            int n = list_len(r->options);
            if (v < 0 || v >= n) continue;
        }
        int start = r->kind == ROW_SLIDER && !r->set && !sliders_set ? r->min : r->value;
        r->value = v;
        r->set = 1;
        got++;
        if (v != start && n_restored < RESTORED) {
            menu_event *e = &restored[n_restored++];
            e->page = pg;
            e->row = (int)(r - pages[pg].rows);
            e->value = v;
        }
    }
    version++;
    ReleaseSRWLockExclusive(&lock);
    fclose(f);
    /* Restore lists/sliders before toggles that may depend on them. */
    for (int a = 0; a < n_restored; a++)
        for (int b = a + 1; b < n_restored; b++) {
            int ka = pages[restored[a].page].rows[restored[a].row].kind == ROW_TOGGLE;
            int kb = pages[restored[b].page].rows[restored[b].row].kind == ROW_TOGGLE;
            if (ka > kb) {
                menu_event t = restored[a];
                restored[a] = restored[b];
                restored[b] = t;
            }
        }
    log_printf("menu: %d saved settings loaded, %d to turn back on", got, n_restored);
}

int menu_take_restored(menu_event *e) {
    if (restored_at >= n_restored) return 0;
    *e = restored[restored_at++];
    return 1;
}

void menu_settings_flush(void) {
    if (!settings_on || !InterlockedExchange(&settings_dirty, 0)) return;
    wchar_t tmp[MAX_PATH];
    _snwprintf_s(tmp, MAX_PATH, _TRUNCATE, L"%s.tmp", settings_path);
    FILE *f = NULL;
    if (_wfopen_s(&f, tmp, L"w") || !f) return;
    AcquireSRWLockShared(&lock);
    for (int pg = 0; pg < PAGE_COUNT; pg++)
        for (int i = 0; pages[pg].rows && i < pages[pg].count; i++) {
            const row *r = &pages[pg].rows[i];
            if (!saved_kind(r) || !r->label) continue;
            fprintf(f, "%d\t%d\t%d\t%s\n", pg, i, r->value, r->label);
        }
    ReleaseSRWLockShared(&lock);
    if (kept_len) fwrite(kept_lines, 1, kept_len, f);
    fclose(f);
    if (!MoveFileExW(tmp, settings_path, MOVEFILE_REPLACE_EXISTING)) DeleteFileW(tmp);
}

void menu_no_save(int pg, int i) {
    AcquireSRWLockExclusive(&lock);
    if (i < 0) {
        for (int k = 0; pg >= 0 && pg < PAGE_COUNT && pages[pg].rows && k < pages[pg].count; k++)
            pages[pg].rows[k].nosave = 1;
    } else {
        row *r = row_at(pg, i);
        if (r) r->nosave = 1;
    }
    ReleaseSRWLockExclusive(&lock);
}

int menu_disable_all(const unsigned char *skip, menu_event *out, int max) {
    int n = 0;
    AcquireSRWLockExclusive(&lock);
    for (int pg = 0; pg < PAGE_COUNT && n < max; pg++) {
        if ((skip && skip[pg]) || !pages[pg].rows || pages[pg].rows == filled[pg]) continue;
        for (int i = 0; i < pages[pg].count && n < max; i++) {
            row *r = &pages[pg].rows[i];
            if (!r->live || !r->value) continue;
            const char *o0 = r->kind == ROW_LIST && r->options ? r->options[0] : NULL;
            if (r->kind != ROW_TOGGLE && !(o0 && (!strncmp(o0, "Off", 3) || !strncmp(o0, "Game", 4)))) continue;
            r->value = 0;
            out[n].page = pg, out[n].row = i, out[n].value = 0, out[n].text[0] = 0;
            n++;
        }
    }
    if (n) {
        version++;
        InterlockedExchange(&settings_dirty, 1);
    }
    ReleaseSRWLockExclusive(&lock);
    return n;
}

void menu_settings_save_now(const wchar_t *path) {
    if (!settings_on) {
        wcsncpy_s(settings_path, MAX_PATH, path, _TRUNCATE);
        settings_on = 1;
    }
    InterlockedExchange(&settings_dirty, 1);
    menu_settings_flush();
}

/* Translation table layout: [count, size, {fnv1a_hash, offset} * count, NUL strings...]. */
static uint32_t *lang_tab;

static uint32_t fnv1a(const char *s) {
    uint32_t h = 0x811c9dc5u;
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x1000193u;
    return h;
}

static const char *tr(const char *english) {
    const uint32_t *t = lang_tab;
    if (!t || !english || !*english) return english;
    uint32_t count = t[0], size = t[1];
    if (size > 0x20000 || (uint64_t)count * 8 + 8 > size) return english;
    uint32_t h = fnv1a(english), lo = 0, hi = count;
    while (lo < hi) {
        uint32_t mid = (lo + hi) >> 1;
        if (t[mid * 2 + 2] < h) lo = mid + 1;
        else hi = mid;
    }
    if (lo >= count || t[lo * 2 + 2] != h) return english;
    uint32_t off = t[lo * 2 + 3];
    const char *s = (const char *)t + off;
    for (uint32_t i = 0;; i++) {
        if (i > 0x78 || off + i >= size) return english;
        if (!s[i]) return s;
    }
}

const char *menu_lang_tr(const char *english) { return tr(english); }

/* UTF-8 safe copy: never splits a multi-byte sequence. */
static void copy_utf8(char *dst, size_t cap, const char *src) {
    if (!cap) return;
    size_t n = 0;
    if (src)
        while (src[n] && n < cap - 1) n++;
    if (src && src[n])
        while (n > 0 && ((uint8_t)src[n] & 0xc0) == 0x80) n--;
    if (n) memcpy(dst, src, n);
    dst[n] = 0;
}

typedef struct lj {
    const uint8_t *p, *end;
} lj;

static void lj_ws(lj *j) {
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r')) j->p++;
}

static int lj_hex4(lj *j, uint32_t *v) {
    *v = 0;
    for (int i = 0; i < 4; i++) {
        if (j->p >= j->end) return -1;
        uint8_t c = *j->p++;
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        *v = *v << 4 | (uint32_t)d;
    }
    return 0;
}

static int lj_str(lj *j, char *out) {
    if (j->p >= j->end || *j->p != '"') return -1;
    j->p++;
    char *o = out;
    while (1) {
        if (j->p >= j->end) return -1;
        uint8_t c = *j->p++;
        if (c == '"') break;
        if (c < 0x20) return -1;
        if (c != '\\') {
            *o++ = (char)c;
            continue;
        }
        if (j->p >= j->end) return -1;
        uint8_t e = *j->p++;
        uint32_t u;
        switch (e) {
        case '"': case '\\': case '/': u = e; break;
        case 'b': u = 8; break;
        case 'f': u = 12; break;
        case 'n': u = 10; break;
        case 'r': u = 13; break;
        case 't': u = 9; break;
        case 'u':
            if (lj_hex4(j, &u)) return -1;
            if ((u & 0xfc00) == 0xdc00) return -1;
            if ((u & 0xfc00) == 0xd800) {
                uint32_t lo;
                if (j->end - j->p < 6 || j->p[0] != '\\' || j->p[1] != 'u') return -1;
                j->p += 2;
                if (lj_hex4(j, &lo) || (lo & 0xfc00) != 0xdc00) return -1;
                u = 0x10000 + ((u - 0xd800) << 10) + (lo - 0xdc00);
            }
            break;
        default:
            return -1;
        }
        if (u < 0x80) {
            *o++ = (char)u;
        } else if (u < 0x800) {
            *o++ = (char)(0xc0 | u >> 6), *o++ = (char)(0x80 | (u & 0x3f));
        } else if (u < 0x10000) {
            *o++ = (char)(0xe0 | u >> 12), *o++ = (char)(0x80 | (u >> 6 & 0x3f)), *o++ = (char)(0x80 | (u & 0x3f));
        } else {
            *o++ = (char)(0xf0 | u >> 18), *o++ = (char)(0x80 | (u >> 12 & 0x3f));
            *o++ = (char)(0x80 | (u >> 6 & 0x3f)), *o++ = (char)(0x80 | (u & 0x3f));
        }
    }
    *o = 0;
    return (int)(o - out);
}

typedef struct lj_ent {
    uint32_t hash, index, voff;
} lj_ent;

static int lj_cmp(const void *a, const void *b) {
    const lj_ent *x = a, *y = b;
    if (x->hash != y->hash) return x->hash < y->hash ? -1 : 1;
    return x->index < y->index ? -1 : x->index > y->index;
}

static int lj_brand_dropped(const char *k, const char *v) {
    static const char *const names[] = {"Florida", "FLORIDA", "DiM", "github.com/dim-ghub/Florida"};
    for (int i = 0; i < 4; i++)
        if (strstr(k, names[i]) && !strstr(v, names[i])) return 1;
    return 0;
}

static int lang_build(const uint8_t *buf, size_t len, uint32_t **out, int *line, int *col, int *dropped) {
    enum { MAX_E = 0x2000, LIMIT = 0x20000 };
    lj j = {buf, buf + len};
    if (len > 2 && buf[0] == 0xef && buf[1] == 0xbb && buf[2] == 0xbf) j.p += 3;
    char *keys = HeapAlloc(GetProcessHeap(), 0, len + 1);
    char *vals = HeapAlloc(GetProcessHeap(), 0, len + 1);
    lj_ent *ents = HeapAlloc(GetProcessHeap(), 0, sizeof(lj_ent) * MAX_E);
    int rc = -0x56;
    uint32_t n = 0, index = 0;
    size_t voff = 0;
    *dropped = 0;
    if (!keys || !vals || !ents) {
        rc = -12;
        goto done;
    }
    lj_ws(&j);
    if (j.p >= j.end || *j.p++ != '{') goto bad;
    lj_ws(&j);
    if (j.p < j.end && *j.p == '}') {
        j.p++;
    } else {
        while (1) {
            lj_ws(&j);
            if (lj_str(&j, keys) < 0) goto bad;
            lj_ws(&j);
            if (j.p >= j.end || *j.p++ != ':') goto bad;
            lj_ws(&j);
            char *v = vals + voff;
            int vl = lj_str(&j, v);
            if (vl < 0) goto bad;
            for (char *c = v; *c; c++)
                if (*c == '<') *c = '(';
                else if (*c == '>') *c = ')';
            if (*v && lj_brand_dropped(keys, v)) *v = 0, ++*dropped;
            if (keys[0] == '_') *v = 0;
            if (n < MAX_E) {
                ents[n].hash = fnv1a(keys);
                ents[n].index = index++;
                ents[n].voff = (uint32_t)voff;
                n++;
            }
            voff += (size_t)vl + 1;
            lj_ws(&j);
            if (j.p >= j.end) goto bad;
            if (*j.p == ',') {
                j.p++;
                continue;
            }
            if (*j.p++ != '}') goto bad;
            break;
        }
    }
    lj_ws(&j);
    if (j.p < j.end) goto bad;
    qsort(ents, n, sizeof *ents, lj_cmp);
    /* Deduplicate by hash (first wins) and drop empty translations. */
    uint32_t kept = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (i && ents[i].hash == ents[i - 1].hash) continue;
        if (!vals[ents[i].voff]) continue;
        ents[kept++] = ents[i];
    }
    uint32_t size = kept * 8 + 8;
    rc = -0x1b;
    if (size > LIMIT) goto done;
    for (uint32_t i = 0; i < kept; i++) size += (uint32_t)strlen(vals + ents[i].voff) + 1;
    if (size > LIMIT) goto done;
    uint32_t *t = HeapAlloc(GetProcessHeap(), 0, size);
    if (!t) {
        rc = -12;
        goto done;
    }
    t[0] = kept, t[1] = size;
    uint32_t at = kept * 8 + 8;
    for (uint32_t i = 0; i < kept; i++) {
        size_t l = strlen(vals + ents[i].voff) + 1;
        memcpy((char *)t + at, vals + ents[i].voff, l);
        t[i * 2 + 2] = ents[i].hash;
        t[i * 2 + 3] = at;
        at += (uint32_t)l;
    }
    *out = t;
    rc = 0;
    goto done;
bad:
    *line = 1, *col = 1;
    for (const uint8_t *c = buf; c < j.p && c < j.end; c++) {
        if (*c == '\n') ++*line, *col = 1;
        else ++*col;
    }
    rc = -0x56;
done:
    if (keys) HeapFree(GetProcessHeap(), 0, keys);
    if (vals) HeapFree(GetProcessHeap(), 0, vals);
    if (ents) HeapFree(GetProcessHeap(), 0, ents);
    return rc;
}

static void lang_swap(uint32_t *t) {
    AcquireSRWLockExclusive(&lock);
    uint32_t *old = lang_tab;
    lang_tab = t;
    version++;
    ReleaseSRWLockExclusive(&lock);
    if (old) HeapFree(GetProcessHeap(), 0, old);
}

void menu_lang_off(char *status, size_t n) {
    lang_swap(NULL);
    copy_utf8(status, n, "off: English");
}

int menu_lang_load(const wchar_t *path, char *status, size_t n) {
    lang_swap(NULL); /* reset to English first so error statuses below stay untranslated */
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    int rc, line = 0, col = 0, dropped = 0;
    uint32_t *t = NULL;
    uint8_t *buf = NULL;
    DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE) {
        rc = GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? -2 : -5;
    } else {
        buf = HeapAlloc(GetProcessHeap(), 0, 0x100001);
        rc = !buf || !ReadFile(h, buf, 0x100001, &got, NULL) ? -5 : got > 0x100000 ? -0x1b : 0;
        CloseHandle(h);
        if (!rc) rc = lang_build(buf, got, &t, &line, &col, &dropped);
    }
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    if (dropped) log_printf("lang: %d translation(s) without the menu's name (Florida, DiM...) left in English", dropped);
    if (rc == -0x56) log_printf("lang: language.json: not valid JSON at line %d, column %d (menu stays English)", line, col);
    if (!rc) {
        lang_swap(t);
        _snprintf_s(status, n, _TRUNCATE, "%s %u", tr("texts loaded:"), t[0]);
        log_printf("lang: %u texts (%u bytes)", t[0], t[1]);
        return (int)t[0];
    }
    const char *m = rc == -0x56 ? "language.json is not valid JSON (loader.log)"
                    : rc == -0x1b ? "language.json too big: English"
                    : rc == -2    ? "no language.json: English"
                                  : "read error: English";
    copy_utf8(status, n, m);
    log_printf("lang: language.json res %d", rc);
    return rc;
}
