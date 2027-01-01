// Works out where every body part goes for one original animation frame. No game access here, so it can be tested on a PC.
#include "person.h"
#include "poses.h"
typedef struct { float m[12]; } Mat;                    // rows: right, forward, up, origin
typedef struct { float x, y, z; } Vec;
enum { TORSO, HEAD, UARM, FARM, UARM2, FARM2, THIGH, SHIN, THIGH2, SHIN2, GUN, BONES };
#define SQRT __builtin_sqrtf
static Vec add(Vec a, Vec b, float k) { Vec r = { a.x + b.x*k, a.y + b.y*k, a.z + b.z*k }; return r; }
static float dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static Vec cross(Vec a, Vec b) { Vec r = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x }; return r; }
static Vec unit(Vec a) { float l = SQRT(dot(a, a)); Vec z = { 0, 0, 0 }; return l > 1e-5f ? add(z, a, 1 / l) : z; }
static void put(Mat *o, Vec x, Vec y, Vec z, Vec p) { Vec v[4]; int i; v[0] = x; v[1] = y; v[2] = z; v[3] = p; for (i = 0; i < 4; i++) { o->m[i*3] = v[i].x; o->m[i*3+1] = v[i].y; o->m[i*3+2] = v[i].z; } }
// a limb piece hanging from "from" towards "to"; its sideways axis stays as close to "side" as possible
__attribute__((noinline)) static void bone(Mat *o, Vec from, Vec to, Vec side, Vec front) {
    Vec z = unit(add(from, to, -1)), x = add(side, z, -dot(side, z)), y;
    if (dot(x, x) < 0.04f) { y = unit(add(front, z, -dot(front, z))); x = cross(y, z); } else { x = unit(x); y = cross(z, x); }
    put(o, x, y, z, from);
}
__attribute__((noinline)) static Vec limb(Mat *up, Mat *low, Vec a, Vec t, float l1, float l2, Vec bend, Vec side, Vec front) {
    Vec d = add(t, a, -1), n, e; float l = SQRT(dot(d, d)), c, h;
    if (l > (l1 + l2) * 0.998f) l = (l1 + l2) * 0.998f; if (l < 0.12f) l = 0.12f;
    d = unit(d); t = add(a, d, l);
    c = (l1*l1 - l2*l2 + l*l) / (2*l); h = l1*l1 - c*c; h = h > 0 ? SQRT(h) : 0;
    n = add(bend, d, -dot(bend, d)); if (dot(n, n) < 1e-4f) n = add(front, d, -dot(front, d));
    e = add(add(a, d, c), unit(n), h);
    bone(up, a, e, side, front); bone(low, e, t, side, front);
    return t;
}
// an arm: the elbow hangs down and a little back, and the shoulder turns no further than a real one
static float elbow __attribute__((section(".data"))) = 0.35f;     // how far the elbows point outwards
__attribute__((noinline)) static Vec arm(Mat *o, Vec a, Vec t, float sg, Vec side, Vec front, Vec spine) {
    Vec h = limb(o, o + 1, a, t, 0.285f, 0.275f, add(add(add(side, side, sg * elbow - 1), front, -0.6f), spine, -1), side, front), e, u, z = { 0, 0, 0 };
    float b, c, d, l;
    e.x = o[1].m[9]; e.y = o[1].m[10]; e.z = o[1].m[11]; u = unit(add(e, a, -1));
    b = dot(u, front); c = dot(u, side) * sg; d = dot(u, spine);
    if (b >= -0.72f && c >= -0.35f) return h;
    if (b < -0.72f) b = -0.72f; if (c < -0.35f) c = -0.35f;
    l = 1 - b*b - c*c;                                    // what is left goes down (or up, if the arm was raised)
    l = l > 0 ? SQRT(l) : 0; u = unit(add(add(add(z, front, b), side, c * sg), spine, d > 0.3f ? l : -l));
    e = add(a, u, 0.285f); h = add(e, unit(add(t, e, -1)), 0.275f);
    bone(o, a, e, side, front); bone(o + 1, e, h, side, front);
    return h;
}
// ml, mu: right / forward / up / origin axes the game uses for the leg and upper pictures. Returns the parts to draw (bit mask).
// blend two neighbouring original frames; returns the last byte (flags) of the nearer one
__attribute__((noinline)) static int between(float *o, const signed char *p, int size, int n, int frames, float f, int loops) {
    int a = (int)f, b, i; float t = f - a; const signed char *A, *B;
    if (a >= frames) { a = frames - 1; t = 0; }
    b = a + 1 < frames ? a + 1 : loops ? 0 : a; A = p + a * size; B = p + b * size;
    if (size > n && (A[n] >> 1 != B[n] >> 1 || (A[12] | A[13] ? 1 : 0) != (B[12] | B[13] ? 1 : 0))) t = 0;
    for (i = 0; i < n; i++) o[i] = A[i] + (B[i] - A[i]) * t;
    return (unsigned char)A[size - 1];
}
// Walking, running (and sprinting) are animated here, not by the game's pictures: those are drawn from above, where arms swinging out sideways look fine.
// Each row: foot forward, foot up, hand forward, hand up, hand out (hand counted from the hip), at 8 moments of the two steps; 1/64 m.
static const signed char gaits[2][8][5] = {
    { { 17, 4, -7, -3, 14 }, { 7, 4, -5, -4, 14 }, { -5, 4, 0, -5, 14 }, { -15, 5, 6, -4, 13 }, { -19, 10, 9, -3, 13 }, { -9, 13, 6, -4, 13 }, { 6, 10, 0, -5, 14 }, { 16, 6, -5, -4, 14 } },
    { { 18, 5, -8, 0, 14 }, { 3, 4, -5, -1, 14 }, { -14, 6, 3, 0, 14 }, { -28, 16, 11, 4, 13 }, { -25, 29, 14, 7, 12 }, { -5, 29, 11, 4, 13 }, { 17, 22, 3, 0, 14 }, { 25, 12, -5, -1, 14 } } };
