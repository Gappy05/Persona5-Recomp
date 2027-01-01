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

enum { DXT1 = 0x86, DXT5 = 0x88, ARGB_LINEAR = 0xA5, SLOTS = 32, SEEN = 64 };

struct Merged { uint8_t* px; size_t cap; uint64_t base, detail; };
struct Seen { uint32_t loc, off, w, h; uint64_t detail; };   /* a DXT5 picture, and the detail it was merged with */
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

/* A detail layer: every block in the 3-colour mode, and mostly transparent. */
static bool is_detail(const uint8_t* p, size_t n)
{
    size_t holes = 0;
    for (size_t i = 0; i < n; i += 8) {
        if (le16(p + i) > le16(p + i + 2)) return false;
        const uint32_t x = le32(p + i + 4);
        holes += (size_t)__builtin_popcount(x & (x >> 1) & 0x55555555u);
    }
    return holes >= n && holes < n * 2;   /* n bytes hold 2n texels */
}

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

static void merge(const uint8_t* base, const uint8_t* detail, uint32_t w, uint32_t h, uint8_t* out)
{
    for (uint32_t by = 0; by < h / 4; by++)
        for (uint32_t bx = 0; bx < w / 4; bx++, base += 16, detail += 8) {
            uint8_t a[8], c[4][3], d[4][3];
            a[0] = base[0]; a[1] = base[1];
            for (int i = 1; i < 7; i++)
                a[i + 1] = a[0] > a[1] ? (uint8_t)(((7 - i) * a[0] + i * a[1] + 3) / 7)
                         : i < 5 ? (uint8_t)(((5 - i) * a[0] + i * a[1] + 2) / 5) : (uint8_t)(i == 5 ? 0 : 255);
            uint64_t ai = 0;
            memcpy(&ai, base + 2, 6);
            palette(base + 8, true, c); palette(detail, false, d);
            const uint32_t ci = le32(base + 12), di = le32(detail + 4);
            for (uint32_t i = 0; i < 16; i++) {
                const uint32_t dk = di >> (2 * i) & 3;
                const uint8_t* rgb = dk != 3 ? d[dk] : c[ci >> (2 * i) & 3];
                uint8_t* o = out + ((by * 4 + i / 4) * w + bx * 4 + i % 4) * 4;
                o[0] = dk != 3 ? 255 : a[ai >> (3 * i) & 7];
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

static int standin(void*, u32 fmt, u32 w, u32 h, u32 levels, const u8* src, u32 span, rsx_texture_standin* out)
{
    if ((fmt != DXT1 && fmt != DXT5) || levels > 1 || w < 8 || h < 8 || ((w | h) & 3)) return 0;
    const rsx_texture_standin_ctx* at = rsx_draw_engine_standin_ctx();
    const uint32_t n5 = w * h, n1 = n5 / 2;

    if (fmt == DXT1) {
        Seen* b = at->offset >= n5 && span >= n1 ? seen(at->location, at->offset - n5) : NULL;
        if (!b || b->w != w || b->h != h || !is_detail(src, n1)) return 0;
        if (b->detail != hash(src, n1)) {          /* it came after its picture: merge them from the next frame on */
            rsx_draw_engine_texture_standins_changed();
            return 0;
        }
        out->bytes = s_empty; out->fmt = ARGB_LINEAR; out->w = out->h = 4; out->levels = 1; out->pitch = 16;
        return 1;
    }

    Seen* s = seen(at->location, at->offset);
    if (!s) s = &s_seen[s_seen_next++ % SEEN];
    *s = Seen{at->location, at->offset, w, h, 0};
    const uint8_t* detail = src + n5;
    if (span < n5 || !readable(detail, n1) || !is_detail(detail, n1)) return 0;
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
