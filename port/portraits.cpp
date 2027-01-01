/* Dialogue portraits above 720p.
 *
 * A portrait is two textures of the same size, one after the other in memory: a DXT5 picture, and a DXT1 one that
 * holds the texels the DXT5 gets wrong, with transparent black between them. The game draws the second over the
 * first. On the console each texel falls on one pixel, so the linear filter changes nothing. At a higher internal
 * resolution it mixes that black into every corrected texel: a black noise all over the faces.
 *
 * So the two are merged before they reach the GPU: the engine asks here at each texture upload, the first becomes the
 * corrected picture and the second an empty one. Nothing changes in guest memory. P5_PORTRAITS=0 turns it off. */
#ifdef _WIN32
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rsx_draw_engine.h"

enum { DXT1 = 0x86, DXT5 = 0x88, ARGB_LINEAR = 0xA5, SLOTS = 32, SEEN = 256 };

struct Merged { uint8_t* px; size_t cap; uint64_t base, detail; };
struct Seen {                    /* a DXT5 picture that was drawn */
    uint32_t loc, off, w, h;
    const uint8_t* px;
    const uint8_t* layer;        /* where its detail was found, when that is not right after it */
    uint32_t moves;              /* how often that changed: two layers for one picture must not flip for ever */
    uint64_t detail;             /* what it was merged with, 0 for nothing */
};
static Merged s_merged[SLOTS];
static Seen s_seen[SEEN];
static uint32_t s_next, s_seen_next;
static const uint8_t s_empty[4 * 4 * 4] = {0};

static uint64_t hash(const uint8_t* p, size_t n)
{
    uint64_t h = 0x9E3779B97F4A7C15ull;
    for (size_t i = 0; i + 8 <= n; i += 8) { uint64_t v; memcpy(&v, p + i, 8); h ^= v; h *= 0xFF51AFD7ED558CCDull; h ^= h >> 29; }
    return h | 1;
}

static bool readable(const uint8_t* p, size_t n)
{
    for (const uint8_t* end = p + n; p < end;) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
        p = (const uint8_t*)m.BaseAddress + m.RegionSize;
    }
    return true;
}

