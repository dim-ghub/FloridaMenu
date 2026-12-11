/* Part of features.c, compiled only through it: Layout, Theme media, sounds, Language file, Settings 0x34, Title font. */
/* ---- Settings > Layout (PS5 page 0x3c) ----
 * The PS5 keeps these in its shared block (0x9200000864..) and its panel
 * code (FUN_00154c28) sizes and places the menu from them; here ui.c does
 * the same (ui_layout_set). "Reset layout" puts back the PS5's defaults
 * (0x199980). Row icons, Blur and Animations stay off: the Xbox panel
 * doesn't draw the PS5's row icons, blurred backdrop or open animation. */
#define PG_LAYOUT_PAGE 0x3c
enum { LY_SCALE, LY_WIDTH, LY_ROWS, LY_HEADER, LY_ROW, LY_CORNER, LY_ANCHOR, LY_HOFF, LY_VOFF, LY_HDRIMG, LY_LINK,
       LY_FOOTER, LY_SCROLL, LY_VERSION, LY_N };
static const char *const ly_labels[LY_N] = {"Menu scale", "Menu width", "Max visible options", "Header height",
                                            "Row height", "Corner radius", "Anchor", "Horizontal offset",
                                            "Vertical offset", "Header images", "Link text", "Footer", "Scrollbar",
                                            "Version text"};
static int ly_row[LY_N];

static void layout_defaults(void) {
    const ui_layout d = UI_LAYOUT_DEFAULT;
    const int v[LY_N] = {d.scale, d.width, d.max_rows, d.header, d.row, d.corner, d.anchor, d.hoff, d.voff,
                         d.header_images, d.link, d.footer, d.scrollbar, d.version};
    for (int i = 0; i < LY_N; i++)
        if (ly_row[i] >= 0) menu_set_default(PG_LAYOUT_PAGE, ly_row[i], v[i]);
}

/* The rows' values to ui.c. */
static void layout_push(void) {
    int v[LY_N];
    for (int i = 0; i < LY_N; i++) v[i] = ly_row[i] >= 0 ? menu_get(PG_LAYOUT_PAGE, ly_row[i]) : 0;
    ui_layout l = {v[LY_SCALE], v[LY_WIDTH], v[LY_ROWS], v[LY_HEADER], v[LY_ROW], v[LY_CORNER], v[LY_ANCHOR],
                   v[LY_HOFF], v[LY_VOFF], v[LY_HDRIMG], v[LY_LINK], v[LY_FOOTER], v[LY_SCROLL], v[LY_VERSION]};
    ui_layout_set(&l);
}

static void layout_init(void) {
    for (int i = 0; i < LY_N; i++) ly_row[i] = find(PG_LAYOUT_PAGE, ly_labels[i]);
    layout_defaults();
    layout_push();
}

static void layout_event(const menu_event *e, char *note, size_t n) {
    if (e->row == r.ly_reset) {
        layout_defaults();
        _snprintf_s(note, n, _TRUNCATE, "Layout reset");
    }
    layout_push();
}

/* ---- Settings > Theme media pages, menu sounds, Language file (ui agent) ----
 * On the PS5 these are the Debug Menu's "Media" browsers (page 0x01: Sounds
 * 0x03, Textures 0x06 -> Blips 0x07, Images 0x08, Animated 0x0a); the Xbox
 * build lists them under Settings > Theme. Rows from the PS5 row builder
 * airplay_0014fcd5 and FUN_0014df4d's counts (table 0x1619f0: 68 / 1609 / 54
 * / 36), data in media_data.h:
 *   0x03  "N. name" (LAB_00150e1e: the hash's name, else 0x%08X); selecting
 *         one plays it (command 2, menu 0x14ee27: game_2312970 on the sound
 *         object with set 0xc39b8368, here snd_play).
 *   0x07  every blip type in 0x19b280's order: its name (data.bin table 5),
 *         nameless ones "0x<hash> (<name of its texture's blip> variant)";
 *         side panel "id 0x<hash>" plus "  (GFx blip, no texture)" when the
 *         entry has no texture (FUN_00158106 ~2162).
 *   0x08  54 texture dictionaries "name (count)", " - streamed" on the PS5's
 *         mask 0x3ffffffee1c600, headings where count is 0 (mask 0x1020901);
 *         each opens 0x09 with its textures "name  WxH" (data.bin table 6),
 *         side panel "WxH   dictionary" and the texture itself
 *         (img://<dictionary>/<texture>, drawn by ui.c in the square box).
 *   0x0a  36 animated GFx symbols; side panel "N frames   30 fps", or "pulse"
 *         / "rotation" for the last two. Selecting 0x07 / 0x09 / 0x0a rows
 *         does nothing on the PS5 (command 5).
 * Menu sounds: the menu queues FUN_001391a1's indices (menu.c), played here
 * from the PS5 table 0x1896b0 with snd_play.
 * Language file (PS5 row 0x34 / 9, var 0x19f054, on by default): loads
 * language.json next to the DLL into menu.c's lang_tr table. */
