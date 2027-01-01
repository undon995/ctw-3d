// The player on the GTA III body: one skin over 16 bones, blended by the graphics chip.
#include "huang.h"
// He is too big for our corner of the game's memory. Once the game runs, the system has room that the game never uses: he is read into that
// from the end of our own EBOOT.BIN. No room, or nothing to read: the older, smaller figure is drawn instead.
extern int io_open(const char *, int, int), io_read(int, void *, int), io_close(int), mem_alloc(int, const char *, int, int, void *), mem_free(int); extern void *mem_head(int); extern void cache_out(void);
extern long long io_seek(int, long long, int);
volatile int blob_at __attribute__((section(".data"))) = 0;                  // where in the file (filled in by patch.py)
static const unsigned char *blob __attribute__((section(".data"))) = 0;
static volatile int blob_state __attribute__((section(".data"))) = 0;       // frames waited; then -1 loaded, or what went wrong
__attribute__((noinline)) static void huang_load(void) {
    int id, f, n = -1; unsigned char *p;
    if (blob_state < 0 || ++blob_state < 20) return;
    blob_state = -2; if (!blob_at || (id = mem_alloc(2, "huang", 0, HUANG_SIZE, 0)) < 0) return;
    p = mem_head(id); f = io_open("disc0:/PSP_GAME/SYSDIR/EBOOT.BIN", 1, 0);
    if (f >= 0) { io_seek(f, blob_at, 0); n = io_read(f, p, HUANG_SIZE); io_close(f); }
    if (n != HUANG_SIZE) { mem_free(id); blob_state = -3; return; }
    cache_out(); blob = p; blob_state = -1;
}
static struct { float q[16][4], hip[3], w; int move; } hbs[2] __attribute__((section(".data"))) = { { { { 0 } }, { 0 }, 0, -1 }, { { { 0 } }, { 0 }, 0, -1 } };      // everything (or the legs); the upper body while he aims
#define hb hbs[0]
static volatile float huang_size __attribute__((section(".data"))) = 0.96f;
static void m33(float *o, const float *a, const float *b) { int i, j; for (i = 0; i < 9; i += 3) for (j = 0; j < 3; j++) o[i+j] = a[i]*b[j] + a[i+1]*b[3+j] + a[i+2]*b[6+j]; }
static void v33(float *o, const float *v, const float *m) { int j; for (j = 0; j < 3; j++) o[j] = v[0]*m[j] + v[1]*m[3+j] + v[2]*m[6+j]; }
// f: 0..1 through the move. Fills hb.q (joint turns) and hb.hip, easing over from whatever he did before
__attribute__((noinline)) static void huang_pose_(int set, int move, float f) {
#undef hb
#define hb hbs[set]
    int n = huang_move[move].n, loops = move <= M_IDLE, a, b, i, k; const short (*keys)[67] = (const void *)(blob + HUANG_KEYS), *A, *B; float t, u, w, l, q[4];
    t = f * (loops ? n : n - 1); a = (int)t; if (a < 0) a = 0; if (a > n - 1) a = n - 1; t -= a; b = a + 1 < n ? a + 1 : loops ? 0 : a;
    A = keys[huang_move[move].at + a]; B = keys[huang_move[move].at + b];
    if (move != hb.move) { hb.w = hb.move < 0 ? 1 : 0; hb.move = move; }
    hb.w += 0.17f; if (hb.w > 1) hb.w = 1; w = hb.w;
    for (i = 0; i < 16; i++, A += 4, B += 4) {
        for (l = 0, k = 0; k < 4; k++) l += (float)A[k] * B[k];
        u = l < 0 ? -t : t; for (k = 0; k < 4; k++) q[k] = (A[k] * (1 - t) + B[k] * u) / 32767.0f;
        for (l = 0, k = 0; k < 4; k++) l += q[k] * hb.q[i][k];
        u = l < 0 ? -w : w; for (l = 0, k = 0; k < 4; k++) { q[k] = hb.q[i][k] * (1 - w) + q[k] * u; l += q[k] * q[k]; }
        l = l > 1e-6f ? 1 / SQRT(l) : 1; for (k = 0; k < 4; k++) hb.q[i][k] = q[k] * l;
    }
    for (k = 0; k < 3; k++) hb.hip[k] += ((A[k] * (1 - t) + B[k] * t) / 4096.0f - hb.hip[k]) * w;
}
#undef hb
#define hb hbs[0]
#define huang_pose(m, f) huang_pose_(0, m, f)
static const signed char body_part[16] = { TORSO, TORSO, TORSO, HEAD, UARM, FARM, FARM, UARM2, FARM2, FARM2, THIGH, SHIN, SHIN, THIGH2, SHIN2, SHIN2 };
static void turned(float *L, const float *q) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    L[0] = 1-2*(y*y+z*z); L[1] = 2*(x*y+z*w); L[2] = 2*(x*z-y*w); L[3] = 2*(x*y-z*w); L[4] = 1-2*(x*x+z*z); L[5] = 2*(y*z+x*w); L[6] = 2*(x*z+y*w); L[7] = 2*(y*z-x*w); L[8] = 1-2*(x*x+y*y);
}
// ---- both hands on a weapon. Where it sits (right, ahead, up from between the shoulders; which way it points) and where the hands go on it (forward, up)
typedef struct { float at[3], to[3], aim[3], aimto[3], r[2], l[2], over; } Hold;
static const Hold hold[] = {
    /* pistol  */ { { 0 } },
    /* shotgun */ { { .13f,.21f,-.27f }, { -.78f,.45f,.42f }, { .06f,.27f,-.07f }, { 0,1,0 }, { -.07f,-.01f }, { .21f,.005f }, 1 },
    /* ak      */ { { .13f,.21f,-.25f }, { -.78f,.45f,.42f }, { .06f,.25f,-.07f }, { 0,1,0 }, { -.045f,-.05f }, { .27f,.02f }, 1 },
    /* rifle   */ { { .13f,.21f,-.25f }, { -.78f,.45f,.42f }, { .06f,.25f,-.07f }, { 0,1,0 }, { -.04f,-.045f }, { .28f,.01f }, 1 },
    /* smg     */ { { .11f,.25f,-.26f }, { -.70f,.55f,.42f }, { .05f,.36f,-.07f }, { 0,1,0 }, { 0,-.05f }, { .12f,.0f }, 1 },
    /* minigun */ { { .12f,.22f,-.42f }, { -.12f,1,-.10f }, { .12f,.24f,-.40f }, { 0,1,0 }, { -.222f,-.055f }, { .0f,.112f }, -1 },
    /* flamer  */ { { .13f,.16f,-.32f }, { -.45f,.85f,.10f }, { .10f,.22f,-.26f }, { 0,1,0 }, { -.045f,-.04f }, { .25f,.03f }, 1 },
    /* rocket  */ { { .17f,.15f,.03f }, { -.05f,1,.22f }, { .17f,.17f,.03f }, { 0,1,0 }, { -.01f,-.04f }, { .117f,-.04f }, 1 },
    { { 0 } },
    /* bat     */ { { .07f,.27f,-.40f }, { .10f,.42f,.90f }, { 0 }, { 0 }, { .045f,0 }, { -.050f,0 }, 1 },
    /* sword   */ { { .07f,.27f,-.40f }, { .02f,.70f,.72f }, { 0 }, { 0 }, { .040f,0 }, { -.075f,0 }, 1 },
    /* saw     */ { { .05f,.33f,-.40f }, { -.18f,.97f,-.10f }, { .03f,.38f,-.24f }, { 0,1,-.05f }, { -.20f,-.0f }, { .0f,.100f }, -1 } };
