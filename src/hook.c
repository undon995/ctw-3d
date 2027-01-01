// First-person view, linked into the game's own EBOOT at a fixed address.
#if __has_include("huang.h") && !defined(PUBLIC)       // the big player model
#define HUANG
#endif
#include "fpcam.h"
typedef unsigned int u32;
typedef struct { u32 time, buttons, pad[2]; } Pad;
extern int game_peek(Pad *, int), game_sin(int);        // everything called game_ is a function of the game, reached through tramp.S
#define PEEK game_peek         // the game's own sceCtrlPeekBufferPositive import
#define VT_CAR   0x08B74A50
#define VT_BOAT  0x08B749D8
#define VT_PED   0x08B74AC8
#define VT_COVER 0x08B7E00C
#define VT_FIXED 0x08B6CEE8                             // stands still: doors, help messages
#define VT_SCRIPT 0x08B83C6C                            // set up by missions
#define VT_SCRIPT2 0x08B83D5C
#define PLAYER_INDEX (*(volatile int *)0x08B5B238)
#define PLAYER_TABLE ((void *volatile *)0x08C0D160)
extern void original(void *cam);
#define SIN game_sin                 // the game's sine: 65536 = full turn, result 4096 = 1.0
enum { BEHIND, FIRST, NORMAL };
#define BIG 0x0A400000
static volatile int big_state __attribute__((section(".data")));
// up / forward offsets in 1/4096 units, [mode][on foot, driving]; first person in a vehicle starts at its front edge
static struct { int mode; u32 old; FpOffset o[2][2]; } st __attribute__((section(".data"))) =
    { BEHIND, 0, { { { 12900, -18600 }, { 11500, -30000 } }, { { 7900, 500 }, { 0, 0 } } } };

