/* Diagnostic: find the game's Scaleform movies in memory and what owns them.
 *
 * Runs on its own thread (only with LEONIDA_SCAN=1). Every
 * round it:
 *   1. finds AS3 MovieRoot objects (first qword == their vtable, rva 0x663e450);
 *   2. walks up to 4 levels of owners: for each object, every qword in
 *      writable memory that points at it, the owning object's start (the
 *      nearest qword below that points into .rdata, taken as its vtable) and
 *      the field offset; owners in the image's own data are globals;
 *   3. logs the movie's file name when one is found near it.
 * Reads race the game's threads, so every read is under SEH.
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/game.h"
#include "core/log.h"
#include "debug/scan.h"

#define RVA_TEXT_LO 0x1000u
#define RVA_RDATA_LO 0x5f41000u
#define RVA_DATA_LO 0x67e2000u
#define RVA_DATA_HI 0xabce398u
#define RVA_AS3_MOVIEROOT_VT 0x663e450u

#define MAX_HITS 4096
#define MAX_LEVEL 4
#define MAX_PER_TARGET 12

static uintptr_t g_base;
static size_t g_size;

typedef struct {
    uintptr_t at;    /* where the pointer is stored */
    uintptr_t value; /* what it points to */
} hit;

static int in_image(uintptr_t p) { return p >= g_base && p < g_base + g_size; }
static int in_rdata(uintptr_t p) { return p >= g_base + RVA_RDATA_LO && p < g_base + RVA_DATA_LO; }
static int in_data(uintptr_t p) { return p >= g_base + RVA_DATA_LO && p < g_base + RVA_DATA_HI; }
static int in_text(uintptr_t p) { return p >= g_base + RVA_TEXT_LO && p < g_base + RVA_RDATA_LO; }

static int readable_region(const MEMORY_BASIC_INFORMATION *m) {
    if (m->State != MEM_COMMIT) return 0;
    DWORD p = m->Protect;
    if (p & (PAGE_GUARD | PAGE_NOCACHE | PAGE_WRITECOMBINE | PAGE_NOACCESS)) return 0;
    return (p & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE)) != 0;
}

/* ReadProcessMemory on ourselves: a page that is gone fails the call instead
 * of faulting (SEH around plain reads did not catch faults under VIctory). */
static int safe_read(uintptr_t at, void *out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (const void *)at, out, n, &got) && got == n;
}

/* Scan one region for qwords whose value is in targets (sorted). */
#define CHUNK (1u << 20)
static uintptr_t g_chunk[CHUNK / 8];

static int scan_region(uintptr_t lo, uintptr_t hi, const uintptr_t *targets, int nt, const uint8_t *bloom,
                       hit *out, int nout, int max) {
    for (uintptr_t c = lo; c < hi && nout < max; c += CHUNK) {
        size_t len = hi - c < CHUNK ? hi - c : CHUNK;
        if (!safe_read(c, g_chunk, len)) continue;
        for (size_t k = 0; k < len / 8 && nout < max; k++) {
            uintptr_t a = c + k * 8;
            uintptr_t v = g_chunk[k];
            uint32_t h = (uint32_t)(v >> 3) & 0xffff;
            if (!(bloom[h >> 3] & (1 << (h & 7)))) continue;
            int l = 0, r = nt - 1;
            while (l <= r) {
                int mid = (l + r) / 2;
                if (targets[mid] == v) {
                    out[nout].at = a;
                    out[nout].value = v;
                    nout++;
                    break;
                }
                if (targets[mid] < v) l = mid + 1;
                else r = mid - 1;
            }
        }
    }
    return nout;
}

static int cmp_uptr(const void *a, const void *b) {
    uintptr_t x = *(const uintptr_t *)a, y = *(const uintptr_t *)b;
    return x < y ? -1 : x > y;
}

/* Every qword in writable memory equal to one of targets. */
static int find_refs(uintptr_t *targets, int nt, hit *out, int max) {
    static uint8_t bloom[0x2000];
    memset(bloom, 0, sizeof bloom);
    qsort(targets, nt, sizeof *targets, cmp_uptr);
    for (int i = 0; i < nt; i++) {
        uint32_t h = (uint32_t)(targets[i] >> 3) & 0xffff;
        bloom[h >> 3] |= 1 << (h & 7);
    }
    int n = 0;
    MEMORY_BASIC_INFORMATION m;
    uintptr_t a = 0x10000;
    while (n < max && VirtualQuery((void *)a, &m, sizeof m) == sizeof m) {
        uintptr_t lo = (uintptr_t)m.BaseAddress, hi = lo + m.RegionSize;
        if (readable_region(&m) && m.RegionSize < ((size_t)4 << 30))
            n = scan_region(lo, hi, targets, nt, bloom, out, n, max);
        if (hi <= a) break;
        a = hi;
    }
    return n;
}

