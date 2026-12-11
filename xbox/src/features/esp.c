/* Part of features.c, compiled only through it: Misc > ESP. */
/* --- Misc > ESP (PS5 menu_main.c ~13464: nearest 40 peds within the max
 * distance; snap line from the bottom of the screen, box, skeleton, head
 * circle; names over peds and vehicles, menu_00100000.c ~7872).
 * The PS5 walks the ped pool and each ped's skeleton in memory and projects
 * with the camera matrix. Here: GET_PED_NEARBY_PEDS / _VEHICLES, named
 * bones through GET_PED_BONE_COORDS, and GET_SCREEN_COORD_FROM_WORLD_COORD.
 * Drawn by ui.c on the HUD movie. Lag compensation pushes each ped's points
 * on by its screen motion since the last frame times the frames set. */

static const uint32_t esp_rgb[9] = {0xffffff, 0xff2020, 0x20ff20, 0x2060ff, 0xffff20,
                                    0xff60c0, 0x20ffff, 0xffa020, 0x000000};

/* GTA-style ped bone ids: head, neck, upper spine, pelvis, arms, legs. */
enum { B_HEAD, B_NECK, B_SPINE, B_PELVIS, B_LUA, B_LFA, B_LH, B_RUA, B_RFA, B_RH,
       B_LT, B_LC, B_LF, B_RT, B_RC, B_RF, B_COUNT };
static const int esp_bone_id[B_COUNT] = {31086, 39317, 24818, 11816, 45509, 61163, 18905, 40269,
                                         28252, 57005, 58271, 63931, 14201, 51826, 36864, 52301};
static const uint8_t esp_edge[][2] = {{B_HEAD, B_NECK}, {B_NECK, B_SPINE}, {B_SPINE, B_PELVIS},
                                      {B_NECK, B_LUA},  {B_LUA, B_LFA},    {B_LFA, B_LH},
                                      {B_NECK, B_RUA},  {B_RUA, B_RFA},    {B_RFA, B_RH},
                                      {B_PELVIS, B_LT}, {B_LT, B_LC},      {B_LC, B_LF},
                                      {B_PELVIS, B_RT}, {B_RT, B_RC},      {B_RC, B_RF}};

static struct {
    int bones; /* 0 unknown, 1 the ids work, -1 they don't */
    struct { uint64_t a; float x, y; } prev[64], cur[64];
    int nprev, ncur;
    int was_on;
} esp;
static ui_esp esp_out;

static int w2s(vec3 p, float *sx, float *sy) {
    float v[4] = {p.x, p.y, p.z, 0}, x = -1, y = -1;
    uint64_t a[4];
    memcpy(a, v, 16);
    a[2] = (uint64_t)(uintptr_t)&x;
    a[3] = (uint64_t)(uintptr_t)&y;
    int ok = (int)(nat_call(N_GET_SCREEN_COORD_FROM_WORLD_COORD, a, 4, NULL) & 1);
    *sx = x, *sy = y;
    return ok && x >= -0.5f && x <= 1.5f && y >= -0.5f && y <= 1.5f;
}

static vec3 bone_pos(nat_ref p, int id) {
    float off[4] = {0};
    uint64_t a[5] = {p.a, p.b, (uint64_t)(int64_t)id, 0, 0}, ret[4] = {0};
    memcpy(&a[3], off, 16);
    nat_call(N_GET_PED_BONE_COORDS, a, 5, ret);
    vec3 v;
    memcpy(&v, ret, 12);
    return v;
}

static void esp_line(float x0, float y0, float x1, float y1, uint32_t rgb) {
    if (esp_out.lines >= UI_ESP_LINES) return;
    esp_out.line[esp_out.lines].x0 = x0, esp_out.line[esp_out.lines].y0 = y0;
    esp_out.line[esp_out.lines].x1 = x1, esp_out.line[esp_out.lines].y1 = y1;
    esp_out.line[esp_out.lines++].rgb = rgb;
}

static void esp_label(vec3 at, const char *s) {
    float x, y;
    if (!s || esp_out.labels >= UI_ESP_LABELS || !w2s(at, &x, &y)) return;
    esp_out.label[esp_out.labels].x = x, esp_out.label[esp_out.labels].y = y;
    strncpy_s(esp_out.label[esp_out.labels++].text, sizeof esp_out.label[0].text, s, _TRUNCATE);
}

static const char *ped_model_name(uint64_t m, char *buf, size_t n) {
    for (int i = 0; i < MODEL_COUNT; i++)
        if (models[i].hash == m && models[i].name) return models[i].name;
    _snprintf_s(buf, n, _TRUNCATE, "%016llx", (unsigned long long)m);
    return buf;
}

static const char *vehicle_model_name(uint64_t m, char *buf, size_t n) {
    for (int i = 0; i < VEHICLE_COUNT; i++)
        if (vehicles[i].model == m) return veh_name[i] ? veh_name[i] : "Vehicle"; /* .name is NULL for some */
    _snprintf_s(buf, n, _TRUNCATE, "%016llx", (unsigned long long)m);
    return buf;
}