// slices/depth (1/4096): how the pictures are stacked into a body; turn: how far the body turns with the heading;
// size: 4096 = a 1.72 m person. This world is built about 1.35 times too big (cars are over 6 m long), so people are as well; solid: 1 = 3D people; pitch of the on-foot camera; raise in 1/4096: keeps feet above the ground
struct { int slices, depth, turn, pitch, raise, size, solid; } person __attribute__((section(".data"))) = { 9, 1100, 8200, -4300, 1700, 5500, 1 };
// Behind the player, using the game's own camera heading so "up" on the stick is always "into the screen".
// side, tilt: how far the D-pad has turned the view; the camera then circles around the player.
static struct { int yaw, on, push, side, tilt, lr, ud, live; u32 was; } look __attribute__((section(".data"))) = { 0 };
static int limit(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int level(int p) { return p > -128 && p < 128 ? (p < 0 ? -128 : 128) : p; }      // never exactly level: the game divides by the tilt
static void behind(void *cam, const void *ped, const FpOffset *o, int driving) {
    int yaw = (s16_)(S16(cam, 304) + look.side), s = SIN(yaw), c = SIN((s16_)(yaw + 16384)), base = driving ? -2400 : person.pitch, far, up;
    look.tilt = limit(look.tilt, -9364 - base, 6636 - base);        // the same range as in first person
    far = o->fwd * (SIN((s16_)(look.tilt + 16384)) >> 4) >> 8; up = o->up + (o->fwd * (SIN((s16_)look.tilt) >> 4) >> 8);
    if (up < 2400 && look.tilt > 0) up = o->up < 2400 ? o->up : 2400;                    // stay above the ground
    S32(cam,256) = S32(ped,48) + (s * (far >> 4) >> 8);
    S32(cam,260) = S32(ped,52) + (c * (far >> 4) >> 8);
    S32(cam,264) = S32(ped,56) + up;
    S16(cam,300) = level(base + look.tilt); S16(cam,304) = yaw;
}
// The game reads the buttons through this. In our views holding the D-pad looks around, so the game only gets the moment
// it is pressed: enough for cheat codes, too short to walk or steer. Menus and mini-games get everything.
int pads(Pad *c, int n) {
    int r = PEEK(c, n); u32 b = c->buttons;
    if (look.live > 0) { look.live--; c->buttons = b & ~(look.was & 0xF0); }
    look.was = b; return r;
}
// Once per frame: move the view by the D-pad. On foot it stays exactly where it was put, also when walking on
// (ease() below does the heading). In a vehicle the view swings back to the road when the D-pad is let go.
static volatile int half __attribute__((section(".data"))) = 0;            // drawing 60 pictures a second: 1 the one between two steps, 2 the one on the step; 3: the step itself (nothing is drawn, so the view may not turn yet)
#define HALVED (half == 1 || half == 2)
#define BETWEEN (half == 1 || half == 4)          // 4: the only picture of a step, but at the halfway point
static void turn(int k) {
    int v = k < 2, h = HALVED; if (half == 3) return;
    look.tilt += look.ud * 260 >> h;
    look.side = v ? (s16_)(look.side + (look.lr * 420 >> h)) : 0;
    if (st.mode == FIRST) { look.side = limit(look.side, -12000, 12000); look.tilt = limit(look.tilt, -9000, 7000); }
    if (v && !look.lr) look.side = look.side * (h ? 15 : 7) / (h ? 16 : 8);
    if (v && !look.ud) look.tilt = look.tilt * (h ? 15 : 7) / (h ? 16 : 8);
}
// Square on foot: the game's own little hop (61 and 59), seen from above only a change of picture. He gets GTA III's jump for it, and his body
// really leaves the ground. The game keeps his place on the ground, so he cannot get stuck in the air.
#define FRAME (*(volatile u32 *)0x08BC812C)
static struct { u32 from; int on, was, why; } leap __attribute__((section(".data"))) = { 0 };
static volatile float leap_high __attribute__((section(".data"))) = 0.75f;      // metres
static int kind(const void *cam);
static void controls(void) {
    Pad c; u32 hit; int du = 0, df = 0;
    c.buttons = 0; PEEK(&c, 1);
    hit = c.buttons & ~st.old; st.old = c.buttons;
    if (hit & 0x8000 && !(c.buttons & 1) && st.mode == BEHIND && (!leap.on || FRAME - leap.from > 40) && kind(*(void *volatile *)0x08B542E0) == 2) { leap.on = 1; leap.from = FRAME; }
    du = (int)(c.pad[0] & 255) - 128; if (du > -30 && du < 30) du = 0;
    look.push = du; du = 0;
    look.lr = look.ud = 0;
    if (!(c.buttons & 1)) { look.lr = (c.buttons >> 5 & 1) - (c.buttons >> 7 & 1); look.ud = (c.buttons >> 4 & 1) - (c.buttons >> 6 & 1); }
    if (st.mode != NORMAL) look.live = 3; else look.on = 0;
    if (!(c.buttons & 1)) return;                       // SELECT held
    if (hit & 0x1000) { st.mode = (st.mode + 1) % 3; look.side = look.tilt = 0; }                // Triangle
    if (hit & 0x10) du = 256;
    if (hit & 0x40) du = -256;
    if (hit & 0x20) df = 256;
    if (hit & 0x80) df = -256;
    if (st.mode == NORMAL) return;
    { FpOffset *o = st.o[st.mode]; o[0].up += du; o[1].up += du; o[0].fwd += df; o[1].fwd += df; }
}
// The renderer draws the world relative to the camera position stored in the camera object, so our
// values must stay there until the frame is drawn. They are undone just before the game's next update.
typedef struct { void *cam; int now[3], pos[3]; short nowp, nowy, pitch, yaw; } Saved;
static Saved saved[5] __attribute__((section(".data"))) = { { 0 } };
typedef int (*Process)(void *, int, int, int);
static const struct { u32 vt; Process fn; } type[4] = {
    { VT_CAR, (Process)0x088CA5C4 }, { VT_BOAT, (Process)0x088C91C0 },
    { VT_PED, (Process)0x088CD17C }, { VT_COVER, (Process)0x089AF35C } };

static int kind(const void *cam) {
    u32 vt = *(const u32 *)((const char *)cam + 364); int i;
    for (i = 0; i < 4; i++) if (type[i].vt == vt) return i;
    return vt == VT_FIXED || vt == VT_SCRIPT || vt == VT_SCRIPT2 ? 4 : -1;
}
static void undo(void *cam, Saved *s) {
    if (s->cam == cam && S32(cam,256) == s->now[0] && S32(cam,260) == s->now[1] && S32(cam,264) == s->now[2]) {
        S32(cam,256) = s->pos[0]; S32(cam,260) = s->pos[1]; S32(cam,264) = s->pos[2];
        if (S16(cam,300) == s->nowp) S16(cam,300) = s->pitch;
        if (S16(cam,304) == s->nowy) S16(cam,304) = s->yaw;
    }
    s->cam = 0;
}
// Mission cameras start where the last camera was. After ours that is just above the street, but they still look
// steeply down like the game's own high camera, straight at the ground. Those get our view as well.
static int stares(const void *cam, const void *ped) {
    int x = S32(cam,256) - S32(ped,48), y = S32(cam,260) - S32(ped,52), z = S32(cam,264) - S32(ped,56);
    return (*(const u32 *)((const char *)cam + 364) != VT_FIXED || S16(cam,300) < -6000) && x > -40960 && x < 40960 && y > -40960 && y < 40960 && z > 0 && z < 32768;
}
int process(void *cam, int b, int c, int d) {           // replaces the four cameras' per-frame update
    int k = kind(cam);
    undo(cam, &saved[k]);
    if (*(void *volatile *)0x08B542E0 == cam) controls();   // not while a mini-game or mission camera is showing
    return type[k].fn(cam, b, c, d);
}
#define VALID(p) ((u32)(p) >= 0x08800000 && (u32)(p) < 0x0A400000 && !((u32)(p) & 3))
// The vehicle a car or boat camera follows. The driver himself keeps facing the way he got in, so he is no guide.
static const void *vehicle(const void *cam, const void *ped) {
    void *const *r = *(void *const *const *)((const char *)cam + 360); const void *v;
    if (!VALID(r)) return ped;
    v = *r; return VALID(v) ? v : ped;
}
// On foot, both views. Following the body would spin like a top: pushing sideways turns the body, and "sideways" is measured
// from the view. So the stick (or the D-pad) turns the view itself, gently, and it stays put when let go or walking backwards.
static void ease(void *cam) {
    int d = (s16_)(S16(cam,304) - look.yaw), p = look.push;
    if (look.on) d = st.old & 0x200 ? (st.mode == FIRST ? d / 5 : d + look.lr * 413) : p * (p < 0 ? -p : p) / 39 + look.lr * 413;                      // while aiming (R) it does follow the body, or the game's camera
    if (half) d = half == 3 ? 0 : HALVED ? d / 2 : d;
    look.yaw += d; look.on = 1; S16(cam,304) = look.yaw;
}
// Motorcycles: seen from behind they skate through every corner. Take away part of the sideways speed each frame, so they go where they point.
static volatile float grip __attribute__((section(".data"))) = 0.35f;
__attribute__((noinline)) static void tyres(void *cam) {
    char *b = (char *)vehicle(cam, 0); int rx, ry, side;
    if (!b || *(const u32 *)(b + 4) != 0x08B6D4E8 || S32(b,0x74) > 6000 || S32(b,0x74) < -6000 || grip == 0) return;          // only a motorcycle, and not in the air
    rx = S16(b,28); ry = S16(b,30); if (rx * rx + ry * ry < 9000000) return;                                    // nor lying on its side
    side = (int)(((float)S32(b,0x6C) * rx + (float)S32(b,0x70) * ry) / (rx * rx + ry * ry) * 4096 * grip);
    S32(b,0x6C) -= side * rx >> 12; S32(b,0x70) -= side * ry >> 12;
    {   // It also snaps from straight ahead to spinning 170 degrees a second within one frame. Ease into the turn, and turn wider the faster it goes.
        static int last __attribute__((section(".data"))) = 0; int w = S32(b,0xA8), v = (S32(b,0x6C) / 64 * (S16(b,34) / 64) + S32(b,0x70) / 64 * (S16(b,36) / 64)) / 4096, most;
        if (v < 0) v = -v;                              // metres a second
        most = v > 12 ? 4096 * 34 / v : 11600; if (most > 11600) most = 11600;
        if (w > last + 1100 && w > 0) w = last > 0 ? last + 1100 : 1100; if (w < last - 1100 && w < 0) w = last < 0 ? last - 1100 : -1100;
        if (w > most) w = most; if (w < -most) w = -most;
        S32(b,0xA8) = last = w;
    }
}
__attribute__((section(".text.entry"))) void hook(void *cam) {
    int k = kind(cam), idx, yaw, fresh = 0; void *ped; Saved *s;
    if (k < 0) { original(cam); return; }
    if (k < 2 && (half == 0 || half == 3)) tyres(cam);
    s = &saved[k]; yaw = s->nowy; k == 4 && s->cam == cam ? 0 : (fresh = 1); undo(cam, s);
    idx = PLAYER_INDEX;
    if (st.mode == NORMAL || (u32)idx > 1) { original(cam); return; }
    ped = PLAYER_TABLE[idx];
    if ((u32)ped < 0x08800000 || (u32)ped >= 0x0C000000 || ((u32)ped & 3) || (k == 4 && !stares(cam, ped))) { original(cam); return; }
    s->pos[0] = S32(cam,256); s->pos[1] = S32(cam,260); s->pos[2] = S32(cam,264);
    s->pitch = S16(cam,300); s->yaw = S16(cam,304);
    if (k < 2) {                                        // the game turns this view once per step: the picture between two steps gets the direction halfway
        static struct { void *cam; s16_ was[2], at[2]; } road __attribute__((section(".data"))) = { 0 }; int i;
        if (half != 2 && half != 3) { for (i = 0; i < 2; i++) { int now = S16(cam,300 + 4*i); road.was[i] = road.cam == cam && half ? road.at[i] : now; road.at[i] = now; } road.cam = cam; }
        if (BETWEEN) for (i = 0; i < 2; i++) { int d = (s16_)(road.at[i] - road.was[i]); if (d < 8000 && d > -8000) S16(cam,300 + 4*i) = (s16_)(road.was[i] + d / 2); }
    }
    if (k == 4) {                                       // swing round behind the player, as the game's own camera does
        int face = fp_atan2(S16(ped,34), S16(ped,36));
        S16(cam,304) = fresh ? face : yaw + (half == 3 ? 0 : (s16_)(face - yaw) / (HALVED ? 24 : 12));
    }
    if (k < 2 || k == 4) look.on = 0;
    if (k < 4) turn(k); else look.side = look.tilt = 0;
    if (st.mode == FIRST) { if (fp_apply(cam, ped, k < 2 ? vehicle(cam, ped) : ped, &st.o[1][k < 2]) && k > 1) ease(cam); else S16(cam,304) = (s16_)(S16(cam,304) + look.side); S16(cam,300) = level(S16(cam,300) + look.tilt); } else { if (k == 2 || k == 3) { ease(cam); s->yaw = look.yaw; } behind(cam, ped, &st.o[0][k < 2], k < 2); }
    s->now[0] = S32(cam,256); s->now[1] = S32(cam,260); s->now[2] = S32(cam,264);
    s->nowp = S16(cam,300); s->nowy = S16(cam,304); s->cam = cam;
    original(cam);
}

// Every person (player and passers-by) is a stack of flat pictures lying parallel to the ground, placed by one
// 3x4 matrix: m[0..2] picture right, m[3..5] picture up, m[6..8] stacking direction, m[9..11] position.
// We stand the pictures up and draw them several times, one behind the other, so they become a solid body made
// of the game's own art on the game's own animation frame. The game's drawing commands are recorded once and
// replayed from the display list: [jump past] [commands] [return] then, per slice, [matrix] [call commands].
#define GE (*(u32 **)0x08C11EC0)
extern void game_upload(void *, float *), game_finish(void), game_bind(int, const void *, const void *), game_cutter(void *, int);
extern int game_visible(int *), game_cuts(void *, float);
#define UPLOAD game_upload
#define FINISH game_finish
typedef struct { u32 *start; float m[12], b[3]; int flat; } Rec;  // one recorded picture pair (legs, or body and head)
static Rec rec __attribute__((section(".data"))) = { 0 };
// Colour 1 of every person's palette is the black outline. Mark it half transparent (the game ignores that) so the
// slices behind the front one can leave it out; otherwise the sides of the body would be solid black.
static void mark_outlines(void) {
    unsigned char *p = *(unsigned char *volatile *)0x08C1FCCC; int i;
    if ((u32)p < 0x08800000 || (u32)p >= 0x0A400000) return;
    p = (unsigned char *)((u32)p | 0x40000000);         // uncached, so the graphics chip sees it too
    if (p[7] != 255) return;
    for (i = 0; i < 128 && p[3] == 0 && p[7] == 255 && !(p[4] | p[5] | p[6]); i++, p += 64) p[7] = 0x80;
}
static u32 *go(u32 *p, u32 cmd, const u32 *to) {
    u32 a = (u32)to & 0x0FFFFFFF; *p++ = 0x10000000 | (a >> 8 & 0xF0000); *p++ = cmd << 24 | (a & 0xFFFFFF); return p;
}
__attribute__((used,noinline,optimize("no-tree-loop-distribute-patterns"))) void *memset(void *d, int v, unsigned int n) { volatile unsigned char *p = d; while (n--) *p++ = v; return d; }
void *memcpy(void *d, const void *s, unsigned int n) { u32 *a = d; const u32 *b = s; for (; n >= 4; n -= 4) *a++ = *b++; return d; }   // the compiler copies our structs with this (whole words only)
#include "pose.h"
#define BIND(t, clut) game_bind(0, t, clut)
static struct Now { const unsigned char *anim; Mat at; int id, woman, colours, fade; float frame; } now __attribute__((section(".data"))) = { 0 }, legs __attribute__((section(".data"))) = { 0 }, body __attribute__((section(".data"))) = { 0 };
static Rec legpics __attribute__((section(".data"))) = { 0 };
volatile int flat[8] __attribute__((section(".data"))) = { 0 };       // people still drawn as pictures: how many, and which
#define BITS_(f) (((union { float a; int b; }) { f }).b)
static void note(const float *m, const unsigned char *anim, float l) {   // remember which animation frame is being drawn, and where
    int f = *(const int *)anim, i; float k;
    if (!person.solid || (u32)f >= 552 || l < 1e-6f) { flat[0]++; flat[1] = f; flat[2] = BITS_(l); return; }
    k = 1 / __builtin_sqrtf(l);
    for (i = 0; i < 12; i++) now.at.m[i] = i < 6 ? m[i] * k : m[i];
    now.at.m[2] = now.at.m[5] = 0;
    now.woman = f < 276 && anim[37] != 16 && anim[37] != 17; now.id = f % 276; now.frame = *(const int *)(anim + 4) + anim[24] / 256.0f; now.colours = anim[37]; now.fade = anim[39] * 255 / 31;
    if (pose_index[now.id].at == 0xFFFF) { flat[3]++; flat[4] = now.id; now.id = now.id < 220 || now.id == 275 ? now.id & 1 : 0; now.frame = 0; }        // a few rare moves have no 3D pose: just standing beats a flat picture
    now.anim = anim;
}
// A real PSP stops dead on float overflow, division by zero and the like. Our own maths must never be able to do that.
static inline u32 fpu_quiet(void) { u32 o; __asm__ volatile("cfc1 %0, $31" : "=r"(o)); __asm__ volatile("ctc1 %0, $31" :: "r"(o & ~0x0003FF80)); return o; }
static inline void fpu_back(u32 o) { __asm__ volatile("ctc1 %0, $31" :: "r"(o & ~0x0003F000)); }
static void tilt_(void *list, float *m, const unsigned char *anim) {                       // replaces the matrix upload in the picture drawer
    void *cam = *(void *volatile *)0x08B542E0; int k, i, yaw; float *b = rec.b, d, l, s, c;
    rec.start = 0; now.anim = 0;
    if ((u32)cam < 0x08800000 || (u32)cam >= 0x0C000000 || ((u32)cam & 3) || st.mode == NORMAL) { flat[5]++; UPLOAD(list, m); return; }
    k = kind(cam); rec.flat = k < 0 || saved[k].cam != cam;
    if (rec.flat) {                                     // rooms, mission cameras and so on: 3D people, or the untouched picture
        note(m, anim, m[3] * m[3] + m[4] * m[4]);
        if (!now.anim) { UPLOAD(list, m); return; }
        for (i = 0; i < 12; i++) rec.m[i] = m[i];
        rec.start = GE; GE += 2; return;
    }
    yaw = saved[k].nowy; b[0] = -SIN(yaw) / 4096.0f; b[1] = -SIN((s16_)(yaw + 16384)) / 4096.0f; b[2] = 0;   // toward the camera
    l = m[3] * m[3] + m[4] * m[4];
    note(m, anim, l);
    if (l > 1e-6f) {                                    // turn the slab with the person's heading, but never edge-on
        s = (m[3] * b[1] - m[4] * b[0]); c = -(m[3] * b[0] + m[4] * b[1]);      // heading against "away from us"
        i = (int)(2 * s * c / l * person.turn); s = SIN((s16_)i) / 4096.0f; c = SIN((s16_)(i + 16384)) / 4096.0f;
        d = b[0]; b[0] = d * c - b[1] * s; b[1] = d * s + b[1] * c;
    }
    for (i = 0; i < 6; i += 3) {                        // shortest rotation taking straight-up to b
        d = m[i] * b[0] + m[i+1] * b[1];
        m[i] -= d * b[0]; m[i+1] -= d * b[1]; m[i+2] -= d;
    }
    m[6] += b[0] * 0.8f; m[7] += b[1] * 0.8f;           // higher pictures (head) sit slightly in front of lower ones
    for (i = 0; i < 9; i++) m[i] *= 0.73f;
    m[11] += person.raise / 4096.0f;
    for (i = 0; i < 12; i++) rec.m[i] = m[i];
    mark_outlines(); rec.start = GE; GE += 2;
}
#ifdef SHOWFPS
static int in_people __attribute__((section(".data"))) = 0, n_people __attribute__((section(".data"))) = 0, in_cut __attribute__((section(".data"))) = 0, n_cut __attribute__((section(".data"))) = 0, n_corner __attribute__((section(".data"))) = 0;
extern long long game_time(void);
#define T0_ u32 t0_ = (u32)game_time()
#define T1_(a) a += (u32)game_time() - t0_
#else
#define T0_
#define T1_(a)
#endif
void tilt(void *list, float *m, const unsigned char *anim) { T0_; u32 o = fpu_quiet(); tilt_(list, m, anim); fpu_back(o); T1_(in_people); }
#define STATE 13                                        // commands the game emits before its first picture
__attribute__((noinline)) static void slices(const Rec *c) {                      // fallback: a body made of stacked pictures
    int i, j, n = c->flat ? 1 : person.slices; float g[12], o; u32 *p;
    for (i = 0; i < n; i++) {
        for (j = 0; j < 12; j++) g[j] = c->m[j];
        o = c->flat ? 0 : person.depth / 4096.0f * (i - (n - 1) * 0.5f) / n;
        g[9] += c->b[0] * o; g[10] += c->b[1] * o;
        UPLOAD((void *)0x08C11EC0, g);
        p = GE;
        if (i) *p++ = 0xDB000000 | (i < n - 1 ? 0xFFB006 : 0xFF0806);   // only the front slice keeps the outline
        GE = go(p, 0x0A, c->start + (i ? 2 + STATE : 2));                // the first replay also sets the drawing state
    }
}
__attribute__((noinline)) static void piece(const float *m, const Vert *v, const unsigned char *idx, int n) {
    float g[12]; int i; u32 *p;
    for (i = 0; i < 12; i++) g[i] = i < 9 ? m[i] * 2 : m[i];             // mesh units are 1/16384 m, the GE reads 1/32768
    UPLOAD((void *)0x08C11EC0, g);
    p = GE; *p++ = 0x12000921;                                           // 8-bit uv and normal, 16-bit position; 8-bit indices
    p = go(p, 0x02, (const u32 *)idx); p = go(p, 0x01, (const u32 *)v);
    *p++ = 0x04040000 | n; GE = p;
}
#ifndef HUANG
#include "face.h"
static int own_face __attribute__((section(".data"))) = 1;
#endif
#define BITS(f) (((union { float a; u32 b; }) { f }).b)
// on a motorcycle (the drawing spot is then at the handlebars, over a metre from him)
static int riding(void) { int i = legs.id; return i == 91 || i == 93 || i == 165 || i == 167 || i == 213 || i < 0; }
static int no_me __attribute__((section(".data"))) = 0;
static int is_player(void) {
    int i = PLAYER_INDEX; const char *ped;
    if ((u32)i > 1 || no_me || !legs.anim) return 0;
    ped = PLAYER_TABLE[i];
    if ((u32)ped < 0x08800000 || (u32)ped >= 0x0C000000 || ((u32)ped & 3)) return 0;
    return (u32)legs.anim == (u32)S32(ped,448) || (u32)legs.anim == (u32)S32(ped,452);      // whose picture it is, not where: bodies at his feet are not him
}

#include "pak2.h"

static float sunk(void) {                               // the game lets people sink into the ground at a car door (the roof hides it from above)
    float f = now.frame, z = now.id == 14 ? 1.89f - 0.264f * f : now.id == 12 && f < 3 ? 0.172f * f - 0.05f : 0; return z > 0 ? z : 0;
}
// The game's motorcycles are drawn far too big (over 4 m long): from high above that made them easier to see. Next to our people they have to shrink.
// Every bike is drawn smaller around the spot where it stands, and whoever rides it is seated on that smaller bike.
static volatile float small __attribute__((section(".data"))) = 0.55f;
static struct { char *b; int age; } bikes[6] __attribute__((section(".data"))) = { { 0 } };
__attribute__((noinline)) static void ridden(char *b) {      // remember what people sit astride
    int i, j; for (i = 0, j = 0; i < 6; i++) { if (bikes[i].b == b) { j = i; break; } if (bikes[i].age > bikes[j].age) j = i; }
    for (i = 0; i < 6; i++) bikes[i].age++;
    bikes[j].b = b; bikes[j].age = 0;
}
extern void game_draw(void *, int), game_place(void *);
#ifdef SHOWFPS                                          // test builds, top left corner: pictures a second; processor speed in MHz; then in 1/10 ms: processor per step, processor per picture, graphics chip per picture
static volatile struct { int value[5], due, turn; } gauge __attribute__((section(".data"))) = { { 0 } };
__attribute__((noinline)) static void show_fps(void) {
    static short box[2][5 * 3 * 7 * 6 + 10] __attribute__((aligned(64), section(".data"))) = { { 0 } }; static const unsigned char seg[10] = { 0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F };
    static const signed char at[7][4] = { { 0,0,10,2 }, { 0,0,2,10 }, { 8,0,10,10 }, { 0,8,10,10 }, { 0,8,2,18 }, { 8,8,10,18 }, { 0,16,10,18 } };
    static int count __attribute__((section(".data"))) = 0; short *v; int d, i, n = 0, x, y, r, q; u32 *p;
    if (gauge.due) {
        gauge.due = 0; gauge.turn ^= 1; v = (short *)((u32)box[gauge.turn] | 0x40000000);
        for (r = 0; r < 5; r++) for (d = 0, q = gauge.value[r] > 999 ? 999 : gauge.value[r]; d < 3; d++, q /= 10) { x = 36 - d * 14; y = 8 + 22 * r; if (d && !q) break;
            for (i = 0; i < 7; i++) if (seg[q % 10] >> i & 1) { *v++ = x + at[i][0]; *v++ = y + at[i][1]; *v++ = -1; *v++ = x + at[i][2]; *v++ = y + at[i][3]; *v++ = -1; n += 2; } }
        count = n;
    }
    p = GE; *p++ = 0x1E000000; *p++ = 0x17000000; *p++ = 0x23000001; *p++ = 0xE7000000; *p++ = 0x55000000 | 0x20FF20; *p++ = 0x580000FF; *p++ = 0x12800100;
    p = go(p, 0x01, (const u32 *)box[gauge.turn]); *p++ = 0x04060000 | count; *p++ = 0x23000001; *p++ = 0x17000001; *p++ = 0x1E000001; *p++ = 0x55FFFFFF; GE = p;
}
#else
#define show_fps()
#endif
// The game works out where the parts of a moving thing are only while drawing it. Have that done first, or our sizes are overwritten.
#define PLACE(it) if (*(unsigned char *)((it) + 36)) { game_place(it); *(unsigned char *)((it) + 36) = 0; }
#define SKI 0x61
static const Seat saddles[] = { { 49, { -18, 47 }, { 24, 31, 77 }, { 0, 18 } }, { 179, { -18, 47 }, { 24, 31, 77 }, { 0, 18 } }, { 188, { -18, 47 }, { 24, 31, 77 }, { 0, 18 } },
    { 176, { -8, 47 }, { 19, 32, 54 }, { -14, 16 } }, { 181, { -28, 46 }, { 27, 16, 74 }, { 0, 18 } }, { 189, { -9, 55 }, { 28, 32, 74 }, { -2, 18 } },
    { SKI, { -15, 61 }, { 23, 20, 72 }, { 2, 31 } } };            // the jet ski: drawn at its own size
// Bins, skips and rubbish bags are taller than people: the same trick, each around its own spot. Size in 1/100.
static const struct { short model; short size; } litter[] = { { 0xC52, 48 }, { 0x88B, 60 }, { 0xA6E, 60 }, { 0x88D, 60 }, { 0xA6D, 60 }, { 0x88E, 55 }, { 0xE67, 48 }, { 0x8C2, 60 }, { 0xA6F, 60 }, { 0xA6C, 55 }, { 0x1782, 48 } };
#define ISBIKE(b) (*(const u32 *)((b) + 4) == 0x08B6D4E8)
#include "wheel_body.h"
// Thrown grenades and bottles: the game's own are stretched sticks. Noted here, drawn as our models together with the player.
static struct { float at[3]; u32 when; int model, turn; } flying[4] __attribute__((section(".data"))) = { { { 0 } } };
static u32 seen_him __attribute__((section(".data"))) = 0;
static int thrown(char *it) {
    int i, j = 0, k, d = 0; const float *m = *(const float **)(it + 48); u32 fpu; if (FRAME - seen_him > 2 || !VALID(m)) return 0;
    fpu = fpu_quiet();
    for (i = 0; i < 4; i++) { if (flying[i].model == S32(it,32) && FRAME - flying[i].when < 3 && FRAME != flying[i].when) { j = i; break; } if (FRAME - flying[i].when > FRAME - flying[j].when) j = i; }
    for (k = 0; k < 3; k++) { if (flying[j].at[k] != m[3+4*k]) d = 1; flying[j].at[k] = m[3+4*k]; }
    flying[j].turn += d; flying[j].model = S32(it,32); flying[j].when = FRAME; fpu_back(fpu); return 1;
}
// A hit makes the bonnet or boot fly open and the game leaves it standing straight up for good. From above that is nothing, from behind it hides the road: here it only ever gapes a little.
__attribute__((noinline)) static void lids(const char *s, float *b) {
    float *q = b; int n = s ? *(const unsigned short *)s : 0, i, r; if (n > 12) return;
    for (q += 16; --n > 0; q += 16) { float x = 0, u = 0, y; for (i = 0; i < 12; i += 4) { x += q[i] * b[i]; u += q[i+1] * b[i+2]; } if (x < 0.95f || (u < 0.14f && u > -0.14f)) continue;
        u = u > 0 ? 0.14f : -0.14f; for (i = 0; i < 12; i += 4) { y = b[i+1]; r = i + 2; q[i+1] = y * 0.99f + b[r] * u; q[r] = b[r] * 0.99f - y * u; } } }
void smaller(char *it, int a) {                         // replaces the drawing of a vehicle and of its lights
    show_fps();
    if (S32(it,32) == 0x107 || S32(it,32) == 0x109) { PLACE(it) if (thrown(it)) return; }
    char *b = it - 0x1C0; float *m, *n, old[48], z = small; int i, j, k, lights = 0; u32 fpu;
    for (i = 0; i < (int)(sizeof litter / sizeof *litter); i++) if (litter[i].model == S32(it,32)) { z = 0; break; }
    if (!z && VALID(m = n = *(float **)(it + 48))) { PLACE(it) fpu = fpu_quiet(); z = litter[i].size * 0.01f; k = 16; goto draw; }
    z = small;
    if (wheel_on && ISCAR(b) && VALID(*(float **)(it + 48))) {
        Car *c; PLACE(it) fpu = fpu_quiet(); c = car_wheels(S32(it,32)); if (st.mode != NORMAL) lids(car_shape(S32(it,32)), *(float **)(it + 48)); z = big_state == 2 && st.mode != NORMAL; if (z) ((int (*)(int, char *, u32 *))BIG)(4, it, 0); fpu_back(fpu); game_draw(it, a);
        if (z) { fpu = fpu_quiet(); GE = (u32 *)((int (*)(int, char *, u32 *))BIG)(3, it, GE); fpu_back(fpu); }
        if (c) { fpu = fpu_quiet(); draw_wheels(b, c, *(float **)(it + 48)); fpu_back(fpu); }
        return;
    }
    if (S32(it,32) == SKI) { ridden(b); game_draw(it, a); return; }
    if (!ISBIKE(b)) { b = it - 0x300; lights = 1; }
    if (!ISBIKE(b) || !VALID(m = *(float **)(b + 0x1C0 + 48)) || !VALID(n = *(float **)(it + 48))) { game_draw(it, a); return; }
    PLACE(it) if (lights) { PLACE(b + 0x1C0) }
    fpu = fpu_quiet(); k = lights ? 16 : S32(b,0x1E0) == 189 ? 48 : 32;
    if (!lights) {
        ridden(b);
    }
draw:
    for (i = 0; i < k; i++) old[i] = n[i];
    { float o[3]; o[0] = m[3]; o[1] = m[7]; o[2] = m[11];
      for (i = 0; i < k; i++) if ((i & 15) < 12) n[i] = (i & 3) == 3 ? o[i >> 2 & 3] + (n[i] - o[i >> 2 & 3]) * z : n[i] * z; }
    game_draw(it, a);
    for (i = 0; i < k; i++) n[i] = old[i];
    fpu_back(fpu);
}
// Its shadow is worked out once per step from the full size: shrink it with the bike, towards the wheels.
extern void game_shadow(char *, const s16_ *, int);
void shadow(char *it, const s16_ *m, int flag) {
    float *s = (float *)(it + 128), o, z = 0; int i; u32 fpu;
    game_shadow(it, m, flag); fpu = fpu_quiet();
    for (i = 0; i < (int)(sizeof litter / sizeof *litter); i++) if (litter[i].model == S32(it,32)) z = litter[i].size * 0.01f;
    if (!z && ISBIKE(it - 0x1C0)) z = small;
    if (!z) { fpu_back(fpu); return; }
    for (i = 0; i < 2; i++) { o = ((const int *)m)[5 + i] / 4096.0f; s[4*i] *= z; s[4*i+1] *= z; s[4*i+3] = o + (s[4*i+3] - o) * z; }
    fpu_back(fpu);
}
__attribute__((noinline)) static const float *mount(void) {     // the bike under the rider being drawn
    int i, j; float best = 4.0f; const float *r = 0; saddle = 0;
    if (!riding() || (legs.id < 0 && now.id < 60)) return 0;      // (or a body lying next to it)
    for (i = 0; i < 6; i++) {
        const char *b = bikes[i].b; const float *m; float x, y;
        if (!VALID(b) || bikes[i].age > 40 || (!ISBIKE(b) && S32(b,0x1E0) != SKI) || !VALID(m = *(float *const *)(b + 0x1C0 + 48))) continue;
        x = m[3] - legs.at.m[9]; y = m[7] - legs.at.m[10]; x = x * x + y * y; if (x >= best) continue;
        for (j = 0; j < (int)(sizeof saddles / sizeof *saddles); j++) if (saddles[j].model == S32(b,0x1E0)) { saddle = &saddles[j]; saddle_k = S32(b,0x1E0) == SKI ? 1 : small / 0.68f; best = x; r = m; }
    }
    return r;
}
static void seat(Mat *o, const float *m) {              // from "standing upright at the origin" to where the bike is and how it leans
    float g = 1 / SQRT(m[0]*m[0] + m[4]*m[4] + m[8]*m[8]); int i, j, k;
    for (i = 0; i < BONES; i++) for (j = 0; j < 12; j += 3) {
        float v[3], *q = o[i].m + j; for (k = 0; k < 3; k++) v[k] = (q[0]*m[4*k] + q[1]*m[4*k+1] + q[2]*m[4*k+2]) * g + (j == 9 ? m[4*k+3] : 0);
        q[0] = v[0]; q[1] = v[1]; q[2] = v[2];
    }
}
// A parked or cornering motorcycle leans over, and the spot where the game draws its rider leans with it: lean the player as well.
__attribute__((noinline)) static void lean(Mat *o) {
    const char *b = vehicle(*(void *volatile *)0x08B542E0, 0); const float *a = legs.at.m; float s, c, r, z; int i, j;
    if (!b || *(const u32 *)(b + 4) != 0x08B6D4E8 || !is_player()) return;
    s = (a[9] - S32(b,48) / 4096.0f) * a[4] - (a[10] - S32(b,52) / 4096.0f) * a[3];      // how far to the right of the wheels
    if (s > 0.6f) s = 0.6f; if (s < -0.6f) s = -0.6f;
    c = SQRT(1 - s*s);
    for (i = 0; i < BONES; i++) for (j = 0; j < 12; j += 3) {
        float *v = o[i].m + j, x = v[0], y = v[1]; z = v[2]; if (j == 9) { x -= a[9]; y -= a[10]; z -= a[11]; }
        r = x * a[4] - y * a[3]; x += (r*c + z*s - r) * a[4]; y -= (r*c + z*s - r) * a[3]; z = z*c - r*s;
        if (j == 9) { x += a[9]; y += a[10]; z += a[11]; } v[0] = x; v[1] = y; v[2] = z;
    }
}
// Walking (3), running (5) and sprinting (161) go by the ground really covered, not by the clock, so that a foot on the ground stays where it is.
// One round of the walk covers 1.34 m, of the run 3.03, of the sprint 3.97 (model/stride.py); in between, a mixture.
static struct { const void *who; float x, y, at, run, dash; } gait[24] __attribute__((section(".data"))) = { { 0 } };
static float dashing __attribute__((section(".data"))) = 0;
__attribute__((noinline)) static void step(void) {
    static int next __attribute__((section(".data"))) = 0;
    int i, n; float dx, dy, d, f, a, b;
    if (!STEPS(legs.id)) return;
    for (i = 0; i < 24 && gait[i].who != legs.anim; i++) ;
    if (i == 24) { i = next++ % 24; gait[i].who = legs.anim; gait[i].x = 1e6f; gait[i].run = legs.id != 3; gait[i].dash = legs.id == 161; }
    dx = legs.at.m[9] - gait[i].x; dy = legs.at.m[10] - gait[i].y; d = dx * dx + dy * dy; n = pose_index[legs.id].n;
    if (d < 4.0f) {
        d = SQRT(d) * 4096.0f / person.size;
        a = (d - 0.055f) * 25; if (a > 1) a = 1; if (a < 0) a = 0; b = (d - 0.2f) * 16; if (b > 1) b = 1; if (b < 0) b = 0; b = legs.id == 161;          // everybody runs the way he does; the sprint is only for a real sprint
        if (b > 0) a = 1; else if (is_player() && !(st.old & 0x4000)) a = 0;
        gait[i].run += (a - gait[i].run) * 0.15f; gait[i].dash += (b - gait[i].dash) * 0.15f;
        a = is_player() ? gait[i].run > 0.5f ? 3.03f : 2.8f : 1.34f + 1.69f * gait[i].run; a += (3.97f - a) * gait[i].dash; d /= a; if (d > 0.08f && !is_player()) d = 0.08f; f = gait[i].at + d;            // at: 0..1 through the two steps
    } else f = legs.frame / n;
    running = gait[i].run; dashing = gait[i].dash;
    f -= (int)f; if (!(f >= 0 && f < 1)) f = 0;
    gait[i].at = f; gait[i].x = legs.at.m[9]; gait[i].y = legs.at.m[10];
    legs.frame = f * n; 
}
// You: pushing the stick is a walk (the game would have him run at 11 m/s all the time), holding X is a run.
// The game's walkers do 3.4 m/s, which nobody can walk: seen from the street they go at about half that. Whoever runs moves as ever.
extern void game_scaled(void *, const int *, const int *);
void strolling(void *out, const int *speed, const int *time) {
    const char *it = (const char *)speed - 108; int t = *time, x = speed[0] >> 6, y = speed[1] >> 6, i; const u32 *a;
    int is_you = it == *(const char *volatile *)0x08C0D160;
    if (st.mode != NORMAL && (is_you || *(const u32 *)(it + 4) == 0x08B7DC6C) && VALID(a = *(const u32 *const *)(it + 452))) {
        if (is_you) { if (*a % 276 == 5 || *a % 276 == 161) t = t * (st.old & 0x4000 ? 175 : 151) >> 8; } else if (*a % 276 == 3 && x * x + y * y < 256 * 256) t = t * 62 / 100; else if (*a % 276 == 163) { int v = x * x + y * y; for (i = 0; i < 9 && v > 520 * 520; i++) { v = v / 100 * 72; t = t * 85 / 100; } }       // scared, the game sends them off at 60 km/h
    }
    game_scaled(out, speed, &t);
}
#ifndef HUANG
__attribute__((noinline)) static void dress(void) { u32 *p; BIND(&hero, hero_pal); p = GE; *p++ = 0xC6000101; GE = p; }     // the player's own outfit
#endif
#define PIECE(b, name) piece(out[b].m, v_##name, i_##name, N_##name)
#include "guns_body.h"
// The game's muzzle flash: a flame lying on its side, up to 4.5 m long and 2 m above his head, made to be seen from the sky.
extern void game_flash(int);
void flash(int n) {
    const char *f = (const char *)0x08D54380 + 192 * n; float x, y, dx, dy, c, s, z, m[12]; int i; u32 fpu, *p;
    if (st.mode == NORMAL || !guns) { game_flash(n); return; }
    fpu = fpu_quiet(); x = S32(f,0) / 4096.0f; y = S32(f,4) / 4096.0f;
    for (i = 0; i < 16; i++) { dx = armed[i].x - x; dy = armed[i].y - y; if (FRAME - armed[i].when < 3 && dx * dx + dy * dy < 4) { fpu_back(fpu); return; } }       // that gun has its own
    z = person.size * 2.6f / 4096.0f; c = SIN((s16_)(S16(f,12) + 16384)) * z / 4096.0f; s = SIN(S16(f,12)) * z / 4096.0f;       // from a car: at the window
    m[0] = c; m[1] = s; m[2] = 0; m[3] = 0; m[4] = 0; m[5] = z; m[6] = s; m[7] = -c; m[8] = 0; m[9] = x; m[10] = y; m[11] = S32(f,8) / 4096.0f - 1.5f;
    { int k; for (k = 0; k < 48; k++) { const char *v = *(const char *volatile *)(0x08C0DF38 + 0xC0 * k); if (!VALID(v) || *(const u32 *)(v + 4) != 0x08B6F278) continue;
        dx = S32(v,48) / 4096.0f - x; dy = S32(v,52) / 4096.0f - y; if (dx * dx + dy * dy < 4) { float side = m[6] * S16(v,28) + m[7] * S16(v,30) < 0 ? 1.2f : -1.2f;
        m[9] = x + dx + (S16(v,28) * side + S16(v,34) * 0.45f) / 4096; m[10] = y + dy + (S16(v,30) * side + S16(v,36) * 0.45f) / 4096; break; } } }        // the game has it at his door, even when he shoots out of the other side
    BIND(guns, guns + GUNS_PAL); p = GE; *p++ = 0xC6000101; *p++ = 0x483F8000; *p++ = 0x493F8000; *p++ = 0x4A000000; *p++ = 0x4B000000; *p++ = 0x17000000; *p++ = 0x55FFFFFF; *p++ = 0x580000FF; GE = p;
    gun_part_(m, G_FLASH); fpu_back(fpu);
}
// Weapons lying around: the game shows a big flat picture of each. Ours turn slowly in its place.
extern void *game_picture(void *, int);
void *dropped(void *list, int pic, const char *it) {
    static int none __attribute__((section(".data"))) = 0; int t = ((const unsigned char *)it)[122], i, k, w, g, cull = 0x1D000001; u32 fpu, *p; float m[12], z, c, s;
    static const signed char of[] = { -1, G_BATON, G_BAT, G_SWORD, G_SAW, G_PISTOL, G_TWIN, G_REVOLVER, G_SMG, G_MP5, G_PUMP, G_SHOTGUN, G_DOUBLE, G_AK, G_RIFLE, G_MINIGUN, G_FLAMER, G_ROCKET, G_SNIPER, G_TASER, G_GRENADE, G_MOLOTOV };
    w = t == 0x1E ? 1 : t >= 4 && t <= 0x13 ? t - 2 : t == 0x18 ? 18 : t == 0x14 ? 19 : t == 0x1F ? 20 : t == 0x15 ? 21 : 0;
    if (!w || !guns || st.mode == NORMAL) return game_picture(list, pic);
    fpu = fpu_quiet(); g = of[w]; z = person.size * 1.15f / 4096.0f; k = (int)FRAME * 420 + ((u32)it >> 2) * 77;
    c = SIN((s16_)(k + 16384)) * z / 4096.0f; s = SIN((s16_)k) * z / 4096.0f; for (i = 0; i < 9; i++) m[i] = 0;
    m[0] = s; m[1] = -c; if (g == G_MOLOTOV || g == G_GRENADE) { m[3] = -c; m[4] = -s; m[8] = -z; } else { m[5] = z; m[6] = -c; m[7] = -s; }
    for (k = 0; k < 3; k++) m[9+k] = S32(it,48+4*k) / 4096.0f; m[11] += 0.55f;
    for (p = GE - 1, i = 0; i < 1500; i++, p--) if (*p >> 24 == 0x1D) { cull = *p; break; }
    p = GE;
    *p++ = 0x21000000; *p++ = 0x483F8000; *p++ = 0x493F8000; *p++ = 0x4A000000; *p++ = 0x4B000000; *p++ = 0xDE000006; *p++ = 0xE7000000;
    *p++ = 0x23000001; *p++ = 0xDBFF0806; *p++ = 0x22000001; *p++ = 0x18000001; *p++ = 0xC9000100; *p++ = 0x1E000001; *p++ = 0x17000001;
    *p++ = 0x55A4A4A4; *p++ = 0x56C8C8C8; *p++ = 0x57000000; *p++ = 0x580000FF; *p++ = 0x1D000000; GE = p;
    resting = 1; draw_gun(m, g); resting = 0;
    p = GE; *p++ = 0xC6000101; *p++ = 0x57FFFFFF; *p++ = cull; GE = p; fpu_back(fpu); return &none;
}
#ifdef HUANG
#include "huang_body.h"
#endif

#if __has_include("npc.h")
#define NPC
#include "npc_body.h"
#endif
// The dead: after a while the game swaps each for a flat picture stuck to the ground, which stands on end when seen from the street.
// Remember how they lay instead, and go on drawing that.
#define FALLEN 8
static struct { struct Now legs, body; u32 till; } fallen[FALLEN] __attribute__((section(".data"))) = { { { 0 } } };
volatile int stamp __attribute__((section(".data"))) = 0; static int last_time __attribute__((section(".data"))) = 0;
extern int game_shown(const char *);
int dying(const char *ped) {
    int last = *(const unsigned short *)(ped + 566) < 2; last_time = 0; stamp = last;
    if (st.mode != NORMAL) { stamp = 0; last_time = last && ped != *(const char *volatile *)0x08C0D160 ? (int)ped : 0; }
    return game_shown(ped);
}
static void keep(void) {
    int i, j = 0, n = big_state ? FALLEN : 5; float x, y;
    for (i = 0; i < n; i++) {
        x = fallen[i].legs.at.m[9] - legs.at.m[9]; y = fallen[i].legs.at.m[10] - legs.at.m[10];
        if (fallen[i].till > FRAME && x * x + y * y < 0.01f) { j = i; break; }
        if (fallen[i].till < fallen[j].till) j = i;
    }
    fallen[j].legs = legs; fallen[j].body = now; fallen[j].till = FRAME + 1500;
}
__attribute__((noinline)) static int model(void) {                                // the 3D person; 0 = no pose known for this animation
    static Mat out[BONES] __attribute__((section(".data"))) = { { { 0 } } };
    legs.at.m[11] += sunk(); step(); wide = now.woman ? 0.180f : 0.202f;
    static const Mat still = { { -1,0,0, 0,1,0, 0,0,1, 0,0,0 } }; const float *bike = mount();
    int mask = pose(out, bike ? &still : &legs.at, bike ? &still : &now.at, legs.id, legs.frame, now.id, now.frame, person.size / 4096.0f), i, cull = 0x1D000001; u32 *p;
#ifdef HUANG
    huang_load();
#endif
#ifdef NPC
    npc_load(); guns_load();
#endif
    int me; if (!mask) return 0;
    if (bike) seat(out, bike); else if (riding()) lean(out);
    if (st.mode == FIRST) {                             // do not draw ourselves around our own eyes
        const char *cam = *(char *volatile *)0x08B542E0; float x = S32(cam,256) / 4096.0f - legs.at.m[9], y = S32(cam,260) / 4096.0f - legs.at.m[10];
        if (x * x + y * y < 0.5f) return 1;
    }
    for (p = GE - 1, i = 0; i < 1500; i++, p--) if (*p >> 24 == 0x1D) { cull = *p; break; }     // current culling, to put back
    p = GE;
    *p++ = 0x21000000; *p++ = 0x483F8000; *p++ = 0x493F8000; *p++ = 0x4A000000; *p++ = 0x4B000000; *p++ = 0xDE000006; *p++ = 0xE7000000;
    *p++ = 0x23000001; *p++ = 0xDBFF0806; *p++ = 0x22000001; *p++ = 0x18000001; *p++ = 0xC9000100; *p++ = 0x1E000001; *p++ = 0x17000001;
    *p++ = 0x55A4A4A4; *p++ = 0x56C8C8C8; *p++ = 0x57000000; *p++ = 0x58000000 | legs.fade; *p++ = 0x1D000000; GE = p;
#ifdef HUANG
    if (blob && !now.woman && is_player()) {            // the player: GTA III's body, and its moves wherever we have them
        static int side __attribute__((section(".data"))) = 1; int quarter = 0, a_ = now.id; float fu = pose_index[now.id].n > 1 ? now.frame / (pose_index[now.id].n - 1) : 0;
        int own = 0, hands = now.id == 0 || now.id == 2 || now.id == 4 || now.id == 160, holds = mask >> GUN & 1; float f = legs.id >= 0 ? legs.frame / pose_index[legs.id].n : 0;
        if (a_ == 256 && !bike && !riding()) { own = 4 | 8; huang_pose_(1, M_BAT, fu); }                 // the baton is swung, not aimed
        else if ((a_ == 104 || a_ == 233 || a_ == 243) && !holds && !bike && !riding()) { own = 4; huang_pose_(1, a_ == 104 ? M_FIGHT : a_ == 233 ? M_PUNCH2 : M_PUNCH, a_ == 104 ? FRAME % 20 / 20.0f : fu); }
        else if (holds && now.id >= 220 && !bike && !riding() && !(pose_flag >> 1)) {        // a gun up: one hand or two?
            const float *a = out[FARM].m, *b = out[FARM2].m, *o = out[GUN].m; float y[2], g = 1 / (person.size / 4096.0f); int one;
            y[0] = a[11] - 0.275f * a[8]; y[1] = b[11] - 0.275f * b[8]; one = (y[0] - y[1]) * g > 0.2f || (y[1] - y[0]) * g > 0.2f; (void)o;
            own = 4; huang_pose_(1, one || a_ == 231 ? M_PISTOL : M_RIFLE, now.frame / pose_index[now.id].n);
        } else hbs[1].move = -1;
        if (!bike && !riding()) {
            if (STEPS(legs.id)) { own |= hands && !holds ? 3 : 1; huang_pose(legs.id == 161 ? M_SPRINT : running > 0.5f ? M_RUN : M_WALK, f); }
            else if (legs.id == 39 || legs.id == 219) { own = 3; const char *me_ = *(const char *volatile *)0x08C0D160; legs.at.m[3] = S16(me_,34); legs.at.m[4] = S16(me_,36); /* the game turns its flat picture half sideways here */ f = *(volatile u32 *)0x08BC812C % 36 / 36.0f; huang_pose(legs.id == 39 ? M_SWIM : M_TREAD, f); }      // in the water
            else if (legs.id == 1 && now.id == 0 && !holds) { own = 3; f = *(volatile u32 *)0x08BC812C % 84 / 84.0f; huang_pose(M_IDLE, f); }
            else if ((legs.id == 1 || legs.id == 105) && own) {
                own |= 1; if (a_ == 256) huang_pose(M_BAT, fu); else if (a_ == 104 || a_ == 233 || a_ == 243) huang_pose(a_ == 104 ? M_FIGHT : a_ == 233 ? M_PUNCH2 : M_PUNCH, a_ == 104 ? FRAME % 20 / 20.0f : fu); else huang_pose(M_IDLE, 0);
            }
            else if (legs.id == 7 || legs.id == 9 || legs.id == 13 || legs.id == 15 || legs.id == 35) {        // cars: open the door, pull the driver out, get in, get out
                int i = legs.id; float z = pose_index[i].n > 1 ? legs.frame / (pose_index[i].n - 1) : 1; if (z > 1) z = 1;
                own = 3; if (i == 7) side = 1; if (i == 9) side = 0;
                if (i == 7 || i == 9) { quarter = side ? 1 : -1; legs.at.m[9] += legs.at.m[3] * 0.35f * z; legs.at.m[10] += legs.at.m[4] * 0.35f * z; huang_pose(side ? M_OPEN_L : M_OPEN_R, z * 0.8f); }
                else if (i == 35) huang_pose(M_PULL_L, z);
                else if (i == 13) huang_pose(side ? M_GETIN_L : M_GETIN_R, z);
                else huang_pose(M_OUT_L, z);
            }
            else { hb.move = -1; own = 0; }
        }
#define HOPS(id) ((id) == 59 || (id) == 61)
        if (HOPS(legs.id) && !HOPS(leap.was) && !leap.on) { leap.on = 1; leap.from = FRAME; }
        leap.was = legs.id;
        if (leap.on) {                                  // 3 frames to take off, 16 in the air, 6 to land
            int t = (int)(FRAME - leap.from), id = legs.id; float u;
            if (t < 0 || t >= (STEPS(id) ? 19 : 25) || bike || riding() || (id > 5 && id < 40)) { leap.on = 0; leap.why = id; }        // on the move he lands straight into the next step; 6 to 39: cars, falls
            else {
                own |= own & 4 ? 1 : 3;
                if (t < 3) huang_pose(M_LAUNCH, t / 3.0f);
                else if (t < 19) { u = (t - 2) / 17.0f; huang_pose(M_GLIDE, u); legs.at.m[11] += 4 * leap_high * u * (1 - u); }
                else huang_pose(M_LAND, (t - 19) / 6.0f);
            }
        }
        int gun_ = gun_of_player(), kind = gun_ >= 0 ? gun_like[gun_] : -1, how = holds;        // on his feet he always has his weapon in his hand
        if (gun_ >= 0 && !bike && !riding() && (legs.id == 1 || legs.id == 105 || STEPS(legs.id))) { if (kind == G_SAW) how = 8; else if (kind >= G_BATON) how = 4; else if (!holds) how = 2;
            if (hold[kind].over) how = 16 | kind << 8 | ((now.id == 256) == (kind == G_BAT || kind == G_SWORD) && now.id >= 220 ? 32 : 0); }
        tossing(); if (toss.now >= 0 && !bike && !riding() && legs.id >= 0) { how = 16 | 64 | toss.now << 8; gun_ = toss.kind == 21 ? G_MOLOTOV : G_GRENADE; twin = 0; }
        if (legs.id == 39 || legs.id == 219) {          // the water hides what is under it: a sheet at its surface that leaves no colour, only depth
            static const float sheet[4][3] = { { -3,-3,0 }, { 3,-3,0 }, { -3,3,0 }, { 3,3,0 } }; Mat W = still; W.m[0] = 1; W.m[9] = legs.at.m[9]; W.m[10] = legs.at.m[10]; W.m[11] = legs.at.m[11] - (legs.id == 39 ? 0.25f : 0);
            static const u32 cmd[9] = { 0x1E000000, 0x22000000, 0xE8FFFFFF, 0xE90000FF, 0x04040004, 0xE8000000, 0xE9000000, 0x22000001, 0x1E000001 };
            UPLOAD((void *)0x08C11EC0, W.m); p = GE; for (i = 0; i < 9; i++) { if (i == 4) { *p++ = 0x12000180; p = go(p, 0x01, (const u32 *)sheet); } *p++ = cmd[i]; } GE = p;
        }
        huang_draw(out, own, person.size / 4096.0f, how, quarter);
        p = GE; *p++ = 0xC6000101; GE = p;
        if (guns) seen_him = FRAME;
        for (i = 0; i < 4; i++) if (flying[i].model && FRAME - flying[i].when < 2) {
            float m[12], c, s, z = person.size / 4096.0f, l = SQRT(legs.at.m[3]*legs.at.m[3] + legs.at.m[4]*legs.at.m[4]), fx, fy; int k = flying[i].turn * 5700; l = l > 1e-5f ? z / l : z; fx = legs.at.m[3] * l; fy = legs.at.m[4] * l;
            c = SIN((s16_)(k + 16384)) / 4096.0f; s = SIN((s16_)k) / 4096.0f; m[0] = fy; m[1] = -fx; m[2] = 0; m[3] = -fx * s; m[4] = -fy * s; m[5] = z * c; m[6] = -fx * c; m[7] = -fy * c; m[8] = -z * s;
            for (k = 0; k < 3; k++) m[9+k] = flying[i].at[k]; draw_gun(m, flying[i].model == 0x109 ? G_MOLOTOV : G_GRENADE);
        }
        if (how & 64 ? toss.now < 4 : how) { draw_gun(out[GUN].m, gun_ >= 0 ? gun_ : gun_of_pose(out[GUN].m)); if (twin && !(how & 12)) draw_gun(twin_m, gun_); }
        p = GE; *p++ = 0xC6000101; *p++ = 0x57FFFFFF; *p++ = cull; GE = p;
        return 1;
    }
#endif
#ifdef NPC
    if (npc && (now.woman || !is_player())) {           // everyone else
        if (blob && legs.id >= 0 && now.id >= 0 && !bike && !riding()) stroll(out, mask >> GUN & 1, now.woman);
        if (legs.id >= 0 && !bike && !riding()) for (i = 0; i < BONES; i++) {      // about as tall as the player (measured side by side), scaled about the spot he stands on
            int k; float s = now.woman ? 0.99f : npc_look() == 3 ? 1.0f : 1.03f; for (k = 0; k < 12; k++) out[i].m[k] = k < 9 ? out[i].m[k] * s : legs.at.m[k] + (out[i].m[k] - legs.at.m[k]) * s; }
        npc_draw(out, npc_look(), now.woman); p = GE; *p++ = 0xC6000101; GE = p;
        if (mask >> GUN & 1) draw_gun(out[GUN].m, gun_of_pose(out[GUN].m));
        p = GE; *p++ = 0xC6000101; *p++ = 0x57FFFFFF; *p++ = cull; GE = p; if (last_time && !no_me && (u32)now.anim - (u32)last_time < 624) keep();       // only the one who died: the living are drawn elsewhere, without dying()
        return 1;
    }
#endif
    BIND(&skin[now.woman ? 0 : 1], *(unsigned char **)0x08C1FCCC + now.colours * 64);
    p = GE; *p++ = 0xC6000101; GE = p;                  // softened pixels
#ifndef HUANG                                            // (with the big model this is only the way out if that could not be loaded)
    me = !now.woman && is_player();
    if (me) dress();
#endif
    if (now.woman) {
        PIECE(TORSO, wtorso);
        for (i = UARM; i < THIGH; i++) { int j; for (j = 0; j < 6; j++) out[i].m[j] *= 0.74f; }           // thinner arms
    } else { PIECE(TORSO, torso); PIECE(TORSO, collar); }
#ifndef HUANG
    if (own_face && me) {                    // his own face: the neck as usual, the head with the picture of him
        piece(out[HEAD].m, v_head, i_head, 16);
        BIND(&face, face_pal);
        p = GE; *p++ = 0xC6000101; GE = p;
        PIECE(HEAD, hhead);
        dress();
    } else
#endif
    PIECE(HEAD, head);
    for (i = 0; i < 2; i++) {
        if (i) {                                        // the left side is the right one mirrored (both sides of every surface are drawn, so nothing else changes)
            int b, j; for (b = UARM2; b <= SHIN2; b++) if (b != THIGH && b != SHIN) for (j = 0; j < 3; j++) out[b].m[j] = -out[b].m[j];
        }
        PIECE(UARM + 2*i, uarm); PIECE(FARM + 2*i, farm);
        if (now.woman) { PIECE(THIGH + 2*i, wthigh); PIECE(SHIN + 2*i, wshin); } else { PIECE(THIGH + 2*i, thigh); PIECE(SHIN + 2*i, shin); }
    }
    if (mask >> GUN & 1) PIECE(GUN, gun);
    p = GE; *p++ = 0xC6000101; *p++ = 0x57FFFFFF; *p++ = cull; GE = p;
    return 1;
}
__attribute__((noinline)) static void alone(void) {                               // draw an upper body for which no legs came
    struct Now t; if (!body.anim) return;
    t = now; now = legs = body; legs.id = -1; model(); legs.anim = body.anim = 0; now = t;
}
static void lying(void) {                               // once per picture
    static u32 done __attribute__((section(".data"))) = 0; struct Now a, b; int i, s; const char *ped = *(const char *volatile *)0x08C0D160;
    if (done == FRAME || !VALID(ped) || st.mode == NORMAL) return;
    done = FRAME; a = legs; b = now; no_me = 1; s = last_time; last_time = 0;
    for (i = 0; i < FALLEN; i++) {
        int left = (int)(fallen[i].till - FRAME); float x, y; if (left <= 0 || left > 1498) continue;      // newer: the game still draws this one itself
        x = S32(ped,48) / 4096.0f - fallen[i].legs.at.m[9]; y = S32(ped,52) / 4096.0f - fallen[i].legs.at.m[10]; if (x * x + y * y > 2500.0f) continue;
        legs = fallen[i].legs; now = fallen[i].body; if (left < 32) legs.fade = legs.fade * left >> 5; model();
    }
    no_me = 0; last_time = s; legs = a; now = b;
}
void finish(void) {                                     // replaces the last call of the picture drawer
    T0_; Rec *c = &rec; u32 *p, fpu = fpu_quiet(); int i; show_fps();
    if (c->start) {
        p = GE; *p++ = 0x0B000000; GE = p; go(c->start, 0x08, p);        // the game's own pictures are skipped
        if (now.anim && (now.id & 1) && (now.id < 220 || now.id == 275)) {                 // legs: usually drawn just before their upper body
            float dx = body.at.m[9] - now.at.m[9], dy = body.at.m[10] - now.at.m[10];
            if (legs.anim) slices(&legpics);
            legs = now; legpics = rec;
            if (body.anim && dx * dx + dy * dy < 0.25f) { now = body; body.anim = 0; model(); legs.anim = 0; } else if (body.anim) { i = now.anim == body.anim + 48; alone(); legs = now; if (i) legs.anim = 0; }     // lying down, a person's own legs can be 2 m off: the 3D figure already has them
        } else {
            alone();
            if (now.anim && legs.anim) { if (!model()) { flat[6]++; slices(&legpics); slices(&rec); } legs.anim = 0; }
            else if (now.anim) { body = now; if (now.id >= 220) alone(); }       // riding: no legs at all. Otherwise they may still come
            else { flat[7]++; slices(&rec); }
        }
        c->start = 0; lying();
    } else if (legs.anim) { flat[7]++; slices(&legpics); legs.anim = 0; }
    fpu_back(fpu); T1_(in_people);
#ifdef SHOWFPS
    n_people++;
#endif
    FINISH();
}
// The game's visibility box of every water tile lies 21 m below the surface. Seen from high above nobody notices, but near
// the surface the tile around the player counts as out of sight and is left out. Lift the box to where the water is.
// s: bounding ball (4 floats), box middle (4), box half size (4); the tile's matrix is at -64, its drawing flags at +52.
static int water __attribute__((section(".data"))) = 0;  // the piece being drawn: 0 no water, 2 water next to the camera, 3 other water
int visible(int *s) {
    water = 0;
    if (s[13] == 0xC && (u32)s[10] < 0x3A000000) {
        void *cam = *(void *volatile *)0x08B542E0; const float *f = (const float *)s;
        if (s[2] < 0) s[2] = s[6] = 0;
        water = 3;
        if ((u32)cam >= 0x08800000 && (u32)cam < 0x0C000000) {
            u32 fpu = fpu_quiet(); int x = S32(cam,256) / 4096 - (int)f[-13], y = S32(cam,260) / 4096 - (int)f[-9]; fpu_back(fpu);
            if (x > -24 && x < 24 && y > -24 && y < 24) water = 2;
        }
    }
    return game_visible(s);
}
// See-through pieces of the map are now cut at the screen edge like all others (patch.py), as big triangles reaching behind
// the camera get lost otherwise. 2 = cut, 3 = draw whole. The game's own test would use the misplaced box for water.
int cuts(void *box, float size) { return water ? water : game_cuts(box, size); }
// The cutter writes its corners as fully solid. Where the surface is see-through, take that from the surface instead.
void cutter(void *corners, int n) {
    T0_; u32 *p = GE - 1; int i, clear = 0;
    for (i = 0; i < 48; i++, p--) if (*p >> 24 == 0x58) { clear = (*p & 255) != 255; break; }
    if (clear) *GE++ = 0x53000002;
    { u32 fpu = fpu_quiet(); game_cutter(corners, n); fpu_back(fpu); }
    if (clear) *GE++ = 0x53000003;
    T1_(in_cut);
#ifdef SHOWFPS
    n_cut++; n_corner += n;
#endif
}
#include "big_info.h"
// The game's fog is nearly white at every hour, which its high camera never shows. At street level everything far away
// glows white at night (and the game's bloom doubles that). From dusk to dawn the fog may not be brighter than the scene.
extern u32 game_colour(const float *sky, int id, float dim);
u32 haze(const float *sky, int id, float dim) {
    if (big_state == 2) { u32 l = *(volatile u32 *)(BIG_INFO + 72); return l ? l & 0xFFFFFF : game_colour(sky, 0x1D, 0); }      // the longer view: far away everything ends in the colour the sky is filled with
    u32 c = game_colour(sky, id, dim), fpu = fpu_quiet(); int i, top = 0, most = 0, t = S32(sky, 11012), late;
    late = t >= 20 << 12 || t < 6 << 12 ? 4096 : t >= 19 << 12 ? t - (19 << 12) : t < 7 << 12 ? (7 << 12) - t : 0;   // clock: 4096 = one hour
    for (i = 0; i < 3; i++) {
        float f = sky[i * 2]; int v = f > 0 && f < 1e6f ? (int)f / 2048 : 0, k = c >> (i * 8) & 255;    // colour 0: the light on the ground
        if (v > most) most = v;
        if (k > top) top = k;
    }
    fpu_back(fpu); most = most * 6 / 5;
    if (late && most < top) {
        int s = 4096 - (4096 - most * 4096 / top) * late / 4096;
        c = (c & 0xFF000000) | ((c & 255) * s >> 12) | ((c >> 8 & 255) * s >> 12) << 8 | ((c >> 16 & 255) * s >> 12) << 16;
    }
    return c;
}
// The game gives back its hold on the path cells around someone (8AE2CD0). Now and then one of them has been put away already: its place then
// holds a mark instead of an address, and the game writes to it, which a real PSP does not take. Those are left alone here.
void let_go(const unsigned char *at, int r) {
    char *t = *(char *volatile *)0x08C09CC0; int x, y, x0 = at[0] - r, x1 = at[0] + r, y0 = at[1] - r, y1 = at[1] + r;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > 99) x1 = 99; if (y1 > 139) y1 = 139;
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) { u32 p = *(volatile u32 *)(t + 800 * y + 8 * x); if (p < 0x08800000 || p >= 0x0C000000) continue; *(volatile unsigned char *)(p + 193) = 0; --*(volatile unsigned char *)(p + 8); }
}
// PSP-2000 and later have 32 MB more. The game would take all of it for itself without using it; it gets what it has on a PSP-1000, our second part (big.c) gets the rest.
extern int mem_total(void); extern void game_turns(int);
static volatile int big_at __attribute__((section(".data"))) = 0x11, big_size __attribute__((section(".data"))) = 0x11, big_state __attribute__((section(".data"))) = 0;