#include "data/media_data.h"
#define PG_MEDIA_SOUNDS 0x03
#define PG_MEDIA_BLIPS 0x07
#define PG_MEDIA_DICTS 0x08
#define PG_MEDIA_TEX 0x09
#define PG_MEDIA_ANIM 0x0a
static int snd_play(uint32_t sound);

static char md_snd_lbl[MEDIA_SOUNDS][48];
static const char *md_snd_ptr[MEDIA_SOUNDS];
static char (*md_blip_lbl)[64];
static const char *md_blip_ptr[MEDIA_BLIPS];
static char md_dict_lbl[MEDIA_DICTS][64];
static char md_tex_lbl[MEDIA_TEXTURES][64];
static const char *md_tex_ptr[MEDIA_TEXTURES];
static const char *md_anim_ptr[MEDIA_ANIMS];

static int md_blip_by_hash(uint32_t h) { /* FUN_0014beb2: the table is sorted by hash */
    int lo = 0, hi = MEDIA_BLIPS;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (media_blips[mid].hash < h) lo = mid + 1;
        else hi = mid;
    }
    return lo < MEDIA_BLIPS && media_blips[lo].hash == h ? lo : -1;
}

static int fill_md_sounds(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    *labels = md_snd_ptr, *base = 0;
    return MEDIA_SOUNDS;
}
static int fill_md_blips(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    if (!md_blip_lbl) return 0;
    *labels = md_blip_ptr, *base = 0;
    return MEDIA_BLIPS;
}
static int fill_md_tex(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= MEDIA_DICTS || !media_dicts[arg].count) return 0;
    const media_dict *d = &media_dicts[arg];
    if (d->first + d->count > MEDIA_TEXTURES) return 0;
    *title = d->name; /* ui_settings_menu_0015d61e case 9 */
    *labels = md_tex_ptr + d->first, *base = d->first;
    return d->count;
}
static int fill_md_anim(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    *labels = md_anim_ptr, *base = 0;
    return MEDIA_ANIMS;
}

/* side panel detail lines (menu_set_preview_text) */
static void md_blip_text(int v, char *info, size_t n, char *url, size_t un, unsigned long long *dict, int *w, int *h) {
    (void)url, (void)un, (void)dict, (void)w, (void)h;
    if (v < 0 || v >= MEDIA_BLIPS) return;
    const media_blip *b = &media_blips[media_blip_order[v]];
    _snprintf_s(info, n, _TRUNCATE, "%s0x%08X%s", menu_lang_tr("id "), b->hash,
                b->tex ? "" : menu_lang_tr("  (GFx blip, no texture)"));
}
static void md_tex_text(int v, char *info, size_t n, char *url, size_t un, unsigned long long *dict, int *w, int *h) {
    if (v < 0 || v >= MEDIA_TEXTURES) return;
    const media_tex *t = &media_textures[v];
    const media_dict *d = NULL;
    for (int i = 0; i < MEDIA_DICTS && !d; i++)
        if (media_dicts[i].count && v >= media_dicts[i].first && v < media_dicts[i].first + media_dicts[i].count)
            d = &media_dicts[i];
    _snprintf_s(info, n, _TRUNCATE, "%dx%d   %s", t->w, t->h, d ? d->name : "");
    if (d && d->hash && t->hash) { /* the img:// form ui.c's own textures use */
        _snprintf_s(url, un, _TRUNCATE, "img://%lld/%d", (long long)d->hash, (int)t->hash);
        *dict = d->hash, *w = t->w, *h = t->h;
    }
}
static void md_anim_text(int v, char *info, size_t n, char *url, size_t un, unsigned long long *dict, int *w, int *h) {
    (void)url, (void)un, (void)dict, (void)w, (void)h;
    if (v < 0 || v >= MEDIA_ANIMS) return;
    if (v == 0x22 || v == 0x23)
        _snprintf_s(info, n, _TRUNCATE, "%s", menu_lang_tr(v == 0x22 ? "rotation" : "pulse"));
    else
        _snprintf_s(info, n, _TRUNCATE, "%d%s", media_anims[v].frames, menu_lang_tr(" frames   30 fps"));
}

