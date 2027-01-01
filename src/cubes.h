// Turns the game's own top-down person pictures into solid cubes: every pixel becomes a column of cubes.
// Nothing here touches the game, so it can be tested on a PC.
#include "lying.h"
#define GRID 48                                         // pixels per side of the working area
#define MID 24
typedef struct { unsigned char w, h; signed char x, y; unsigned char px[GRID * GRID]; } Pic;    // one decoded layer, x,y = bottom left
typedef struct { short u, v, nx, ny, nz, x, y, z; } Vert;
typedef struct { unsigned char c, b, t; } Cell;         // colour, bottom, top (in cubes)
static Cell cell[GRID + 2][GRID + 2] __attribute__((section(".data"))) = { { { 0 } } };
#define CUBE 1016                                       // 0.062 m in 1/16384 m
#define WIDE 930                                        // pictures are drawn a little wide
static int quad(Vert *o, int n, int max, int c, int axis, int s, int a0, int a1, int b0, int b1, int d) {
    int i; Vert *v = o + n * 4;                         // axis 0: x face, 1: y face, 2: top
    if (n >= max) return n;
    for (i = 0; i < 4; i++, v++) {
        int a = i & 1 ? a1 : a0, b = i & 2 ? b1 : b0;
        v->u = (c * 4 + 2) * 512; v->v = 2 * 512; v->nx = v->ny = v->nz = 0;
        if (axis == 0) { v->x = d * WIDE; v->y = a * WIDE; v->z = b * CUBE; v->nx = s * 32767; }
        else if (axis == 1) { v->x = a * WIDE; v->y = d * WIDE; v->z = b * CUBE; v->ny = s * 32767; }
        else { v->x = a * WIDE; v->y = b * WIDE; v->z = d * CUBE; v->nz = 32767; }
    }
    return n + 1;
}
static int emit(Vert *o, int n, int max, int x0, int x1, int y0, int y1) {
    int x, y, k, s;
#define C(x, y) cell[(y) + MID][(x) + MID]
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x = k) {          // tops, joined along x
        Cell c = C(x, y); k = x + 1; if (!c.t) continue;
        while (k <= x1 && C(k, y).c == c.c && C(k, y).t == c.t) k++;
        n = quad(o, n, max, c.c, 2, 1, x, k, y, y + 1, c.t);
    }
    for (s = -1; s <= 1; s += 2) {
        for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x = k) {
            Cell c = C(x, y), q = C(x, y + s); k = x + 1; if (!c.t) continue;
            while (k <= x1 && C(k, y).c == c.c && C(k, y).t == c.t && C(k, y).b == c.b && C(k, y + s).t == q.t && C(k, y + s).b == q.b) k++;
            if (!q.t || q.t <= c.b || q.b >= c.t) { n = quad(o, n, max, c.c, 1, s, x, k, c.b, c.t, y + (s > 0)); continue; }
            if (q.t < c.t) n = quad(o, n, max, c.c, 1, s, x, k, q.t, c.t, y + (s > 0));
            if (q.b > c.b) n = quad(o, n, max, c.c, 1, s, x, k, c.b, q.b, y + (s > 0));
        }
        for (x = x0; x <= x1; x++) for (y = y0; y <= y1; y = k) {
            Cell c = C(x, y), q = C(x + s, y); k = y + 1; if (!c.t) continue;
            while (k <= y1 && C(x, k).c == c.c && C(x, k).t == c.t && C(x, k).b == c.b && C(x + s, k).t == q.t && C(x + s, k).b == q.b) k++;
            if (!q.t || q.t <= c.b || q.b >= c.t) { n = quad(o, n, max, c.c, 0, s, y, k, c.b, c.t, x + (s > 0)); continue; }
            if (q.t < c.t) n = quad(o, n, max, c.c, 0, s, y, k, q.t, c.t, x + (s > 0));
            if (q.b > c.b) n = quad(o, n, max, c.c, 0, s, y, k, c.b, q.b, x + (s > 0));
        }
    }
    return n;
}
static int at(const Pic *p, int x, int y) { return x < 0 || y < 0 || x >= p->w || y >= p->h ? 0 : p->px[y * p->w + x]; }
static int lying(int id, int f) {
    id = (id % 276) >> 1; if (!lie_index[id].n) return 0;
    if (f >= lie_index[id].n) f = lie_index[id].n - 1; f += lie_index[id].at;
    return lie_bits[f >> 3] >> (f & 7) & 1;
}
enum { HIPS, LEGS, BODY, HEAD };
// colour kept for a pixel: the drawn outline is dropped, solid black areas (shoes, guns) stay
static int keep(const Pic *p, int x, int y, int part) {
    int c = at(p, x, y), i, j, black = 0;
    if (c != 1) return c;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) { int q = at(p, x + i, y + j); if (q > 2) return 0; black += q != 0; }
    if (part == LEGS) return black >= 8;
    return 0;
}
static int cubes(Vert *o, int max, const Pic *p, int part, int flat, int n) {
    int x, y, i, front = 0, back = 0, x0 = GRID, x1 = -GRID, y0 = GRID, y1 = -GRID;
    for (y = 0; y < p->h; y++) for (x = 0; x < p->w; x++) {
        int c = keep(p, x, y, part), X = p->x + x, Y = p->y + y; if (!c) continue;
        if (X < -MID || X >= MID || Y < -MID || Y >= MID) continue;
        C(X, Y).c = c; C(X, Y).t = 1;
        if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y;
    }
    if (x1 < x0) return n;
    front = y1; back = -y0;
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) {
        Cell *q = &C(x, y); int b, t, c = q->c, edge;
        if (!c) continue;
        edge = !C(x - 1, y).c || !C(x + 1, y).c || !C(x, y - 1).c || !C(x, y + 1).c;
        if (flat) { b = part == LEGS ? 0 : 1; t = part == LEGS ? 3 : part == HIPS ? 3 : part == BODY ? 5 - edge : 6 - edge; }
        else if (part == HIPS) { b = 13; t = 16; }
        else if (part == HEAD) { b = 23; t = 29 - edge; }
        else if (part == BODY) {
            int far = x < 0 ? -x : x, fy = y < 0 ? -y : y;
            b = 15; t = 24 - edge;
            if (c >= 12 && c <= 14) { if (far > 3 || fy > 3) { b = fy > 5 ? 17 : 13; t = b + 3; } }     // hands
            else if (c <= 4 && (far > 5 || fy > 4)) { b = fy > 5 ? 18 : 15; t = fy > 5 ? 22 : 23; }        // sleeves
            else if (c >= 8 && fy > 5) { b = 18; t = 22; }
        } else {                                        // legs slope from the hip to the foot
            int d = y < 0 ? -y : y, D = y < 0 ? back : front, k = D <= 5 ? 0 : D >= 11 ? 6 : D - 5, z;
            z = D ? 15 * (D - d) / D : 15;
            b = z - 4; if (b < 0) b = 0; t = z + 3; if (t > 15) t = 15;
            b = b * k / 6; t = 15 + (t - 15) * k / 6;
            if (c == 1) { b = 0; t = 2; if (d > 10 && y < 0) { b = 1; t = 4; } }
            if (!k && x == (x0 + x1) / 2 && b < 11) b = 11;                                             // gap between standing legs
        }
        q->b = b; q->t = t;
    }
#ifdef DUMP
    DUMP
#endif
    n = emit(o, n, max, x0, x1, y0, y1);
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) { C(x, y).c = C(x, y).t = C(x, y).b = 0; }
    (void)i; return n;
}
