// The people in the street: one skin over 10 bones each, original figures made by model/npc.py, coloured after the 16 colours the game gives a passer-by.
#include "npc.h"
#ifndef HUANG
extern int io_open(const char *, int, int), io_read(int, void *, int), io_close(int), mem_alloc(int, const char *, int, int, void *), mem_free(int); extern void *mem_head(int); extern void cache_out(void);
extern long long io_seek(int, long long, int);
#endif
#define NPC_PALS 24
volatile int npc_at[2] __attribute__((section(".data"))) = { 0, 0 };        // all of them, or the light set for the PSP-1000;                   // where in our EBOOT.BIN (filled in by patch.py)
volatile int npc_state __attribute__((section(".data"))) = 0;               // frames waited; then -1 loaded, or what went wrong
volatile int npc_only __attribute__((section(".data"))) = -1;               // for looking at one of them
static const unsigned char *npc __attribute__((section(".data"))) = 0;
static struct { int id; u32 used; } npc_pal[NPC_PALS] __attribute__((section(".data"))) = { { 0, 0 } };
static unsigned char npc_clut[NPC_PALS][192] __attribute__((aligned(64),section(".data"))) = { { 0 } };
static int npc_lite __attribute__((section(".data"))) = 0;
__attribute__((noinline)) static void npc_load(void) {
    int id, f, n = -1, size; unsigned char *p;
    if (npc_state < 0 || ++npc_state < 30) return;
    npc_state = -2; npc_lite = !big_state; size = npc_lite ? NPC1_SIZE : NPC_SIZE; if (!npc_at[0] || (id = mem_alloc(2, "npc", 0, size, 0)) < 0) return;
    p = mem_head(id); f = io_open("disc0:/PSP_GAME/SYSDIR/EBOOT.BIN", 1, 0);
    if (f >= 0) { io_seek(f, npc_at[npc_lite], 0); n = io_read(f, p, size); io_close(f); }
    if (n != size) { mem_free(id); npc_state = -3; return; }
    for (n = 0; n < NPC_PALS; n++) npc_pal[n].id = -1;
    cache_out(); npc = p; npc_state = -1;
}
// 16 uses of a colour (skin, hair, jacket, trousers ...) in 16 shades each; every picture picks 16 of those for each part. The same sums as palette() in npc.py
static const unsigned char uniform[2][2][3] = { { { 34,56,104 }, { 20,26,50 } }, { { 26,28,34 }, { 20,22,28 } } };        // shirt and trousers
__attribute__((noinline)) static const unsigned char *npc_colours(int id, int art) {
    int i, k, old = 0, key = id * 8 + art; u32 now_ = FRAME; unsigned char *o; const unsigned char *g = *(unsigned char *volatile *)0x08C1FCCC + id * 64;
    for (i = 0; i < NPC_PALS; i++) { if (npc_pal[i].id == key) { npc_pal[i].used = now_; return npc_clut[i]; } if (npc_pal[old].id >= 0 && (npc_pal[i].id < 0 || npc_pal[i].used < npc_pal[old].used)) old = i; }
    npc_pal[old].id = key; npc_pal[old].used = now_; o = (unsigned char *)((u32)npc_clut[old] | 0x40000000);
    for (i = 0; i < 48; i++, o += 4) {
        int a = npc_map[art][i] >> 4, s = npc_map[art][i] & 15, c[3], fix = npc_fixed[a][0], m, f = s < 8 ? 40 + 11 * s : 128 + (s - 8) * 7;
        for (k = 0; k < 3; k++) c[k] = fix ? npc_fixed[a][k] : a == 1 ? g[48 + k] * (k ? 84 : 116) >> 7 : g[4 * npc_from[a] + k];
        if ((id == 16 || id == 17) && !fix && a > 2 && a < 10) for (k = 0; k < 3; k++) c[k] = uniform[id - 16][a > 7][k];
        m = (c[0] * 2 + c[1] * 5 + c[2]) >> 3;
        for (k = 0; k < 3; k++) {
            int r = c[k], low = a == 2 ? 20 : 26;
            if (!fix) { if (a == 2) r = (r * 6 + m * 10) >> 4; else if (a > 2) r = (r * 10 + m * 6) >> 4; if (r < low) r = low; }
            r = r * f >> 7; if (a < 2 && s < 8 && k) r = r * ((k == 1 ? 120 : 116) + s) >> 7; if (s > 8) r += (255 - r) * (s - 8) >> 6; o[k] = r > 255 ? 255 : r;
        }
        o[3] = 255;
    }
    return npc_clut[old];
}
#define KIND_(f) (npc_lite ? npc1_kind[look].f : npc_kind[look].f)
static int npc_look(void) {                             // who gets which figure; 16 is the police, 17 their heavy squad, 0 dresses alike
    int c = now.colours; if (npc_only >= 0) return npc_only; if (now.woman) return 4 + (c * 7 + c / 3) % 2; return c == 0 || c == 16 || c == 17 ? 3 : (c * 5 + c / 4) % 3;
}
// Everyone on the street moves as in GTA III: pictures of where each body part points (model/steps.py), kept behind the player's model.
// What the game plays only says which move, and how far along it is. What we have no move for stays the game's.
volatile int npc_test[2] __attribute__((section(".data"))) = { -1, -1 };        // tests only: everyone plays these
static int strolls __attribute__((section(".data"))) = 0;
typedef struct { const void *who; short lo, up; u32 when; float w; short r[94]; } Was;                 // how somebody stood a moment ago
static void frame_of(float *r, int from, int to, int move, float f, float much) {
    const signed char (*t)[96] = (const void *)(blob + STEPS_AT); int n = steps_of[move][1], loops = move <= M_IDLE, a, b, i; const signed char *A, *B; float u;
    if (f < 0) f = 0; if (f > 1) f = 1;
    u = f * (loops ? n : n - 1); a = (int)u; if (a >= n) a = loops ? 0 : n - 1; u -= (int)u; b = a + 1 < n ? a + 1 : loops ? 0 : a; A = t[steps_of[move][0] + a]; B = t[steps_of[move][0] + b];
    for (i = from; i < to && i < 90; i++) r[i] += (A[i] + (B[i] - A[i]) * u) * much / 127.0f;
    if (to > 90) for (i = 0; i < 3; i++) { const short *p = (const short *)(A + 90), *q = (const short *)(B + 90); r[90+i] += (p[i] + (q[i] - p[i]) * u) * much / 4096.0f; }
}
__attribute__((noinline)) static void stroll(Mat *out, int holds, int woman) {
    static const unsigned char part[10] = { TORSO, HEAD, UARM, FARM, UARM2, FARM2, THIGH, SHIN, THIGH2, SHIN2 }; static const signed char from[10] = { -1, 0, 0, 2, 0, 4, 0, 6, 0, 8 };
    static const float J[10][2] = { { 0,0 }, { 0,.535f }, { 1,.455f }, { 0,-.285f }, { -1,.455f }, { 0,-.285f }, { .415f,-.045f }, { 0,-.42f }, { -.415f,-.045f }, { 0,-.42f } };
    int a = now.id, b = legs.id, lo = -1, up = -1, i, j, k, quarter = 0, club = 0; float size = person.size / 4096.0f, w = woman ? 0.166f : 0.194f, r[93], l, d[3], at[3], ax[2][2], old[12], fl, fu; Was *was = (Was *)(blob + STEPS_WAS), *me = 0;
    u32 tick = *(volatile u32 *)0x08BC812C + ((u32)legs.anim >> 5) * 37;
    if (npc_test[0] >= 0) { b = npc_test[0]; a = npc_test[1]; legs.frame = *(volatile u32 *)0x08BC812C % 40 / 40.0f * (pose_index[b].n - 1); now.frame = *(volatile u32 *)0x08BC812C % 40 / 40.0f * (pose_index[a].n - 1); }
    fl = b >= 0 && pose_index[b].n > 1 ? legs.frame / (pose_index[b].n - 1) : 1; fu = a >= 0 && pose_index[a].n > 1 ? now.frame / (pose_index[a].n - 1) : 1;
    if (STEPS(b)) { lo = dashing > 0.5f ? M_SPRINT : running > 0.5f ? M_RUN : M_WALK; fl = legs.frame / pose_index[b].n; if (!holds && (a == 0 || a == 2 || a == 4 || a == 160 || (b != 3 && a < 220 && a != 104))) up = lo; }
    else if (b == 1 || b == 105) { lo = M_IDLE; fl = tick % 84 / 84.0f; if (!holds && a == 0) up = lo; }
    else if (b == 7 || b == 9) { lo = up = b == 7 ? M_OPEN_L : M_OPEN_R; quarter = b == 7 ? 1 : -1; fl *= 0.8f; }
    else if (b == 13) lo = up = M_GETIN_L; else if (b == 15) lo = up = M_OUT_L; else if (b == 35) lo = up = M_PULL_L;
    if (lo < 0) return;
    if (up == lo) fu = fl;
    else if (a == 256) { up = M_BAT; club = holds; }
    else if (!holds && (a == 104 || a == 233 || a == 243)) { up = a == 104 ? M_FIGHT : a == 233 ? M_PUNCH2 : M_PUNCH; if (a == 104) fu = tick % 20 / 20.0f; }
    else if (holds && a >= 220 && !(pose_flag >> 1)) {      // a gun up: one hand or two?
        const float *p = out[FARM].m, *q = out[FARM2].m; l = (p[11] - 0.275f * p[8] - q[11] + 0.275f * q[8]) / size; up = l > 0.2f || l < -0.2f || a == 231 ? M_PISTOL : M_RIFLE; fu = now.frame / pose_index[a].n;
    }
    if (lo == M_IDLE && up >= M_BAT) { lo = up; fl = fu; }
    for (i = 0; i < 93; i++) r[i] = 0;
    if (STEPS(b)) for (i = 0; i < 3; i++) { l = i == 2 ? dashing : (1 - dashing) * (i ? running : 1 - running); if (l > 0.02f) { frame_of(r, 54, 93, i, fl, l); if (up == lo) frame_of(r, 0, 54, i, fl, l); } }
    else { frame_of(r, 54, 93, lo, fl, 1); if (up == lo) frame_of(r, 0, 54, lo, fl, 1); }
    if (up >= 0 && up != lo) frame_of(r, 0, 54, up, fu, 1);
    for (i = 0; i < 16 && !me; i++) if (was[i].who == legs.anim) me = was + i;      // ease over from the move before
    if (!me) for (me = was, i = 1; i < 16; i++) if (was[i].when < me->when) me = was + i;
    k = STEPS(b) ? 0 : lo; j = up == lo ? k : up;
    if (me->who != legs.anim || FRAME - me->when > 8) { me->who = legs.anim; me->w = 1; } else if (me->lo != k || me->up != j) me->w = j < 0 || me->up < 0 ? 1 : 0;
    me->lo = k; me->up = j; me->w += 0.15f; if (me->w > 1) me->w = 1;
    for (i = 0; i < 93; i++) { if (me->w < 1) r[i] = me->r[i] / 8192.0f + (r[i] - me->r[i] / 8192.0f) * me->w; me->r[i] = r[i] * 8192; }
    me->when = FRAME;
    for (i = 0; i < 2; i++) { const float *mm = i ? now.at.m : legs.at.m; l = SQRT(mm[3]*mm[3] + mm[4]*mm[4]); l = l > 1e-5f ? 1 / l : 1; ax[i][0] = mm[3] * l; ax[i][1] = mm[4] * l; }
    { const float *mm = legs.at.m; float fx = ax[0][0], fy = ax[0][1];
    for (k = 0; k < 3; k++) at[k] = mm[9+k];
    if (quarter) { float z = fl * 1.25f; if (z > 1) z = 1; at[0] += mm[3] * 0.35f * z; at[1] += mm[4] * 0.35f * z; ax[0][0] = fx = -quarter * mm[4] * 1 / size; ax[0][1] = fy = quarter * mm[3] / size; ax[1][0] = fx; ax[1][1] = fy; }
    at[0] += (fy * r[90] + fx * r[91]) * size; at[1] += (fy * r[91] - fx * r[90]) * size; at[2] += (r[92] - 0.03f) * size; }
    if (up == lo) { ax[1][0] = ax[0][0]; ax[1][1] = ax[0][1]; }
    for (k = 0; k < 3; k++) d[k] = at[k] - out[TORSO].m[9+k];
    if (up < 0) for (i = 0; i < BONES; i++) for (k = 0; k < 3; k++) out[i].m[9+k] += d[k];       // the upper body comes along with the hips
    for (i = 0; i < 12; i++) old[i] = out[FARM].m[i];
    for (i = 0; i < 10; i++) {
        float *m = out[part[i]].m, fx = ax[i < 6][0], fy = ax[i < 6][1]; const float *q = r + 9 * i, *o;
        if (i < 6 && up < 0) continue;
        for (j = 0; j < 9; j += 3, q += 3) { l = q[0]*q[0] + q[1]*q[1] + q[2]*q[2]; l = l > 1e-6f ? size / SQRT(l) : 0; m[j] = (fy * q[0] + fx * q[1]) * l; m[j+1] = (fy * q[1] - fx * q[0]) * l; m[j+2] = q[2] * l; }
        if (from[i] < 0) { for (k = 0; k < 3; k++) m[9+k] = at[k]; continue; }
        o = out[part[(int)from[i]]].m; for (k = 0; k < 3; k++) m[9+k] = o[9+k] + J[i][0] * w * o[k] + J[i][1] * o[6+k];
    }
    if (holds && up >= 0) {                             // what he holds goes where the hand went
        float *o = out[GUN].m; const float *m = out[FARM].m;
        if (club) { float n[12], q, s2 = 1 / (size * size); for (i = 0; i < 12; i += 3) { for (k = 0; k < 3; k++) n[i+k] = 0; for (j = 0; j < 9; j += 3) { q = 0; for (k = 0; k < 3; k++) q += (i == 9 ? o[9+k] - old[9+k] : o[i+k]) * old[j+k]; for (k = 0; k < 3; k++) n[i+k] += q * s2 * m[j+k]; } } for (k = 0; k < 9; k++) o[k] = n[k]; for (k = 0; k < 3; k++) o[9+k] = n[9+k] + m[9+k]; }
        else {
            float L_ = SQRT(o[6]*o[6] + o[7]*o[7] + o[8]*o[8]), fx = ax[1][0], fy = ax[1][1];
            o[0] = fy * size; o[1] = -fx * size; o[2] = 0; o[3] = o[4] = 0; o[5] = size; o[6] = -fx * L_; o[7] = -fy * L_; o[8] = 0;
            for (k = 0; k < 3; k++) o[9+k] = m[9+k] - 0.275f * m[6+k] - o[6+k] * 0.12f / L_ * size;
        }
    }
    strolls++;
}
__attribute__((noinline)) static void npc_draw(const Mat *out, int look, int woman) {
    static const float J[10][3] = { { 0,0,0 }, { 0,0,0.535f }, { 1,0,0.455f }, { 1,0,0.17f }, { -1,0,0.455f }, { -1,0,0.17f }, { 0.415f,0,-0.045f }, { 0.415f,0,-0.465f }, { -0.415f,0,-0.045f }, { -0.415f,0,-0.465f } };
    float W[12], w = woman ? 0.166f : 0.194f; const float *at = out[TORSO].m + 9; int i, k, p, b, n; u32 *c; const unsigned char *pal = npc_colours(now.colours, npc_lite ? npc1_art[look] : npc_art[look]);
    for (i = 0; i < 12; i++) W[i] = i == 0 || i == 4 || i == 8 ? 1 : i > 8 ? at[i - 9] : 0;
    UPLOAD((void *)0x08C11EC0, W);
    for (p = 0; p < 3; p++) {
        BIND(npc + KIND_(tex), pal + 64 * p); n = KIND_(part[p].n);
        c = GE; *c++ = npc_lite ? 0xC6000101 : 0xC6000105; *c++ = 0x2A000000;
        for (k = 0; k < npc_nb[p]; k++) {
            const float *m = out[b = npc_bones[p][k]].m; float x = J[b][0] * w, z = J[b][2];
            for (i = 0; i < 9; i++) *c++ = 0x2B000000 | BITS(m[i] * 2) >> 8;             // mesh units are 1/16384 m, the chip reads 1/32768
            for (i = 0; i < 3; i++) *c++ = 0x2B000000 | BITS(m[9 + i] - at[i] - x * m[i] - z * m[6 + i]) >> 8;
        }
        *c++ = 0x12000321 | (n & 0x8000 ? 0x1000 : 0x800) | (npc_nb[p] - 1) << 14; c = go(c, 0x02, (const u32 *)(npc + KIND_(part[p].i))); c = go(c, 0x01, (const u32 *)(npc + KIND_(part[p].v)));
        *c++ = 0x04040000 | (n & 0x7FFF); GE = c;
    }
}