/* The object a pointer stored at `at` belongs to: the nearest qword at or
 * below `at` (within 0x4000) that points into .rdata, i.e. a vtable. */
static uintptr_t owner_of(uintptr_t at, uintptr_t *vt) {
    static uintptr_t below[0x800];
    uintptr_t top = at & ~(uintptr_t)7;
    /* stay inside at's page run: shrink the window until it reads */
    for (size_t win = 0x4000; win >= 0x40; win /= 2) {
        uintptr_t lo = top + 8 - win;
        if (!safe_read(lo, below, win)) continue;
        for (size_t i = win / 8; i-- > 0;)
            if (in_rdata(below[i])) {
                *vt = below[i];
                return lo + i * 8;
            }
        break;
    }
    *vt = 0;
    return 0;
}

static void describe(uintptr_t v, char *buf, size_t n) {
    if (in_text(v)) _snprintf_s(buf, n, _TRUNCATE, "text+%llx", (unsigned long long)(v - g_base));
    else if (in_rdata(v)) _snprintf_s(buf, n, _TRUNCATE, "rdata+%llx", (unsigned long long)(v - g_base));
    else if (in_image(v)) _snprintf_s(buf, n, _TRUNCATE, "img+%llx", (unsigned long long)(v - g_base));
    else _snprintf_s(buf, n, _TRUNCATE, "%llx", (unsigned long long)v);
}

/* Dump an object's first qwords, image pointers as rvas. */
static void dump(const char *what, uintptr_t obj, int qwords) {
    uintptr_t q[64];
    if (qwords > 64) qwords = 64;
    if (!safe_read(obj, q, qwords * 8)) {
        log_printf("  %s %llx: unreadable", what, (unsigned long long)obj);
        return;
    }
    log_printf("  %s %llx:", what, (unsigned long long)obj);
    for (int i = 0; i < qwords; i += 4) {
        char a[40], b[40], c[40], d[40];
        describe(q[i], a, sizeof a);
        describe(q[i + 1], b, sizeof b);
        describe(q[i + 2], c, sizeof c);
        describe(q[i + 3], d, sizeof d);
        log_printf("    +%03x %s %s %s %s", i * 8, a, b, c, d);
    }
}

/* A file name (".gfx" / ".swf") within two pointer hops of obj. */
static int printable_name(const char *s, int n, char *out, size_t on) {
    for (int i = 0; i + 4 <= n; i++) {
        if ((s[i] == '.' && ((s[i + 1] == 'g' && s[i + 2] == 'f' && s[i + 3] == 'x') ||
                             (s[i + 1] == 's' && s[i + 2] == 'w' && s[i + 3] == 'f')))) {
            int st = i;
            while (st > 0 && s[st - 1] >= 0x20 && s[st - 1] < 0x7f && i - st < 120) st--;
            int len = i + 4 - st;
            if (len < 6) continue;
            _snprintf_s(out, on, _TRUNCATE, "%.*s", len, s + st);
            return 1;
        }
    }
    return 0;
}

static void find_name(uintptr_t obj, int depth, char *out, size_t on, int *found) {
    char buf[0x200];
    if (*found || !safe_read(obj, buf, sizeof buf)) return;
    if (printable_name(buf, sizeof buf, out, on)) {
        *found = 1;
        return;
    }
    if (depth == 0) return;
    for (int i = 0; i < 0x200 && !*found; i += 8) {
        uintptr_t p = *(uintptr_t *)(buf + i);
        if (p > 0x10000 && p < 0x7fffffffffff && !in_image(p) && (p & 7) == 0) find_name(p, depth - 1, out, on, found);
    }
}

#define RVA_MOVIEIMPL_VT 0x6636ac0u

static uintptr_t rd(uintptr_t at) {
    uintptr_t v = 0;
    return safe_read(at, &v, 8) ? v : 0;
}

static void rd_str(uintptr_t at, char *out, size_t n) {
    out[0] = 0;
    if (!at || !safe_read(at, out, n - 1)) {
        /* the string may end near a page edge: try shorter */
        if (!at || !safe_read(at, out, 16)) {
            out[0] = 0;
            return;
        }
        out[16] = 0;
    }
    out[n - 1] = 0;
    for (size_t i = 0; out[i]; i++)
        if ((unsigned char)out[i] < 0x20 || (unsigned char)out[i] >= 0x7f) {
            out[i] = 0;
            break;
        }
}

