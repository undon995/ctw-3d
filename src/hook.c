// First-person view, linked into the game's own EBOOT at a fixed address.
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
// up / forward offsets in 1/4096 units, [mode][on foot, driving]; first person in a vehicle starts at its front edge
static struct { int mode; u32 old; FpOffset o[2][2]; } st __attribute__((section(".data"))) =
    { BEHIND, 0, { { { 11800, -16500 }, { 11500, -30000 } }, { { 6700, 500 }, { 0, 0 } } } };

// slices/depth (1/4096): how the pictures are stacked into a body; turn: how far the body turns with the heading;
// size: 4096 = a 1.8 m person; solid: 1 = 3D people; pitch of the on-foot camera; raise in 1/4096: keeps feet above the ground
struct { int slices, depth, turn, pitch, raise, size, solid; } person __attribute__((section(".data"))) = { 9, 1100, 8200, -4300, 1700, 4700, 1 };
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
static void turn(int k) {
    int v = k < 2;
    look.tilt += look.ud * 260;
    look.side = v ? (s16_)(look.side + look.lr * 420) : 0;
    if (st.mode == FIRST) { look.side = limit(look.side, -12000, 12000); look.tilt = limit(look.tilt, -9000, 7000); }
    if (v && !look.lr) look.side = look.side * 7 / 8;
    if (v && !look.ud) look.tilt = look.tilt * 7 / 8;
}
static void controls(void) {
    Pad c; u32 hit; int du = 0, df = 0;
    c.buttons = 0; PEEK(&c, 1);
    hit = c.buttons & ~st.old; st.old = c.buttons;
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
#define VALID(p) ((u32)(p) >= 0x08800000 && (u32)(p) < 0x0A000000 && !((u32)(p) & 3))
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
    look.yaw += d; look.on = 1; S16(cam,304) = look.yaw;
}
__attribute__((section(".text.entry"))) void hook(void *cam) {
    int k = kind(cam), idx, yaw, fresh = 0; void *ped; Saved *s;
    if (k < 0) { original(cam); return; }
    s = &saved[k]; yaw = s->nowy; k == 4 && s->cam == cam ? 0 : (fresh = 1); undo(cam, s);
    idx = PLAYER_INDEX;
    if (st.mode == NORMAL || (u32)idx > 1) { original(cam); return; }
    ped = PLAYER_TABLE[idx];
    if ((u32)ped < 0x08800000 || (u32)ped >= 0x0C000000 || ((u32)ped & 3) || (k == 4 && !stares(cam, ped))) { original(cam); return; }
    s->pos[0] = S32(cam,256); s->pos[1] = S32(cam,260); s->pos[2] = S32(cam,264);
    s->pitch = S16(cam,300); s->yaw = S16(cam,304);
    if (k == 4) {                                       // swing round behind the player, as the game's own camera does
        int face = fp_atan2(S16(ped,34), S16(ped,36));
        S16(cam,304) = fresh ? face : yaw + (s16_)(face - yaw) / 12;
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
    if ((u32)p < 0x08800000 || (u32)p >= 0x0A000000) return;
    p = (unsigned char *)((u32)p | 0x40000000);         // uncached, so the graphics chip sees it too
    if (p[7] != 255) return;
    for (i = 0; i < 128 && p[3] == 0 && p[7] == 255 && !(p[4] | p[5] | p[6]); i++, p += 64) p[7] = 0x80;
}
static u32 *go(u32 *p, u32 cmd, const u32 *to) {
    u32 a = (u32)to & 0x0FFFFFFF; *p++ = 0x10000000 | (a >> 8 & 0xF0000); *p++ = cmd << 24 | (a & 0xFFFFFF); return p;
}
void *memcpy(void *d, const void *s, unsigned int n) { u32 *a = d; const u32 *b = s; for (; n >= 4; n -= 4) *a++ = *b++; return d; }   // the compiler copies our structs with this (whole words only)
#include "pose.h"
#define BIND(t, clut) game_bind(0, t, clut)
static struct Now { const unsigned char *anim; Mat at; int id, woman, colours, fade; float frame; } now __attribute__((section(".data"))) = { 0 }, legs __attribute__((section(".data"))) = { 0 }, body __attribute__((section(".data"))) = { 0 };
static Rec legpics __attribute__((section(".data"))) = { 0 };
static void note(const float *m, const unsigned char *anim, float l) {   // remember which animation frame is being drawn, and where
    int f = *(const int *)anim, i; float k;
    if (!person.solid || (u32)f >= 552 || l < 1e-6f) return;
    k = 1 / __builtin_sqrtf(l);
    for (i = 0; i < 12; i++) now.at.m[i] = i < 6 ? m[i] * k : m[i];
    now.at.m[2] = now.at.m[5] = 0;
    now.woman = f < 276; now.id = f % 276; now.frame = *(const int *)(anim + 4) + anim[24] / 256.0f; now.colours = anim[37]; now.fade = anim[39] * 255 / 31;
    if (pose_index[now.id].at != 0xFFFF) now.anim = anim;
}
// A real PSP stops dead on float overflow, division by zero and the like. Our own maths must never be able to do that.
static inline u32 fpu_quiet(void) { u32 o; __asm__ volatile("cfc1 %0, $31" : "=r"(o)); __asm__ volatile("ctc1 %0, $31" :: "r"(o & ~0x0003FF80)); return o; }
static inline void fpu_back(u32 o) { __asm__ volatile("ctc1 %0, $31" :: "r"(o & ~0x0003F000)); }
static void tilt_(void *list, float *m, const unsigned char *anim) {                       // replaces the matrix upload in the picture drawer
    void *cam = *(void *volatile *)0x08B542E0; int k, i, yaw; float *b = rec.b, d, l, s, c;
    rec.start = 0; now.anim = 0;
    if ((u32)cam < 0x08800000 || (u32)cam >= 0x0C000000 || ((u32)cam & 3) || st.mode == NORMAL) { UPLOAD(list, m); return; }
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
void tilt(void *list, float *m, const unsigned char *anim) { u32 o = fpu_quiet(); tilt_(list, m, anim); fpu_back(o); }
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
__attribute__((noinline)) static void piece(const float *m, const short *v, const unsigned char *idx, int n) {
    float g[12]; int i; u32 *p;
    for (i = 0; i < 12; i++) g[i] = i < 9 ? m[i] * 2 : m[i];             // mesh units are 1/16384 m, the GE reads 1/32768
    UPLOAD((void *)0x08C11EC0, g);
    p = GE; *p++ = 0x12000942;                                           // 16-bit uv, normal, position; 8-bit indices
    p = go(p, 0x02, (const u32 *)idx); p = go(p, 0x01, (const u32 *)v);
    *p++ = 0x04040000 | n; GE = p;
}
#include "face.h"
static int own_face __attribute__((section(".data"))) = 0;
#define BITS(f) (((union { float a; u32 b; }) { f }).b)
// on a motorcycle (the drawing spot is then at the handlebars, over a metre from him)
static int riding(void) { int i = legs.id; return i == 91 || i == 93 || i == 165 || i == 167 || i == 213 || i < 0; }
static int is_player(void) {
    int i = PLAYER_INDEX; const char *ped; float x, y;
    if ((u32)i > 1) return 0;
    ped = PLAYER_TABLE[i];
    if ((u32)ped < 0x08800000 || (u32)ped >= 0x0C000000 || ((u32)ped & 3)) return 0;
    x = S32(ped,48) / 4096.0f - legs.at.m[9]; y = S32(ped,52) / 4096.0f - legs.at.m[10];
    return x * x + y * y < (riding() ? 2.5f : 0.04f);
}
static float sunk(void) {                               // the game lets people sink into the ground at a car door (the roof hides it from above)
    float f = now.frame, z = now.id == 14 ? 1.89f - 0.264f * f : now.id == 12 && f < 3 ? 0.172f * f - 0.05f : 0; return z > 0 ? z : 0;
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
__attribute__((noinline)) static int model(void) {                                // the 3D person; 0 = no pose known for this animation
    static Mat out[BONES] __attribute__((section(".data"))) = { { { 0 } } };
    legs.at.m[11] += sunk();
    int mask = pose(out, &legs.at, &now.at, legs.id, legs.frame, now.id, now.frame, person.size / 4096.0f), i, cull = 0x1D000001; u32 *p;
    if (!mask) return 0;
    if (riding()) lean(out);
    if (st.mode == FIRST) {                             // do not draw ourselves around our own eyes
        const char *cam = *(char *volatile *)0x08B542E0; float x = S32(cam,256) / 4096.0f - legs.at.m[9], y = S32(cam,260) / 4096.0f - legs.at.m[10];
        if (x * x + y * y < 0.5f) return 1;
    }
    for (p = GE - 1, i = 0; i < 1500; i++, p--) if (*p >> 24 == 0x1D) { cull = *p; break; }     // current culling, to put back
    p = GE;
    *p++ = 0x21000000; *p++ = 0x483F8000; *p++ = 0x493F8000; *p++ = 0x4A000000; *p++ = 0x4B000000; *p++ = 0xDE000006; *p++ = 0xE7000000;
    *p++ = 0x23000001; *p++ = 0xDBFF0806; *p++ = 0x22000001; *p++ = 0x18000001; *p++ = 0xC9000100; *p++ = 0x1E000001; *p++ = 0x17000001;
    *p++ = 0x55B4B4B4; *p++ = 0x56C8C8C8; *p++ = 0x57000000; *p++ = 0x58000000 | legs.fade; *p++ = 0x1D000000; GE = p;
    BIND(&skin[now.woman ? 0 : 1], *(unsigned char **)0x08C1FCCC + now.colours * 64);
    p = GE; *p++ = 0xC6000101; GE = p;                  // softened pixels
#define PIECE(b, name) piece(out[b].m, v_##name, i_##name, N_##name)
    PIECE(TORSO, torso);
    if (own_face && !now.woman && is_player()) {                    // his own face: the neck as usual, the head with the picture of him
        piece(out[HEAD].m, v_head, i_head, 14);
        BIND(&face, face_pal);
        p = GE; *p++ = 0xC6000101; *p++ = 0x48000000 | BITS(3.315789f) >> 8; *p++ = 0x49000000 | BITS(7.75f) >> 8;
        *p++ = 0x4A000000 | BITS(-1.675987f) >> 8; *p++ = 0x4B000000 | BITS(-0.044922f) >> 8; GE = p;
        piece(out[HEAD].m, v_head, i_head + 16, N_head - 16);
        BIND(&skin[1], *(unsigned char **)0x08C1FCCC + now.colours * 64);
        p = GE; *p++ = 0xC6000101; *p++ = 0x483F8000; *p++ = 0x493F8000; *p++ = 0x4A000000; *p++ = 0x4B000000; GE = p;
    } else PIECE(HEAD, head);
    for (i = 0; i < 2; i++) { PIECE(UARM + 2*i, uarm); PIECE(FARM + 2*i, farm); PIECE(THIGH + 2*i, thigh); PIECE(SHIN + 2*i, shin); }
    if (mask >> GUN & 1) PIECE(GUN, gun);
    p = GE; *p++ = 0xC6000101; *p++ = 0x57FFFFFF; *p++ = cull; GE = p;
    return 1;
}
__attribute__((noinline)) static void alone(void) {                               // draw an upper body for which no legs came
    struct Now t; if (!body.anim) return;
    t = now; now = legs = body; legs.id = -1; model(); legs.anim = body.anim = 0; now = t;
}
void finish(void) {                                     // replaces the last call of the picture drawer
    Rec *c = &rec; u32 *p, fpu = fpu_quiet();
    if (c->start) {
        p = GE; *p++ = 0x0B000000; GE = p; go(c->start, 0x08, p);        // the game's own pictures are skipped
        if (now.anim && (now.id & 1) && (now.id < 220 || now.id == 275)) {                 // legs: usually drawn just before their upper body
            float dx = body.at.m[9] - now.at.m[9], dy = body.at.m[10] - now.at.m[10];
            if (legs.anim) slices(&legpics);
            legs = now; legpics = rec;
            if (body.anim && dx * dx + dy * dy < 0.25f) { now = body; body.anim = 0; model(); legs.anim = 0; } else if (body.anim) { alone(); legs = now; }
        } else {
            alone();
            if (now.anim && legs.anim) { if (!model()) { slices(&legpics); slices(&rec); } legs.anim = 0; }
            else if (now.anim) { body = now; if (now.id >= 220) alone(); }       // riding: no legs at all. Otherwise they may still come
            else slices(&rec);
        }
        c->start = 0;
    } else if (legs.anim) { slices(&legpics); legs.anim = 0; }
    fpu_back(fpu);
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
    u32 *p = GE - 1; int i, clear = 0;
    for (i = 0; i < 48; i++, p--) if (*p >> 24 == 0x58) { clear = (*p & 255) != 255; break; }
    if (clear) *GE++ = 0x53000002;
    { u32 fpu = fpu_quiet(); game_cutter(corners, n); fpu_back(fpu); }
    if (clear) *GE++ = 0x53000003;
}
// The game's fog is nearly white at every hour, which its high camera never shows. At street level everything far away
// glows white at night (and the game's bloom doubles that). From dusk to dawn the fog may not be brighter than the scene.
extern u32 game_colour(const float *sky, int id, float dim);
u32 haze(const float *sky, int id, float dim) {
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