static uint32_t le16(const uint8_t* p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t le32(const uint8_t* p) { return le16(p) | le16(p + 2) << 16; }

static void palette(const uint8_t* b, bool four, uint8_t c[4][3])
{
    for (int i = 0; i < 2; i++) {
        const uint32_t v = le16(b + 2 * i), r = v >> 11, g = v >> 5 & 63, l = v & 31;
        c[i][0] = (uint8_t)(r << 3 | r >> 2); c[i][1] = (uint8_t)(g << 2 | g >> 4); c[i][2] = (uint8_t)(l << 3 | l >> 2);
    }
    for (int k = 0; k < 3; k++) {
        c[2][k] = (uint8_t)(four ? (2 * c[0][k] + c[1][k] + 1) / 3 : (c[0][k] + c[1][k]) / 2);
        c[3][k] = (uint8_t)(four ? (c[0][k] + 2 * c[1][k] + 1) / 3 : 0);
    }
}

static uint8_t alpha_at(const uint8_t* b, uint32_t i)
{
    uint64_t bits = 0;
    memcpy(&bits, b + 2, 6);
    const uint32_t k = bits >> (3 * i) & 7;
    if (k < 2) return b[k];
    if (b[0] > b[1]) return (uint8_t)(((8 - k) * b[0] + (k - 1) * b[1] + 3) / 7);
    return k < 6 ? (uint8_t)(((6 - k) * b[0] + (k - 1) * b[1] + 2) / 5) : (uint8_t)(k == 6 ? 0 : 255);
}

/* Is `detail` the detail layer of `base`? Either it is nearly all holes, every block in the 3-colour mode; or it has
 * some holes and elsewhere repeats the colours of the picture: close to the texel it covers, and not close to the
 * texel of another place. `stats` gets the measures. */
struct Stats { uint32_t holes, covered, near_, far_, texels; };
static bool is_detail(const uint8_t* base, const uint8_t* detail, uint32_t w, uint32_t h, Stats* stats)
{
    const size_t blocks = (size_t)w * h / 16;
    size_t holes = 0;
    bool three = true;
    for (size_t i = 0; i < blocks; i++) {
        const uint8_t* d = detail + i * 8;
        if (le16(d) > le16(d + 2)) { three = false; continue; }
        const uint32_t x = le32(d + 4);
        holes += (size_t)__builtin_popcount(x & (x >> 1) & 0x55555555u);
    }
    *stats = Stats{(uint32_t)holes, 0, 0, 0, (uint32_t)(blocks * 16)};
    if (holes == blocks * 16) return false;
    if (three && holes >= blocks * 8) return true;
    if (holes < blocks * 16 / 200) return false;

    const size_t step = blocks / 2048 + 1, away = blocks / 3 + w / 8;
    uint64_t near_ = 0, far_ = 0, n = 0;
    for (size_t i = 0; i < blocks; i += step) {
        const uint8_t *d = detail + i * 8, *b = base + i * 16, *o = base + (i + away) % blocks * 16;
        const bool four = le16(d) > le16(d + 2);
        uint8_t dc[4][3], bc[4][3], oc[4][3];
        palette(d, four, dc); palette(b + 8, true, bc); palette(o + 8, true, oc);
        const uint32_t di = le32(d + 4), bi = le32(b + 12), oi = le32(o + 12);
        for (uint32_t k = 0; k < 16; k++) {
            const uint32_t dk = di >> (2 * k) & 3;
            if ((!four && dk == 3) || !alpha_at(b, k)) continue;
            n++;
            for (int c = 0; c < 3; c++) {
                near_ += (uint64_t)abs(dc[dk][c] - bc[bi >> (2 * k) & 3][c]);
                far_ += (uint64_t)abs(dc[dk][c] - oc[oi >> (2 * k) & 3][c]);
            }
        }
    }
    if (n < 64) return false;
    stats->covered = (uint32_t)n; stats->near_ = (uint32_t)(near_ / (n * 3)); stats->far_ = (uint32_t)(far_ / (n * 3));
    return near_ <= n * 3 * 36 && far_ * 2 >= near_ * 3;
}

static void merge(const uint8_t* base, const uint8_t* detail, uint32_t w, uint32_t h, uint8_t* out)
{
    for (uint32_t by = 0; by < h / 4; by++)
        for (uint32_t bx = 0; bx < w / 4; bx++, base += 16, detail += 8) {
            uint8_t c[4][3], d[4][3];
            const bool four = le16(detail) > le16(detail + 2);     /* a block without holes */
            palette(base + 8, true, c); palette(detail, four, d);
            const uint32_t ci = le32(base + 12), di = le32(detail + 4);
            for (uint32_t i = 0; i < 16; i++) {
                const uint32_t dk = di >> (2 * i) & 3;
                const bool on = four || dk != 3;
                const uint8_t* rgb = on ? d[dk] : c[ci >> (2 * i) & 3];
                uint8_t* o = out + ((by * 4 + i / 4) * w + bx * 4 + i % 4) * 4;
                o[0] = on ? 255 : alpha_at(base, i);
                memcpy(o + 1, rgb, 3);
            }
        }
    /* The colour of a transparent texel is black: between two texels the filter would mix it in and draw a dark edge.
     * Next to the picture it takes its neighbours' colour instead, and stays transparent. */
    for (int y = 0; y < (int)h; y++)
        for (int x = 0; x < (int)w; x++) {
            uint8_t* o = out + (y * (int)w + x) * 4;
            if (o[0]) continue;
            uint32_t n = 0, sum[3] = {0, 0, 0};
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    const int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= (int)w || ny >= (int)h) continue;
                    const uint8_t* q = out + (ny * (int)w + nx) * 4;
                    if (q[0]) { n++; for (int k = 0; k < 3; k++) sum[k] += q[1 + k]; }
                }
            if (n) for (int k = 0; k < 3; k++) o[1 + k] = (uint8_t)(sum[k] / n);
        }
}

static Seen* seen(uint32_t loc, uint32_t off)
{
    for (Seen& s : s_seen) if (s.w && s.loc == loc && s.off == off) return &s;
    return NULL;
}