static float running __attribute__((section(".data"))) = -1;       // 0 walking .. 1 running, or -1: go by the animation's number
#define STEPS(id) ((id) == 3 || (id) == 5 || (id) == 161 || (id) == 163)          // 163: running away scared
__attribute__((noinline)) static void stride(float *l, float *u, float r, float f) {       // f: 0..1 through the two steps
    int s, i, k, a; float t, c[4], v[5], up = 55.5f + (f < 0.5f ? (f - 0.25f) * (f - 0.25f) : (f - 0.75f) * (f - 0.75f)) * -40 * r;     // a soft bounce, twice a round
    for (s = 0; s < 2; s++) {                           // the right side first; the left is half a round later
        t = (f + s * 0.5f) * 8; a = (int)t; t -= a;
        c[0] = ((2 - t) * t - 1) * t * 0.5f; c[1] = ((3*t - 5) * t * t + 2) * 0.5f; c[2] = ((4 - 3*t) * t + 1) * t * 0.5f; c[3] = (t - 1) * t * t * 0.5f;       // a smooth curve through the moments
        for (i = 0; i < 5; i++) for (v[i] = 0, k = 0; k < 4; k++) { int q = (a + k + 7) & 7; v[i] += c[k] * (gaits[0][q][i] * (1 - r) + gaits[1][q][i] * r); }
        if (l) { l[3 + 3*s] = s ? 5 : -5; l[4 + 3*s] = v[0]; l[5 + 3*s] = v[1]; }
        if (u) { u[6 + 3*s] = s ? v[4] : -v[4]; u[7 + 3*s] = v[2]; u[8 + 3*s] = up + v[3]; }
    }
    if (l) { l[0] = l[1] = 0; l[2] = up; }
    if (u) { u[0] = u[1] = 0; u[2] = up; u[3] = 0; u[4] = 4 + 13 * r; u[5] = 126; }
}
// On a motorcycle whose shape we know: seat (ahead, up), grips (out, ahead, up), pegs (ahead, up), in metres on the drawn bike.
typedef struct { short model; signed char seat[2], grip[3], peg[2]; } Seat;        // 1/50 m
static float saddle_k __attribute__((section(".data"))) = 1;            // the size the bike is drawn at, against the 0.68 it was measured at
static const Seat *saddle __attribute__((section(".data"))) = 0;
static float wide __attribute__((section(".data"))) = 0.202f;      // from the spine to the shoulder joint
static int pose_flag __attribute__((section(".data"))) = 0;
static int pose(Mat *out, const Mat *ml, const Mat *mu, int idl, float fl, int idu, float fu, float size) {
    float l[9], u[14]; int uflag; Vec Xl, Yl, Xu, Yu, Z = { 0, 0, 1 }, P, hip, hipu, spine, front, side, sh, q, hand, h[2]; int i, mask = (1 << GUN) - 1, flag; float k = 1 / 64.0f;
    if (idl > 275 || (unsigned)idu > 275 || (idl >= 0 && pose_index[idl].at == 0xFFFF) || pose_index[idu].at == 0xFFFF) return 0;
    elbow = 0.35f;
    if (idl < 0) {                                      // riding: the game draws no legs, so sit him down with bent knees
        static const signed char seat[9] = { 0, -49, 40, -14, -46, 1, 14, -46, 1 };
        between(l, seat, 9, 9, 1, 0, 0);
    } else between(l, pose_data + pose_index[idl].at, 9, 9, pose_index[idl].n, fl, idl < 6);
    uflag = between(u, pose_data + pose_index[idu].at, 15, 14, pose_index[idu].n, fu, idu < 6); flag = uflag >> 1;
    if (STEPS(idl)) { int arms = idu == 2 || idu == 4 || idu == 160 || idu == 162; if (arms) uflag = flag = 0; stride(l, arms ? u : 0, running >= 0 ? running : idl == 3 ? 0 : 1, fl / pose_index[idl].n); if (arms) { u[12] = u[13] = 0; elbow = 0.05f; } }
    if (saddle) {
        const signed char *g = saddle->seat; float q = 64 / 50.0f / size * saddle_k, a, b; int bars = idl < 0 || idu == idl - 1;
        l[0] = 0; l[1] = g[0] * q; l[2] = g[1] * q; for (i = 0; i < 2; i++) { l[3+3*i] = (i ? 11 : -11) * (saddle_k == 1 ? 2.2f : 1); l[4+3*i] = g[5] * q; l[5+3*i] = g[6] * q; }
        a = u[0]; b = u[1]; u[0] = 0; u[1] = 0; if (!bars) for (i = 0; i < 2; i++) { u[6+3*i] -= a; u[7+3*i] -= b; }
        if (bars) {
            for (i = 0; i < 2; i++) { u[6+3*i] = (i ? g[2] : -g[2]) * q; u[7+3*i] = (g[3] - g[0]) * q; u[8+3*i] = (g[4] - g[1]) * q; }
            u[2] = 0; u[12] = u[13] = 0; uflag = flag = 0; u[3] = 0; u[4] = 45; u[5] = 100; elbow = 0.08f;
        }
    }
    Xl.x = ml->m[0]; Xl.y = ml->m[1]; Xl.z = 0; Yl.x = ml->m[3]; Yl.y = ml->m[4]; Yl.z = 0; Xu.x = mu->m[0]; Xu.y = mu->m[1]; Xu.z = 0; Yu.x = mu->m[3]; Yu.y = mu->m[4]; Yu.z = 0;
    P.x = P.y = P.z = 0;                                // built around the origin at real size, scaled and moved at the end
#define ATL(p) add(add(add(P, Xl, (p)[0]*k), Yl, (p)[1]*k), Z, (p)[2]*k)
#define ATU(p) add(add(add(P, Xu, (p)[0]*k), Yu, (p)[1]*k), Z, (p)[2]*k)
    hip = ATL(l); hipu = ATU(u);
    spine = unit(add(add(add(P, Xu, u[3]), Yu, u[4]), Z, u[5]));
    front = flag == 2 ? Z : flag == 1 ? add(P, Z, -1) : Yu;
    front = unit(add(front, spine, -dot(front, spine))); side = cross(front, spine);
    put(&out[TORSO], side, front, spine, hip);
    sh = add(hip, spine, 0.535f);
    { Vec s = flag ? spine : unit(add(spine, Z, 0.8f)), f = unit(add(front, s, -dot(front, s))); put(&out[HEAD], cross(f, s), f, s, sh); }
    for (i = 0; i < 2; i++) {                           // arms: 0 = right
        float sg = i ? -1 : 1; Vec a = add(add(hip, spine, 0.455f), side, sg * wide);
        q = add(add(hip, ATU(u + 6 + 3*i), 1), hipu, -1);
        h[i] = arm(&out[UARM + 2*i], a, q, sg, side, front, spine);
    }
    {   // legs use their own heading
        Vec lf = flag == 2 ? Z : flag == 1 ? add(P, Z, -1) : Yl, ls;
        if (flag) { lf = front; ls = side; } else ls = add(P, Xl, -1);
        if (!flag && dot(cross(Yl, Z), ls) < 0) ls = add(P, ls, -1);
        for (i = 0; i < 2; i++) {
            float sg = i ? -1 : 1; Vec a = add(add(hip, flag ? spine : Z, -0.045f), ls, sg * wide * 0.415f);
            limb(&out[THIGH + 2*i], &out[SHIN + 2*i], a, ATL(l + 3 + 3*i), 0.42f, 0.38f, lf, ls, lf);
        }
    }
    if (u[12] || u[13]) {                               // the art shows something long and dark in one hand
        float len, L; Vec d = add(add(P, Xu, u[12]*k), Yu, u[13]*k), dir; len = SQRT(dot(d, d)); dir = add(P, d, 1 / len);
        hand = h[uflag & 1]; L = len + 0.10f; if (L > 0.95f) L = 0.95f; hand = add(add(hand, dir, 0.02f), Z, 0.03f);
        if (!flag && pose_index[idu].n && idu >= 220) {   // the free hand holds the front of the gun if it is anywhere near
            int o = !(uflag & 1); float sg = o ? -1 : 1, r = L - 0.12f; Vec a = add(add(hip, spine, 0.455f), side, sg * wide), g; if (r > 0.30f) r = 0.30f; if (r < 0.10f) r = 0.10f;
            g = add(add(hand, dir, r), Z, -0.05f); g = add(g, h[o], -1);
            if (dot(g, g) < 0.36f) arm(&out[UARM + 2*o], a, add(h[o], g, 1), sg, side, front, spine);
        }
        bone(&out[GUN], hand, add(hand, dir, 1), cross(dir, Z), Z);
        for (i = 6; i < 9; i++) out[GUN].m[i] *= L;
        mask |= 1 << GUN;
    }
    pose_flag = uflag;
    for (i = 0; i < BONES; i++) {
        int j; if (!(mask >> i & 1)) continue;          // parts not drawn hold old numbers: scaling those again and again overflows and stops a real PSP
        for (j = 0; j < 12; j++) out[i].m[j] *= size;
        out[i].m[11] -= 0.03f * size; for (j = 0; j < 3; j++) out[i].m[9+j] += ml->m[9+j];
    }
    return mask;
}