static void md_sounds_tick(void) {
    int i;
    while ((i = menu_take_sound()) >= 0)
        if (i < (int)(sizeof media_nav_sounds / sizeof *media_nav_sounds)) snd_play(media_nav_sounds[i]);
}

/* Settings > Language file */
static int lang_apply(int on, char *note, size_t n) {
    char st[48];
    int rc = 0;
    if (on) {
        wchar_t p[MAX_PATH];
        _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%slanguage.json", log_dir());
        rc = menu_lang_load(p, st, sizeof st);
    } else {
        menu_lang_off(st, sizeof st);
    }
    int row = menu_row(0x34, "Language file") + 1; /* the Language info row under it */
    if (row > 0) menu_set_info(0x34, row, st);
    if (note) _snprintf_s(note, n, _TRUNCATE, "%s", st);
    return rc;
}

static void media_init(void) {
    for (int i = 0; i < MEDIA_SOUNDS; i++) {
        if (media_sounds[i].name)
            _snprintf_s(md_snd_lbl[i], sizeof md_snd_lbl[i], _TRUNCATE, "%d. %s", i + 1, media_sounds[i].name);
        else
            _snprintf_s(md_snd_lbl[i], sizeof md_snd_lbl[i], _TRUNCATE, "%d. 0x%08X", i + 1, media_sounds[i].hash);
        md_snd_ptr[i] = md_snd_lbl[i];
    }
    md_blip_lbl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*md_blip_lbl) * MEDIA_BLIPS);
    for (int i = 0; md_blip_lbl && i < MEDIA_BLIPS; i++) {
        const media_blip *b = &media_blips[media_blip_order[i]];
        if (b->name[0]) {
            strncpy_s(md_blip_lbl[i], 64, b->name, _TRUNCATE);
        } else {
            int k = b->tex ? md_blip_by_hash(b->tex) : -1;
            if (k >= 0 && media_blips[k].name[0])
                _snprintf_s(md_blip_lbl[i], 64, _TRUNCATE, "0x%08X (%s%s", b->hash, media_blips[k].name,
                            " variant)");
            else
                _snprintf_s(md_blip_lbl[i], 64, _TRUNCATE, "0x%08X", b->hash);
        }
        md_blip_ptr[i] = md_blip_lbl[i];
    }
    for (int i = 0; i < MEDIA_TEXTURES; i++) {
        _snprintf_s(md_tex_lbl[i], sizeof md_tex_lbl[i], _TRUNCATE, "%s  %dx%d", media_textures[i].name,
                    media_textures[i].w, media_textures[i].h);
        md_tex_ptr[i] = md_tex_lbl[i];
    }
    for (int i = 0; i < MEDIA_ANIMS; i++) md_anim_ptr[i] = media_anims[i].name;
    static menu_rowdef dict_rows[MEDIA_DICTS];
    for (int i = 0; i < MEDIA_DICTS; i++) {
        const media_dict *d = &media_dicts[i];
        menu_rowdef *rd = &dict_rows[i];
        memset(rd, 0, sizeof *rd);
        if (!d->count && i < 64 && (0x1020901ull >> i & 1)) {
            rd->label = d->name, rd->kind = ROW_SECTION;
            continue;
        }
        _snprintf_s(md_dict_lbl[i], sizeof md_dict_lbl[i], _TRUNCATE, "%s (%d)%s", d->name, d->count,
                    i < 64 && (0x3ffffffee1c600ull >> i & 1) ? " - streamed" : "");
        rd->label = md_dict_lbl[i], rd->kind = ROW_SUB, rd->live = 1, rd->page = PG_MEDIA_TEX, rd->arg = i;
    }
    menu_set_page_rows(PG_MEDIA_DICTS, NULL, dict_rows, MEDIA_DICTS);
    menu_set_fill(PG_MEDIA_SOUNDS, fill_md_sounds);
    menu_set_fill(PG_MEDIA_BLIPS, fill_md_blips);
    menu_set_fill(PG_MEDIA_TEX, fill_md_tex);
    menu_set_fill(PG_MEDIA_ANIM, fill_md_anim);
    /* side panel on 0x07 / 0x09 / 0x0a (FUN_00158106 mask 0x1008000000680), square box */
    menu_set_preview_page(PG_MEDIA_BLIPS, 2);
    menu_set_preview_page(PG_MEDIA_TEX, 2);
    menu_set_preview_page(PG_MEDIA_ANIM, 2);
    menu_set_preview_text(PG_MEDIA_BLIPS, md_blip_text);
    menu_set_preview_text(PG_MEDIA_TEX, md_tex_text);
    menu_set_preview_text(PG_MEDIA_ANIM, md_anim_text);
    /* their actions play their own sound (0x03) or none (command 5) */
    menu_set_page_silent(PG_MEDIA_SOUNDS);
    menu_set_page_silent(PG_MEDIA_BLIPS);
    menu_set_page_silent(PG_MEDIA_TEX);
    menu_set_page_silent(PG_MEDIA_ANIM);
    menu_no_save(PG_MEDIA_DICTS, -1);
    int lang_row = menu_row(0x34, "Language file");
    if (lang_row >= 0) lang_apply(menu_get(0x34, lang_row), NULL, 0); /* on by default (PS5 0x19f054 = 1) */
    log_printf("features: media pages: %d sounds, %d blips, %d dictionaries, %d textures, %d animated", MEDIA_SOUNDS,
               md_blip_lbl ? MEDIA_BLIPS : 0, MEDIA_DICTS, MEDIA_TEXTURES, MEDIA_ANIMS);
}