int memory_left(void) { int n = mem_total(); if (n > 0x1C00000) { big_state = 1; n = 0x1295800 + (PAK2_SIZE ? 0x380000 : 0x200000); } else n -= (GUNS1_SIZE + 0x1FFF) & ~0xFFF; return n; }      // 2 MB more than on a PSP-1000: with many cars, police and explosions its own store can run dry, and it never checks
// PSP-2000/3000: the city comes from a second store further back on the disc, with pictures of twice the size (model/pak2.py makes it from the player's own disc).
int opens(const char *p, int flags, int mode) {
    static const char want[] = "GAME.PAK"; int n = 0, i, f; if (PAK2_SIZE && big_state && (u32)p >= 0x08800000 && (u32)p < 0x0C000000) {
        while (n < 256 && p[n]) n++; for (i = 0; i < 8 && n >= 8; i++) if ((p[n-8+i] & 0xDF) != (want[i] & 0xDF)) break;
        if (i == 8 && n >= 8 && (f = io_open(PAK2_PATH, 1, 0777)) >= 0) return f; }
    return io_open(p, flags, mode);
}
// The city's own store in memory: bigger pictures need more of it.
// Each cell is read into the end of one of four buffers and unpacked in place from its start; the game's are 0x67800 bytes, just enough for its own cells.
#define CELL_MORE 0x18800
void *cell_room(void *a, int n, int al) { if (PAK2_SIZE && big_state) n += CELL_MORE; return ((void *(*)(void *, int, int))0x089385BC)(a, n, al); }
int cell_ask(void *a, int id, void *who, char *to, int x, int y) { if (PAK2_SIZE && big_state) to += CELL_MORE; return ((int (*)(void *, int, void *, char *, int, int))0x089F7360)(a, id, who, to, x, y); }
// While a cell is being unpacked the game already uses what the cell's list says is ready; with bigger pictures that list runs ahead, so everything waits for the end.
void cell_part(void *a, int n) { if (!(PAK2_SIZE && big_state)) ((void (*)(void *, int))0x089F1AEC)(a, n); }
void street_room(void *a, int n) { if (PAK2_SIZE && big_state) n += 0x280000; ((void (*)(void *, int))0x089F68B4)(a, n); }
// Which 3 x 3 cells are loaded hangs on where the middle of the view meets the ground. Seen from the street that is up to 64 m off, and as soon as the
// view is level or goes up it even lies BEHIND the camera: the street in front was put away. Here it is always a little ahead, so the ground around the player stays.
static int ahead_(const int *v, const int *lo, const int *hi, int at) {
    const char *cam = *(const char *volatile *)0x08B542E0; int r = *v < *lo << 12 ? *lo << 12 : *v > *hi << 12 ? *hi << 12 : *v;
    if ((u32)cam >= 0x08800000 && (u32)cam < 0x0C000000 && S32(cam,252) < 2048) { u32 fpu = fpu_quiet(); float x = S32(cam,244), y = S32(cam,248), l = x * x + y * y; if (l > 1e4f) r = (int)((at ? y : x) / __builtin_sqrtf(l) * (32 * 4096.0f)); fpu_back(fpu); }
    return r;
}
int *ahead_x(int *out, const int *v, const int *lo, const int *hi) { *out = ahead_(v, lo, hi, 0); return out; }
int *ahead_y(int *out, const int *v, const int *lo, const int *hi) { *out = ahead_(v, lo, hi, 1); return out; }
// The longer view (big.c): what lies beyond the game's own 3 x 3 cells is drawn first. On a PSP-1000 this only passes the call on.
extern void game_scene(void *), game_lens(void *, int);
// The game lays the tazer's beam along the road, from foot to foot. Here it leaves the two prongs, crackles, and ends at the other one's chest.
#define game_lines ((void (*)(void *, int, int, int, const void *, const void *))0x089100C0)
void beam(void *list, int prim, int kind, int n, const void *index, const float *v) {
    static float zap[6][12][3] __attribute__((aligned(64),section(".data"))) = { { { 0 } } }; static int turn __attribute__((section(".data"))) = 0;
    u32 fpu = fpu_quiet(); int s, i, k; const float *me = prong.at; float d[3], a = v[0] - me[0], b = v[1] - me[1], c, l;
    for (k = 0; k < 3; k++) d[k] = v[3+k] - v[k]; l = d[0]*d[0] + d[1]*d[1];
    if (FRAME - prong.when > 3 || a*a + b*b > 2.5f || l < 0.5f || l > 2500 || d[2]*d[2] > l) { fpu_back(fpu); game_lines(list, prim, kind, n, index, v); return; }
    l = 1 / SQRT(l); a = -d[1] * l; b = d[0] * l;             // sideways
    for (s = 0; s < 2; s++) {
        float (*o)[3] = (float (*)[3])((u32)zap[turn = (turn + 1) % 6] | 0x40000000); u32 r = FRAME * 7919 + s * 104729;
        for (i = 0; i < 12; i++) {
            float t = i / 11.0f, w = i == 0 || i == 11 ? 0 : 0.0011f, side, up; r = r * 1103515245 + 12345; side = ((int)(r >> 16 & 127) - 64) * w; up = ((int)(r >> 23 & 127) - 64) * w;
            for (k = 0; k < 3; k++) { c = k < 2 ? v[3+k] : (d[2] > 0.4f ? prong.at[2] : v[5] + 1.1f) - s * 0.12f; o[i][k] = prong.at[k] + (c - prong.at[k]) * t; }
            o[i][0] += a * side; o[i][1] += b * side; o[i][2] += up + (s ? -0.027f : 0.027f) * (1 - t);
        }
        fpu_back(fpu); game_lines(list, 2, kind, 12, 0, (void *)((u32)o & ~0x40000000)); fpu_quiet();
    }
    fpu_back(fpu);
}
void scene(void *all) {
    char *cam = *(char *volatile *)0x08B542E0;
    if (big_state == 2 && (u32)cam >= 0x08800000 && (u32)cam < 0x0C000000 && !((u32)cam & 3)) {
        u32 fpu = fpu_quiet(); int far = S32(cam,96) >> 12, r;
        game_lens(cam, 0); GE = (u32 *)((int (*)(int, char *, u32 *))BIG)(1, cam, GE); game_lens(cam, 1);
        r = *(volatile int *)(BIG_INFO + 4); if (r >= 150 && r <= 640 && far >= 100 && far <= 400) S32(cam,96) = S32(cam,608) = r << 12;
        fpu_back(fpu); game_scene(all);
        fpu = fpu_quiet(); GE = (u32 *)((int (*)(int, char *, u32 *))BIG)(2, cam, GE); fpu_back(fpu); return;
    }
    game_scene(all);
}
// The game works the camera out once per step. With two pictures per step it is done again for each, else he would seem to jump back and forth.
static struct { void *cam; int at[3], was[3]; } raw __attribute__((section(".data"))) = { 0 };
static void again(void) {
    void *cam = *(void *volatile *)0x08B542E0; int i, k, far = 0, keep[3];
    if ((u32)cam < 0x08800000 || (u32)cam >= 0x0C000000 || ((u32)cam & 3)) return;
    k = kind(cam); if (k >= 0 && saved[k].cam == cam) { raw.cam = 0; hook(cam); return; }
    if (BETWEEN) { for (i = 0; i < 3; i++) { int d; raw.was[i] = raw.at[i]; raw.at[i] = S32(cam,256+4*i); d = raw.at[i] - raw.was[i]; if (raw.cam != cam || d > 20480 || d < -20480) far = 1; } raw.cam = cam; }
    if (BETWEEN && !far) {
        for (i = 0; i < 3; i++) { keep[i] = S32(cam,256+4*i); S32(cam,256+4*i) = raw.was[i] + (raw.at[i] - raw.was[i]) / 2; }
        original(cam); for (i = 0; i < 3; i++) S32(cam,256+4*i) = keep[i];
    } else original(cam);
}
// The game moves everybody on at the end of a picture. With two pictures per step that must happen after the second only, else all goes at double speed.
extern void game_move(void *);
#include "fast.h"
void move_on(void *all) { if (half == 4) place(is, mid); if (half != 1) game_move(all); }
void move_rest(void *p, void (*f)(void *)) { if (half != 1) f(p); }
#undef was
#undef is
#undef mid
void turns(int n) {
    if (big_state == 1 && blob_state < 0) {
        int f, r = -1; big_state = -2;
        if (mem_alloc(2, "big", 2, 0x1400000, (void *)BIG) >= 0 && (f = io_open("disc0:/PSP_GAME/SYSDIR/EBOOT.BIN", 1, 0)) >= 0) {
            io_seek(f, big_at, 0); r = io_read(f, (void *)BIG, big_size); io_close(f); cache_out(); if (r == big_size) big_state = 2; }
    }
    if (!big_state) fps.on = 0;                         // PSP-1000: a steady 30
    loop(n); playing = 0;
#ifdef SHOWFPS
    probe_turn();
    { static s64_ from __attribute__((section(".data"))) = 0; static int then __attribute__((section(".data"))) = 0, steps __attribute__((section(".data"))) = 0; s64_ t = game_time(); int d = (int)(t - from), i, a;
      if (d > 1000000 || d < 0) {
        int np = fps.shown - then, ns = fps.steps - steps; if (np < 1) np = 1; if (ns < 1) ns = 1; if (d < 0 || d > 30000000) d = 1000000;
        gauge.value[0] = (np * 1000 + d / 2000) / (d / 1000); gauge.value[2] = blocks; gauge.value[3] = cost.show / np / 100; gauge.value[4] = cost.lists ? cost.ge / np / 100 : 0;
        t = game_time(); for (i = 0; i < 400; i++) __asm__ volatile(".rept 64\n addiu %0, %0, 1\n .endr" : "=r"(a) : "0"(i)); a = (int)(game_time() - t); if (a > 0) gauge.value[1] = 400 * 65 / a;
        if (gauge.value[1] < 290) power_fast(333, 333, 166);
        cost.step = cost.show = cost.ge = cost.lists = 0; then = fps.shown; steps = fps.steps; from = game_time(); } }
#endif
}