/* The nearest of `in` within max_d (sorted), at most `max`. */
static int esp_nearest(nat_ref *list, int n, vec3 me, float max_d, int max, float *d2s) {
    nat_ref out[64];
    int k = 0;
    if (max > 64) max = 64;
    for (int i = 0; i < n; i++) {
        vec3 p = coords_of(list[i]);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z, d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > max_d * max_d || (k == max && d2 >= d2s[k - 1])) continue;
        int j = k < max ? k++ : max - 1;
        while (j > 0 && d2s[j - 1] > d2) {
            out[j] = out[j - 1], d2s[j] = d2s[j - 1];
            j--;
        }
        out[j] = list[i], d2s[j] = d2;
    }
    memcpy(list, out, k * sizeof out[0]);
    return k;
}

static void esp_tick(nat_ref ped) {
    int npc = menu_get(PG_ESP, r.esp_on), names_p = menu_get(PG_ESP, r.esp_pnames),
        names_v = menu_get(PG_ESP, r.esp_vnames);
    int names_o = r.esp_ohash >= 0 && menu_get(PG_ESP, r.esp_ohash); /* entity pool block */
    if (!npc && !names_p && !names_v && !names_o) {
        if (esp.was_on) ui_esp_set(NULL);
        esp.was_on = 0;
        return;
    }
    esp.was_on = 1;
    esp_out.lines = esp_out.circles = esp_out.labels = 0;
    esp_out.thickness = (float)menu_get(PG_ESP, r.esp_thick);
    if (esp_out.thickness < 1) esp_out.thickness = 1;
    float max_d = (float)menu_get(PG_ESP, r.esp_dist);
    if (max_d < 10) max_d = 10;
    vec3 me = coords_of(ped);
    char buf[24];

    nat_ref all[64], list[64];
    float d2[64];
    int n = nearby(ped, 0, all, 64);
    if (npc) {
        int animals = menu_get(PG_ESP, r.esp_animals), dead = menu_get(PG_ESP, r.esp_dead),
            only_on = menu_get(PG_ESP, r.esp_onscreen), lag = menu_get(PG_ESP, r.esp_lag);
        int snap = menu_get(PG_ESP, r.esp_snap), box = menu_get(PG_ESP, r.esp_box),
            skel = menu_get(PG_ESP, r.esp_skel), head = menu_get(PG_ESP, r.esp_head);
        uint32_t c_snap = esp_rgb[menu_get(PG_ESP, r.esp_csnap) % 9], c_box = esp_rgb[menu_get(PG_ESP, r.esp_cbox) % 9],
                 c_skel = esp_rgb[menu_get(PG_ESP, r.esp_cskel) % 9];
        int m = 0;
        for (int i = 0; i < n; i++) {
            if (!animals && !is_human(all[i])) continue;
            if (!dead && (nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){all[i].a, all[i].b}, 2, NULL) & 1)) continue;
            list[m++] = all[i];
        }
        m = esp_nearest(list, m, me, max_d, 40, d2);
        esp.ncur = 0;
        for (int i = 0; i < m; i++) {
            nat_ref p = list[i];
            if (!esp.bones && is_human(p)) {
                uint64_t a[3] = {p.a, p.b, (uint64_t)esp_bone_id[B_HEAD]};
                int64_t hi = (int32_t)nat_call(N_GET_PED_BONE_INDEX, a, 3, NULL);
                a[2] = (uint64_t)esp_bone_id[B_LF];
                int64_t fi = (int32_t)nat_call(N_GET_PED_BONE_INDEX, a, 3, NULL);
                esp.bones = hi >= 0 && fi >= 0 && hi != fi ? 1 : -1;
                log_printf("features: esp: bone index head %lld foot %lld -> skeleton %s", (long long)hi, (long long)fi,
                           esp.bones > 0 ? "on" : "off (bone ids differ in this build)");
            }
            float sx[B_COUNT], sy[B_COUNT];
            int ok[B_COUNT] = {0}, any = 0;
            vec3 base = coords_of(p);
            int use_bones = esp.bones > 0 && is_human(p);
            if (use_bones) {
                for (int b = 0; b < B_COUNT; b++) any |= ok[b] = w2s(bone_pos(p, esp_bone_id[b]), &sx[b], &sy[b]);
            } else {
                /* head and feet from the ped's position */
                ok[B_HEAD] = w2s((vec3){base.x, base.y, base.z + 0.75f}, &sx[B_HEAD], &sy[B_HEAD]);
                ok[B_NECK] = w2s((vec3){base.x, base.y, base.z + 0.55f}, &sx[B_NECK], &sy[B_NECK]);
                ok[B_LF] = w2s((vec3){base.x, base.y, base.z - 1.0f}, &sx[B_LF], &sy[B_LF]);
                any = ok[B_HEAD] | ok[B_LF];
            }
            if (!any) continue;
            /* bounds of what projected */
            float x0 = 2, y0 = 2, x1 = -1, y1 = -1;
            for (int b = 0; b < B_COUNT; b++) {
                if (!ok[b]) continue;
                if (sx[b] < x0) x0 = sx[b];
                if (sx[b] > x1) x1 = sx[b];
                if (sy[b] < y0) y0 = sy[b];
                if (sy[b] > y1) y1 = sy[b];
            }
            float h = y1 - y0;
            if (!use_bones) { /* a box 0.4 of its height wide */
                float cx = (x0 + x1) / 2, w = h * 0.4f * (9.0f / 16.0f);
                x0 = cx - w / 2, x1 = cx + w / 2;
            }
            y0 -= h * 0.08f, y1 += h * 0.03f; /* the top of the head, the soles */
            float padx = (x1 - x0) * 0.12f;
            x0 -= padx, x1 += padx;
            if (only_on && (x1 < 0 || x0 > 1 || y1 < 0 || y0 > 1)) continue;
            /* lag compensation: push by the motion since last frame */
            float shx = 0, shy = 0, hx = (x0 + x1) / 2, hy = y0;
            for (int k = 0; lag && k < esp.nprev; k++)
                if (esp.prev[k].a == p.a) {
                    shx = (hx - esp.prev[k].x) * lag, shy = (hy - esp.prev[k].y) * lag;
                    if (fabsf(shx) > 0.2f || fabsf(shy) > 0.2f) shx = shy = 0;
                    break;
                }
            if (esp.ncur < 64) esp.cur[esp.ncur].a = p.a, esp.cur[esp.ncur].x = hx, esp.cur[esp.ncur++].y = hy;
            x0 += shx, x1 += shx, y0 += shy, y1 += shy;
            for (int b = 0; b < B_COUNT; b++) sx[b] += shx, sy[b] += shy;

            if (snap) esp_line(0.5f, 1.0f, (x0 + x1) / 2, y1, c_snap);
            if (box) {
                esp_line(x0, y0, x1, y0, c_box);
                esp_line(x1, y0, x1, y1, c_box);
                esp_line(x1, y1, x0, y1, c_box);
                esp_line(x0, y1, x0, y0, c_box);
            }
            if (skel && use_bones)
                for (int k = 0; k < (int)(sizeof esp_edge / sizeof esp_edge[0]); k++) {
                    int a = esp_edge[k][0], b = esp_edge[k][1];
                    if (head && a == B_HEAD) continue; /* the circle stands in for the head */
                    if (ok[a] && ok[b]) esp_line(sx[a], sy[a], sx[b], sy[b], c_skel);
                }
            if (head && ok[B_HEAD] && ok[B_NECK] && esp_out.circles < UI_ESP_CIRCLES) {
                float dx = (sx[B_HEAD] - sx[B_NECK]) * 16.0f / 9.0f, dy = sy[B_HEAD] - sy[B_NECK];
                float rr = sqrtf(dx * dx + dy * dy); /* in screen heights */
                if (rr < 0.004f) rr = 0.004f;
                if (rr > 0.1f) rr = 0.1f;
                esp_out.circle[esp_out.circles].x = sx[B_HEAD], esp_out.circle[esp_out.circles].y = sy[B_HEAD];
                esp_out.circle[esp_out.circles].r = rr;
                esp_out.circle[esp_out.circles++].rgb = c_skel;
            }
        }
        memcpy(esp.prev, esp.cur, sizeof esp.cur);
        esp.nprev = esp.ncur;
    }
    if (names_p) {
        int m = n;
        memcpy(list, all, sizeof all);
        m = esp_nearest(list, m, me, max_d, 16, d2);
        for (int i = 0; i < m; i++) {
            vec3 p = coords_of(list[i]);
            p.z += 1.1f;
            esp_label(p, ped_model_name(model_of(list[i]), buf, sizeof buf));
        }
    }
    if (names_v) {
        int m = nearby(ped, 1, list, 64);
        m = esp_nearest(list, m, me, max_d, 16, d2);
        for (int i = 0; i < m; i++) {
            vec3 p = coords_of(list[i]);
            p.z += 1.2f;
            esp_label(p, vehicle_model_name(model_of(list[i]), buf, sizeof buf));
        }
    }
    if (names_o) { /* Object model hashes (entity pool block) */
        vec3 op[16];
        uint64_t oh[16];
        int m = ep_esp_objects(me, max_d, op, oh, 16);
        for (int i = 0; i < m; i++) {
            _snprintf_s(buf, sizeof buf, _TRUNCATE, "0x%016llx", (unsigned long long)oh[i]);
            esp_label(op[i], buf);
        }
    }
    ui_esp_set(&esp_out);
}