/* Returns 1 when it handled the event. */
static int media_event(const menu_event *e, char *note, size_t n) {
    if (e->page == PG_MEDIA_SOUNDS) {
        if (e->value >= 0 && e->value < MEDIA_SOUNDS && !snd_play(media_sounds[e->value].hash))
            _snprintf_s(note, n, _TRUNCATE, "The game's sound function wasn't found");
        return 1;
    }
    return e->page == PG_MEDIA_BLIPS || e->page == PG_MEDIA_TEX || e->page == PG_MEDIA_ANIM; /* command 5: nothing */
}
/* ---- end of Settings > Theme media pages, menu sounds, Language file ---- */

/* ---- Settings 0x34 ---- */
enum { ST_DISABLE, ST_S_THEME, ST_TITLEFONT, ST_LAYOUT, ST_HOTKEYS, ST_PREVIEW, ST_NOTIFY, ST_SOUNDS, ST_BLIPS,
       ST_IMAGES, ST_ANIMATED, ST_S_SAVE, ST_SAVE_NOW, ST_LOAD, ST_DELETE, ST_LOAD_START, ST_SAVED, ST_S_OPEN,
       ST_OPEN_L, ST_OPEN_R, ST_S_LANG, ST_LANG_FILE, ST_LANG, ST_N };
static const char *const st_left_opts[] = {"D-pad Right", "D-pad Left", "D-pad Up", "D-pad Down", "LB", "LT", "L3", NULL};
static const char *const st_right_opts[] = {"R3", "RB", "RT", "X", "Y", NULL};
static const menu_rowdef st_rows[ST_N] = {
    {"Disable all mods", ROW_ACTION, 1},
    {"Theme", ROW_SECTION, 0},
    {"Title font", ROW_SUB, 1, PG_TITLE_FONT},
    {"Layout", ROW_SUB, 1, 0x3c},
    {"Hotkeys", ROW_SUB, 1, 0x3d},
    {"Preview", ROW_SUB, 1, 0x04},
    {"Notification Menu", ROW_SUB, 1, 0x15},
    {"Sounds", ROW_SUB, 1, 0x03},
    {"Blips", ROW_SUB, 1, 0x07},
    {"Images", ROW_SUB, 1, 0x08},
    {"Animated", ROW_SUB, 1, 0x0a},
    {"Save & load", ROW_SECTION, 0},
    {"Save settings now", ROW_ACTION, 1},
    {"Load saved settings", ROW_ACTION, 1},
    {"Delete saved settings", ROW_ACTION, 1},
    {"Load on start", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1},
    {"Saved settings", ROW_INFO, 1},
    {"Open menu", ROW_SECTION, 0},
    {"Open menu: left button", ROW_LIST, 1, 0, st_left_opts, 0, 0, 0, 0},
    {"Open menu: right button", ROW_LIST, 1, 0, st_right_opts, 0, 0, 0, 1},
    {"Language", ROW_SECTION, 0},
    {"Language file", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1}, /* PS5 0x19f054, on (media block: lang_apply) */
    {"Language", ROW_INFO, 1},
};
static int ly_anim_row = -1;