/* P5_PORTRAITS_DUMP=<folder>: the pairs that look like a picture and its layer but were left alone. */
static void report(const uint8_t* base, const uint8_t* detail, uint32_t w, uint32_t h, const Stats& s)
{
    static const char* dir = getenv("P5_PORTRAITS_DUMP");
    static uint64_t done[64];
    static uint32_t n;
    if (!dir || !*dir || n >= 64 || !s.holes || s.holes == s.texels) return;
    if (detail != base + w * h && (!s.covered || s.near_ > 60)) return;
    const uint64_t key = hash(base, w * h) ^ hash(detail, w * h / 2);
    for (uint64_t d : done) if (d == key) return;
    done[n] = key;
    char name[600];
    snprintf(name, sizeof name, "%s\\pair%02u_%ux%u.bin", dir, n++, w, h);
    fprintf(stderr, "[portraits] left alone %ux%u: holes %u of %u, covered %u, near %u, far %u -> %s\n",
            w, h, s.holes, s.texels, s.covered, s.near_, s.far_, name);
    if (FILE* f = fopen(name, "wb")) { fwrite(base, 1, w * h, f); fwrite(detail, 1, w * h / 2, f); fclose(f); }
}

static bool pair(const uint8_t* base, const uint8_t* detail, uint32_t w, uint32_t h, bool tell)
{
    Stats s;
    if (!readable(base, w * h) || !readable(detail, w * h / 2)) return false;
    if (is_detail(base, detail, w, h, &s)) return true;
    if (tell) report(base, detail, w, h, s);
    return false;
}

static int standin(void*, u32 fmt, u32 w, u32 h, u32 levels, const u8* src, u32 span, rsx_texture_standin* out)
{
    if ((fmt != DXT1 && fmt != DXT5) || levels > 1 || w < 8 || h < 8 || ((w | h) & 3)) return 0;
    const rsx_texture_standin_ctx* at = rsx_draw_engine_standin_ctx();
    const uint32_t n5 = w * h, n1 = n5 / 2;

    if (fmt == DXT1) {
        if (span < n1) return 0;
        const uint64_t hd = hash(src, n1);
        for (const Seen& s : s_seen)
            if (s.w == w && s.h == h && s.detail == hd) {
                out->bytes = s_empty; out->fmt = ARGB_LINEAR; out->w = out->h = 4; out->levels = 1; out->pitch = 16;
                return 1;
            }
        /* It came after its picture, or does not follow it in memory: merge them from the next frame on. */
        for (Seen& s : s_seen)
            if (s.w == w && s.h == h && s.moves < 16 && pair(s.px, src, w, h, true)) {
                s.layer = src; s.moves++;
                rsx_draw_engine_texture_standins_changed();
                break;
            }
        return 0;
    }

    if (span < n5) return 0;
    Seen* s = seen(at->location, at->offset);
    if (!s || s->w != w || s->h != h || s->px != src) {
        if (!s) s = &s_seen[s_seen_next++ % SEEN];
        *s = Seen{at->location, at->offset, w, h, src, NULL, 0, 0};
    }
    s->detail = 0;
    const uint8_t* detail = s->layer && pair(src, s->layer, w, h, false) ? s->layer : src + n5;
    if (detail == src + n5 && !pair(src, detail, w, h, false)) return 0;
    const uint64_t hb = hash(src, n5), hd = hash(detail, n1);
    Merged* m = NULL;
    for (Merged& k : s_merged) if (k.px && k.base == hb && k.detail == hd) m = &k;
    if (!m) {
        m = &s_merged[s_next++ % SLOTS];
        if (m->cap < n5 * 4u) {
            free(m->px);
            m->px = (uint8_t*)malloc(n5 * 4u); m->cap = m->px ? n5 * 4u : 0;
            if (!m->px) return 0;
        }
        m->base = hb; m->detail = hd;
        merge(src, detail, w, h, m->px);
    }
    s->detail = hd;
    out->bytes = m->px; out->fmt = ARGB_LINEAR; out->w = w; out->h = h; out->levels = 1; out->pitch = w * 4;
    out->flags = RSX_STANDIN_CLAMP;
    return 1;
}

__attribute__((constructor)) static void init(void)
{
    const char* e = getenv("P5_PORTRAITS");
    if (!e || *e != '0') rsx_draw_engine_set_texture_standin(standin, NULL);
}
#endif