// a swing of the bat, from over the right shoulder round to the left: when, where, which way it points
static const float swing[6][7] = { { 0, .07f,.27f,-.40f, .10f,.42f,.90f }, { .22f, .24f,.12f,-.06f, .55f,-.55f,.62f }, { .40f, .20f,.34f,-.16f, .95f,.30f,.10f }, { .52f, .02f,.46f,-.24f, -.10f,1,-.05f }, { .68f, -.20f,.30f,-.20f, -.95f,.25f,.10f }, { 1, -.12f,.26f,-.34f, -.45f,.45f,.75f } };
static float arm_S[16][9] __attribute__((section(".data"))) = { { 0 } }, arm_T[16][3] __attribute__((section(".data"))) = { { 0 } };
#define S arm_S
#define T arm_T
static void unit3(float *v) { float l = SQRT(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]); int k; l = l > 1e-5f ? 1 / l : 0; for (k = 0; k < 3; k++) v[k] *= l; }
static void cross3(float *o, const float *a, const float *b) { o[0] = a[1]*b[2] - a[2]*b[1]; o[1] = a[2]*b[0] - a[0]*b[2]; o[2] = a[0]*b[1] - a[1]*b[0]; }
static void axes3(float *s, const float *a, const float *N) { int i, j; for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) s[i*3+j] = a[i]*N[j] + a[3+i]*N[3+j] + a[6+i]*N[6+j]; }
static void joint(int b, const float *at) { int k; v33(T[b], bone_axes[b] + 9, S[b]); for (k = 0; k < 3; k++) T[b][k] = at[k] - T[b][k]; }
// bends one arm (b: its upper bone) so that the wrist comes to W; pole: which way the elbow goes
__attribute__((noinline)) static void reach(int b, float *W, const float *pole) {
    const float *j0 = bone_axes[b] + 9, *j1 = bone_axes[b+1] + 9, *j2 = bone_axes[b+2] + 9; float P[3], E[3], d[3], q[3], N[9], u, r, a, h, A = 0, B = 0; int k;
    v33(P, j0, S[b]); for (k = 0; k < 3; k++) { P[k] += T[b][k]; d[k] = W[k] - P[k]; A += (j1[k]-j0[k])*(j1[k]-j0[k]); B += (j2[k]-j1[k])*(j2[k]-j1[k]); }
    r = SQRT(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]); h = (SQRT(A) + SQRT(B)) * 0.995f; u = r > h ? h : r < 0.12f ? 0.12f : r; unit3(d); r = u;
    a = (A - B + r*r) / (2*r); h = A - a*a; h = h > 0 ? SQRT(h) : 0; u = pole[0]*d[0] + pole[1]*d[1] + pole[2]*d[2]; for (k = 0; k < 3; k++) q[k] = pole[k] - u*d[k]; unit3(q);
    for (k = 0; k < 3; k++) { W[k] = P[k] + d[k]*r; E[k] = P[k] + d[k]*a + q[k]*h; N[6+k] = P[k] - E[k]; }
    cross3(N, d, q); for (k = 0; k < 3; k++) N[k] = -N[k]; unit3(N);                      // the hinge
    unit3(N + 6); cross3(N + 3, N + 6, N); axes3(S[b], bone_axes[b], N); joint(b, P);
    for (k = 0; k < 3; k++) N[6+k] = E[k] - W[k]; unit3(N + 6); cross3(N + 3, N + 6, N); axes3(S[b+1], bone_axes[b+1], N); joint(b + 1, E);
}
// F: heading (right, ahead, up). o: gets the weapon's place
__attribute__((noinline)) static void both_hands(const Hold *w, int aim, int club, float when, const float *F, float *o, const float *at, float d, float size) {
    float C[3], O[3], N[9], R[9], W[3], P[3], pole[3], l, way[6]; int k, side; const float *p = aim ? w->aim : w->at, *to = aim ? w->aimto : w->to;
    if (club && aim) { for (k = 0; k < 4 && when > swing[k+1][0]; k++) ; l = (when - swing[k][0]) / (swing[k+1][0] - swing[k][0]); l = l < 0 ? 0 : l > 1 ? 1 : l; for (side = 0; side < 6; side++) way[side] = swing[k][1+side] + (swing[k+1][1+side] - swing[k][1+side]) * l; p = way; to = way + 3; }
    v33(C, bone_axes[4] + 9, S[4]); v33(P, bone_axes[7] + 9, S[7]); v33(O, p, F); for (k = 0; k < 3; k++) O[k] += (C[k] + T[4][k] + P[k] + T[7][k]) / 2;
    v33(N + 3, to, F); unit3(N + 3); N[6] = N[7] = 0; N[8] = 1; cross3(N, N + 3, N + 6); unit3(N); cross3(N + 6, N, N + 3);      // the weapon: right, forward, up
    for (side = 0; side < 2; side++) {
        const float *h = side ? w->l : w->r; int b = side ? 7 : 4; float f = side ? -1 : 1, g[3] = { f*0.6f, -0.25f, -1 }, L[9] = { 0 };
        for (k = 0; k < 3; k++) P[k] = O[k] + N[3+k]*h[0] + N[6+k]*h[1];
        v33(pole, g, F);
        if (side || club) { v33(W, bone_axes[b] + 9, S[b]); for (k = 0; k < 3; k++) { R[6+k] = N[3+k] * w->over; R[3+k] = P[k] - W[k] - T[b][k]; } l = R[3]*N[3] + R[4]*N[4] + R[5]*N[5]; for (k = 0; k < 3; k++) R[3+k] -= l * N[3+k]; unit3(R + 3); }
        else for (k = 0; k < 6; k++) R[3+k] = N[3+k];
        cross3(R, R + 3, R + 6);
        for (k = 0; k < 3; k++) W[k] = P[k] - R[3+k] * 0.075f;
        reach(b, W, pole);
        for (k = 0; k < 3; k++) { L[3+k] = fist_out[k] * (k ? 1 : f); L[6+k] = fist_up[k] * (k ? 1 : f); } cross3(L, L + 3, L + 6);
        axes3(S[b+2], L, R); joint(b + 2, W);
    }
    for (k = 0; k < 3; k++) { o[k] = N[k] * size; o[3+k] = N[6+k] * size; o[6+k] = -N[3+k] * size; o[9+k] = at[k] + O[k] * d; }
}
// one arm back over the shoulder with a bottle, then the throw. step: 0 waiting, 1.. the frames of the throw
__attribute__((noinline)) static void one_hand(int step, const float *F, float *o, const float *at, float d, float size) {
    static const float way[5][7] = { { 0, .31f,-.07f,.20f, 0,-.35f,.94f }, { 1, .28f,-.02f,.32f, 0,-.10f,1 }, { 4, .14f,.50f,.24f, 0,.75f,.65f }, { 7, .0f,.40f,-.14f, 0,1,.0f }, { 11, .17f,.14f,-.42f, 0,.8f,.5f } };
    static const float pole[3] = { .85f, .25f, -.45f }; float C[3], P[3], W[3], N[9], R[9], L[9], p[6], g[3], l; int k, i;
    for (i = 0; i < 3 && step > way[i+1][0]; i++) ; l = (step - way[i][0]) / (way[i+1][0] - way[i][0]); for (k = 0; k < 6; k++) p[k] = way[i][1+k] + (way[i+1][1+k] - way[i][1+k]) * l;
    v33(C, bone_axes[4] + 9, S[4]); v33(P, bone_axes[7] + 9, S[7]); v33(W, p, F); for (k = 0; k < 3; k++) { C[k] += T[4][k]; P[k] = W[k] + (C[k] + P[k] + T[7][k]) / 2; R[3+k] = P[k] - C[k]; }
    v33(N + 6, p + 3, F); unit3(N + 6); for (k = 0; k < 3; k++) N[k] = F[k]; cross3(N + 3, N + 6, N); unit3(N + 3); cross3(N, N + 3, N + 6);
    l = R[3]*N[6] + R[4]*N[7] + R[5]*N[8]; for (k = 0; k < 3; k++) { R[3+k] -= l * N[6+k]; R[6+k] = N[6+k]; } unit3(R + 3); cross3(R, R + 3, R + 6);
    for (k = 0; k < 3; k++) W[k] = P[k] - R[3+k] * 0.075f; v33(g, pole, F); reach(4, W, g);
    for (k = 0; k < 3; k++) { L[3+k] = fist_out[k]; L[6+k] = fist_up[k]; } cross3(L, L + 3, L + 6); axes3(S[6], L, R); joint(6, W);
    for (k = 0; k < 3; k++) { o[k] = N[k] * size; o[3+k] = N[6+k] * size; o[6+k] = -N[3+k] * size; o[9+k] = at[k] + (W[k] + R[3+k] * 0.075f) * d; }
}
#undef S
#undef T
// out: where the game's own pose has the body parts. own: 1 legs, 2 everything above them follow GTA III's moves instead
__attribute__((noinline)) static void huang_draw(Mat *out, int own, float size, int gun, int quarter) {     // quarter: turned a quarter left (1) or right (-1) of the game's heading
    static float R[16][9] __attribute__((section(".data"))) = { { 0 } }; float (*S)[9] = arm_S, (*T)[3] = arm_T;
    const float *mm = legs.at.m; float at[3], g = 1 / size, W[12], l, *q, d; int b, i, j, k, p; u32 *c;
    l = SQRT(mm[3]*mm[3] + mm[4]*mm[4]); l = l > 1e-5f ? 1 / l : 1;
    { float H[9] = { mm[4]*l, -mm[3]*l, 0, mm[3]*l, mm[4]*l, 0, 0, 0, 1 }, L[9], N[9], RU[9], HU[9] = { 1,0,0, 0,1,0, 0,0,1 };
    if (quarter) { float x = H[3], y = H[4]; H[3] = -quarter * y; H[4] = quarter * x; H[0] = H[4]; H[1] = -H[3]; }
    if (own & 1) { v33(at, hb.hip, H); for (i = 0; i < 3; i++) at[i] = mm[9+i] + at[i] * size * huang_size; at[2] += (1.0f * huang_size - 0.03f) * size; }
    else for (i = 0; i < 3; i++) at[i] = out[TORSO].m[9+i];
    if (own & 4) {                                      // aiming: the upper body turns to where he aims, whatever the legs do
        const float *um = now.at.m; l = SQRT(um[3]*um[3] + um[4]*um[4]); l = l > 1e-5f ? 1 / l : 1;
        HU[0] = um[4]*l; HU[1] = -um[3]*l; HU[3] = um[3]*l; HU[4] = um[4]*l; turned(L, hbs[1].q[0]); m33(RU, L, HU);
    }
    for (b = 0; b < 16; b++) {
        int upper = b >= 1 && b < 10, up = bone_up[b];
        if (own) {                                      // GTA III's turn of this joint, on top of its parent's
            q = hbs[upper && own & 4 ? 1 : 0].q[b]; turned(L, q);
            m33(R[b], L, up < 0 ? H : b == 1 && own & 4 ? RU : R[up]);
        }
        if (own & (upper ? 6 : 1)) m33(S[b], bone_rest[b], R[b]);
        else {                                          // the game's own pose: turn the resting axes onto the axes of the body part
            const float *o = out[(int)body_part[b]].m, *a = bone_axes[b]; float s = g;
            if (o[0]*o[0] + o[1]*o[1] + o[2]*o[2] < 1e-6f) s = 0;
            for (i = 0; i < 9; i++) N[i] = o[i] * s;
            for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) S[b][i*3+j] = a[i]*N[j] + a[3+i]*N[3+j] + a[6+i]*N[6+j];
        }
        if (twin && b >= 7 && b < 10 && gun && !(gun & 12) && own & 4) {      // two guns: the left arm does what the right one does, mirrored on the way he aims
            const float *um = now.at.m; float n[2], q; l = SQRT(um[3]*um[3] + um[4]*um[4]); l = l > 1e-5f ? 1 / l : 1; n[0] = um[4]*l; n[1] = -um[3]*l;
            for (i = 0; i < 9; i += 3) { const float *r = S[b-3] + i; q = 2 * (r[0]*n[0] + r[1]*n[1]); l = i ? 1 : -1; S[b][i] = l * (r[0] - q*n[0]); S[b][i+1] = l * (r[1] - q*n[1]); S[b][i+2] = l * r[2]; }
        }
        // the joint stays where the parent has it
        v33(T[b], bone_axes[b] + 9, S[b]); for (k = 0; k < 3; k++) T[b][k] = -T[b][k];
        if (up >= 0) { float J[3]; v33(J, bone_axes[b] + 9, S[up]); for (k = 0; k < 3; k++) T[b][k] += J[k] + T[up][k]; }
    } }
    if (!(own & 1) && S[2][8] > 0.7f && !riding()) {     // standing on the game's pose: put the soles where its feet are
        float lo = 1e6f, me = 1e6f; for (i = 0; i < 2; i++) {
            const float *o = out[SHIN + 2*i].m; float z = o[11] - 0.38f * o[8], J[3]; if (z < lo) lo = z;
            b = i ? 15 : 12; v33(J, bone_axes[b] + 9, S[b]); z = at[2] + (J[2] + T[b][2]) * size * huang_size; if (z < me) me = z; }
        d = lo - 0.07f * size + ANKLE * size * huang_size - me; if (d < 0.25f && d > -0.25f) at[2] += d;
    }
    if (gun & 16) {                                     // something for two hands
        float F[9] = { 0 }; const float *um = gun & 32 ? now.at.m : mm; l = SQRT(um[3]*um[3] + um[4]*um[4]); l = l > 1e-5f ? 1 / l : 1; F[0] = F[4] = um[4]*l; F[3] = um[3]*l; F[1] = -F[3]; F[8] = 1;
        if (gun & 64) one_hand(gun >> 8, F, out[GUN].m, at, size * huang_size, size); else both_hands(&hold[gun >> 8], gun & 32, gun >> 8 == G_BAT || gun >> 8 == G_SWORD, now.frame / (pose_index[now.id].n - 1 + (pose_index[now.id].n < 2)), F, out[GUN].m, at, size * huang_size, size);
    } else if (gun & 14) {                                     // just carried: 2 a gun, 4 something swung (it stands in the fist), 8 held in front with both hands
        float J[3], *o = out[GUN].m; const float *um = now.at.m; v33(J, bone_axes[6] + 9, S[6]); v33(o + 3, gun & 4 ? fist_out : fist_up, S[6]); v33(o + 6, gun & 4 ? fist_up : fist_out, S[6]);
        if (gun & 8) { l = SQRT(um[3]*um[3] + um[4]*um[4]); l = l > 1e-5f ? 1 / l : 1; o[3] = o[4] = o[8] = 0; o[5] = 1; o[6] = um[3]*l; o[7] = um[4]*l; }
        for (k = 0; k < 3; k++) { o[9+k] = at[k] + (J[k] + T[6][k]) * size * huang_size; o[3+k] *= size; o[6+k] *= -size; }
        o[0] = (o[4]*o[8] - o[5]*o[7]) * g; o[1] = (o[5]*o[6] - o[3]*o[8]) * g; o[2] = (o[3]*o[7] - o[4]*o[6]) * g;
        for (k = 0; k < 3; k++) o[9+k] -= o[6+k] * 0.08f;           // the joint is the wrist; the palm is a little further
    } else if (gun) {                                          // bring the gun along to where his hand really is
        float best = 1e6f, mv[3] = { 0, 0, 0 };
        for (i = 0; i < 2; i++) { const float *o = out[FARM + 2*i].m; float J[3], e[3], r = 0; b = i ? 9 : 6; v33(J, bone_axes[b] + 9, S[b]);
            for (k = 0; k < 3; k++) { float h = o[9+k] - 0.275f * o[6+k]; e[k] = at[k] + (J[k] + T[b][k]) * size * huang_size - h; h -= out[GUN].m[9+k]; r += h * h; }
            if (own & 4) { if (i) continue; r = 0; }       // GTA III holds every gun in the right hand
            if (r < best) { best = r; for (k = 0; k < 3; k++) mv[k] = e[k]; } }
        for (k = 0; k < 3; k++) out[GUN].m[9+k] += mv[k];
        if (own & 8) {                                  // something swung: it stands in his fist
            float J[3], u[3], f[3], *o = out[GUN].m, L_ = SQRT(o[6]*o[6] + o[7]*o[7] + o[8]*o[8]); v33(J, bone_axes[6] + 9, S[6]); v33(u, fist_up, S[6]); v33(f, fist_out, S[6]);
            for (k = 0; k < 3; k++) { o[9+k] = at[k] + (J[k] + T[6][k]) * size * huang_size; o[6+k] = -u[k] * L_; o[3+k] = f[k] * size; }
            o[0] = f[1]*u[2] - f[2]*u[1]; o[1] = f[2]*u[0] - f[0]*u[2]; o[2] = f[0]*u[1] - f[1]*u[0]; for (k = 0; k < 3; k++) o[k] *= size;
        } else if (own & 4) {                           // pointing where he aims
            const float *um = now.at.m; float *o = out[GUN].m, J[3], L_ = SQRT(o[6]*o[6] + o[7]*o[7] + o[8]*o[8]); l = SQRT(um[3]*um[3] + um[4]*um[4]); l = l > 1e-5f ? 1 / l : 1;
            v33(J, bone_axes[6] + 9, S[6]); for (k = 0; k < 3; k++) o[9+k] = at[k] + (J[k] + T[6][k]) * size * huang_size;
            o[0] = um[4]*l*size; o[1] = -um[3]*l*size; o[2] = 0; o[3] = 0; o[4] = 0; o[5] = size; o[6] = -um[3]*l*L_; o[7] = -um[4]*l*L_; o[8] = 0;
            for (k = 0; k < 3; k++) o[9+k] -= o[6+k] * 0.12f / L_ * size;
        }
    }
    if (twin && gun && !(gun & 28)) {                   // the second gun
        float J[3], *o = twin_m; for (i = 0; i < 12; i++) o[i] = out[GUN].m[i]; v33(J, bone_axes[9] + 9, S[9]);
        if (gun & 2) { float a[3] = { -fist_out[0], fist_out[1], fist_out[2] }, u[3] = { -fist_up[0], fist_up[1], fist_up[2] }; v33(o + 3, u, S[9]); v33(o + 6, a, S[9]); for (k = 0; k < 3; k++) { o[3+k] *= size; o[6+k] *= -size; }
            o[0] = (o[4]*o[8] - o[5]*o[7]) * g; o[1] = (o[5]*o[6] - o[3]*o[8]) * g; o[2] = (o[3]*o[7] - o[4]*o[6]) * g; }
        l = SQRT(o[6]*o[6] + o[7]*o[7] + o[8]*o[8]); l = l > 1e-5f ? 1 / l : 1;
        for (k = 0; k < 3; k++) o[9+k] = at[k] + (J[k] + T[9][k]) * size * huang_size - o[6+k] * l * (gun & 2 ? 0.08f : 0.12f) * size;
    }
    d = size * huang_size; for (i = 0; i < 12; i++) W[i] = i == 0 || i == 4 || i == 8 ? d : 0; W[9] = at[0]; W[10] = at[1]; W[11] = at[2];
    UPLOAD((void *)0x08C11EC0, W);
    BIND(blob + HUANG_TEX, blob + HUANG_TEX_PAL); c = GE; *c++ = 0xC6000105; GE = c;
    for (p = 0; p < HUANG_PARTS; p++) {
        if (p == HUANG_BODY) { BIND(blob + HUANG_FACE, blob + HUANG_FACE_PAL); c = GE; *c++ = 0xC6000105; GE = c; }
        c = GE; *c++ = 0x2A000000;
        for (k = 0; k < huang_part[p].n; k++) {
            b = huang_part[p].bones[k];
            for (i = 0; i < 9; i++) *c++ = 0x2B000000 | BITS(S[b][i] * 2) >> 8;          // mesh units are 1/16384 m, the chip reads 1/32768
            for (i = 0; i < 3; i++) *c++ = 0x2B000000 | BITS(T[b][i]) >> 8;
        }
        *c++ = 0x12000B21 | 7 << 14;
        c = go(c, 0x02, (const u32 *)(blob + huang_part[p].i)); c = go(c, 0x01, (const u32 *)(blob + huang_part[p].v));
        *c++ = 0x04030000 | huang_part[p].count; GE = c;
    }
}