static void settings_path_of(wchar_t *p, const wchar_t *name) {
    _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s%s", log_dir(), name);
}

/* "Load on start" off is a file of its own (the setting can't live in the
 * file it decides about): leonida_settings.noload next to the DLL. */
static int settings_load_on_start(void) {
    wchar_t p[MAX_PATH];
    settings_path_of(p, L"leonida_settings.noload");
    int on = GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES;
    if (!on) log_printf("features: Settings > Load on start is off: saved settings not loaded");
    menu_set(PG_SETTINGS_MENU, ST_LOAD_START, on);
    return on;
}

static void settings_saved_info(void) {
    wchar_t p[MAX_PATH];
    settings_path_of(p, L"leonida_settings.txt");
    FILE *f = NULL;
    int lines = 0, found = 0;
    char buf[256];
    if (!_wfopen_s(&f, p, L"r") && f) {
        found = 1;
        while (fgets(buf, sizeof buf, f)) lines++;
        fclose(f);
    }
    char t[48];
    if (found) _snprintf_s(t, sizeof t, _TRUNCATE, "%d rows", lines);
    else strcpy_s(t, sizeof t, "None");
    menu_set_info(PG_SETTINGS_MENU, ST_SAVED, t);
}

static void settings_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    wchar_t p[MAX_PATH];
    settings_path_of(p, L"leonida_settings.txt");
    switch (e->row) {
    case ST_DISABLE: {
        static unsigned char skip[0x100];
        static const int keep[] = {PG_SETTINGS_MENU, 0x01, PG_TITLE_FONT, 0x03, 0x04, 0x05, 0x07, 0x08, 0x0a, 0x15,
                                   0x3c, 0x3d, PG_ENT_ONE, PG_PLACE_ENT, PG_ATTACH_ENT};
        for (int i = 0; i < (int)(sizeof keep / sizeof *keep); i++) skip[keep[i]] = 1;
        static menu_event ev[512];
        int k = menu_disable_all(skip, ev, 512);
        for (int i = 0; i < k; i++) on_event(ped, &ev[i]);
        _snprintf_s(note, n, _TRUNCATE, "Disabled all mods (%d rows)", k);
        log_printf("features: disable all mods: done (%d rows)", k);
        break;
    }
    case ST_SAVE_NOW:
        menu_settings_save_now(p);
        settings_saved_info();
        strcpy_s(note, n, "Settings saved");
        break;
    case ST_LOAD: {
        if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) {
            strcpy_s(note, n, "No saved settings");
            break;
        }
        menu_settings_load(p);
        menu_event r2;
        int k = 0;
        while (menu_take_restored(&r2)) on_event(ped, &r2), k++;
        _snprintf_s(note, n, _TRUNCATE, "Saved settings loaded (%d changed)", k);
        break;
    }
    case ST_DELETE:
        strcpy_s(note, n, DeleteFileW(p) ? "Saved settings deleted" : "No saved settings");
        settings_saved_info();
        break;
    case ST_LOAD_START: {
        wchar_t q[MAX_PATH];
        settings_path_of(q, L"leonida_settings.noload");
        if (e->value) {
            DeleteFileW(q);
        } else {
            HANDLE h = CreateFileW(q, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        }
        break;
    }
    case ST_LANG_FILE:
        lang_apply(e->value, note, n);
        break;
    case ST_OPEN_L:
    case ST_OPEN_R: {
        int l = menu_get(PG_SETTINGS_MENU, ST_OPEN_L), rr = menu_get(PG_SETTINGS_MENU, ST_OPEN_R);
        input_set_open_buttons(l, rr);
        _snprintf_s(note, n, _TRUNCATE, "Open menu: %s + %s", st_left_opts[l >= 0 && l < 7 ? l : 0],
                    st_right_opts[rr >= 0 && rr < 5 ? rr : 1]);
        break;
    }
    }
}