/* Logs the objects that point at `obj` (owner start, field offset, vtable),
 * and returns up to max owners. */
static int owners(const char *what, uintptr_t obj, uintptr_t *out, int max, int dump_n) {
    static hit hits[MAX_HITS];
    uintptr_t t[1] = {obj};
    int nh = find_refs(t, 1, hits, MAX_HITS);
    int n = 0;
    log_printf(" %s %llx: %d pointer(s) to it", what, (unsigned long long)obj, nh);
    for (int i = 0; i < nh && i < 40; i++) {
        uintptr_t at = hits[i].at, vt;
        if (in_data(at)) {
            log_printf("  GLOBAL data+%llx", (unsigned long long)(at - g_base));
            continue;
        }
        uintptr_t own = owner_of(at, &vt);
        if (!own) {
            log_printf("  at %llx (no vtable found below)", (unsigned long long)at);
            continue;
        }
        log_printf("  obj %llx +%llx (vtable rdata+%llx)", (unsigned long long)own, (unsigned long long)(at - own),
                   (unsigned long long)(vt - g_base));
        if (dump_n) dump("owner", own, dump_n);
        if (n < max) out[n++] = own;
    }
    return n;
}

static void round_once(int round) {
    static hit hits[MAX_HITS];
    static uintptr_t t[MAX_HITS];
    t[0] = g_base + RVA_AS3_MOVIEROOT_VT;
    int n = find_refs(t, 1, hits, MAX_HITS);
    log_printf("scan %d: %d AS3 MovieRoot pointer(s)", round, n);
    uintptr_t hud = 0;
    uint32_t hud_kids = 0;
    for (int i = 0; i < n; i++) {
        uintptr_t r = hits[i].at;
        if (in_image(r)) continue;
        uintptr_t m = rd(r + 0x10);
        if (rd(m) != g_base + RVA_MOVIEIMPL_VT) continue; /* not a live root */
        uintptr_t iface = rd(m + 0x40), d48 = rd(m + 0x48), name_p = rd(d48 + 0x68);
        char name[128];
        rd_str(name_p, name, sizeof name);
        uintptr_t kids = rd(rd(rd(m + 0x58) + 0xd8));
        uint32_t nkids = 0;
        if (kids) safe_read(kids + 0xe0, &nkids, 4);
        log_printf(" root %llx movie %llx iface %llx (vtable rdata+%llx) m48 %llx (vtable rdata+%llx) children %u name \"%s\"",
                   (unsigned long long)r, (unsigned long long)m, (unsigned long long)iface,
                   (unsigned long long)(rd(iface) - g_base), (unsigned long long)d48,
                   (unsigned long long)(rd(d48) - g_base), nkids, name);
        /* PS5 01.002.001 HUD is ",824569,"; the Xbox file is 824949 bytes.
         * Of its copies, the one with the most children (as the PS5 loader). */
        if (strstr(name, ",824949,") && (!hud || nkids > hud_kids)) {
            hud = m;
            hud_kids = nkids;
        }
    }
    if (!hud) {
        log_printf(" no movie named ,824949, (the HUD) this round");
        return;
    }
    if (round > 1 && round % 3 != 1) return;
    log_printf("HUD movie %llx", (unsigned long long)hud);
    dump("hud movie", hud, 64);
    uintptr_t lv1[8], lv2[8];
    int n1 = owners("HUD movie", hud, lv1, 8, 64);
    for (int i = 0; i < n1; i++) {
        int n2 = owners("  owner", lv1[i], lv2, 8, 32);
        for (int j = 0; j < n2; j++) {
            uintptr_t lv3[4];
            owners("    owner", lv2[j], lv3, 4, 0);
        }
    }
}

static DWORD WINAPI scan_thread(LPVOID arg) {
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    Sleep(30000);
    for (int round = 1; round <= 12; round++) {
        DWORD t0 = GetTickCount();
        round_once(round);
        log_printf("scan %d took %lu ms", round, GetTickCount() - t0);
        Sleep(round < 4 ? 20000 : 60000);
    }
    log_printf("scan: done");
    return 0;
}

void scan_start(uintptr_t base, size_t size) {
    char v[8];
    if (!GetEnvironmentVariableA("LEONIDA_SCAN", v, sizeof v) || v[0] != '1') return;
    g_base = base;
    g_size = size;
    HANDLE h = CreateThread(NULL, 0, scan_thread, NULL, 0, NULL);
    if (h) CloseHandle(h);
    log_printf("scan: diagnostic thread started (first round in 30 s)");
}
