// Cars: the game's wheels are flat hexagons that are part of the body and never turn. Find them in the loaded shape (each is a small piece of its own that touches the ground),
// fold them away, and draw round ones in their place that roll as far as the car has moved.
#include "wheel.h"
extern void cache_out(void);
#define ISCAR(b) (*(const u32 *)((b) + 4) == 0x08B6F278)
typedef struct { short x, y, z, r, w, pad; } Wheel;     // (whole words: our memcpy copies nothing smaller)
//        // 1/4096 m; w is negative on the left side
typedef struct { int id; u32 used; const short *seen; short is[3], n; Wheel at[6]; } Car;
// One place for every kind of car in the game (they have 107 vehicles). With only 24, a car that stays loaded (the one in his yard, the police) was forgotten
// after enough other cars had passed, and its wheels could not be found again: they had already been folded away.
#define KINDS 108
static Car cars[KINDS] __attribute__((section(".data"))) = { { -1 } };
static struct { const char *b; u32 used; float x, y, fx, fy, steer; int roll; } rolls[16] __attribute__((section(".data"))) = { { 0 } };
volatile int wheel_on __attribute__((section(".data"))) = 1, wheel_info[4] __attribute__((section(".data"))) = { 0 };
static const char *car_shape(int id) {                  // the game's own table of loaded shapes
    const char *t = *(const char **)0x08C10A7C, *e = *(const char **)0x08C10A80; int h, i; if (!(VALID(t) || ((u32)t & 0x3FFFC000) == 0x00010000) || !VALID(e)) return 0;      // (the index sits in the fast memory on the chip)
    for (h = *(const unsigned short *)(t + 2 * (id & 2047)), i = 0; h != 0xFFFF && i < 60; i++) { const char *q = e + 12 * h; if (S32(q,4) == id) { q = *(const char **)q; if (!VALID(q) || *(const unsigned short *)(q + 8) != 5) return 0; q = *(const char **)(q + 16); return VALID(q) ? q : 0; } h = *(const unsigned short *)(q + 8); }
    return 0;
}
#define AT(i) ((short *)(v + 12 * (i) + 6))
#define SAME(a, b) ((a)[0] == (b)[0] && (a)[1] == (b)[1] && (a)[2] == (b)[2])
__attribute__((noinline)) static void find_wheels(Car *c, const char *s) {
    int np = *(unsigned short *)s, nd = *(unsigned short *)(s + 2), nr = *(unsigned short *)(s + 4), d, i, j, k, n, m, found = 0; float size = *(float *)(s + 72);
    const unsigned char *D = (unsigned char *)s + 24 + 52 * np, *R = D + 8 * nd; char *v = (char *)R + 16 * nr; Wheel w[6];
    c->seen = 0; if (np > 20 || nd > 60 || nd > nr || !(size > 1e-6f && size < 1e-2f)) return;
    for (d = n = 0; d < nd; d++) n += *(unsigned short *)(R + 16 * d);
    if (v + 12 * n > s - 8 + (S32(s,-8) & 0x0FFFFFFF)) return;            // must lie wholly inside its own piece of memory
    c->seen = AT(0);
    for (d = 0; d < nd; d++, R += 16, v += 12 * n) {
        n = *(unsigned short *)R; if (D[8*d+4] || (D[8*d+2] & 33) != 0) continue;
        for (i = 0; i < n && found < 6; i++) {
            short set[20][3], lo[3], hi[3]; float x, y, z; int more = 1;
            if (AT(i)[2] * size > 0.12f) continue;
            for (k = 0; k < 3; k++) set[0][k] = AT(i)[k];
            for (m = 1; more && m; ) for (more = 0, j = 0; j < n - 2 && m; j++) {      // everything joined to this corner
                const short *t[3] = { AT(j), AT(j + 1), AT(j + 2) }; int in = 0, q;
                if (SAME(t[0], t[1]) || SAME(t[1], t[2]) || SAME(t[0], t[2])) continue;
                for (q = 0; q < 3; q++) for (k = 0; k < m; k++) if (SAME(t[q], set[k])) { in |= 1 << q; break; }
                if (!in || in == 7) continue;
                for (q = 0; q < 3; q++) if (!(in >> q & 1)) { if (m == 20) { m = 0; break; } for (k = 0; k < 3; k++) set[m][k] = t[q][k]; m++; more = 1; }
            }
            if (m < 8) continue;
            for (k = 0; k < 3; k++) for (lo[k] = hi[k] = set[0][k], j = 1; j < m; j++) { if (set[j][k] < lo[k]) lo[k] = set[j][k]; if (set[j][k] > hi[k]) hi[k] = set[j][k]; }
            x = (hi[0] - lo[0]) * size; y = (hi[1] - lo[1]) * size; z = (hi[2] - lo[2]) * size;
            if (z < 0.4f || z > 1.6f || y < 0.8f * z || y > 1.35f * z || x < 0.08f || x > 0.8f || (lo[0] < 0 && hi[0] > 0)) continue;
            { Wheel *o = &w[found++]; int left = lo[0] < 0; o->r = (y + z) * 1024; o->y = (lo[1] + hi[1]) * size * 2048; o->z = lo[2] * size * 4096 + o->r; o->x = (left ? hi[0] : lo[0]) * size * 4096; o->w = (left ? -x : x) * 4096 * 1.02f; }
            { short mid[3]; for (k = 0; k < 3; k++) mid[k] = (lo[k] + hi[k]) / 2;
              for (j = 0; j < n; j++) for (k = 0; k < m; k++) if (SAME(AT(j), set[k])) { for (k = 0; k < 3; k++) AT(j)[k] = mid[k]; break; }
              c->seen = AT(i); }
        }
    }
    if (found) { c->n = found; for (i = 0; i < found; i++) c->at[i] = w[i]; cache_out(); wheel_info[0]++; wheel_info[1] = c->id; wheel_info[2] = found; }
    for (k = 0; k < 3; k++) c->is[k] = c->seen[k];
}
__attribute__((noinline)) static Car *car_wheels(int id) {  // before the body is drawn
    int i, old = 0; Car *c; const char *s = car_shape(id); if (!s) return 0;
    for (i = 0; i < KINDS; i++) { if (cars[i].id == id) { old = i; break; } if (cars[i].used < cars[old].used) old = i; }
    c = &cars[old]; if (i == KINDS) { c->id = id; c->n = 0; c->seen = 0; }
    c->used = FRAME;
    if (!c->seen || (const char *)c->seen < s || (const char *)c->seen > s + 60000 || !SAME(c->seen, c->is)) find_wheels(c, s);
    return c->n > 1 ? c : 0;
}
__attribute__((noinline)) static void draw_wheels(const char *b, const Car *c, const float *m) {
    const char *cam = *(const char *volatile *)0x08B542E0; int i, j, old = 0, near; float dx, dy, g, step, turn, back = 0, front = 0; u32 *p;
    for (i = 0; i < 16; i++) { if (rolls[i].b == b) { old = i; break; } if (rolls[i].used < rolls[old].used) old = i; }
    g = 1 / SQRT(m[1]*m[1] + m[5]*m[5] + m[9]*m[9] + 1e-6f); dx = m[3] - rolls[old].x; dy = m[7] - rolls[old].y;
    if (i == 16 || dx * dx + dy * dy > 36) { rolls[old].b = b; rolls[old].roll = rolls[old].steer = dx = dy = 0; rolls[old].fx = m[1] * g; rolls[old].fy = m[5] * g; }
    step = (dx * m[1] + dy * m[5]) * g; turn = rolls[old].fx * m[5] * g - rolls[old].fy * m[1] * g;
    for (i = 0; i < c->n; i++) { if (c->at[i].y > front) front = c->at[i].y; if (c->at[i].y < back) back = c->at[i].y; }
    if (step > 0.02f || step < -0.02f) { float t = turn / step * (front - back) / 4096; if (t > 0.5f) t = 0.5f; if (t < -0.5f) t = -0.5f; rolls[old].steer += (t - rolls[old].steer) * 0.2f; }
    rolls[old].x = m[3]; rolls[old].y = m[7]; rolls[old].fx = m[1] * g; rolls[old].fy = m[5] * g; rolls[old].used = FRAME;
    dx = m[3] - (VALID(cam) ? S32(cam,256) / 4096.0f : 0); dy = m[7] - (VALID(cam) ? S32(cam,260) / 4096.0f : 0); near = dx * dx + dy * dy < 20 * 20;
    rolls[old].roll = (rolls[old].roll + (int)(step * 1000)) & 0xFFFFFF;                                                          // the way travelled, in mm
    if (!VALID(cam)) return; const float *eye = (const float *)(cam + 64);        // the game draws cars as seen from here
    BIND(wheel_pic, wheel_clut);
    p = GE; *p++ = 0x17000001; *p++ = 0x1E000001; *p++ = 0x21000000; *p++ = 0x1D000000; *p++ = 0xC6000101; *p++ = 0x48000000 | BITS(1.0f) >> 8; *p++ = 0x49000000 | BITS(1.0f) >> 8; *p++ = 0x4A000000; *p++ = 0x4B000000; GE = p;
    for (i = 0; i < c->n; i++) {
        const Wheel *w = &c->at[i]; float a[3][3], M[12], r = w->r / 4096.0f, f = w->w < 0 ? -1 : 1, s, q, width = w->w * f / 4096.0f; int e = (int)(rolls[old].roll % (int)(r * 6283 + 1) * 10.43f / r) * (int)f;
        for (j = 0; j < 3; j++) { a[0][j] = m[4*j] * f; a[1][j] = m[4*j+1] * f; a[2][j] = m[4*j+2]; M[9+j] = m[4*j+3] - eye[j] + (m[4*j] * w->x + m[4*j+1] * w->y + m[4*j+2] * w->z) / 4096; }
        if (w->y > 0 && w->y > front - 1024) { s = rolls[old].steer; q = 1 - s * s / 2; for (j = 0; j < 3; j++) { float x = a[0][j], y = a[1][j]; a[0][j] = x * q + y * s; a[1][j] = y * q - x * s; } }
        s = SIN((s16_)e) / 4096.0f; q = SIN((s16_)(e + 16384)) / 4096.0f;
        for (j = 0; j < 3; j++) { M[j] = a[0][j] * width * 2; M[3+j] = (a[1][j] * q - a[2][j] * s) * r * 2; M[6+j] = (a[1][j] * s + a[2][j] * q) * r * 2; }
        UPLOAD((void *)0x08C11EC0, M); p = GE;
        *p++ = 0x12000921; p = go(p, 0x02, (const u32 *)(near ? wheel_i_near : wheel_i_far)); p = go(p, 0x01, (const u32 *)(near ? wheel_v_near : wheel_v_far)); *p++ = 0x04040000 | (near ? sizeof wheel_i_near : sizeof wheel_i_far); GE = p;
    }
    wheel_info[3]++;
}