/* ---- Title font 0x02: the game's $font7 .. $font30 (names 0x16fa70) ---- */
#define TF_FIRST 7
#define TF_N 24
static const char *const tf_names[TF_N] = {
    "gta_art_deco_gamer_condensed_bold", "", "", "", "", "gta_art_deco_regular", "gta_art_deco_bold",
    "robin_pro_bold", "robin_pro_regular", "gta_art_deco_condensed_heavy", "gta_art_deco_regular_monospaced",
    "gta_art_deco_condensed_bold_monospaced", "pricedown", "", "futura_book", "machine_pro", "gta_subtract",
    "gta_art_deco_currency_condensed_bold", "pricedown_italic", "rage_italic", "gta_art_deco_regular",
    "gta_art_deco_regular", "gta_art_deco_bold", "gta_art_deco_condensed_bold"};
static char tf_lbl[TF_N][64];
static const char *tf_ptr[TF_N];
static int fill_title_font(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    int cur = ui_title_font();
    for (int i = 0; i < TF_N; i++) {
        _snprintf_s(tf_lbl[i], sizeof tf_lbl[i], _TRUNCATE, "$font%d%s%s%s", TF_FIRST + i, tf_names[i][0] ? " " : "",
                    tf_names[i], TF_FIRST + i == cur ? " (current)" : "");
        tf_ptr[i] = tf_lbl[i];
    }
    *labels = tf_ptr, *base = TF_FIRST;
    return TF_N;
}

static void ent_extra_init(void) {
    mp_rows();
    static const menu_rowdef at_rows[AT_N] = {
        {"Attach to", ROW_LIST, 1, 0, at_to_opts, 0, 0, 0, 0},
        {"Bone (me)", ROW_LIST, 1, 0, at_bone_opts, 0, 0, 0, 0},
        {"Collision while attached", ROW_TOGGLE, 1},
        {"Detach", ROW_ACTION, 1},
        {"Remove spooner props stuck on me", ROW_ACTION, 1},
    };
    menu_set_page_rows(PG_ATTACH_ENT, "Attachment", at_rows, AT_N);
    menu_no_save(PG_PLACE_ENT, -1); /* about one entity: not kept across games */
    menu_no_save(PG_ATTACH_ENT, -1);
    sync_row = find(PG_ANIM, "Sync with partner (?)");
    menu_set_page_rows(PG_SETTINGS_MENU, NULL, st_rows, ST_N);
    menu_no_save(PG_SETTINGS_MENU, ST_LOAD_START);
    menu_set_info(PG_SETTINGS_MENU, ST_LANG, "English");
    menu_set_fill(PG_TITLE_FONT, fill_title_font);
    ly_anim_row = find(PG_LAYOUT_PAGE, "Animations");
    if (ly_anim_row >= 0) menu_set_default(PG_LAYOUT_PAGE, ly_anim_row, 1); /* PS5 0x199980: on */
}

static void ent_extra_tick(void) {
    int pg = menu_current_page();
    if (pg != mp.last_page) {
        if (pg == PG_PLACE_ENT || pg == PG_ATTACH_ENT) {
            int i = ent_sel_index();
            if (i < 0) menu_note("That entity is gone");
            else if (!same(spawned[i].ent, mp.ent)) mp_select(i);
            else if (pg == PG_PLACE_ENT && !mp.on) mp_read(mp.ent); /* moved since: offsets from here */
        }
        if (pg == PG_SETTINGS_MENU) settings_saved_info();
        mp.last_page = pg;
    }
    anim_sync_tick();
}

/* Returns 1 when it handled the event. */
static int ent_extra_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_PLACE_ENT) return mp_event(ped, e, note, n), 1;
    if (e->page == PG_ATTACH_ENT) return attach_event(ped, e, note, n), 1;
    if (e->page == PG_SETTINGS_MENU) return settings_event(ped, e, note, n), 1;
    if (e->page == PG_TITLE_FONT) {
        if (e->value >= TF_FIRST && e->value < TF_FIRST + TF_N) {
            ui_set_title_font(e->value);
            menu_refill(PG_TITLE_FONT);
            _snprintf_s(note, n, _TRUNCATE, "Title font: $font%d", e->value);
        }
        return 1;
    }
    if (e->page == PG_LAYOUT_PAGE && ly_anim_row >= 0) {
        if (e->row == ly_anim_row) ui_set_open_anim(e->value);
        if (e->row == r.ly_reset) menu_set(PG_LAYOUT_PAGE, ly_anim_row, 1), ui_set_open_anim(1);
    }
    return 0;
}
